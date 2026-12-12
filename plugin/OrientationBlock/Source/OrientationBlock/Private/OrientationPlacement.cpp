#include "OrientationPlacement.h"
#include "OrientationPlacementMath.h"
#include "OrientationContinuation.h"
#include "OrientationBlockActors.h"
#include "OrientationBlockConfig.h"
#include "OrientationGeometry.h"
#include "AbstractInstanceManager.h"
#include "FGLightweightBuildableSubsystem.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableWalkway.h"
#include "FGBuildableBeam.h"
#include "FGBuildablePillar.h"
#include "Hologram/FGBeamHologram.h"
#include "Hologram/FGFactoryHologram.h"
#include "Hologram/FGFoundationHologram.h"
#include "Hologram/FGWallHologram.h"
#include "Hologram/FGWallAttachmentHologram.h"
#include "Hologram/FGPowerPoleHologram.h"
#include "Hologram/FGPowerPoleWallHologram.h"
#include "Hologram/FGPowerSwitchHologram.h"
#include "Hologram/FGPowerTowerHologram.h"
#include "Hologram/FGLadderHologram.h"
#include "Hologram/FGSplineHologram.h"
#include "Hologram/FGPipePartHologram.h"
#include "Hologram/FGWireHologram.h"
#include "Hologram/FGResourceExtractorHologram.h"
#include "Hologram/FGBlueprintHologram.h"
#include "Hologram/FGTrainPlatformHologram.h"
#include "Hologram/FGPassthroughHologram.h"
#include "Hologram/FGStackableStorageHologram.h"
#include "Hologram/FGPipeReservoirHologram.h"
#include "Hologram/FGFactoryBuildingHologram.h"
#include "Hologram/FGStackablePoleHologram.h"
#include "Hologram/FGStackableShelfHologram.h"
#include "Hologram/FGCeilingLightHologram.h"
#include "Hologram/FGFloodlightHologram.h"
#include "UObject/UnrealType.h"
#include "Components/StaticMeshComponent.h"

