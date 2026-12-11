#include "OrientationBlockActors.h"
#include "OrientationBlockConfig.h"
#include "OrientationGeometry.h"
#include "OrientationPlacement.h"
#include "OrientationPlacementMath.h"

#include "Buildables/FGBuildableFoundation.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Equipment/FGBuildGun.h"
#include "Equipment/FGBuildGunBuild.h"
#include "FGCharacterPlayer.h"
#include "Configuration/ConfigManager.h"
#include "Configuration/Properties/ConfigPropertyInteger.h"
#include "Configuration/Properties/ConfigPropertyString.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Net/UnrealNetwork.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include <initializer_list>

#define LOCTEXT_NAMESPACE "OrientationBlock"

using namespace OrientationGeometry;

namespace
{
    constexpr ECollisionChannel BuildGunChannel = ECC_GameTraceChannel5;
    constexpr double TopTargetHalfThickness = 0.25;
    const FVector PivotCorners[] = {
        FVector(-HalfWidth, -HalfWidth, 0), FVector(HalfWidth, -HalfWidth, 0),
        FVector(HalfWidth, HalfWidth, 0), FVector(-HalfWidth, HalfWidth, 0)
    };

    class FOrientationWheelInput final : public IInputProcessor
    {
    public:
        explicit FOrientationWheelInput(AOrientationBlockHologram* InHologram) : Hologram(InHologram) {}

        void Tick(float, FSlateApplication& Slate, TSharedRef<ICursor>) override
        {
            if (!Slate.IsActive())
            {
                PressedKeys.Reset();
            }
        }

        bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& Event) override
        {
            PressedKeys.Add(Event.GetKey());
            auto* ActiveHologram = Hologram.Get();
            return ActiveHologram && ActiveHologram->SelectNextCorner(Event);
        }

        bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
        {
            PressedKeys.Remove(Event.GetKey());
            return false;
        }

        bool HandleMouseWheelOrGestureEvent(FSlateApplication&, const FPointerEvent& Event,
            const FPointerEvent* Gesture) override
        {
            auto* ActiveHologram = Hologram.Get();
            return !Gesture && ActiveHologram && ActiveHologram->AdjustFromWheel(Event, PressedKeys);
        }

    private:
        TWeakObjectPtr<AOrientationBlockHologram> Hologram;
        TSet<FKey> PressedKeys;
    };

    // Game placement clearance uses boxes. The rendered mesh has its own exact convex hull.
    void SetClearance(TArray<FFGClearanceData>& Boxes, int32 Slope)
    {
        Boxes.Reset();
        const int32 Count = Slope == 0 ? 1 : 16;
        const double Width = Height / Count;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const double X = -HalfWidth + Index * Width;
            // Inscribe clearance slices: protruding above the slope would block flush attachments.
            const double Top = FMath::Lerp(Height, LowEdge(Slope), double(Index + 1) / Count);
            if (Top <= 0.1)
            {
                continue;
            }
            FFGClearanceData& Box = Boxes.AddDefaulted_GetRef();
            Box.ClearanceBox = FBox(FVector(X, -49.9, 0.1), FVector(X + Width, 49.9, Top - 0.01));
        }
    }

    APlayerController* LocalController(const AOrientationBlockHologram& Hologram)
    {
        const auto* Instance = Hologram.GetGameInstance();
        if (!Instance)
        {
            return nullptr;
        }
        for (auto* Player : Instance->GetLocalPlayers())
        {
            auto* Controller = Player->GetPlayerController(Hologram.GetWorld());
            const auto* Character = Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr;
            const auto* Gun = Character && Character->IsBuildGunEquipped() ? Character->GetBuildGun() : nullptr;
            const auto* State = Gun ? Cast<UFGBuildGunStateBuild>(Gun->GetCurrentState()) : nullptr;
            if (State && State->GetHologram() == &Hologram)
            {
                return Controller;
            }
        }
        return nullptr;
    }

    UConfigPropertySection* Settings(const UWorld* World)
    {
        auto* Instance = World ? World->GetGameInstance() : nullptr;
        auto* Config = Instance ? Instance->GetSubsystem<UConfigManager>() : nullptr;
        return Config ? Config->GetConfigurationRootSection(UOrientationBlockConfig::Id()) : nullptr;
    }

    FKey ReadKey(const UConfigPropertySection* Section, const TCHAR* Name, const FKey& Default)
    {
        const auto* Value = Section ? Cast<UConfigPropertyString>(Section->SectionProperties.FindRef(Name).Get()) : nullptr;
        const FKey Key(Value ? FName(*Value->Value.TrimStartAndEnd()) : NAME_None);
        return Key.IsValid() ? Key : Default;
    }

    int32 ReadStep(const UConfigPropertySection* Section, const TCHAR* Name)
    {
        const auto* Value = Section ? Cast<UConfigPropertyInteger>(Section->SectionProperties.FindRef(Name).Get()) : nullptr;
        return Value ? Value->Value : 1;
    }

    TSharedRef<SWidget> Shortcut(TAttribute<FText> Action, TAttribute<FText> Keys)
    {
        const auto* Background = FCoreStyle::Get().GetBrush("WhiteBrush");
        return SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(0, 0, 14, 0)
            [
                SNew(STextBlock).Text(Action).ColorAndOpacity(FLinearColor::White)
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 14))
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(SBorder).BorderImage(Background)
                .BorderBackgroundColor(FLinearColor(0.82f, 0.34f, 0.085f))
                .Padding(FMargin(8, 3))
                [
                    SNew(STextBlock).Text(Keys).ColorAndOpacity(FLinearColor::White)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 12))
                ]
            ];
    }
}

