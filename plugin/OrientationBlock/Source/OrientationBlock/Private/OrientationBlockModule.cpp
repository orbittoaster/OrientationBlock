#include "OrientationPlacement.h"
#include "Modules/ModuleManager.h"
#include "Patching/NativeHookManager.h"
#include "FGConstructDisqualifier.h"
#include "Hologram/FGBeamHologram.h"
#include "Hologram/FGBlueprintHologram.h"
#include "Hologram/FGBuildableHologram.h"
#include "Hologram/FGCeilingLightHologram.h"
#include "Hologram/FGConveyorAttachmentHologram.h"
#include "Hologram/FGFloodlightHologram.h"
#include "Hologram/FGFoundationHologram.h"
#include "Hologram/FGGenericBuildableHologram.h"
#include "Hologram/FGLadderHologram.h"
#include "Hologram/FGPillarHologram.h"
#include "Hologram/FGPipeReservoirHologram.h"
#include "Hologram/FGPoleHologram.h"
#include "Hologram/FGPowerPoleHologram.h"
#include "Hologram/FGPowerPoleWallHologram.h"
#include "Hologram/FGPowerSwitchHologram.h"
#include "Hologram/FGStackablePoleHologram.h"
#include "Hologram/FGStackableShelfHologram.h"
#include "Hologram/FGStackableStorageHologram.h"
#include "Hologram/FGWalkwayHologram.h"
#include "Hologram/FGWallHologram.h"

