#pragma once

#include "CoreMinimal.h"
#include "Buildables/FGBuildable.h"
#include "FGClearanceData.h"
#include "Hologram/FGGenericBuildableHologram.h"
#include "OrientationBlockActors.generated.h"

class UStaticMesh;
class UBoxComponent;
class UStaticMeshComponent;
class UGameViewportClient;
class SWidget;
class IInputProcessor;

struct FOrientationBlockFace
{
    FTransform Plane;
    TArray<FVector2D, TInlineAllocator<4>> Outline;

    FVector NearestCorner(const FVector& AimPoint) const;
    FVector2D HalfExtents() const;
    double EdgeDistance(const FVector2D& Direction) const;
};

UCLASS()
class ORIENTATIONBLOCK_API AOrientationBlock : public AFGBuildable
{
    GENERATED_BODY()

public:
    AOrientationBlock();
    virtual void BeginPlay() override;
    virtual void PostLoadGame_Implementation(int32 SaveVersion, int32 GameVersion) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void SetSlope(int32 Angle);
    bool GetPlacementFace(const FHitResult& Hit, FOrientationBlockFace& Face) const;
    UStaticMesh* GetShape(int32 Angle) const;

    UPROPERTY(EditDefaultsOnly, Category = "Shape")
    TArray<TObjectPtr<UStaticMesh>> Shapes;

    UPROPERTY(VisibleDefaultsOnly, Category = "Shape")
    TObjectPtr<UStaticMeshComponent> Body;

private:
    FVector2D GetTopHalfExtents() const;

    UPROPERTY()
    TObjectPtr<UBoxComponent> TopTarget;

    UFUNCTION()
    void RefreshMesh();

    UPROPERTY(SaveGame, ReplicatedUsing = RefreshMesh)
    uint8 Slope = 0;
};

UCLASS()
class ORIENTATIONBLOCK_API AOrientationBlockHologram : public AFGGenericBuildableHologram
{
    GENERATED_BODY()

public:
    AOrientationBlockHologram();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual bool IsValidHitResult(const FHitResult& Hit) const override;
    virtual bool IsValidHitActor(AActor* HitActor) const override;
    virtual void SetHologramLocationAndRotation(const FHitResult& Hit) override;
    virtual void PostHologramPlacement(const FHitResult& Hit, bool bCallForChildren) override;
    virtual bool TrySnapToActor(const FHitResult& Hit) override;
    bool AdjustFromWheel(const FPointerEvent& Event, const TSet<FKey>& PressedKeys);
    bool SelectNextCorner(const FKeyEvent& Event);
    virtual float GetNudgeDistance() const override;
    virtual ENudgeFailReason NudgeHologram(const FVector& Input, const FHitResult& Hit) override;
    virtual void SerializeConstructMessage(FArchive& Archive, FNetConstructionID Id) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void GetClearanceData(TArray<const FFGClearanceData*>& Out) const override;

protected:
    virtual FTransform GetNudgeSpaceTransform() const override;
    virtual void ConfigureActor(AFGBuildable* Buildable) const override;
    virtual void ConfigureComponents(AFGBuildable* Buildable) const override;
    virtual USceneComponent* SetupComponent(USceneComponent* Parent, UActorComponent* Template,
        const FName& Name, const FName& Socket) override;

private:
    void ApplyMountPose();
    void RotateHeading(int32 Delta, int32 Step, const FVector* Pivot);
    int32 PivotCornerIndex() const;
    TSharedRef<SWidget> MakePlacementHints();
    void RemovePlacementHints();
    UFUNCTION()
    void RefreshShape();

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Preview;

    UPROPERTY(ReplicatedUsing = RefreshShape)
    uint8 Slope = 0;
    int32 Heading = 0;
    int32 SelectedPivotCorner = INDEX_NONE;
    TSharedPtr<SWidget> PlacementHints;
    TSharedPtr<IInputProcessor> WheelInput;
    TWeakObjectPtr<UGameViewportClient> HintViewport;
    TArray<FFGClearanceData> PlacementClearance;
    TWeakObjectPtr<AActor> MountActor;
    FVector MountAnchor = FVector::ZeroVector;
    FVector MountOffset = FVector::ZeroVector;
    FVector MountCorner = FVector::ZeroVector;
    FQuat MountBasis = FQuat::Identity;
    FVector2D CornerMarker = FVector2D::ZeroVector;
    bool bHasMount = false;
    bool bSnapped = false;
    bool bShowCornerMarker = false;
};