FVector FOrientationBlockFace::NearestCorner(const FVector& AimPoint) const
{
    const FVector2D Aim(Plane.InverseTransformPosition(AimPoint));
    FVector2D Corner = Outline[0];
    for (const FVector2D& Vertex : Outline)
    {
        if (FVector2D::DistSquared(Vertex, Aim) < FVector2D::DistSquared(Corner, Aim))
        {
            Corner = Vertex;
        }
    }
    return Plane.TransformPosition(FVector(Corner.X, Corner.Y, 0));
}

FVector2D FOrientationBlockFace::HalfExtents() const
{
    FVector2D Half = FVector2D::ZeroVector;
    for (const FVector2D& Vertex : Outline)
    {
        Half.X = FMath::Max(Half.X, FMath::Abs(Vertex.X));
        Half.Y = FMath::Max(Half.Y, FMath::Abs(Vertex.Y));
    }
    return Half;
}

double FOrientationBlockFace::EdgeDistance(const FVector2D& Direction) const
{
    double Distance = TNumericLimits<double>::Max();
    for (int32 Index = 0; Index < Outline.Num(); ++Index)
    {
        const FVector2D& A = Outline[Index];
        const FVector2D Edge = Outline[(Index + 1) % Outline.Num()] - A;
        const double Cross = FVector2D::CrossProduct(Direction, Edge);
        if (!FMath::IsNearlyZero(Cross))
        {
            const double Progress = FVector2D::CrossProduct(A, Direction) / Cross;
            const double Along = FVector2D::CrossProduct(A, Edge) / Cross;
            if (Progress >= -UE_KINDA_SMALL_NUMBER && Progress <= 1.0 + UE_KINDA_SMALL_NUMBER && Along >= 0)
            {
                Distance = FMath::Min(Distance, Along);
            }
        }
    }
    return Distance < TNumericLimits<double>::Max() ? Distance : 0;
}

AOrientationBlock::AOrientationBlock()
{
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockBody"));
    if (GetRootComponent())
    {
        Body->SetupAttachment(GetRootComponent());
    }
    else
    {
        SetRootComponent(Body);
    }
    Body->SetCollisionProfileName(TEXT("BlockAll"));
    Body->SetCollisionResponseToChannel(BuildGunChannel, ECR_Block);

    TopTarget = CreateDefaultSubobject<UBoxComponent>(TEXT("BuildGunTop"));
    TopTarget->SetupAttachment(GetRootComponent());
    TopTarget->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    TopTarget->SetCollisionResponseToAllChannels(ECR_Ignore);
    TopTarget->SetCollisionResponseToChannel(BuildGunChannel, ECR_Block);
    TopTarget->SetGenerateOverlapEvents(false);
    TopTarget->SetCanEverAffectNavigation(false);
    SetClearance(mClearanceData, 0);
}