namespace
{
    thread_local int32 NativeSnapDepth=0;
    thread_local const AFGHologram* Validating=nullptr;
    struct FNativeCall { FNativeCall(){++NativeSnapDepth;} ~FNativeCall(){--NativeSnapDepth;} };
}
class FOrientationBlockModule final : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
#if !WITH_EDITOR
        const auto OnSnap=[](auto& Scope,auto* H,const FHitResult& Hit) {
            if(NativeSnapDepth) return;
            bool Native;
            { FNativeCall Guard; Native=Scope(H,Hit); }
            Scope.Override(OrientationPlacement::Snap(H,Hit,Native) || Native);
        };
        const auto OnHit=[](auto& Scope,const auto* H,const FHitResult& Hit) {
            if(OrientationPlacement::CanUseHit(H,Hit)) Scope.Override(true);
        };
        const auto OnPost=[](auto* H,const FHitResult& Hit,bool) {
            OrientationPlacement::PostPlacement(H,Hit);
        };
        Snap0=SUBSCRIBE_METHOD_VIRTUAL(AFGBuildableHologram::TrySnapToActor,GetMutableDefault<AFGBuildableHologram>(),OnSnap);
        Snap1=SUBSCRIBE_METHOD_VIRTUAL(AFGFoundationHologram::TrySnapToActor,GetMutableDefault<AFGFoundationHologram>(),OnSnap);
        Snap2=SUBSCRIBE_METHOD_VIRTUAL(AFGWallHologram::TrySnapToActor,GetMutableDefault<AFGWallHologram>(),OnSnap);
        Snap3=SUBSCRIBE_METHOD_VIRTUAL(AFGGenericBuildableHologram::TrySnapToActor,GetMutableDefault<AFGGenericBuildableHologram>(),OnSnap);
        Snap4=SUBSCRIBE_METHOD_VIRTUAL(AFGBeamHologram::TrySnapToActor,GetMutableDefault<AFGBeamHologram>(),OnSnap);
        Snap5=SUBSCRIBE_METHOD_VIRTUAL(AFGPowerPoleHologram::TrySnapToActor,GetMutableDefault<AFGPowerPoleHologram>(),OnSnap);
        Snap6=SUBSCRIBE_METHOD_VIRTUAL(AFGPowerPoleWallHologram::TrySnapToActor,GetMutableDefault<AFGPowerPoleWallHologram>(),OnSnap);
        Snap7=SUBSCRIBE_METHOD_VIRTUAL(AFGPillarHologram::TrySnapToActor,GetMutableDefault<AFGPillarHologram>(),OnSnap);
        Snap8=SUBSCRIBE_METHOD_VIRTUAL(AFGWalkwayHologram::TrySnapToActor,GetMutableDefault<AFGWalkwayHologram>(),OnSnap);
        Snap9=SUBSCRIBE_METHOD_VIRTUAL(AFGLadderHologram::TrySnapToActor,GetMutableDefault<AFGLadderHologram>(),OnSnap);
        Snap10=SUBSCRIBE_METHOD_VIRTUAL(AFGStackableStorageHologram::TrySnapToActor,GetMutableDefault<AFGStackableStorageHologram>(),OnSnap);
        Snap11=SUBSCRIBE_METHOD_VIRTUAL(AFGPipeReservoirHologram::TrySnapToActor,GetMutableDefault<AFGPipeReservoirHologram>(),OnSnap);
        Snap12=SUBSCRIBE_METHOD_VIRTUAL(AFGConveyorAttachmentHologram::TrySnapToActor,GetMutableDefault<AFGConveyorAttachmentHologram>(),OnSnap);
        Snap13=SUBSCRIBE_METHOD_VIRTUAL(AFGCeilingLightHologram::TrySnapToActor,GetMutableDefault<AFGCeilingLightHologram>(),OnSnap);
        Snap14=SUBSCRIBE_METHOD_VIRTUAL(AFGFloodlightHologram::TrySnapToActor,GetMutableDefault<AFGFloodlightHologram>(),OnSnap);
        Snap15=SUBSCRIBE_METHOD_VIRTUAL(AFGStackablePoleHologram::TrySnapToActor,GetMutableDefault<AFGStackablePoleHologram>(),OnSnap);
        Snap16=SUBSCRIBE_METHOD_VIRTUAL(AFGStackableShelfHologram::TrySnapToActor,GetMutableDefault<AFGStackableShelfHologram>(),OnSnap);
        BlueprintSnap=SUBSCRIBE_METHOD_VIRTUAL(AFGBlueprintHologram::TrySnapToActor,GetMutableDefault<AFGBlueprintHologram>(),OnSnap);
        BlueprintHit=SUBSCRIBE_METHOD_VIRTUAL(AFGBlueprintHologram::IsValidHitResult,GetMutableDefault<AFGBlueprintHologram>(),OnHit);
        BlueprintPost=SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGBlueprintHologram::PostHologramPlacement,GetMutableDefault<AFGBlueprintHologram>(),OnPost);
        Hit0=SUBSCRIBE_METHOD_VIRTUAL(AFGBuildableHologram::IsValidHitResult,GetMutableDefault<AFGBuildableHologram>(),OnHit);
        Hit1=SUBSCRIBE_METHOD_VIRTUAL(AFGBeamHologram::IsValidHitResult,GetMutableDefault<AFGBeamHologram>(),OnHit);
        Hit2=SUBSCRIBE_METHOD_VIRTUAL(AFGLadderHologram::IsValidHitResult,GetMutableDefault<AFGLadderHologram>(),OnHit);
        Hit3=SUBSCRIBE_METHOD_VIRTUAL(AFGPowerPoleHologram::IsValidHitResult,GetMutableDefault<AFGPowerPoleHologram>(),OnHit);
        Hit4=SUBSCRIBE_METHOD_VIRTUAL(AFGPowerPoleWallHologram::IsValidHitResult,GetMutableDefault<AFGPowerPoleWallHologram>(),OnHit);
        Hit5=SUBSCRIBE_METHOD_VIRTUAL(AFGPowerSwitchHologram::IsValidHitResult,GetMutableDefault<AFGPowerSwitchHologram>(),OnHit);
        Hit6=SUBSCRIBE_METHOD_VIRTUAL(AFGStackableStorageHologram::IsValidHitResult,GetMutableDefault<AFGStackableStorageHologram>(),OnHit);
        Hit7=SUBSCRIBE_METHOD_VIRTUAL(AFGPipeReservoirHologram::IsValidHitResult,GetMutableDefault<AFGPipeReservoirHologram>(),OnHit);
        Hit8=SUBSCRIBE_METHOD_VIRTUAL(AFGConveyorAttachmentHologram::IsValidHitResult,GetMutableDefault<AFGConveyorAttachmentHologram>(),OnHit);
        Hit9=SUBSCRIBE_METHOD_VIRTUAL(AFGPoleHologram::IsValidHitResult,GetMutableDefault<AFGPoleHologram>(),OnHit);
        Hit10=SUBSCRIBE_METHOD_VIRTUAL(AFGFloodlightHologram::IsValidHitResult,GetMutableDefault<AFGFloodlightHologram>(),OnHit);
        Post0=SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGBuildableHologram::PostHologramPlacement,GetMutableDefault<AFGBuildableHologram>(),OnPost);
        Post1=SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGPowerPoleHologram::PostHologramPlacement,GetMutableDefault<AFGPowerPoleHologram>(),OnPost);
        Post2=SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGPowerPoleWallHologram::PostHologramPlacement,GetMutableDefault<AFGPowerPoleWallHologram>(),OnPost);
        Validation=SUBSCRIBE_METHOD(AFGHologram::ValidatePlacementAndCost,
            [](auto& Scope,AFGHologram* H,UFGInventoryComponent* Inventory) {
                auto* B=Cast<AFGBuildableHologram>(H);
                if(!B || !OrientationPlacement::Prepare(B)) return;
                if(B->IsA<AFGBlueprintHologram>()) return; // Keep native group validation.
                const bool NeedsFloor=B->GetNeedsValidFloor();
                B->SetNeedsValidFloor(false);
                const auto* Previous=Validating;Validating=H;
                Scope(H,Inventory);
                Validating=Previous;
                B->SetNeedsValidFloor(NeedsFloor);
            });
        Support=SUBSCRIBE_METHOD(AFGHologram::AddConstructDisqualifier,
            [](auto& Scope,AFGHologram* H,TSubclassOf<UFGConstructDisqualifier> Reason) {
                if(Validating!=H || !OrientationPlacement::HasAttachment(H)) return;
                OrientationPlacement::FCapability C;
                if(!OrientationPlacement::Describe(H,C)) return;
                // Only replace the support requirement fulfilled by the concrete attachment.
                // Resource, cost, connection and blueprint-boundary disqualifiers stay native.
                if(Reason==UFGCDMustSnap::StaticClass() ||
                    (Reason==UFGCDMustSnapWall::StaticClass() && C.Kind==OrientationPlacement::EKind::WallAttachment) ||
                    (Reason==UFGCDMustSnapToCeiling::StaticClass() && C.Ceiling)) Scope.Cancel();
            });
        const auto OnNudge=[](auto& Scope,auto* H,const FVector& Input,const FHitResult& Hit) {
            uint8 Result=0;
            if(OrientationPlacement::Nudge(H,Input,Hit,Result)) Scope.Override(static_cast<ENudgeFailReason>(Result));
        };
        Nudge=SUBSCRIBE_METHOD_VIRTUAL(AFGHologram::NudgeHologram,GetMutableDefault<AFGBuildableHologram>(),OnNudge);
        LightNudge=SUBSCRIBE_METHOD_VIRTUAL(AFGFloodlightHologram::NudgeHologram,GetMutableDefault<AFGFloodlightHologram>(),OnNudge);
