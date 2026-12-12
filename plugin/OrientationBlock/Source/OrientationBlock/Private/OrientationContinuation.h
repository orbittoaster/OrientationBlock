#pragma once
#include "Buildables/FGBuildableFoundation.h"
#include "Buildables/FGBuildableWall.h"
#include "OrientationGeometry.h"
#include "OrientationPlacementMath.h"
// Geometric continuation adapters retained from OrientationBlock 0.1.12.
// Called only for supported structural pairs; all computations use the support's full basis.
namespace OrientationContinuation
{
    inline FVector NearestEdge(const FVector& LocalAim, const FVector2D& Half)
    {
        // Transform roundoff at a face centre/corner must not change the chosen edge.
        constexpr double Tolerance=1.e-6;
        const double X=FMath::Abs(LocalAim.X)<Tolerance?0:LocalAim.X;
        const double Y=FMath::Abs(LocalAim.Y)<Tolerance?0:LocalAim.Y;
        return FMath::Abs(X)*Half.Y+Tolerance>=FMath::Abs(Y)*Half.X
            ? FVector(X>=0?1:-1,0,0) : FVector(0,Y>=0?1:-1,0);
    }

    inline double ExtentAlong(const FVector& Half, const FVector& Axis)
    {
        return FVector::DotProduct(Half, Axis.GetAbs());
    }

    inline bool FoundationEdgeDisabled(const AFGBuildableFoundation& Foundation, const FVector& Axis)
    {
        const auto& Disabled = Foundation.mDisableSnapOn;
        return (Axis.X > 0 && Disabled.Front) || (Axis.X < 0 && Disabled.Back)
            || (Axis.Y > 0 && Disabled.Right) || (Axis.Y < 0 && Disabled.Left)
            || (Axis.Z > 0 && Disabled.Top) || (Axis.Z < 0 && Disabled.Bottom);
    }

    inline bool ExtendFoundation(const AFGBuildableFoundation& Existing, const AFGBuildableFoundation& Next,
        const FTransform& Basis, const FHitResult& Hit, float Heading, const FVector& Scale, FTransform& Out)
    {
        if (FMath::Abs(Next.mElevation) > 0.01 || Existing.mWidth <= 0 || Existing.mDepth <= 0
            || Next.mWidth <= 0 || Next.mDepth <= 0)
        {
            return false;
        }
        const FVector SupportHalf = FVector(Existing.mWidth, Existing.mDepth, Existing.mHeight) * 0.5;
        const FVector NextHalf = FVector(Next.mWidth, Next.mDepth, Next.mHeight) * Scale.GetAbs() * 0.5;
        const FVector Aim = Basis.InverseTransformPosition(Hit.ImpactPoint);
        const FVector HitNormal = Basis.InverseTransformVectorNoScale(Hit.ImpactNormal);
        const FVector2D HalfXY(SupportHalf.X, SupportHalf.Y);
        FVector Edge = NearestEdge(FVector(HitNormal.X, HitNormal.Y, 0), FVector2D(1, 1));
        if (FMath::Abs(HitNormal.Z) > 0.7)
        {
            constexpr double EdgeZone = 0.60;
            Edge = HitNormal.Z < 0 || (FMath::Abs(Aim.X) < EdgeZone * HalfXY.X
                && FMath::Abs(Aim.Y) < EdgeZone * HalfXY.Y)
                ? FVector(0, 0, FMath::Sign(HitNormal.Z)) : NearestEdge(Aim, HalfXY);
        }
        const FQuat Spin = OrientationGeometry::HeadingRotation(FMath::RoundToInt(Heading / 90.0f) * 90);
        const FVector NextEdge = Spin.UnrotateVector(Edge);
        const auto Cardinal = [](const FVector& V)
        {
            return FVector(FMath::RoundToInt(V.X), FMath::RoundToInt(V.Y), FMath::RoundToInt(V.Z));
        };
        if (FoundationEdgeDisabled(Existing, Edge) || FoundationEdgeDisabled(Next, Cardinal(-NextEdge)))
        {
            return false;
        }
        FVector Local = Edge * (ExtentAlong(SupportHalf, Edge) + ExtentAlong(NextHalf, NextEdge));
        if (Edge.Z == 0)
        {
            Local.Z = SupportHalf.Z - NextHalf.Z;
        }
        Out = FTransform(Basis.GetRotation() * Spin, Basis.TransformPosition(Local), Scale);
        return true;
    }