void AOrientationBlock::BeginPlay()
{
    Super::BeginPlay();
    RefreshMesh();
}

void AOrientationBlock::PostLoadGame_Implementation(int32 SaveVersion, int32 GameVersion)
{
    Super::PostLoadGame_Implementation(SaveVersion, GameVersion);
    RefreshMesh();
}

void AOrientationBlock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOrientationBlock, Slope);
}

void AOrientationBlock::SetSlope(int32 Angle)
{
    Slope = FMath::Clamp(Angle, 0, MaximumSlope);
    RefreshMesh();
}

void AOrientationBlock::RefreshMesh()
{
    const int32 Angle = FMath::Min<int32>(Slope, MaximumSlope);
    UStaticMesh* Mesh = GetShape(Angle);
    Body->SetStaticMesh(Mesh);
    Body->SetCollisionResponseToChannel(BuildGunChannel, ECR_Block);
    const FTransform Top = TopPlane(Angle);
    TopTarget->SetRelativeLocationAndRotation(
        Top.TransformPosition(FVector(0, 0, -TopTargetHalfThickness)), Top.GetRotation());
    const FVector2D Extent = GetTopHalfExtents();
    TopTarget->SetBoxExtent(FVector(Extent.X, Extent.Y, TopTargetHalfThickness));
    TopTarget->SetCollisionEnabled(Mesh ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    SetClearance(mClearanceData, Angle);
}

UStaticMesh* AOrientationBlock::GetShape(int32 Angle) const
{
    return Shapes.IsValidIndex(Angle) ? Shapes[Angle].Get() : nullptr;
}

FVector2D AOrientationBlock::GetTopHalfExtents() const
{
    return FVector2D(HalfWidth / FMath::Cos(FMath::DegreesToRadians(double(FMath::Min<int32>(Slope, MaximumSlope)))),
        HalfWidth);
}

bool AOrientationBlock::GetPlacementFace(const FHitResult& Hit, FOrientationBlockFace& Face) const
{
    if (!Hit.IsValidBlockingHit() || Hit.GetActor() != this)
    {
        return false;
    }

    const FTransform Block = GetActorTransform();
    const FVector Aim = Block.InverseTransformPosition(Hit.ImpactPoint);
    const FVector ImpactNormal = Block.InverseTransformVectorNoScale(Hit.ImpactNormal);
    const int32 Angle = FMath::Min<int32>(Slope, MaximumSlope);
    const double Low = LowEdge(Angle);
    const FVector A(-HalfWidth, -HalfWidth, 0), B(HalfWidth, -HalfWidth, 0);
    const FVector C(HalfWidth, HalfWidth, 0), D(-HalfWidth, HalfWidth, 0);
    const FVector E(-HalfWidth, -HalfWidth, Height), F(HalfWidth, -HalfWidth, Low);
    const FVector G(HalfWidth, HalfWidth, Low), H(-HalfWidth, HalfWidth, Height);

    const auto Match = [&](const FVector& Normal, std::initializer_list<FVector> Vertices)
    {
        if (FVector::DotProduct(ImpactNormal, Normal) <= 0.95
            || FMath::Abs(FVector::DotProduct(Aim - *Vertices.begin(), Normal)) >= 1.0)
        {
            return false;
        }
        FVector Center = FVector::ZeroVector;
        for (const FVector& Vertex : Vertices)
        {
            Center += Vertex;
        }
        Center /= double(Vertices.size());
        const FTransform LocalPlane(SurfaceBasis(Normal, FQuat::Identity), Center);
        Face.Plane = LocalPlane * Block;
        Face.Outline.Reset();
        for (const FVector& Vertex : Vertices)
        {
            Face.Outline.Emplace(LocalPlane.InverseTransformPosition(Vertex));
        }
        return true;
    };
    const FQuat Roof = TopPlane(Angle).GetRotation();
    return Match(Roof.GetUpVector(), {E, F, G, H})
        || Match(-FVector::UpVector, {A, B, C, D})
        || Match(-FVector::ForwardVector, {A, D, H, E})
        || (Low > 0.01 && Match(FVector::ForwardVector, {B, C, G, F}))
        || Match(-FVector::RightVector, {A, B, F, E})
        || Match(FVector::RightVector, {D, C, G, H});
}

AOrientationBlockHologram::AOrientationBlockHologram()
{
    SetNeedsValidFloor(false);
    PrimaryActorTick.bCanEverTick = true;
    mCanLockHologram = true;
    mCanSnapToFoundationFloor = true;
    mCanSnapToFoundationCeiling = true;
    mCanSnapToFoundationSide = true;
    mCanSnapToWalls = true;
    mCanSnapToAngularWalls = true;
    mIsWallRotationAllowed = true;
    mBeamSnappingMode = EBeamSnappingMode::BSM_AllSides;
    mPillarSnappingMode = EPillarSnappingMode::PSM_AllSides;
    mSnapAxis = EAxis::Z;
    mFoundationSnappingInset = 0;
}

void AOrientationBlockHologram::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Controller = LocalController(*this);
    auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
    auto* Viewport = Player ? Player->ViewportClient.Get() : nullptr;
    if (!Viewport)
    {
        RemovePlacementHints();
        return;
    }

    if (!PlacementHints)
    {
        PlacementHints = MakePlacementHints();
        HintViewport = Viewport;
        Viewport->AddViewportWidgetContent(PlacementHints.ToSharedRef(), 5);
        if (FSlateApplication::IsInitialized())
        {
            WheelInput = MakeShared<FOrientationWheelInput>(this);
            FSlateApplication::Get().RegisterInputPreProcessor(WheelInput, 0);
        }
    }

    bShowCornerMarker = false;
    if (bHasMount && Viewport->Viewport)
    {
        FVector Corner = PivotCorners[PivotCornerIndex()];
        Corner.Z = Corner.X < 0 ? Height : LowEdge(Slope);
        FVector2D Pixel;
        const FIntPoint Size = Viewport->Viewport->GetSizeXY();
        const FVector2D LayoutSize = PlacementHints->GetCachedGeometry().GetLocalSize();
        if (Size.X > 0 && Size.Y > 0 && LayoutSize.X > 0 && LayoutSize.Y > 0
            && Controller->ProjectWorldLocationToScreen(GetActorTransform().TransformPosition(Corner), Pixel)
            && Pixel.X >= 0 && Pixel.X < Size.X && Pixel.Y >= 0 && Pixel.Y < Size.Y)
        {
            CornerMarker = FVector2D(Pixel.X * LayoutSize.X / Size.X, Pixel.Y * LayoutSize.Y / Size.Y);
            bShowCornerMarker = true;
        }
    }
}