namespace OrientationPlacement
{
namespace
{
    struct FRotationAccess : AFGHologram { static auto Function() { return &FRotationAccess::ApplyScrollRotationTo; } };
    struct FAttachment
    {
        TWeakObjectPtr<AActor> Support;
        TWeakObjectPtr<UClass> BuildClass;
        TWeakObjectPtr<UObject> BlueprintDescriptor;
        TOptional<FLightweightBuildableInstanceRef> Instance;
        bool IsValid() const { return Instance.IsSet()?Instance->IsValid():Support.IsValid(); }
        FTransform Reference;
        FTransform Pose;
        double InitialScroll=0;
        uint64 UpdatedFrame=0;
        bool DirectBlock=false;
    };
    TMap<TWeakObjectPtr<AFGHologram>,FAttachment> Attachments;
    double Scroll(AFGHologram* H) { return (H->*FRotationAccess::Function())(0,false); }
    double Number(const UObject* O,const TCHAR* Name,double Default=0)
    {
        const auto* P=O?FindFProperty<FFloatProperty>(O->GetClass(),Name):nullptr;
        return P?P->GetPropertyValue_InContainer(O):Default;
    }
    const AFGBuildable* Default(const AFGHologram* H)
    {
        const auto Class=H->GetBuildClass();
        return Class?Cast<AFGBuildable>(Class->GetDefaultObject()):nullptr;
    }
    void SetSupport(AFGBuildableHologram* H,const FSupport& S)
    {
        static const auto* P=FindFProperty<FObjectPropertyBase>(AFGBuildableHologram::StaticClass(),TEXT("mSnappedBuilding"));
        if(P) P->SetObjectPropertyValue_InContainer(H,Cast<AFGBuildable>(S.Actor.Get()));
    }
    bool Tilted(const FTransform& T) { return !T.GetUnitAxis(EAxis::Z).Equals(FVector::UpVector,.00001); }
    bool SameReference(const FAttachment& A,const FSupport& S,const FTransform& Plane,const AFGHologram* H)
    {
        return A.Support==S.Actor && A.BuildClass.Get()==H->GetBuildClass()
            && A.Reference.GetRotation().Equals(Plane.GetRotation(),.001)
            && A.Reference.GetLocation().Equals(Plane.GetLocation(),.1);
    }
    void Prune()
    {
        for(auto It=Attachments.CreateIterator();It;++It)
            if(!It.Key().IsValid() || !It.Value().IsValid()) It.RemoveCurrent();
    }
}

bool Continuing(const AFGHologram* H)
{
    // Preserve native length/Zoop stages exactly as the original frame adapter did.
    for(const TCHAR* Name:{TEXT("mBuildableHologramBuildStep"),TEXT("mBuildStep")}) {
        if(const auto* P=FindFProperty<FEnumProperty>(H->GetClass(),Name)) {
            if(P->GetUnderlyingProperty()->GetSignedIntPropertyValue(P->ContainerPtrToValuePtr<void>(H))!=0) return true;
        } else if(const auto* Byte=FindFProperty<FByteProperty>(H->GetClass(),Name)) {
            if(Byte->GetPropertyValue_InContainer(H)!=0) return true;
        }
    }
    return false;
}

bool Describe(const AFGHologram* H,FCapability& Out)
{
    if(const auto* Blueprint=Cast<AFGBlueprintHologram>(H)) {
        Out=FCapability();
        // Use the native bounds visualization in actor-local space. This includes the
        // blueprint's origin offset without relying on private, non-reflected SDK fields.
        const auto* Property=FindFProperty<FObjectPropertyBase>(AFGBlueprintHologram::StaticClass(),TEXT("mBlueprintBoundsMesh"));
        const auto* Bounds=Property?Cast<UStaticMeshComponent>(Property->GetObjectPropertyValue_InContainer(Blueprint)):nullptr;
        if(!Blueprint->mBlueprintDescriptor || !Bounds || !Bounds->GetStaticMesh()) return false;
        const FTransform Local=Bounds->GetComponentTransform().GetRelativeTransform(Blueprint->GetActorTransform());
        Out.Bounds=Bounds->CalcBounds(Local).GetBox();
        if(!Out.Bounds.IsValid || Out.Bounds.Min.ContainsNaN() || Out.Bounds.Max.ContainsNaN()
            || Out.Bounds.GetSize().GetMin()<=KINDA_SMALL_NUMBER) return false;
        Out.Kind=EKind::Blueprint;
        Out.Anchor=FVector(Out.Bounds.GetCenter().X,Out.Bounds.GetCenter().Y,Out.Bounds.Min.Z);
        return true;
    }
    return DescribeBuildable(H?Default(H):nullptr,H,Out);
}

bool DescribeBuildable(const AFGBuildable* B,const AFGHologram* H,FCapability& Out)
{
    Out=FCapability();
    // These have native endpoint/resource placement contracts, not a rigid mounting plane.
    if(!H || !B || B->IsA<AOrientationBlock>() || H->IsA<AFGWireHologram>()
        || H->IsA<AFGSplineHologram>() || H->IsA<AFGPipePartHologram>()
        || H->IsA<AFGResourceExtractorHologram>() || H->IsA<AFGBlueprintHologram>()
        || H->IsA<AFGTrainPlatformHologram>() || H->IsA<AFGPassthroughHologram>()) return false;
    Out.Bounds=B->GetCombinedClearanceBox();
    if(const auto* F=Cast<AFGBuildableFoundation>(B)) {
        if(F->mWidth<=0 || F->mDepth<=0 || F->mHeight<=0) return false;
        const FVector Half(F->mWidth*.5,F->mDepth*.5,F->mHeight*.5);
        Out.Kind=EKind::Foundation; Out.Bounds=FBox(-Half,Half); Out.Anchor=FVector(0,0,-Half.Z);
    } else if(const auto* W=Cast<AFGBuildableWall>(B)) {
        if(W->mWidth<=0) return false;
        Out.Kind=EKind::Wall; Out.Anchor=FVector(0,-W->mWidth*.5,0);
    } else if(const auto* Beam=Cast<AFGBuildableBeam>(B)) {
        Out.Kind=EKind::Beam; Out.MountAxis=EAxis::X; Out.Anchor=FVector::ZeroVector;
        TArray<FFGClearanceData> Boxes; Beam->GetBeamClearanceData(Boxes,Beam->GetDefaultLength());
        Out.Bounds=FBox(ForceInit);for(const auto& Box:Boxes) if(Box.IsValid()) Out.Bounds+=Box.GetTransformedClearanceBox();
    } else if(H->IsA<AFGCeilingLightHologram>()) {
        Out.Kind=EKind::Floor;Out.Ceiling=true;
        if(Out.Bounds.IsValid) Out.Anchor=FVector(Out.Bounds.GetCenter().X,Out.Bounds.GetCenter().Y,Out.Bounds.Max.Z);
    } else if(H->IsA<AFGFloodlightHologram>()) {
        const auto* Mount=FindFProperty<FEnumProperty>(H->GetClass(),TEXT("mMountingType"));
        const bool Wall=Mount && Mount->GetUnderlyingProperty()->GetSignedIntPropertyValue(Mount->ContainerPtrToValuePtr<void>(H))!=0;
        Out.Kind=Wall?EKind::WallAttachment:EKind::Floor;Out.MountAxis=Wall?EAxis::X:EAxis::Z;
        if(Out.Bounds.IsValid) Out.Anchor=Wall?FVector(Out.Bounds.Min.X,Out.Bounds.GetCenter().Y,Out.Bounds.GetCenter().Z)
            :FVector(Out.Bounds.GetCenter().X,Out.Bounds.GetCenter().Y,Out.Bounds.Min.Z);
    } else if(H->IsA<AFGWallAttachmentHologram>()) {
        Out.Kind=EKind::WallAttachment; Out.MountAxis=EAxis::X;
        if(Out.Bounds.IsValid) Out.Anchor=FVector(Out.Bounds.Min.X,Out.Bounds.GetCenter().Y,Out.Bounds.GetCenter().Z);
    } else if(const auto* Walk=Cast<AFGBuildableWalkway>(B)) {
        Out.Kind=EKind::Floor; Out.Anchor=FVector(-Number(Walk,TEXT("mSize"))*.5,0,0);
    } else if(B->IsA<AFGBuildablePillar>() || H->IsA<AFGLadderHologram>()
        || H->IsA<AFGPowerPoleHologram>() || H->IsA<AFGPowerSwitchHologram>() || H->IsA<AFGPowerTowerHologram>()) {
        Out.Kind=EKind::Floor;
        if(Out.Bounds.IsValid) Out.Anchor=FVector(Out.Bounds.GetCenter().X,Out.Bounds.GetCenter().Y,Out.Bounds.Min.Z);
    } else if(H->IsA<AFGFactoryHologram>()) {
        // Inherit the original capability rule: floor-mounted factory subclasses include storage and reservoirs.
        // Resource, blueprint and connection-constrained families were excluded above.
        Out.Kind=EKind::Machine; Out.Grid=Number(H,TEXT("mGridSnapSize"),100);
        if(!FMath::IsFinite(Out.Grid)||Out.Grid<=0) return false;
    } else if(H->IsA<AFGGenericBuildableHologram>()) {
        const auto* Floor=FindFProperty<FBoolProperty>(H->GetClass(),TEXT("mCanSnapToFoundationFloor"));
        const auto* Socket=FindFProperty<FBoolProperty>(H->GetClass(),TEXT("mMustSnapToAttachmentPoint"));
        const bool NeedsSocket=Socket && Socket->GetPropertyValue_InContainer(H);
        if((!Floor || !Floor->GetPropertyValue_InContainer(H)) && !NeedsSocket) return false;
        Out.Kind=NeedsSocket?EKind::Socket:EKind::Floor;
        if(Out.Bounds.IsValid) Out.Anchor=FVector(Out.Bounds.GetCenter().X,Out.Bounds.GetCenter().Y,Out.Bounds.Min.Z);
    } else {
        const UClass* Native=H->GetClass();while(Native && !Native->HasAnyClassFlags(CLASS_Native))Native=Native->GetSuperClass();
        // Plain buildable/structural holograms are also used by workbenches, power storage and decorations.
        if(Native!=AFGBuildableHologram::StaticClass() && Native!=AFGFactoryBuildingHologram::StaticClass()
            && !H->IsA<AFGStackablePoleHologram>() && !H->IsA<AFGStackableShelfHologram>()) return false;
        Out.Kind=EKind::Floor;
        if(Out.Bounds.IsValid) Out.Anchor=FVector(Out.Bounds.GetCenter().X,Out.Bounds.GetCenter().Y,Out.Bounds.Min.Z);
    }
    return !Out.Anchor.ContainsNaN();
}

bool ResolveSupport(const FHitResult& Hit,FSupport& Out)
{
    Out=FSupport();if(!Hit.IsValidBlockingHit()) return false;
    Out.Actor=Hit.GetActor();
    if(const auto* Actor=Cast<AFGBuildable>(Hit.GetActor())) {
        Out.Buildable=Actor;Out.Transform=GetLWActorTransform(Actor);
        if(Actor->GetIsLightweightTemporary()) {
            FLightweightBuildableInstanceRef Instance;Instance.InitializeFromTemporary(Actor);
            Out.Instance=Instance;
        }
    } else if(auto* Manager=Cast<AAbstractInstanceManager>(Hit.GetActor())) {
        FInstanceHandle Handle;FLightweightBuildableInstanceRef Instance;
        if(!Manager->ResolveHit(Hit,Handle)||!AFGLightweightBuildableSubsystem::ResolveLightweightInstance(Handle,Instance)) return false;
        const auto Class=Instance.GetBuildableClass();
        Out.Buildable=Class?Class->GetDefaultObject<AFGBuildable>():nullptr;Out.Transform=Instance.GetBuildableTransform();
        Out.Instance=Instance;
    }
    return Out.Buildable && !Out.Transform.ContainsNaN() && Out.Transform.GetScale3D().Equals(FVector::OneVector,.001);
}

bool DescribeReference(const AFGBuildable* B,FCapability& Out)
{
    const auto* Property=B?FindFProperty<FClassProperty>(B->GetClass(),TEXT("mHologramClass")):nullptr;
    const auto* Class=Property?Cast<UClass>(Property->GetObjectPropertyValue_InContainer(B)):nullptr;
    return DescribeBuildable(B,Class?Class->GetDefaultObject<AFGHologram>():nullptr,Out);
}

bool CanUseHit(const AFGHologram* H,const FHitResult& Hit)
{
    FCapability C;FSupport S;
    if(!Describe(H,C)||C.Kind==EKind::Socket||!ResolveSupport(Hit,S)) return false;
    if(const auto* Blueprint=Cast<AFGBlueprintHologram>(H)) {
        // Proxy snapping and automatic-connection modes keep their native contracts.
        const auto DefaultMode=Blueprint->GetDefaultBuildGunMode();
        if(DefaultMode && !Blueprint->IsCurrentBuildMode(DefaultMode)) return false;
        if(!Cast<AOrientationBlock>(Hit.GetActor())) {
            const auto* Foundation=Cast<AFGBuildableFoundation>(S.Buildable);
            if(!Foundation || FMath::Abs(Foundation->mElevation)>.01
                || S.Transform.InverseTransformVectorNoScale(Hit.ImpactNormal).Z<.999) return false;
        }
    }
    if(const auto* Block=Cast<AOrientationBlock>(Hit.GetActor())) { FOrientationBlockFace Face;return Block->GetPlacementFace(Hit,Face); }
    // A non-block reference must be a real tilted buildable. No provenance dependency on a deleted cube.
    FCapability Reference;
    return Tilted(S.Transform) && DescribeReference(S.Buildable,Reference);
}

bool HasAttachment(const AFGHologram* H)
{
    const auto* A=Attachments.Find(const_cast<AFGHologram*>(H));
    const auto* Blueprint=Cast<AFGBlueprintHologram>(H);
    return A && A->IsValid() && A->BuildClass.Get()==H->GetBuildClass()
        && (!Blueprint || A->BlueprintDescriptor.Get()==Blueprint->mBlueprintDescriptor);
}

namespace
{
    // Native socket/beam results and the existing stacking rules retain priority.
    bool SolveNativePlacement(AFGBuildableHologram* H, const FSupport& S, const FCapability& C,
        const AFGBuildable* B, const FHitResult& Hit, const FVector& Normal, const FVector& Scale, FTransform& Desired)
    {
        bool Solved=false;
        const FTransform Native=H->GetActorTransform();
        Desired=Native;
        if(C.Kind==EKind::Socket || C.Kind==EKind::Beam) Solved=true;
        if(const auto* Existing=Cast<AFGBuildableFoundation>(S.Buildable)) {
            if(const auto* Next=Cast<AFGBuildableFoundation>(B))
                Solved=OrientationContinuation::CorrectNativeFoundation(*Existing,*Next,S.Transform,Native,Hit,Scale,Desired);
        }
        // Structural walls must choose their anchor from the hit, even after native success.
        if(C.Kind==EKind::Wall) {
            FTransform Aimed;
            const FQuat Upright=FRotator(0,S.Transform.Rotator().Yaw,0).Quaternion();
            const FQuat Source=Native.GetUnitAxis(EAxis::Z).Equals(FVector::UpVector,.001)
                ? Upright : S.Transform.GetRotation();
            const double Heading=(Source.Inverse()*Native.GetRotation()).Rotator().Yaw;
            const auto* Next=Cast<AFGBuildableWall>(B);
            if(const auto* Existing=Cast<AFGBuildableWall>(S.Buildable); Existing && Next)
                Solved=OrientationContinuation::ExtendWall(*Existing,*Next,S.Transform,Hit,Heading,Scale,Aimed);
            else if(const auto* Foundation=Cast<AFGBuildableFoundation>(S.Buildable); Foundation && Next) {
                const FVector NativeLocal=Source.UnrotateVector(Native.GetLocation()-S.Transform.GetLocation());
                const FVector NativeEdge=OrientationContinuation::NearestEdge(NativeLocal,FVector2D(Foundation->mWidth*.5,Foundation->mDepth*.5));
                const FVector NativeFacing=Source.UnrotateVector(Native.GetUnitAxis(EAxis::X));
                const double Flip=FVector::DotProduct(NativeFacing,NativeEdge)<0?180.0:0.0;
                Solved=OrientationContinuation::SnapWallToFoundation(*Foundation,*Next,S.Transform,Hit,Flip,Scale,Aimed);
            }
            if(Solved) {
                // Preserve an already-correct facing, but never its conflicting position.
                if(S.Buildable->IsA<AFGBuildableWall>() && Native.GetUnitAxis(EAxis::Z).Equals(S.Transform.GetUnitAxis(EAxis::Z),.001))
                    Aimed.SetRotation(Native.GetRotation());
                Desired=Aimed;
            }
            return Solved;
        }
        if(!Solved && (H->IsA<AFGStackableStorageHologram>() || H->IsA<AFGPipeReservoirHologram>() || H->IsA<AFGStackablePoleHologram>())) {
            const double StackHeight=Number(S.Buildable,TEXT("mStackingHeight"),Number(S.Buildable,TEXT("mStackHeight")));
            const FVector Offset=Native.GetLocation()-S.Transform.GetLocation();
            bool Recognized=false;
            if(StackHeight>0) for(double Sign:{-1.0,1.0}) {
                const FVector Step(0,0,Sign*StackHeight);
                Recognized |= Offset.Equals(S.Transform.TransformVectorNoScale(Step),.5) || Offset.Equals(Step,.5);
            }
            if(Recognized) {
                const FVector LocalNormal=S.Transform.InverseTransformVectorNoScale(Normal);
                const FVector LocalHit=S.Transform.InverseTransformPosition(Hit.ImpactPoint);
                const double Center=S.Buildable->GetCombinedClearanceBox().GetCenter().Z;
                const double Sign=FMath::Abs(LocalNormal.Z)>.5 ? FMath::Sign(LocalNormal.Z) : (LocalHit.Z>=Center?1.0:-1.0);
                Desired.SetLocation(S.Transform.TransformPosition(FVector(0,0,Sign*StackHeight)));
                if(Native.GetUnitAxis(EAxis::Z).Equals(FVector::UpVector,.001)) {
                    const FQuat Yaw=FRotator(0,S.Transform.Rotator().Yaw,0).Quaternion();
                    Desired.SetRotation((S.Transform.GetRotation()*Yaw.Inverse()*Native.GetRotation()).GetNormalized());
                }
                Solved=true;
            }
        }
        if(!Solved && C.Kind!=EKind::Foundation) {
            // Correct orientation without orbiting a world-space attachment position around the support.
            const FVector NativeUp=Native.GetUnitAxis(EAxis::Z);
            const bool Aligned=NativeUp.Equals(S.Transform.GetUnitAxis(EAxis::Z),.001)
                || (C.MountAxis==EAxis::X && FMath::Abs(FVector::DotProduct(Native.GetUnitAxis(EAxis::X),Normal))>.999)
                || (C.Kind==EKind::Floor && NativeUp.Equals(Normal,.001));
            if(Aligned) Solved=true;
            else if(NativeUp.Equals(FVector::UpVector,.001)) {
                const FQuat Upright=FRotator(0,S.Transform.Rotator().Yaw,0).Quaternion();
                Desired.SetRotation((S.Transform.GetRotation()*Upright.Inverse()*Native.GetRotation()).GetNormalized());
                const FVector Contact=Native.TransformPosition(C.Anchor);
                Desired.SetLocation(Contact-Desired.GetRotation().RotateVector(C.Anchor*Scale));
                Solved=true;
            }
        }
        return Solved;
    }