#endif
    }
    virtual void ShutdownModule() override
    {
#if !WITH_EDITOR
        UNSUBSCRIBE_METHOD(AFGBlueprintHologram::TrySnapToActor,BlueprintSnap);
        UNSUBSCRIBE_METHOD(AFGBlueprintHologram::IsValidHitResult,BlueprintHit);
        UNSUBSCRIBE_METHOD(AFGBlueprintHologram::PostHologramPlacement,BlueprintPost);
        UNSUBSCRIBE_METHOD(AFGBuildableHologram::TrySnapToActor,Snap0);
        UNSUBSCRIBE_METHOD(AFGFoundationHologram::TrySnapToActor,Snap1);
        UNSUBSCRIBE_METHOD(AFGWallHologram::TrySnapToActor,Snap2);
        UNSUBSCRIBE_METHOD(AFGGenericBuildableHologram::TrySnapToActor,Snap3);
        UNSUBSCRIBE_METHOD(AFGBeamHologram::TrySnapToActor,Snap4);
        UNSUBSCRIBE_METHOD(AFGPowerPoleHologram::TrySnapToActor,Snap5);
        UNSUBSCRIBE_METHOD(AFGPowerPoleWallHologram::TrySnapToActor,Snap6);
        UNSUBSCRIBE_METHOD(AFGPillarHologram::TrySnapToActor,Snap7);
        UNSUBSCRIBE_METHOD(AFGWalkwayHologram::TrySnapToActor,Snap8);
        UNSUBSCRIBE_METHOD(AFGLadderHologram::TrySnapToActor,Snap9);
        UNSUBSCRIBE_METHOD(AFGStackableStorageHologram::TrySnapToActor,Snap10);
        UNSUBSCRIBE_METHOD(AFGPipeReservoirHologram::TrySnapToActor,Snap11);
        UNSUBSCRIBE_METHOD(AFGConveyorAttachmentHologram::TrySnapToActor,Snap12);
        UNSUBSCRIBE_METHOD(AFGCeilingLightHologram::TrySnapToActor,Snap13);
        UNSUBSCRIBE_METHOD(AFGFloodlightHologram::TrySnapToActor,Snap14);
        UNSUBSCRIBE_METHOD(AFGStackablePoleHologram::TrySnapToActor,Snap15);
        UNSUBSCRIBE_METHOD(AFGStackableShelfHologram::TrySnapToActor,Snap16);
        UNSUBSCRIBE_METHOD(AFGBuildableHologram::IsValidHitResult,Hit0);
        UNSUBSCRIBE_METHOD(AFGBeamHologram::IsValidHitResult,Hit1);
        UNSUBSCRIBE_METHOD(AFGLadderHologram::IsValidHitResult,Hit2);
        UNSUBSCRIBE_METHOD(AFGPowerPoleHologram::IsValidHitResult,Hit3);
        UNSUBSCRIBE_METHOD(AFGPowerPoleWallHologram::IsValidHitResult,Hit4);
        UNSUBSCRIBE_METHOD(AFGPowerSwitchHologram::IsValidHitResult,Hit5);
        UNSUBSCRIBE_METHOD(AFGStackableStorageHologram::IsValidHitResult,Hit6);
        UNSUBSCRIBE_METHOD(AFGPipeReservoirHologram::IsValidHitResult,Hit7);
        UNSUBSCRIBE_METHOD(AFGConveyorAttachmentHologram::IsValidHitResult,Hit8);
        UNSUBSCRIBE_METHOD(AFGPoleHologram::IsValidHitResult,Hit9);
        UNSUBSCRIBE_METHOD(AFGFloodlightHologram::IsValidHitResult,Hit10);
        UNSUBSCRIBE_METHOD(AFGBuildableHologram::PostHologramPlacement,Post0);
        UNSUBSCRIBE_METHOD(AFGPowerPoleHologram::PostHologramPlacement,Post1);
        UNSUBSCRIBE_METHOD(AFGPowerPoleWallHologram::PostHologramPlacement,Post2);
        UNSUBSCRIBE_METHOD(AFGHologram::ValidatePlacementAndCost,Validation);
        UNSUBSCRIBE_METHOD(AFGHologram::AddConstructDisqualifier,Support);
        UNSUBSCRIBE_METHOD(AFGHologram::NudgeHologram,Nudge);
        UNSUBSCRIBE_METHOD(AFGFloodlightHologram::NudgeHologram,LightNudge);
        OrientationPlacement::Reset();
#endif
    }
private:
    FDelegateHandle BlueprintSnap,BlueprintHit,BlueprintPost,Snap0,Snap1,Snap2,Snap3,Snap4,Snap5,Snap6,Snap7,Snap8,Snap9,Snap10,Snap11,Snap12,Snap13,Snap14,Snap15,Snap16,Hit0,Hit1,Hit2,Hit3,Hit4,Hit5,Hit6,Hit7,Hit8,Hit9,Hit10,Post0,Post1,Post2,Validation,Support,Nudge,LightNudge;
};
IMPLEMENT_MODULE(FOrientationBlockModule,OrientationBlock)