TSharedRef<SWidget> AOrientationBlockHologram::MakePlacementHints()
{
    const TWeakObjectPtr<AOrientationBlockHologram> Hologram(this);
    const auto Text = [](auto Getter)
    {
        return TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateLambda(Getter));
    };
    const auto Binding = [Hologram, Text](const TCHAR* Name, FKey Default, bool bScroll)
    {
        return Text([Hologram, Name, Default, bScroll]()
        {
            const auto* Block = Hologram.Get();
            const auto* Section = Block ? Settings(Block->GetWorld()) : nullptr;
            return FText::Format(bScroll ? LOCTEXT("ScrollBinding", "Left Shift + {0} + Scroll")
                : LOCTEXT("TapBinding", "Left Shift + {0}"), ReadKey(Section, Name, Default).GetDisplayName());
        });
    };
    return SNew(SOverlay)
        .Visibility(EVisibility::HitTestInvisible)
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(28, 0))
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor(FLinearColor(0.025f, 0.025f, 0.025f, 0.86f))
            .Padding(FMargin(14, 11))
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
                [
                    SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16))
                    .ColorAndOpacity(FLinearColor::White)
                    .Text_Lambda([Hologram]()
                    {
                        const auto* Block = Hologram.Get();
                        return FText::Format(LOCTEXT("Heading", "Rotation {0}°"), Block ? Block->Heading : 0);
                    })
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 2)
                [Shortcut(LOCTEXT("CenterRotation", "Rotate at center"), Binding(TEXT("RotationKey"), EKeys::J, true))]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 2)
                [Shortcut(LOCTEXT("CornerRotation", "Rotate at corner"), Binding(TEXT("CornerRotationKey"), EKeys::L, true))]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 2)
                [
                    Shortcut(Text([Hologram]()
                    {
                        const auto* Block = Hologram.Get();
                        return FText::Format(LOCTEXT("ChoosePivot", "Pivot corner {0}/4"),
                            Block ? Block->PivotCornerIndex() + 1 : 1);
                    }), Binding(TEXT("PivotCornerKey"), EKeys::I, false))
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 2)
                [
                    Shortcut(Text([Hologram]()
                    {
                        const auto* Block = Hologram.Get();
                        return FText::Format(LOCTEXT("Slope", "Slope {0}°"), Block ? int32(Block->Slope) : 0);
                    }), Binding(TEXT("SlopeKey"), EKeys::K, true))
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 2)
                [Shortcut(LOCTEXT("MicroNudge", "Nudge 1 mm while locked"), LOCTEXT("NudgeKeys", "Left Shift + Nudge"))]
                + SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
                [
                    SNew(STextBlock)
                    .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 13))
                    .ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.85f))
                    .Text_Lambda([Hologram]()
                    {
                        const auto* Block = Hologram.Get();
                        const FVector Offset = Block && Block->IsHologramLocked()
                            ? Block->GetActorQuat().UnrotateVector(Block->GetHologramNudgeOffset())
                            : FVector::ZeroVector;
                        constexpr double MillimetersPerCentimeter = 10.0;
                        return FText::Format(LOCTEXT("NudgeOffsets", "X {0} mm    Y {1} mm    Z {2} mm"),
                            FMath::RoundToInt64(Offset.X * MillimetersPerCentimeter),
                            FMath::RoundToInt64(Offset.Y * MillimetersPerCentimeter),
                            FMath::RoundToInt64(Offset.Z * MillimetersPerCentimeter));
                    })
                ]
            ]
        ]
        + SOverlay::Slot()
        [
            SNew(SConstraintCanvas)
            + SConstraintCanvas::Slot().AutoSize(true).Alignment(FVector2D(0.5, 0.5))
            .Offset_Lambda([Hologram]()
            {
                const auto* Block = Hologram.Get();
                return Block ? FMargin(Block->CornerMarker.X, Block->CornerMarker.Y, 0, 0) : FMargin();
            })
            [
                SNew(SBox).WidthOverride(15).HeightOverride(15)
                .Visibility_Lambda([Hologram]()
                {
                    const auto* Block = Hologram.Get();
                    return Block && Block->bShowCornerMarker ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
                })
                [
                    SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                    .BorderBackgroundColor(FLinearColor(0.025f, 0.025f, 0.025f))
                    .Padding(2)
                    [
                        SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                        .BorderBackgroundColor(FLinearColor(1.0f, 0.42f, 0.08f))
                    ]
                ]
            ]
        ];
}