    enum class EStructuralResult { NotApplicable, Solved, Rejected };

    EStructuralResult SolveStructuralPlacement(const FSupport& S, const AFGBuildable* B,
        const FHitResult& Hit, double Heading, const FVector& Scale, FTransform& Desired)
    {
        bool Solved=false;
        if(const auto* Existing=Cast<AFGBuildableFoundation>(S.Buildable)) {
            if(const auto* Next=Cast<AFGBuildableFoundation>(B)) {
                // Ramps retain native placement rather than falling through to flat mounting.
                if(FMath::Abs(Existing->mElevation)>.01 || FMath::Abs(Next->mElevation)>.01)
                    return EStructuralResult::Rejected;
                Solved=OrientationContinuation::ExtendFoundation(*Existing,*Next,S.Transform,Hit,Heading,Scale,Desired);
            } else if(const auto* Wall=Cast<AFGBuildableWall>(B)) {
                Solved=OrientationContinuation::SnapWallToFoundation(*Existing,*Wall,S.Transform,Hit,Heading,Scale,Desired);
            }
        } else if(const auto* ExistingWall=Cast<AFGBuildableWall>(S.Buildable)) {
            if(const auto* Next=Cast<AFGBuildableWall>(B))
                Solved=OrientationContinuation::ExtendWall(*ExistingWall,*Next,S.Transform,Hit,Heading,Scale,Desired);
        }
        return Solved ? EStructuralResult::Solved : EStructuralResult::NotApplicable;
    }
}

bool Snap(AFGBuildableHologram* H,const FHitResult& Hit,bool NativeSnapped)
{
    Prune();
    if(H->IsHologramLocked() || Continuing(H)) return HasAttachment(H);
    FCapability C; FSupport S;
    if(!Describe(H,C)||!ResolveSupport(Hit,S)) { Attachments.Remove(H);return false; }
    if(C.Kind==EKind::Socket) {
        if(!NativeSnapped || !Tilted(S.Transform) || Cast<AOrientationBlock>(Hit.GetActor())) { Attachments.Remove(H);return false; }
    } else if(!CanUseHit(H,Hit)) { Attachments.Remove(H);return false; }
    const auto* Block=Cast<AOrientationBlock>(Hit.GetActor());
    FOrientationBlockFace Face;
    const bool Direct=Block && Block->GetPlacementFace(Hit,Face);
    const FVector Normal=Hit.ImpactNormal.GetSafeNormal();
    if(Normal.IsNearlyZero()) { Attachments.Remove(H);return false; }
    const FTransform Plane=Direct?Face.Plane:FTransform(S.Transform.GetRotation(),S.Transform.GetLocation());
    auto& A=Attachments.FindOrAdd(H);
    const auto* Blueprint=Cast<AFGBlueprintHologram>(H);
    if(!SameReference(A,S,Plane,H) || (Blueprint && A.BlueprintDescriptor.Get()!=Blueprint->mBlueprintDescriptor)) A.InitialScroll=Scroll(H);
    const double Delta=FMath::FindDeltaAngleDegrees(A.InitialScroll,Scroll(H));
    const double Heading=C.Kind==EKind::Machine?Delta:FMath::RoundToDouble(Delta/90)*90;
    FTransform Desired;bool Solved=false;
    const AFGBuildable* B=Default(H);
    const FVector Scale=H->GetActorScale3D();
    const FVector LocalNormal=S.Transform.InverseTransformVectorNoScale(Normal);
    const bool SurfaceMount=!Direct && (C.Kind==EKind::Blueprint || (
        (S.Buildable->IsA<AFGBuildableFoundation>() && (C.Ceiling?LocalNormal.Z<-.5:LocalNormal.Z>.5)
            && (C.Kind==EKind::Machine || C.Kind==EKind::Floor))
        || (S.Buildable->IsA<AFGBuildableWall>() && FMath::Abs(LocalNormal.X)>.5 && C.Kind==EKind::WallAttachment)));
    const FQuat NativeRotation=H->GetActorQuat();
    if(!Direct && NativeSnapped && !SurfaceMount)
        Solved=SolveNativePlacement(H,S,C,B,Hit,Normal,Scale,Desired);
    if(!Direct && !Solved) {
        const auto Result=SolveStructuralPlacement(S,B,Hit,Heading,Scale,Desired);
        if(Result==EStructuralResult::Rejected) { Attachments.Remove(H);return false; }
        Solved=Result==EStructuralResult::Solved;
    }
    if(!Solved && !Direct && !NativeSnapped && !SurfaceMount) { Attachments.Remove(H);return false; }
    if(!Solved) {
        // A face of the cube or a tilted support is a full local construction frame.
        const FTransform Mount=Direct?Face.Plane:FTransform(OrientationGeometry::SurfaceBasis(Normal,S.Transform.GetRotation()),Hit.ImpactPoint);
        FQuat Spin=OrientationGeometry::HeadingRotation(FMath::RoundToInt(Heading));
        if(C.MountAxis==EAxis::X) Spin*=FQuat(FVector::RightVector,-HALF_PI);
        if(C.Ceiling) Spin*=FQuat(FVector::ForwardVector,PI);
        if(SurfaceMount && NativeSnapped && C.Kind!=EKind::Blueprint) {
            // Native rotation already includes scroll; decode against the unscrolled mount frame.
            FQuat Target=Mount.GetRotation();
            if(C.MountAxis==EAxis::X) Target*=FQuat(FVector::RightVector,-HALF_PI);
            if(C.Ceiling) Target*=FQuat(FVector::ForwardVector,PI);
            Target.Normalize();
            const FVector NativeAxis=(C.MountAxis==EAxis::X?NativeRotation.GetAxisX():NativeRotation.GetAxisZ());
            const FVector TargetAxis=(C.MountAxis==EAxis::X?Target.GetAxisX():Target.GetAxisZ());
            if(NativeAxis.Equals(TargetAxis,.001))
                Spin=(Mount.GetRotation().Inverse()*NativeRotation).GetNormalized();
            else if(NativeRotation.GetUpVector().Equals(FVector::UpVector,.001)) {
                const FQuat Upright=FRotator(0,Target.Rotator().Yaw,0).Quaternion();
                Spin=(Mount.GetRotation().Inverse()*Target*Upright.Inverse()*NativeRotation).GetNormalized();
            }
        }
        FVector Point=Mount.GetLocation();FVector Anchor=C.Anchor;
        if(Direct && !UOrientationBlockConfig::CenterBuildables(H->GetWorld())) {
            Point=Face.NearestCorner(Hit.ImpactPoint);
            if(C.Kind==EKind::Foundation) {
                // Preserve original corner attachment semantics, adapted to the selected cube face.
                Anchor=OrientationPlacementMath::FaceCornerAnchor(Mount,Spin,Point,C.Bounds.GetExtent());
            } else if(C.Kind==EKind::Machine) {
                // Original machine reference-grid behavior, now relative to the selected face.
                FVector Local=Mount.InverseTransformPosition(Hit.ImpactPoint);
                Local.X=FMath::GridSnap(Local.X,C.Grid);Local.Y=FMath::GridSnap(Local.Y,C.Grid);Local.Z=0;
                Point=Mount.TransformPosition(Local);
            } else if(C.Kind==EKind::Wall) {
                const FVector Aim=(Mount.GetRotation()*Spin).UnrotateVector(Hit.ImpactPoint-Mount.GetLocation());
                Anchor.Y=Aim.Y>=0?-FMath::Abs(Anchor.Y):FMath::Abs(Anchor.Y);
            } else Point=Mount.GetLocation();
        } else if(Direct && C.Kind==EKind::Wall) Anchor=FVector::ZeroVector;
        if(!Direct) {
            // Snap the face-plane grid relative to the supporting object, never world XY.
            const FTransform Grid(Mount.GetRotation(),S.Transform.GetLocation());
            FVector P=Grid.InverseTransformPosition(Hit.ImpactPoint);
            P.X=FMath::GridSnap(P.X,C.Grid);P.Y=FMath::GridSnap(P.Y,C.Grid);
            Point=Grid.TransformPosition(P);
        }
        Desired=OrientationPlacementMath::Attach(Mount,Spin,Anchor,Point,Scale);
    }
    if(Desired.ContainsNaN()) { Attachments.Remove(H);return false; }
    SetSupport(H,S);H->SetActorTransform(Desired,false,nullptr,ETeleportType::TeleportPhysics);
    A.BlueprintDescriptor=Blueprint?Blueprint->mBlueprintDescriptor.Get():nullptr;
    A.Support=S.Actor;A.Instance=S.Instance;A.BuildClass=H->GetBuildClass();A.Reference=Plane;A.Pose=Desired;A.DirectBlock=Direct;A.UpdatedFrame=GFrameCounter;
    return true;
}

void PostPlacement(AFGBuildableHologram* H,const FHitResult& Hit)
{
    if(H->IsHologramLocked() || Continuing(H)) {
        if(auto* A=Attachments.Find(H);A && HasAttachment(H)) {
            // Native lock/nudge and Zoop remain authoritative. Beam Default length must retain its chosen axis.
            if(H->IsA<AFGBeamHologram>() && Continuing(H) && !H->IsHologramLocked()
                && H->IsCurrentBuildMode(H->GetDefaultBuildGunMode()))
                H->SetActorLocationAndRotation(A->Pose.GetLocation(),A->Pose.GetRotation(),false,nullptr,ETeleportType::TeleportPhysics);
            A->Pose=H->GetActorTransform();A->UpdatedFrame=GFrameCounter;
        }
        return;
    }
    // Snap hooks may have already solved this frame. Reapply without changing the scroll origin.
    if(auto* A=Attachments.Find(H);A && A->UpdatedFrame==GFrameCounter && A->Support.Get()==Hit.GetActor()) {
        H->SetActorTransform(A->Pose,false,nullptr,ETeleportType::TeleportPhysics);return;
    }
    Snap(H,Hit);
}

bool Prepare(AFGBuildableHologram* H)
{
    auto* A=Attachments.Find(H);if(!A || !HasAttachment(H)) return false;
    if(H->IsHologramLocked() || Continuing(H)) A->Pose=H->GetActorTransform();
    else if(A->UpdatedFrame!=GFrameCounter) { Attachments.Remove(H);return false; }
    else H->SetActorTransform(A->Pose,false,nullptr,ETeleportType::TeleportPhysics);
    return !A->Pose.ContainsNaN();
}

bool Nudge(AFGHologram* H,const FVector& Input,const FHitResult& Hit,uint8& Result)
{
    const auto* A=Attachments.Find(H);if(!A || !HasAttachment(H) || !H->IsHologramLocked()) return false;
    const FVector Direction=OrientationPlacementMath::NudgeDirection(A->Pose.GetRotation(),Input,Hit.TraceEnd-Hit.TraceStart);
    Result=static_cast<uint8>(H->AddNudgeOffset(Direction*H->GetNudgeDistance()));return true;
}
void Reset() { Attachments.Reset(); }
}
