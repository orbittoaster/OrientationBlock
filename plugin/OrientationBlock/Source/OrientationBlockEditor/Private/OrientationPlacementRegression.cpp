#include "CoreMinimal.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Hologram/FGFoundationHologram.h"
#include "Hologram/FGWallHologram.h"
#include "Hologram/FGBuildableHologram.h"
#include "Hologram/FGGenericBuildableHologram.h"
#include "Hologram/FGBeamHologram.h"
#include "Hologram/FGBlueprintHologram.h"
#include "FGBuildableBeam.h"
#include "OrientationBlockActors.h"
#include "OrientationPlacement.h"
#include "UObject/UnrealType.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "../../OrientationBlock/Private/OrientationContinuation.h"

DEFINE_LOG_CATEGORY_STATIC(LogOrientationRegression, Log, All);

bool VerifyPlacementRegression(UClass* FoundationClass, UClass* WallClass, const UClass* BlockClass)
{
    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    if (!World || !FoundationClass || !WallClass || !BlockClass) return false;
    int32 Checks = 0;
    const auto Check = [&](bool Good, const TCHAR* Name) {
        ++Checks;
        if (!Good) UE_LOG(LogOrientationRegression, Error, TEXT("OB_REGRESSION_FAILED %s check=%d"), Name, Checks);
        return Good;
    };
    struct FCleanup
    {
        TArray<AActor*> Actors;
        ~FCleanup() { OrientationPlacement::Reset(); for (auto* Actor : Actors) if (Actor) Actor->Destroy(); }
    } Cleanup;
    FActorSpawnParameters Params;
    Params.ObjectFlags = RF_Transient;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Existing = World->SpawnActor<AFGBuildableFoundation>(FoundationClass, FTransform::Identity, Params);
    auto* H = World->SpawnActor<AFGFoundationHologram>(AFGFoundationHologram::StaticClass(), FTransform::Identity, Params);
    auto* W = World->SpawnActor<AFGBuildableWall>(WallClass, FTransform::Identity, Params);
    auto* WH = World->SpawnActor<AFGWallHologram>(AFGWallHologram::StaticClass(), FTransform::Identity, Params);
    auto* SaveBlock = World->SpawnActor<AOrientationBlock>(const_cast<UClass*>(BlockClass), FTransform::Identity, Params);
    auto* LoadBlock = World->SpawnActor<AOrientationBlock>(const_cast<UClass*>(BlockClass), FTransform::Identity, Params);
    Cleanup.Actors = {Existing, H, W, WH, SaveBlock, LoadBlock};
    if (!Check(Existing && H && W && WH && SaveBlock && LoadBlock, TEXT("spawn_actors"))) return false;
    const auto SetBuildClass = [](AFGHologram* Hologram, UClass* Class) {
        auto* Property = FindFProperty<FClassProperty>(Hologram->GetClass(), TEXT("mBuildClass"));
        if (Property) Property->SetObjectPropertyValue_InContainer(Hologram, Class);
        return Property != nullptr;
    };
    if (!Check(SetBuildClass(H, FoundationClass) && SetBuildClass(WH, WallClass), TEXT("build_classes"))) return false;
    const auto SpawnAuthored = [&](const TCHAR* RelativePath, AFGBuildable*& Buildable, AFGBuildableHologram*& Hologram) {
        const FString Name=FPaths::GetCleanFilename(RelativePath);
        const FString Path=FString(TEXT("/Game/FactoryGame/Buildable/"))+RelativePath+TEXT(".")+Name+TEXT("_C");
        UClass* Class=LoadClass<AFGBuildable>(nullptr,*Path);
        auto* Default=Class?Class->GetDefaultObject<AFGBuildable>():nullptr;
        auto* Property=Default?FindFProperty<FClassProperty>(Default->GetClass(),TEXT("mHologramClass")):nullptr;
        UClass* HC=Property?Cast<UClass>(Property->GetObjectPropertyValue_InContainer(Default)):nullptr;
        if(!Class || !HC) return false;
        Buildable=World->SpawnActor<AFGBuildable>(Class,FTransform::Identity,Params);
        Hologram=World->SpawnActor<AFGBuildableHologram>(HC,FTransform::Identity,Params);
        Cleanup.Actors.Add(Buildable);Cleanup.Actors.Add(Hologram);
        return Buildable && Hologram && SetBuildClass(Hologram,Class);
    };
    AFGBuildable *Machine=nullptr,*Outlet=nullptr,*Storage=nullptr,*Ceiling=nullptr,*Pole=nullptr;
    AFGBuildableHologram *MH=nullptr,*OH=nullptr,*SH=nullptr,*CH=nullptr,*PH=nullptr;
    if(!Check(SpawnAuthored(TEXT("Factory/ConstructorMk1/Build_ConstructorMk1"),Machine,MH)
        && SpawnAuthored(TEXT("Factory/PowerPoleWall/Build_PowerPoleWall"),Outlet,OH)
        && SpawnAuthored(TEXT("Factory/StorageContainerMk1/Build_StorageContainerMk1"),Storage,SH)
        && SpawnAuthored(TEXT("Factory/CeilingLight/Build_CeilingLight"),Ceiling,CH)
        && SpawnAuthored(TEXT("Factory/PowerPoleMk1/Build_PowerPoleMk1"),Pole,PH),TEXT("spawn_mount_and_stack_families"))) return false;
    auto* SocketH=World->SpawnActor<AFGGenericBuildableHologram>(AFGGenericBuildableHologram::StaticClass(),FTransform::Identity,Params);
    auto* BeamH=World->SpawnActor<AFGBeamHologram>(AFGBeamHologram::StaticClass(),FTransform::Identity,Params);
    Cleanup.Actors.Add(SocketH);Cleanup.Actors.Add(BeamH);
    auto* SocketFlag=FindFProperty<FBoolProperty>(AFGGenericBuildableHologram::StaticClass(),TEXT("mMustSnapToAttachmentPoint"));
    if(!Check(SocketH && BeamH && SocketFlag && SetBuildClass(SocketH,Machine->GetClass())
        && SetBuildClass(BeamH,AFGBuildableBeam::StaticClass()),TEXT("native_contract_holograms"))) return false;
    SocketFlag->SetPropertyValue_InContainer(SocketH,true);
    const auto* Next = FoundationClass->GetDefaultObject<AFGBuildableFoundation>();
    const auto* Wall = WallClass->GetDefaultObject<AFGBuildableWall>();
    const FVector Half(Next->mWidth * .5, Next->mDepth * .5, Next->mHeight * .5);
    TArray<FRotator> Rotations = {FRotator(0,0,180), FRotator(180,0,0), FRotator(90,0,0),
        FRotator(0,0,90), FRotator(17,33,11), FRotator(-89.9,71,179.9)};
    FRandomStream Random(20261211);
    for (int32 I=0; I<300; ++I)
        Rotations.Emplace(Random.FRandRange(-180,180), Random.FRandRange(-180,180), Random.FRandRange(-180,180));

    for (const FRotator Rotation : Rotations)
    {
        const FTransform Basis(Rotation, FVector(10000,20000,30000));
        Existing->SetActorTransform(Basis);
        const FQuat Upright = FRotator(0, Basis.Rotator().Yaw, 0).Quaternion();
        for (int32 Heading : {0,90,180,270})
        for (const FVector Axis : {FVector(1,0,0),FVector(-1,0,0),FVector(0,1,0),FVector(0,-1,0),FVector(0,0,1),FVector(0,0,-1)})
        for (bool UprightInput : {false,true})
        {
            OrientationPlacement::Reset();
            const FQuat Spin = OrientationGeometry::HeadingRotation(Heading);
            const FVector Step = Axis * (Half + Half);
            const FQuat Source = UprightInput ? Upright : Basis.GetRotation();
            H->SetActorTransform(FTransform(Source * Spin, Basis.GetLocation() + Source.RotateVector(Step)));
            FHitResult Hit(Existing, nullptr, Basis.TransformPosition(Axis * Half), Basis.TransformVectorNoScale(Axis));
            Hit.bBlockingHit = true;
            const bool Solved = OrientationPlacement::Snap(H, Hit, true);
            if (!Check(Solved && H->GetActorQuat().Equals(Basis.GetRotation() * Spin, .00001)
                && H->GetActorLocation().Equals(Basis.TransformPosition(Step), .00001), TEXT("native_foundation_pose_and_local_yaw"))) return false;
        }
        // The native world-up solver can choose a different neighbour from the aimed face.
        // Cover every aimed face against every conflicting native neighbour in both frames.
        for (const FVector AimAxis : {FVector(1,0,0),FVector(-1,0,0),FVector(0,1,0),FVector(0,-1,0),FVector(0,0,1),FVector(0,0,-1)})
        for (const FVector NativeAxis : {FVector(1,0,0),FVector(-1,0,0),FVector(0,1,0),FVector(0,-1,0),FVector(0,0,1),FVector(0,0,-1)})
        for (bool UprightInput : {false,true})
        {
            if (AimAxis == NativeAxis) continue;
            OrientationPlacement::Reset();
            const FQuat Source = UprightInput ? Upright : Basis.GetRotation();
            const FQuat Spin = OrientationGeometry::HeadingRotation(90);
            H->SetActorTransform(FTransform(Source * Spin, Basis.GetLocation() + Source.RotateVector(NativeAxis * (Half + Half))));
            FHitResult AimHit(Existing,nullptr,Basis.TransformPosition(AimAxis * Half),Basis.TransformVectorNoScale(AimAxis));
            AimHit.bBlockingHit = true;
            if (!Check(OrientationPlacement::Snap(H,AimHit,true)
                && H->GetActorLocation().Equals(Basis.TransformPosition(AimAxis * (Half + Half)),.00001)
                && H->GetActorQuat().Equals(Basis.GetRotation() * Spin,.00001), TEXT("foundation_aim_overrides_wrong_native_neighbour"))) return false;
        }
        // Complete fallback path, independent of the native-success tests above.
        OrientationPlacement::Reset();
        H->SetActorTransform(FTransform::Identity);
        FHitResult FallbackHit(Existing, nullptr, Basis.TransformPosition(FVector(Half.X,0,0)), Basis.GetUnitAxis(EAxis::X));
        FallbackHit.bBlockingHit = true;
        if (!Check(OrientationPlacement::Snap(H, FallbackHit, false)
            && H->GetActorQuat().Equals(Basis.GetRotation(), .00001)
            && H->GetActorLocation().Equals(Basis.TransformPosition(FVector(2*Half.X,0,0)), .00001), TEXT("foundation_fallback"))) return false;

        // Foundation-mounted walls change edge while retaining the user's facing flip.
        for(const FVector Edge:{FVector(1,0,0),FVector(-1,0,0),FVector(0,1,0),FVector(0,-1,0)})
        for(double Flip:{0.0,180.0}) for(bool WorldUp:{false,true}) {
            OrientationPlacement::Reset();
            const FVector NativeEdge(-Edge.Y,Edge.X,0);
            const FQuat Source=WorldUp?Upright:Basis.GetRotation();
            const FQuat Facing=FRotationMatrix::MakeFromZX(FVector::UpVector,NativeEdge).ToQuat()*OrientationGeometry::HeadingRotation(Flip);
            WH->SetActorTransform(FTransform(Source*Facing,Basis.GetLocation()+Source.RotateVector(NativeEdge*Half+FVector(0,0,Half.Z))));
            FHitResult Hit(Existing,nullptr,Basis.TransformPosition(Edge*Half),Basis.TransformVectorNoScale(Edge));Hit.bBlockingHit=true;
            const FVector ExpectedPoint=Basis.TransformPosition(Edge*Half+FVector(0,0,Half.Z));
            const FVector ExpectedFacing=Basis.TransformVectorNoScale(Edge*(Flip==0?1:-1));
            if(!Check(OrientationPlacement::Snap(WH,Hit,true) && WH->GetActorLocation().Equals(ExpectedPoint,.0001)
                && WH->GetActorForwardVector().Equals(ExpectedFacing,.0001),TEXT("wall_foundation_aim_and_flip"))) return false;
        }
        for(auto* NativeH:{static_cast<AFGBuildableHologram*>(SocketH),static_cast<AFGBuildableHologram*>(BeamH)}) {
            OrientationPlacement::Reset();
            const FTransform NativePose(FRotator(23,47,19),Basis.TransformPosition(FVector(137,211,Half.Z)));
            NativeH->SetActorTransform(NativePose);
            FHitResult Hit(Existing,nullptr,Basis.TransformPosition(FVector(100,200,Half.Z)),Basis.GetUnitAxis(EAxis::Z));Hit.bBlockingHit=true;
            if(!Check(OrientationPlacement::Snap(NativeH,Hit,true) && NativeH->GetActorTransform().Equals(NativePose,.0001),TEXT("beam_socket_native_pose_preserved"))) return false;
        }
        W->SetActorTransform(Basis);
        for (const FVector LocalHit : {FVector(0,390,200),FVector(0,-390,200),FVector(0,0,390),FVector(0,0,10)})
        {
            FHitResult WallHit(W, nullptr, Basis.TransformPosition(LocalHit), Basis.GetUnitAxis(EAxis::X));
            WallHit.bBlockingHit = true;
            FTransform Original;
            if (!Check(OrientationContinuation::ExtendWall(*Wall,*Wall,Basis,WallHit,0,FVector::OneVector,Original), TEXT("wall_base_pose"))) return false;
            for (int32 Heading : {0,180,-180,360})
            {
                FTransform Turned;
                const bool Solved = OrientationContinuation::ExtendWall(*Wall,*Wall,Basis,WallHit,Heading,FVector::OneVector,Turned);
                const FQuat Expected = Basis.GetRotation() * OrientationGeometry::HeadingRotation(Heading);
                if (!Check(Solved && Turned.GetLocation().Equals(Original.GetLocation(), .00001)
                    && Turned.GetRotation().Equals(Expected, .00001), TEXT("wall_half_turn_preserves_mount"))) return false;
                // Deliberately supply another native edge: aim must still win, preserving facing.
                OrientationPlacement::Reset();
                WH->SetActorTransform(FTransform(Turned.GetRotation(),Basis.TransformPosition(FVector(0,800,400))));
                if(!Check(OrientationPlacement::Snap(WH,WallHit,true) && WH->GetActorTransform().Equals(Turned,.00001),TEXT("wall_aim_overrides_native_neighbour"))) return false;
                // The native-success path must preserve a correct wall facing instead of overwriting it.
                OrientationPlacement::Reset(); WH->SetActorTransform(Turned);
                if (!Check(OrientationPlacement::Snap(WH,WallHit,true) && WH->GetActorTransform().Equals(Turned,.00001), TEXT("native_wall_facing_preserved"))) return false;
            }
        }
    }
    for(const FRotator Rotation:Rotations) {
        const FTransform Basis(Rotation,FVector(10000,20000,30000));
        Existing->SetActorTransform(Basis);W->SetActorTransform(Basis);Storage->SetActorTransform(Basis);
        for(auto* MountH:{MH,OH,CH,PH}) {
            const bool WallMount=MountH==OH;
            const bool CeilingMount=MountH==CH;
            auto* Support=WallMount?static_cast<AFGBuildable*>(W):static_cast<AFGBuildable*>(Existing);
            OrientationPlacement::FCapability C;
            if(!Check(OrientationPlacement::Describe(MountH,C),TEXT("surface_capability"))) return false;
            for(const FVector XY:{FVector(100,200,0),FVector(-200,100,0),FVector(0,-100,0)}) {
                const FVector LocalPoint=WallMount?FVector(0,XY.X,200+XY.Y):FVector(XY.X,XY.Y,CeilingMount?-Half.Z:Half.Z);
                const FVector Normal=Basis.GetUnitAxis(WallMount?EAxis::X:EAxis::Z)*(CeilingMount?-1:1);
                const FVector Point=Basis.TransformPosition(LocalPoint);
                for(bool WorldUp:{false,true}) for(double Size:{1.0,1.25}) {
                    OrientationPlacement::Reset();
                    const FQuat Q=WorldUp?FRotator(0,Basis.Rotator().Yaw,0).Quaternion():Basis.GetRotation();
                    MountH->SetActorTransform(FTransform(Q,Point+FVector(1234,2345,3456),FVector(Size)));
                    FHitResult Hit(Support,nullptr,Point,Normal);Hit.bBlockingHit=true;
                    if(!Check(OrientationPlacement::Snap(MountH,Hit,true),TEXT("surface_native_snap"))) return false;
                    const FVector Contact=MountH->GetActorTransform().TransformPosition(C.Anchor);
                    if(!Check(Contact.Equals(Point,.0001),TEXT("surface_contact_follows_aim_not_native_position"))) return false;
                    const FVector MountAxis=MountH->GetActorTransform().GetUnitAxis(C.MountAxis);
                    if(!Check(MountAxis.Equals(Normal*(CeilingMount?-1:1),.0001),TEXT("surface_mount_axis"))) return false;
                }
            }
        }
        auto* HeightProperty=FindFProperty<FFloatProperty>(Storage->GetClass(),TEXT("mStackingHeight"));
        if(!Check(HeightProperty!=nullptr,TEXT("authored_stack_height_property"))) return false;
        const double Height=HeightProperty->GetPropertyValue_InContainer(Storage);
        if(!Check(Height>0,TEXT("authored_stack_height_positive"))) return false;
        for(double Sign:{-1.0,1.0}) for(bool WorldOffset:{false,true}) {
            OrientationPlacement::Reset();
            const FVector WrongStep(0,0,-Sign*Height);
            const FVector Position=Basis.GetLocation()+(WorldOffset?WrongStep:Basis.TransformVectorNoScale(WrongStep));
            SH->SetActorTransform(FTransform(Basis.GetRotation(),Position));
            FHitResult Hit(Storage,nullptr,Basis.TransformPosition(FVector(0,0,Sign>0?Height:0)),Basis.TransformVectorNoScale(FVector(0,0,Sign)));
            Hit.bBlockingHit=true;
            if(!Check(OrientationPlacement::Snap(SH,Hit,true)
                && SH->GetActorLocation().Equals(Basis.TransformPosition(FVector(0,0,Sign*Height)),.0001),TEXT("stack_side_follows_aim"))) return false;
        }
    }
    // Reject tilted native answers that match neither reference-up nor world-up.
    FTransform Rejected;
    if (!Check(!OrientationContinuation::CorrectNativeFoundation(*Next,*Next,FTransform(FRotator(0,0,180)),
        FTransform(FRotator(31,0,0),FVector(800,0,0)),FHitResult(),FVector::OneVector,Rejected), TEXT("unsupported_native_rotation_rejected"))) return false;
    Existing->mElevation = 100;
    if (!Check(!OrientationContinuation::CorrectNativeFoundation(*Existing,*Next,FTransform::Identity,
        FTransform(FVector(800,0,0)),FHitResult(),FVector::OneVector,Rejected), TEXT("native_ramp_not_flattened"))) return false;
    Existing->mElevation = 0;

    // Blueprint adapter integration: deliberately offset bounds and an internally rotated
    // child catch root-origin assumptions and accidental flattening of the saved group.
    auto* BH=World->SpawnActor<AFGBlueprintHologram>(AFGBlueprintHologram::StaticClass(),FTransform::Identity,Params);
    Cleanup.Actors.Add(BH);
    auto* BoundsProperty=FindFProperty<FObjectPropertyBase>(AFGBlueprintHologram::StaticClass(),TEXT("mBlueprintBoundsMesh"));
    auto* CubeMesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!Check(BH && BoundsProperty && CubeMesh,TEXT("blueprint_fixture"))) return false;
    BH->mBlueprintDescriptor=NewObject<UFGBlueprintDescriptor>(BH);
    auto* Bounds=NewObject<UStaticMeshComponent>(BH);
    Bounds->SetupAttachment(BH->GetRootComponent());Bounds->SetStaticMesh(CubeMesh);Bounds->RegisterComponent();
    BoundsProperty->SetObjectPropertyValue_InContainer(BH,Bounds);
    auto* Child=NewObject<USceneComponent>(BH);
    Child->SetupAttachment(BH->GetRootComponent());Child->RegisterComponent();
    const FTransform ChildLocal(FRotator(45,23,11),FVector(173,-296,408));
    Child->SetRelativeTransform(ChildLocal);
    for(const FVector Offset:{FVector::ZeroVector,FVector(125,-275,350)}) {
        Bounds->SetRelativeTransform(FTransform(FQuat::Identity,Offset,FVector(8,12,6)));
        OrientationPlacement::FCapability Capability;
        if(!Check(OrientationPlacement::Describe(BH,Capability)
            && Capability.Kind==OrientationPlacement::EKind::Blueprint
            && Capability.Anchor.Equals(Offset+FVector(0,0,-300),.001),TEXT("blueprint_offset_bottom_centre"))) return false;
        for(const FRotator Rotation:Rotations) for(bool NativeSnapped:{false,true}) {
            OrientationPlacement::Reset();
            const FTransform Basis(Rotation,FVector(10000,20000,30000));Existing->SetActorTransform(Basis);
            FHitResult Hit(Existing,nullptr,Basis.TransformPosition(FVector(137,-284,Half.Z)),Basis.GetUnitAxis(EAxis::Z));Hit.bBlockingHit=true;
            BH->SetActorTransform(FTransform(FRotator(0,71,0),FVector(-1300,1450,680)));
            if(!Check(OrientationPlacement::Snap(BH,Hit,NativeSnapped)
                && BH->GetActorUpVector().Equals(Basis.GetUnitAxis(EAxis::Z),.0001)
                && BH->GetActorTransform().TransformPosition(Capability.Anchor).Equals(Basis.TransformPosition(FVector(100,-300,Half.Z)),.001),
                TEXT("blueprint_aimed_local_grid"))) return false;
            if(!Check(Child->GetRelativeTransform().Equals(ChildLocal,.0001)
                && Child->GetComponentTransform().Equals(ChildLocal*BH->GetActorTransform(),.001),TEXT("blueprint_child_transform_preserved"))) return false;
        }
    }
    const FTransform Untouched(FRotator(0,27,0),FVector(123,456,789));
    Existing->SetActorTransform(FTransform::Identity);BH->SetActorTransform(Untouched);
    FHitResult FlatHit(Existing,nullptr,FVector(0,0,Half.Z),FVector::UpVector);FlatHit.bBlockingHit=true;
    if(!Check(!OrientationPlacement::Snap(BH,FlatHit,true) && BH->GetActorTransform().Equals(Untouched),TEXT("blueprint_flat_native_unchanged"))) return false;
    Existing->SetActorRotation(FRotator(90,0,0));
    FHitResult SideHit(Existing,nullptr,Existing->GetActorLocation(),Existing->GetActorForwardVector());SideHit.bBlockingHit=true;
    if(!Check(!OrientationPlacement::Snap(BH,SideHit,true),TEXT("blueprint_foundation_side_rejected"))) return false;
    BoundsProperty->SetObjectPropertyValue_InContainer(BH,nullptr);
    OrientationPlacement::FCapability MissingBounds;
    if(!Check(!OrientationPlacement::Describe(BH,MissingBounds),TEXT("blueprint_unloaded_bounds_rejected"))) return false;
    BoundsProperty->SetObjectPropertyValue_InContainer(BH,Bounds);

    auto* SlopeProperty = FindFProperty<FByteProperty>(AOrientationBlock::StaticClass(), TEXT("Slope"));
    if (!Check(SlopeProperty && SlopeProperty->HasAnyPropertyFlags(CPF_SaveGame), TEXT("slope_save_property"))) return false;
    for (int32 Angle=0; Angle<=45; ++Angle)
    {
        SaveBlock->SetSlope(Angle); TArray<uint8> Bytes;
        { FMemoryWriter Writer(Bytes); FObjectAndNameAsStringProxyArchive Archive(Writer,false); Archive.ArIsSaveGame=true; SaveBlock->Serialize(Archive); }
        LoadBlock->SetSlope(0);
        { FMemoryReader Reader(Bytes); FObjectAndNameAsStringProxyArchive Archive(Reader,false); Archive.ArIsSaveGame=true; LoadBlock->Serialize(Archive); }
        LoadBlock->PostLoadGame_Implementation(0,523335);
        if (!Check(SlopeProperty->GetPropertyValue_InContainer(LoadBlock)==Angle
            && LoadBlock->Body->GetStaticMesh()==LoadBlock->GetShape(Angle), TEXT("slope_save_and_mesh_restore"))) return false;
        const FTransform Basis(FRotator(17,31,53),FVector(10000,20000,30000)); SaveBlock->SetActorTransform(Basis);
        const FTransform Top=OrientationGeometry::TopPlane(Angle);
        for (const FVector Normal : {Top.GetUnitAxis(EAxis::Z),-FVector::UpVector,-FVector::ForwardVector,FVector::ForwardVector,-FVector::RightVector,FVector::RightVector})
        {
            if (Angle==45 && Normal.Equals(FVector::ForwardVector)) continue;
            FVector Point=Top.GetLocation();
            if (Normal.Equals(-FVector::UpVector)) Point=FVector::ZeroVector;
            else if (Normal.Equals(-FVector::ForwardVector)) Point=FVector(-50,0,50);
            else if (Normal.Equals(FVector::ForwardVector)) Point=FVector(50,0,OrientationGeometry::LowEdge(Angle)*.5);
            else if (FMath::Abs(Normal.Y)>.9) Point=FVector(0,Normal.Y*50,(100+OrientationGeometry::LowEdge(Angle))*.25);
            FHitResult Hit(SaveBlock,SaveBlock->Body,Basis.TransformPosition(Point),Basis.TransformVectorNoScale(Normal)); Hit.bBlockingHit=true;
            FOrientationBlockFace Face;
            if (!Check(SaveBlock->GetPlacementFace(Hit,Face) && Face.Plane.GetUnitAxis(EAxis::Z).Equals(Hit.ImpactNormal,.00001)
                && FMath::Abs(Face.Plane.InverseTransformPosition(Hit.ImpactPoint).Z)<.00001, TEXT("all_slope_faces"))) return false;
            OrientationPlacement::Reset();BH->SetActorTransform(FTransform::Identity);
            OrientationPlacement::FCapability BlueprintCapability;
            if(!Check(OrientationPlacement::Describe(BH,BlueprintCapability) && OrientationPlacement::Snap(BH,Hit)
                && BH->GetActorUpVector().Equals(Face.Plane.GetUnitAxis(EAxis::Z),.0001)
                && BH->GetActorTransform().TransformPosition(BlueprintCapability.Anchor).Equals(Face.Plane.GetLocation(),.001),
                TEXT("blueprint_cube_all_slope_faces"))) return false;
        }
    }
    UE_LOG(LogOrientationRegression, Display, TEXT("OB_PLACEMENT_REGRESSION_PASS checks=%d"), Checks);
    return true;
}