void AOrientationBlockHologram::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    RemovePlacementHints();
    Super::EndPlay(EndPlayReason);
}

void AOrientationBlockHologram::RemovePlacementHints()
{
    if (WheelInput && FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().UnregisterInputPreProcessor(WheelInput);
    }
    WheelInput.Reset();
    if (auto* Viewport = HintViewport.Get(); Viewport && PlacementHints)
    {
        Viewport->RemoveViewportWidgetContent(PlacementHints.ToSharedRef());
    }
    PlacementHints.Reset();
    HintViewport.Reset();
}

void AOrientationBlockHologram::PostHologramPlacement(const FHitResult& Hit, bool bCallForChildren)
{
    Super::PostHologramPlacement(Hit, bCallForChildren);
    ApplyMountPose();
}

bool AOrientationBlockHologram::IsValidHitResult(const FHitResult& Hit) const
{
    if (const auto* Block = Cast<AOrientationBlock>(Hit.GetActor()))
    {
        FOrientationBlockFace Face;
        return Block->GetPlacementFace(Hit, Face);
    }
    return Hit.IsValidBlockingHit() && !Hit.ImpactNormal.IsNearlyZero()
        && IsValidHitActor(Hit.GetActor());
}

bool AOrientationBlockHologram::IsValidHitActor(AActor* HitActor) const
{
    return !Cast<APawn>(HitActor) && !Cast<AFGHologram>(HitActor);
}