    // A native neighbour can be returned in world-up space. Correct its position
    // and rotation together; never accept a position match with an inverted up axis.
    inline bool CorrectNativeFoundation(const AFGBuildableFoundation& Existing, const AFGBuildableFoundation& Next,
        const FTransform& Basis, const FTransform& Native, const FHitResult& Hit, const FVector& Scale, FTransform& Out)
    {
        if (FMath::Abs(Existing.mElevation) > 0.01 || FMath::Abs(Next.mElevation) > 0.01)
        {
            return false;
        }
        const FVector NativeUp = Native.GetUnitAxis(EAxis::Z);
        const bool AlreadyAligned = NativeUp.Equals(Basis.GetUnitAxis(EAxis::Z), 0.001);
        if (!AlreadyAligned && !NativeUp.Equals(FVector::UpVector, 0.001))
        {
            return false;
        }
        const FTransform SourceFrame = AlreadyAligned ? Basis
            : FTransform(FRotator(0, Basis.Rotator().Yaw, 0), Basis.GetLocation());
        const FQuat Relative = (SourceFrame.GetRotation().Inverse() * Native.GetRotation()).GetNormalized();
        const FVector Half = FVector(Next.mWidth, Next.mDepth, Next.mHeight) * Scale.GetAbs() * 0.5;
        const FVector NextHalf = Relative.GetAxisX().GetAbs() * Half.X
            + Relative.GetAxisY().GetAbs() * Half.Y + Relative.GetAxisZ().GetAbs() * Half.Z;
        const FVector ExistingHalf = FVector(Existing.mWidth, Existing.mDepth, Existing.mHeight) * 0.5;
        FVector Local;
        if (!OrientationPlacementMath::NativeNeighbour(SourceFrame, Native.GetLocation(), ExistingHalf, NextHalf, Local))
        {
            return false;
        }
        // A world-up native solver may choose the wrong neighbour on a tilted support.
        // Decode its rotation, but choose the anchor from the actual support-local hit.
        if (!ExtendFoundation(Existing, Next, Basis, Hit, Relative.Rotator().Yaw, Scale, Out))
        {
            return false;
        }
        Out.SetRotation((Basis.GetRotation() * Relative).GetNormalized());
        return true;
    }

    inline bool ExtendWall(const AFGBuildableWall& Existing, const AFGBuildableWall& Next,
        const FTransform& Basis, const FHitResult& Hit, float Heading, const FVector& Scale, FTransform& Out)
    {
        if (FMath::Abs(Existing.mAngularDepth) > 0.01 || FMath::Abs(Next.mAngularDepth) > 0.01
            || Existing.mWidth <= 0 || Existing.mHeight <= 0 || Next.mWidth <= 0 || Next.mHeight <= 0)
        {
            return false;
        }
        const FVector Aim = Basis.InverseTransformPosition(Hit.ImpactPoint);
        const FVector Normal = Basis.InverseTransformVectorNoScale(Hit.ImpactNormal);
        const auto Stable=[](double Value) { return FMath::Abs(Value)<1.e-6 ? 0.0 : Value; };
        const double Vertical = Stable(Aim.Z / Existing.mHeight * 2.0 - 1.0);
        const double Side = Stable(Aim.Y / (Existing.mWidth * 0.5));
        FVector Local = FVector::ZeroVector;
        if (FMath::Abs(Normal.Z) > 0.7 || (FMath::Abs(Normal.Y) <= 0.7 && FMath::Abs(Vertical) > FMath::Abs(Side) + 1.e-6))
        {
            const double Up = FMath::Abs(Normal.Z) > 0.7 ? Normal.Z : Vertical;
            Local.Z = Up > 0 ? Existing.mHeight : -Next.mHeight * FMath::Abs(Scale.Z);
        }
        else
        {
            Local.Y = (Side >= 0 ? 1 : -1) * (Existing.mWidth + Next.mWidth * FMath::Abs(Scale.Y)) * 0.5;
        }
        const FQuat Facing = OrientationGeometry::HeadingRotation(FMath::RoundToInt(Heading / 180.0f) * 180);
        Out = FTransform((Basis.GetRotation() * Facing).GetNormalized(), Basis.TransformPosition(Local), Scale);
        return true;
    }

    inline bool SnapWallToFoundation(const AFGBuildableFoundation& Foundation, const AFGBuildableWall& Wall,
        const FTransform& Basis, const FHitResult& Hit, float Heading, const FVector& Scale, FTransform& Out)
    {
        const FVector Half = FVector(Foundation.mWidth, Foundation.mDepth, Foundation.mHeight) * 0.5;
        const double WallWidth = Wall.mWidth * FMath::Abs(Scale.Y);
        if (Half.X <= 0 || Half.Y <= 0 || WallWidth <= 0)
        {
            return false;
        }

        const FVector Aim = Basis.InverseTransformPosition(Hit.ImpactPoint);
        const FVector Normal = Basis.InverseTransformVectorNoScale(Hit.ImpactNormal);
        const FVector Edge = FMath::Abs(Normal.Z) > 0.7
            ? NearestEdge(Aim, FVector2D(Half.X, Half.Y))
            : NearestEdge(Normal, FVector2D(1, 1));
        const FVector Along = FVector::CrossProduct(FVector::UpVector, Edge);
        const double HalfLength = ExtentAlong(Half, Along);
        const double WallHalfWidth = WallWidth * 0.5;
        double CenterAlong = 0;
        if (WallHalfWidth < HalfLength)
        {
            const double FirstCenter = -HalfLength + WallHalfWidth;
            const double AimAlong = FVector::DotProduct(Aim, Along);
            CenterAlong = FMath::Clamp(FirstCenter + FMath::GridSnap(AimAlong - FirstCenter, WallWidth),
                FirstCenter, HalfLength - WallHalfWidth);
        }

        FVector Local = Edge * ExtentAlong(Half, Edge) + Along * CenterAlong;
        Local.Z = Normal.Z < -0.7 ? -Half.Z - Wall.mHeight * FMath::Abs(Scale.Z) : Half.Z;
        const int32 HalfTurns = FMath::RoundToInt(Heading / 180.0f);
        const FVector Facing = HalfTurns % 2 == 0 ? Edge : -Edge;
        const FQuat Rotation = Basis.GetRotation() * FRotationMatrix::MakeFromZX(FVector::UpVector, Facing).ToQuat();
        Out = FTransform(Rotation, Basis.TransformPosition(Local), Scale);
        return true;
    }

}
