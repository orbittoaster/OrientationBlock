#include "OrientationBlockAssetBuilder.h"
#include "OrientationGeometry.h"
#include "OrientationBlockActors.h"
#include "FGUseableInterface.h"
#include "OrientationPlacement.h"
#include "OrientationPlacementMath.h"
#include "../../OrientationBlock/Private/OrientationContinuation.h"
#include "Hologram/FGHologram.h"
#include "Buildables/FGBuildable.h"
#include "UObject/UnrealType.h"

bool VerifyPlacementRegression(UClass* FoundationClass, UClass* WallClass, const UClass* BlockClass);

DEFINE_LOG_CATEGORY_STATIC(LogOrientationVerification, Log, All);

bool UOrientationBlockAssetBuilder::VerifyGeometry()
{
    int32 Checks=0;
    const auto Check=[&](bool Good,const TCHAR* Name) {
        ++Checks;if(!Good) UE_LOG(LogOrientationVerification,Error,TEXT("OB_VERIFY_FAILED %s"),Name);return Good;
    };
    using namespace OrientationGeometry;
    using namespace OrientationPlacementMath;
    for(int32 Slope=0;Slope<=45;++Slope) {
        const FTransform Top=TopPlane(Slope);
        for(double X:{-50.0,50.0}) for(double Y:{-50.0,50.0}) {
            const FVector Vertex(X,Y,X<0?100:LowEdge(Slope));
            if(!Check(FMath::Abs(Top.InverseTransformPosition(Vertex).Z)<.00001,TEXT("slope_plane_matches_mesh"))) return false;
        }
        if(!Check(LowEdge(Slope)>=0 && LowEdge(Slope)<=100,TEXT("slope_height_range")))return false;
        for(int32 Step:{1,7,45}) {
            if(!Check(Tilt(Slope,1000,Step)==45 && Tilt(Slope,-1000,Step)==0,TEXT("slope_clamps")))return false;
        }
    }
    for(int32 Before:{0,1,17,90,359}) for(int32 Delta:{-7,-1,1,7}) for(int32 Step:{1,7,90,359})
    for(double X:{-50.0,50.0}) for(double Y:{-50.0,50.0}) {
        const FQuat A=HeadingRotation(Before),B=HeadingRotation(Rotate(Before,Delta,Step));
        const FVector Pivot(X,Y,0),Offset(12,-31,0),Next=PivotOffset(Offset,A,B,Pivot);
        if(!Check((Offset+A.RotateVector(Pivot)).Equals(Next+B.RotateVector(Pivot),.000001),TEXT("pivot_fixed")))return false;
    }
    for(const FRotator Rotation:{FRotator::ZeroRotator,FRotator(17,33,11),FRotator(90,0,0),FRotator(0,0,90),FRotator(180,23,0)}) {
        const FTransform Basis(Rotation,FVector(12345,-54321,1700));
        for(const FVector Anchor:{FVector::ZeroVector,FVector(400,-400,-200),FVector(0,-400,0),FVector(-50,0,50)}) {
            const FVector Point=Basis.TransformPosition(FVector(17,31,9));
            const FTransform Result=Attach(Basis,HeadingRotation(37),Anchor,Point,FVector::OneVector);
            if(!Check(Result.TransformPosition(Anchor).Equals(Point,.000001),TEXT("attachment_anchor_exact")))return false;
        }
        for(int32 Heading:{0,37,90,180,270}) for(double X:{-50.0,50.0}) for(double Y:{-50.0,50.0}) {
            const FVector Point(X,Y,0),Half(400,400,50);
            const FQuat Spin=HeadingRotation(Heading);
            if(!Check(FaceCornerAnchor(Basis,Spin,Basis.TransformPosition(Point),Half).Equals(
                FaceCornerAnchor(FTransform::Identity,Spin,Point,Half),.00001),TEXT("cube_corner_covariance")))return false;
        }
        for(double H:{50.0,100.0,200.0}) for(const FVector Axis:{FVector(1,0,0),FVector(-1,0,0),FVector(0,1,0),FVector(0,-1,0),FVector(0,0,1),FVector(0,0,-1)}) {
            const FVector Half(400,400,H),Expected=Axis*(Half+Half);
            FVector Found;
            if(!Check(NativeNeighbour(Basis,Basis.TransformPosition(Expected),Half,Half,Found)&&Found.Equals(Expected,.00001),TEXT("native_full_basis_neighbour")))return false;
            const FQuat Yaw=FRotator(0,Rotation.Yaw,0).Quaternion();
            // Some 90/180 degree cases are ambiguous by symmetry; only assert exact full-frame matches above.
            if(FMath::Abs(Rotation.Pitch)<89 && FMath::Abs(Rotation.Roll)<89) {
                if(!Check(NativeNeighbour(Basis,Basis.GetLocation()+Yaw.RotateVector(Expected),Half,Half,Found),TEXT("native_yaw_neighbour_recognized")))return false;
            }
        }
        for(const FVector Input:{FVector(1,0,0),FVector(0,1,0),FVector(0,0,1)}) {
            const FVector D=NudgeDirection(Basis.GetRotation(),Input,FVector(1,1,-.2));
            if(!Check(FMath::IsNearlyEqual(D.Size(),1.0,.00001),TEXT("nudge_unit_step")))return false;
            if(Input.Z==0 && !Check(FMath::Abs(FVector::DotProduct(D,Basis.GetUnitAxis(EAxis::Z)))<.00001,TEXT("nudge_in_plane")))return false;
        }
    }
    // Cube arrow pairs must never collapse onto one axis at arbitrary lock orientations.
    for(const FRotator Rotation:{FRotator::ZeroRotator,FRotator(17,33,11),FRotator(41,137,78),FRotator(90,0,0),FRotator(0,0,90),FRotator(180,23,0)})
    for(const FVector View:{FVector(1,1,-.2),FVector(-1,.3,.8),FVector(0,0,-1),FVector(0,0,1),FVector::ZeroVector}) {
        const FQuat Q=Rotation.Quaternion();
        const FVector Forward=NudgeDirection(Q,FVector(1,0,0),View);
        const FVector Right=NudgeDirection(Q,FVector(0,1,0),View);
        if(!Check(FMath::Abs(FVector::DotProduct(Forward,Right))<.000001,TEXT("cube_arrow_axes_distinct")))return false;
        for(const FVector Input:{FVector(1,0,0),FVector(0,1,0),FVector(0,0,1)}) {
            const FVector Step=NudgeDirection(Q,Input,View)*.1;
            const FVector Local=Q.UnrotateVector(Step);
            if(!Check(FMath::IsNearlyEqual(Step.Size(),.1,.000001),TEXT("cube_one_millimeter_step")))return false;
            if(!Check((Step+NudgeDirection(Q,-Input,View)*.1).IsNearlyZero(.000001),TEXT("cube_opposite_arrows_cancel")))return false;
            if(!Check(Input.Z==0?FMath::Abs(Local.Z)<.000001:Local.Equals(FVector(0,0,.1),.000001),TEXT("cube_nudge_axis_and_readout")))return false;
        }
    }
    // Covariance: rotating a complete scene must rotate every structural continuation identically.
    auto* FC=LoadClass<AFGBuildableFoundation>(nullptr,TEXT("/Game/FactoryGame/Buildable/Building/Foundation/Build_Foundation_8x1_01.Build_Foundation_8x1_01_C"));
    auto* WC=LoadClass<AFGBuildableWall>(nullptr,TEXT("/Game/FactoryGame/Buildable/Building/Wall/Build_Wall_8x4_01.Build_Wall_8x4_01_C"));
    if(!Check(FC&&WC,TEXT("structural_test_assets")))return false;
    const auto* Foundation=FC->GetDefaultObject<AFGBuildableFoundation>();
    const auto* Wall=WC->GetDefaultObject<AFGBuildableWall>();
    for(const FRotator Rotation:{FRotator(0,0,0),FRotator(17,33,11),FRotator(90,0,0),FRotator(0,0,90),FRotator(180,23,0)})
    for(int32 Heading:{0,90,180,270})
    for(const FVector LocalHit:{FVector(400,0,0),FVector(-400,0,0),FVector(0,400,0),FVector(0,-400,0),FVector(0,0,50),FVector(0,0,-50),FVector(390,0,50)}) {
        const FVector Normal=FMath::Abs(LocalHit.Z)>0?FVector(0,0,FMath::Sign(LocalHit.Z)):LocalHit.GetSafeNormal();
        FHitResult FlatHit;FlatHit.ImpactPoint=LocalHit;FlatHit.ImpactNormal=Normal;
        const FTransform Basis(Rotation,FVector(1234,-4321,500));
        FHitResult TiltHit=FlatHit;TiltHit.ImpactPoint=Basis.TransformPosition(LocalHit);TiltHit.ImpactNormal=Basis.TransformVectorNoScale(Normal);
        FTransform Flat,Tilt;
        if(!Check(OrientationContinuation::ExtendFoundation(*Foundation,*Foundation,FTransform::Identity,FlatHit,Heading,FVector::OneVector,Flat)
            && OrientationContinuation::ExtendFoundation(*Foundation,*Foundation,Basis,TiltHit,Heading,FVector::OneVector,Tilt)
            && Tilt.Equals(Flat*Basis,.00001),TEXT("foundation_continuation_covariance")))return false;
        if(!Check(OrientationContinuation::SnapWallToFoundation(*Foundation,*Wall,FTransform::Identity,FlatHit,Heading,FVector::OneVector,Flat)
            && OrientationContinuation::SnapWallToFoundation(*Foundation,*Wall,Basis,TiltHit,Heading,FVector::OneVector,Tilt)
            && Tilt.Equals(Flat*Basis,.00001),TEXT("wall_on_foundation_covariance")))return false;
    }
    for(const FRotator Rotation:{FRotator::ZeroRotator,FRotator(17,33,11),FRotator(90,0,0),FRotator(0,0,90),FRotator(180,23,0)})
    for(const FVector HitPoint:{FVector(0,0,200),FVector(0,390,200),FVector(0,-390,200),FVector(0,0,390),FVector(0,0,10),FVector(0,200,300)}) {
        FHitResult FlatHit;FlatHit.ImpactPoint=HitPoint;FlatHit.ImpactNormal=FVector::ForwardVector;
        const FTransform Basis(Rotation,FVector(-4321,1234,567));
        FHitResult TiltHit=FlatHit;TiltHit.ImpactPoint=Basis.TransformPosition(HitPoint);TiltHit.ImpactNormal=Basis.TransformVectorNoScale(FlatHit.ImpactNormal);
        FTransform Flat,Tilt;
        if(!Check(OrientationContinuation::ExtendWall(*Wall,*Wall,FTransform::Identity,FlatHit,0,FVector::OneVector,Flat)
            && OrientationContinuation::ExtendWall(*Wall,*Wall,Basis,TiltHit,0,FVector::OneVector,Tilt)
            && Tilt.Equals(Flat*Basis,.00001),TEXT("wall_continuation_covariance")))return false;
    }
    // Inspect actual authored buildables and hologram capability contracts, not only native type names.
    struct FCase { const TCHAR* Path; bool Supported; };
    for(const FCase Case:{
        FCase{TEXT("Building/Foundation/Build_Foundation_8x1_01"),true},
        FCase{TEXT("Building/Wall/Build_Wall_8x4_01"),true},
        FCase{TEXT("Building/Walkway/Build_WalkwayStraight"),true},
        FCase{TEXT("Building/Foundation/Build_PillarMiddle"),true},
        FCase{TEXT("Building/Ladder/Build_Ladder"),true},
        FCase{TEXT("Factory/ConstructorMk1/Build_ConstructorMk1"),true},
        FCase{TEXT("Factory/StorageContainerMk1/Build_StorageContainerMk1"),true},
        FCase{TEXT("Factory/PowerPoleMk1/Build_PowerPoleMk1"),true},
        FCase{TEXT("Factory/PowerPoleWall/Build_PowerPoleWall"),true},
        FCase{TEXT("Factory/PowerPoleWallDouble/Build_PowerPoleWallDouble"),true},
        FCase{TEXT("Factory/PowerSwitch/Build_PowerSwitch"),true},
        FCase{TEXT("Factory/CeilingLight/Build_CeilingLight"),true},
        FCase{TEXT("Factory/Floodlight/Build_FloodlightWall"),true},
        FCase{TEXT("Factory/Floodlight/Build_FloodlightPole"),true},
        FCase{TEXT("Factory/PowerStorage/Build_PowerStorageMk1"),true},
        FCase{TEXT("Factory/WorkBench/Build_WorkBench"),true},
        FCase{TEXT("Factory/ConveyorPoleStackable/Build_ConveyorPoleStackable"),true},
        FCase{TEXT("Factory/ConveyorBeltMk1/Build_ConveyorBeltMk1"),false},
        FCase{TEXT("Factory/Pipeline/Build_Pipeline"),false}
    }) {
        const FString Name=FPaths::GetCleanFilename(Case.Path);
        const FString Path=FString(TEXT("/Game/FactoryGame/Buildable/"))+Case.Path+TEXT(".")+Name+TEXT("_C");
        const auto* Class=LoadClass<AFGBuildable>(nullptr,*Path);
        const auto* Buildable=Class?Class->GetDefaultObject<AFGBuildable>():nullptr;
        const auto* Property=Buildable?FindFProperty<FClassProperty>(Buildable->GetClass(),TEXT("mHologramClass")):nullptr;
        const auto* HClass=Property?Cast<UClass>(Property->GetObjectPropertyValue_InContainer(Buildable)):nullptr;
        const auto* H=HClass?HClass->GetDefaultObject<AFGHologram>():nullptr;
        OrientationPlacement::FCapability Capability;
        const bool Supported=OrientationPlacement::DescribeBuildable(Buildable,H,Capability);
        UE_LOG(LogOrientationVerification,Display,TEXT("OB_CAPABILITY %s hologram=%s supported=%d kind=%d"),*Path,*GetPathNameSafe(HClass),Supported,int32(Capability.Kind));
        if(!Check(Buildable&&H&&Supported==Case.Supported,TEXT("authored_capability")))return false;
        OrientationPlacement::FCapability Reference;
        if(!Check(OrientationPlacement::DescribeReference(Buildable,Reference)==Case.Supported,TEXT("placed_reference_capability")))return false;
    }
    // Exercise the same reflected dispatch that crashed in the retail interaction trace.
    const auto* BlockClass=LoadClass<AOrientationBlock>(nullptr,TEXT("/OrientationBlock/Build_OrientationBlock.Build_OrientationBlock_C"));
    if(!Check(BlockClass!=nullptr,TEXT("interaction_blueprint_class")))return false;
    for(auto* Block:{GetMutableDefault<AOrientationBlock>(),BlockClass->GetDefaultObject<AOrientationBlock>()}) {
        const FName OriginalName=Block->GetFName();
        for(int32 Iteration=0;Iteration<100;++Iteration) {
            FUseState State;
            IFGUseableInterface::Execute_UpdateUseState(Block,nullptr,FVector::ZeroVector,nullptr,State);
            // The starter editor DLL stubs FUseState::SetUseState (returns without assigning).
            // Compare reflected dispatch with the qualified native implementation instead of
            // asserting retail-only state mutation. Retail callback identities are checked in verify_abi.py.
            FUseState DirectState;
            Block->AFGBuildable::UpdateUseState_Implementation(nullptr,FVector::ZeroVector,nullptr,DirectState);
            if(!Check(State.GetState()==DirectState.GetState() && Block->GetFName()==OriginalName,TEXT("interaction_dispatch_keeps_actor_alive")))return false;
        }
        TArray<AActor*> Dependants;
        IFGUseableInterface::Execute_GetDependantHighPriorityReplicationActors(Block,Dependants);
        if(!Check(Dependants.IsEmpty(),TEXT("interaction_replication_default")))return false;
    }
    if (!VerifyPlacementRegression(FC, WC, BlockClass)) return false;
    UE_LOG(LogOrientationVerification,Display,TEXT("OB_INTERACTION_PASS native_and_blueprint_updates=200"));
    UE_LOG(LogOrientationVerification,Display,TEXT("OB_GEOMETRY_PASS checks=%d"),Checks);
    return true;
}

int32 UOrientationBlockAssetBuilder::InspectBuildable(const FString& ClassPath)
{
    const auto* Class=LoadClass<AFGBuildable>(nullptr,*ClassPath);
    const auto* Buildable=Class?Class->GetDefaultObject<AFGBuildable>():nullptr;
    const auto* Property=Buildable?FindFProperty<FClassProperty>(Buildable->GetClass(),TEXT("mHologramClass")):nullptr;
    const auto* HClass=Property?Cast<UClass>(Property->GetObjectPropertyValue_InContainer(Buildable)):nullptr;
    const auto* H=HClass?HClass->GetDefaultObject<AFGHologram>():nullptr;
    if(!Buildable||!H) return -1;
    OrientationPlacement::FCapability C;
    return OrientationPlacement::DescribeBuildable(Buildable,H,C)?int32(C.Kind):0;
}