bool AOrientationBlockHologram::TrySnapToActor(const FHitResult& Hit)
{
    if (IsHologramLocked())
    {
        return bHasMount;
    }
    if (!IsValidHitResult(Hit))
    {
        bHasMount = false;
        return false;
    }
    OrientationPlacement::FSupport Support;
    if (!OrientationPlacement::ResolveSupport(Hit, Support))
    {
        return false;
    }

    SetHologramLocationAndRotation(Hit);
    return true;
}

void AOrientationBlockHologram::SetHologramLocationAndRotation(const FHitResult& Hit)
{
    if (IsHologramLocked() || !IsValidHitResult(Hit))
    {
        return;
    }
    auto* HitActor = Hit.GetActor();
    const auto* Block = Cast<AOrientationBlock>(HitActor);
    auto* Structure = Cast<AFGBuildable>(HitActor);
    FOrientationBlockFace Face;
    const bool bBlockFace = Block && Block->GetPlacementFace(Hit, Face);
    OrientationPlacement::FSupport Support;
    const bool bStructure = OrientationPlacement::ResolveSupport(Hit, Support);
    const FTransform Reference = bBlockFace ? Face.Plane
        : bStructure ? Support.Transform : HitActor ? HitActor->GetActorTransform() : FTransform::Identity;
    const FVector Normal = bBlockFace ? Reference.GetUnitAxis(EAxis::Z) : Hit.ImpactNormal.GetSafeNormal();
    const FQuat Basis = bBlockFace ? Reference.GetRotation() : SurfaceBasis(Normal, Reference.GetRotation());

    FVector Position = Hit.ImpactPoint;
    if (bBlockFace)
    {
        Position = Face.NearestCorner(Hit.ImpactPoint);
    }
    else if (bStructure)
    {
        auto* Foundation = Cast<AFGBuildableFoundation>(HitActor);
        const FVector Up = Reference.GetUnitAxis(EAxis::Z);
        const double UpDot = FVector::DotProduct(Up, Normal);
        if (Foundation && FMath::Abs(Foundation->mElevation) > 0.01 && FMath::Abs(UpDot) > 0.5)
        {
            FRotator Rotation = Reference.Rotator();
            SnapToFloor(Foundation, Position, Rotation);
            Position -= Up * (FVector::DotProduct(Position - Hit.ImpactPoint, Normal) / UpDot);
        }
        else if (Structure && Super::TrySnapToActor(Hit))
        {
            Position = FVector::PointPlaneProject(GetActorLocation(), Hit.ImpactPoint, Normal);
        }
        else
        {
            // Use an actor-relative grid on faces without a native attachment rule.
            FVector Offset = Basis.UnrotateVector(Hit.ImpactPoint - Reference.GetLocation());
            Offset.X = FMath::GridSnap(Offset.X, Height);
            Offset.Y = FMath::GridSnap(Offset.Y, Height);
            Position = Reference.GetLocation() + Basis.RotateVector(Offset);
        }
    }

    const bool bNewSnap = bStructure;
    if (!bHasMount || MountActor.Get() != HitActor || !MountBasis.Equals(Basis, 0.001)
        || bSnapped != bNewSnap || (bNewSnap && !MountAnchor.Equals(Position, 0.1)))
    {
        MountOffset = FVector::ZeroVector;
        MountCorner = BaseCornerToward(FVector::ZeroVector);
        if (bNewSnap)
        {
            const FQuat Spin = HeadingRotation(Heading);
            const FVector Outward = (Basis * Spin).UnrotateVector(Position - Reference.GetLocation());
            MountCorner = BaseCornerToward(Outward);
            MountOffset = -Spin.RotateVector(MountCorner);
        }
    }

    bHasMount = true;
    bSnapped = bNewSnap;
    MountActor = HitActor;
    MountAnchor = Position;
    MountBasis = Basis;
    mSnappedBuilding = Structure;
    ApplyMountPose();
}

