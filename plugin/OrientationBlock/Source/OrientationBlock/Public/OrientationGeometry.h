#pragma once

#include "CoreMinimal.h"

namespace OrientationGeometry
{
    constexpr int32 MaximumSlope = 45;
    constexpr double HalfWidth = 50.0;
    constexpr double Height = 100.0;

    inline int32 Rotate(int32 Angle, int32 Delta, int32 Step)
    {
        const int64 Turn = (Angle + int64(Delta) * FMath::Clamp(Step, 1, 359)) % 360;
        return int32((Turn + 360) % 360);
    }

    inline int32 Tilt(int32 Angle, int32 Delta, int32 Step)
    {
        return int32(FMath::Clamp<int64>(Angle + int64(Delta) * FMath::Clamp(Step, 1, MaximumSlope), 0, MaximumSlope));
    }

    inline FQuat HeadingRotation(int32 Angle)
    {
        return FQuat(FVector::UpVector, FMath::DegreesToRadians(double(Angle)));
    }

    inline FVector BaseCornerToward(const FVector& Direction)
    {
        return FVector(Direction.X > 0 ? HalfWidth : -HalfWidth,
            Direction.Y > 0 ? HalfWidth : -HalfWidth, 0);
    }

    inline double LowEdge(int32 Slope)
    {
        return Slope >= MaximumSlope ? 0.0 : Height * (1.0 - FMath::Tan(FMath::DegreesToRadians(double(Slope))));
    }

    inline FTransform TopPlane(int32 Slope)
    {
        return FTransform(FQuat(FVector::RightVector, FMath::DegreesToRadians(double(Slope))),
            FVector(0, 0, (Height + LowEdge(Slope)) * 0.5));
    }

    inline FQuat SurfaceBasis(const FVector& Normal, const FQuat& Reference)
    {
        const FVector X = FVector::VectorPlaneProject(Reference.GetForwardVector(), Normal);
        return (X.SizeSquared() > 0.25
            ? FRotationMatrix::MakeFromZX(Normal, X)
            : FRotationMatrix::MakeFromZY(Normal, Reference.GetRightVector())).ToQuat();
    }
}
