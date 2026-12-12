#pragma once
#include "CoreMinimal.h"
#include "FGLightweightBuildableSubsystem.h"
class AFGHologram;
class AFGBuildableHologram;
class AFGBuildable;
struct FOrientationBlockFace;

// Local-frame placement and hologram lifecycle adapters.
namespace OrientationPlacement
{
    enum class EKind : uint8 { Unsupported, Foundation, Wall, Beam, Floor, WallAttachment, Machine, Socket, Blueprint };
    struct FCapability
    {
        EKind Kind = EKind::Unsupported;
        FVector Anchor = FVector::ZeroVector;
        FBox Bounds = FBox(ForceInit);
        double Grid = 100;
        EAxis::Type MountAxis = EAxis::Z;
        bool Ceiling = false;
    };
    struct FSupport
    {
        const AFGBuildable* Buildable = nullptr;
        TWeakObjectPtr<AActor> Actor;
        FTransform Transform;
        TOptional<FLightweightBuildableInstanceRef> Instance;
    };
    ORIENTATIONBLOCK_API bool Describe(const AFGHologram* Hologram, FCapability& Out);
    ORIENTATIONBLOCK_API bool DescribeBuildable(const AFGBuildable* Buildable, const AFGHologram* Hologram, FCapability& Out);
    ORIENTATIONBLOCK_API bool DescribeReference(const AFGBuildable* Buildable, FCapability& Out);
    ORIENTATIONBLOCK_API bool Continuing(const AFGHologram* Hologram);
    ORIENTATIONBLOCK_API bool ResolveSupport(const FHitResult& Hit, FSupport& Out);
    ORIENTATIONBLOCK_API bool CanUseHit(const AFGHologram* Hologram, const FHitResult& Hit);
    ORIENTATIONBLOCK_API bool Snap(AFGBuildableHologram* Hologram, const FHitResult& Hit, bool NativeSnapped = false);
    void PostPlacement(AFGBuildableHologram* Hologram, const FHitResult& Hit);
    bool Prepare(AFGBuildableHologram* Hologram);
    bool HasAttachment(const AFGHologram* Hologram);
    bool Nudge(AFGHologram* Hologram, const FVector& Input, const FHitResult& Hit, uint8& Result);
    ORIENTATIONBLOCK_API void Reset();
}