void AOrientationBlockHologram::ApplyMountPose()
{
    if (bHasMount && !IsHologramLocked())
    {
        SetActorLocationAndRotation(MountAnchor + MountBasis.RotateVector(MountOffset),
            MountBasis * HeadingRotation(Heading));
    }
}

int32 AOrientationBlockHologram::PivotCornerIndex() const
{
    if (SelectedPivotCorner != INDEX_NONE)
    {
        return SelectedPivotCorner;
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(PivotCorners); ++Index)
    {
        if (MountCorner == PivotCorners[Index])
        {
            return Index;
        }
    }
    return 0;
}

bool AOrientationBlockHologram::SelectNextCorner(const FKeyEvent& Event)
{
    if (Event.IsRepeat() || !Event.IsLeftShiftDown() || Event.IsRightShiftDown()
        || Event.IsControlDown() || Event.IsAltDown() || Event.IsCommandDown()
        || Event.GetKey() != ReadKey(Settings(GetWorld()), TEXT("PivotCornerKey"), EKeys::I))
    {
        return false;
    }
    const auto* Controller = LocalController(*this);
    const auto* Viewport = HintViewport.Get();
    if (!Controller || Controller->ShouldShowMouseCursor() || !Viewport || !Viewport->Viewport
        || !Viewport->Viewport->HasFocus())
    {
        return false;
    }
    SelectedPivotCorner = (PivotCornerIndex() + 1) % UE_ARRAY_COUNT(PivotCorners);
    return true;
}

void AOrientationBlockHologram::RotateHeading(int32 Delta, int32 Step, const FVector* Pivot)
{
    if (IsHologramLocked())
    {
        return;
    }

    const int32 NextHeading = Rotate(Heading, Delta, Step);
    if (Pivot && bHasMount)
    {
        const FQuat Before = HeadingRotation(Heading);
        const FQuat After = HeadingRotation(NextHeading);
        MountOffset = OrientationPlacementMath::PivotOffset(MountOffset, Before, After, *Pivot);
    }
    else if (bSnapped)
    {
        MountCorner = BaseCornerToward(HeadingRotation(NextHeading).UnrotateVector(-MountOffset));
    }
    Heading = NextHeading;
    ApplyMountPose();
    SetIsChanged(true);
}

bool AOrientationBlockHologram::AdjustFromWheel(const FPointerEvent& Event, const TSet<FKey>& PressedKeys)
{
    const auto* Controller = LocalController(*this);
    const auto* Viewport = HintViewport.Get();
    if (!Controller || !Viewport || !Viewport->Viewport || !Viewport->Viewport->HasFocus()
        || Controller->ShouldShowMouseCursor() || Event.GetWheelDelta() == 0.0f)
    {
        return false;
    }

    const int32 Delta = Event.GetWheelDelta() < 0.0f
        ? FMath::Min(-1, FMath::RoundToInt(Event.GetWheelDelta()))
        : FMath::Max(1, FMath::RoundToInt(Event.GetWheelDelta()));
    if (Event.IsControlDown() || Event.IsAltDown() || Event.IsCommandDown() || Event.IsRightShiftDown())
    {
        return false;
    }
    if (!Event.IsLeftShiftDown())
    {
        if (IsHologramLocked())
        {
            return false;
        }
        RotateHeading(Delta, 90, bSnapped && bHasMount ? &MountCorner : nullptr);
        return true;
    }

    const auto* Section = Settings(GetWorld());
    const auto IsPressed = [Controller, &PressedKeys](const FKey& Key)
    {
        return PressedKeys.Contains(Key) || Controller->IsInputKeyDown(Key);
    };
    if (IsPressed(ReadKey(Section, TEXT("SlopeKey"), EKeys::K)))
    {
        const int32 Adjusted = Tilt(Slope, Delta, ReadStep(Section, TEXT("SlopeStep")));
        if (Adjusted != Slope)
        {
            Slope = Adjusted;
            RefreshShape();
            SetIsChanged(true);
        }
        return true;
    }
    if (IsPressed(ReadKey(Section, TEXT("RotationKey"), EKeys::J)))
    {
        RotateHeading(Delta, ReadStep(Section, TEXT("RotationStep")), nullptr);
        return true;
    }
    if (IsPressed(ReadKey(Section, TEXT("CornerRotationKey"), EKeys::L)))
    {
        RotateHeading(Delta, ReadStep(Section, TEXT("RotationStep")), &PivotCorners[PivotCornerIndex()]);
        return true;
    }
    return false;
}

ENudgeFailReason AOrientationBlockHologram::NudgeHologram(const FVector& Input, const FHitResult& Hit)
{
    if (!IsHologramLocked() || !CanNudgeHologram())
    {
        return Super::NudgeHologram(Input, Hit);
    }
    FVector View = Hit.TraceEnd - Hit.TraceStart;
    if (View.IsNearlyZero())
    {
        if (const auto* Controller = LocalController(*this)) View = Controller->GetControlRotation().Vector();
    }
    // Select the two arrow axes together, in the cube's local XY plane. Native
    // independent world-direction snapping can select local Z for both arrows.
    const FVector Direction = OrientationPlacementMath::NudgeDirection(GetActorQuat(), Input, View);
    return AddNudgeOffset(Direction * GetNudgeDistance());
}

FTransform AOrientationBlockHologram::GetNudgeSpaceTransform() const
{
    // Native offset quantization, range limits and the local-axis HUD must agree.
    return FTransform(GetActorQuat(), GetHologramLockLocation());
}

float AOrientationBlockHologram::GetNudgeDistance() const
{
    const auto* Controller = LocalController(*this);
    if (IsHologramLocked() && Controller && Controller->IsInputKeyDown(EKeys::LeftShift))
    {
        return 0.1f; // Unreal distances are in centimeters.
    }
    return Super::GetNudgeDistance();
}

USceneComponent* AOrientationBlockHologram::SetupComponent(USceneComponent* Parent, UActorComponent* Template,
    const FName& Name, const FName& Socket)
{
    auto* Component = Super::SetupComponent(Parent, Template, Name, Socket);
    if (Template->GetFName() == TEXT("BlockBody") || Name == TEXT("BlockBody"))
    {
        Preview = Cast<UStaticMeshComponent>(Component);
        RefreshShape();
    }
    return Component;
}

void AOrientationBlockHologram::RefreshShape()
{
    const auto* Block = mBuildClass ? Cast<AOrientationBlock>(mBuildClass->GetDefaultObject()) : nullptr;
    if (Block && !Preview)
    {
        TInlineComponentArray<UStaticMeshComponent*> Meshes(this);
        for (auto* Mesh : Meshes)
        {
            if (Mesh->GetStaticMesh() == Block->GetShape(0))
            {
                Preview = Mesh;
                break;
            }
        }
    }
    if (Preview && Block)
    {
        Preview->SetStaticMesh(Block->GetShape(Slope));
    }
    SetClearance(PlacementClearance, FMath::Min<int32>(Slope, MaximumSlope));
}

void AOrientationBlockHologram::GetClearanceData(TArray<const FFGClearanceData*>& Out) const
{
    if (PlacementClearance.IsEmpty())
    {
        Super::GetClearanceData(Out);
        return;
    }

    for (const FFGClearanceData& Box : PlacementClearance)
    {
        Out.Add(&Box);
    }
}

void AOrientationBlockHologram::SerializeConstructMessage(FArchive& Archive, FNetConstructionID Id)
{
    Super::SerializeConstructMessage(Archive, Id);
    Archive << Slope;
    if (Archive.IsLoading())
    {
        if (Slope > MaximumSlope)
        {
            Archive.SetError();
            return;
        }
        RefreshShape();
    }
}

void AOrientationBlockHologram::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AOrientationBlockHologram, Slope);
}

void AOrientationBlockHologram::ConfigureActor(AFGBuildable* Buildable) const
{
    Super::ConfigureActor(Buildable);
    if (auto* Block = Cast<AOrientationBlock>(Buildable))
    {
        Block->SetSlope(Slope);
    }
}

void AOrientationBlockHologram::ConfigureComponents(AFGBuildable* Buildable) const
{
    Super::ConfigureComponents(Buildable);
    if (auto* Block = Cast<AOrientationBlock>(Buildable))
    {
        Block->SetSlope(Slope);
    }
}

#undef LOCTEXT_NAMESPACE
