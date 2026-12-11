#pragma once
#include "CoreMinimal.h"

namespace OrientationPlacementMath
{
    // Original frame anchor: choose a neighbour quadrant and the aimed top/bottom corner.
    inline FVector FoundationAnchor(FVector Half, FVector Aim)
    {
        double X = Aim.X >= 0 ? 1 : -1, Y = Aim.Y >= 0 ? 1 : -1;
        if (X > 0 && Y > 0) { if (Aim.X > Aim.Y) Y = -1; else X = -1; }
        return FVector(-X * Half.X, -Y * Half.Y, Aim.Z > 0 ? -Half.Z : Half.Z);
    }
    inline FVector FaceCornerAnchor(const FTransform& Plane, const FQuat& Spin, const FVector& Point, const FVector& Half)
    {
        const FVector Local=(Plane.GetRotation()*Spin).UnrotateVector(Point-Plane.GetLocation());
        return FVector(Local.X>=-UE_SMALL_NUMBER?-Half.X:Half.X,
            Local.Y>=-UE_SMALL_NUMBER?-Half.Y:Half.Y,-Half.Z);
    }
    inline FTransform Attach(const FTransform& Plane, const FQuat& LocalRotation,
        const FVector& LocalAnchor, const FVector& Point, const FVector& Scale)
    {
        const FQuat Q = (Plane.GetRotation() * LocalRotation).GetNormalized();
        return FTransform(Q, Point - Q.RotateVector(LocalAnchor * Scale), Scale);
    }
    inline FVector PivotOffset(const FVector& Offset, const FQuat& Before, const FQuat& After, const FVector& Pivot)
    {
        return Offset + Before.RotateVector(Pivot) - After.RotateVector(Pivot);
    }
    inline FVector NudgeDirection(const FQuat& Plane, const FVector& Input, const FVector& View)
    {
        const FVector X=Plane.GetAxisX(), Y=Plane.GetAxisY(), Z=Plane.GetAxisZ();
        const FVector ViewRight=FVector::CrossProduct(FVector::UpVector,View).GetSafeNormal();
        const double DX=FVector::DotProduct(ViewRight,X), DY=FVector::DotProduct(ViewRight,Y);
        FVector Right;
        if (FMath::Max(FMath::Abs(DX),FMath::Abs(DY)) > UE_KINDA_SMALL_NUMBER)
            Right=FMath::Abs(DX)>FMath::Abs(DY) ? X*FMath::Sign(DX) : Y*FMath::Sign(DY);
        else {
            const double FX=FVector::DotProduct(View,X), FY=FVector::DotProduct(View,Y);
            const FVector Forward=FMath::Abs(FY)>FMath::Abs(FX) ? Y*(FY>=0?1:-1) : X*(FX>=0?1:-1);
            Right=FVector::CrossProduct(Z,Forward);
        }
        return (FVector::CrossProduct(Right,Z)*Input.X+Right*Input.Y+Z*Input.Z).GetClampedToMaxSize(1);
    }
    // Recognize the native chosen neighbour, including the native yaw/world-Z displacement bug.
    // Full-basis matches take precedence. Ambiguous choices are never silently reinterpreted.
    inline bool NativeNeighbour(const FTransform& Basis, const FVector& Position,
        const FVector& ExistingHalf, const FVector& NextHalf, FVector& Local)
    {
        const FVector Delta=Position-Basis.GetLocation();
        const FQuat Yaw=FRotator(0,Basis.Rotator().Yaw,0).Quaternion();
        for (int32 Pass=0;Pass<2;++Pass) {
            int32 Matches=0;
            for (const FVector Axis : {FVector(1,0,0),FVector(-1,0,0),FVector(0,1,0),FVector(0,-1,0),FVector(0,0,1),FVector(0,0,-1)}) {
                FVector Step=Axis*(ExistingHalf+NextHalf);
                if (Axis.Z==0) Step.Z=ExistingHalf.Z-NextHalf.Z;
                const FVector Expected=Pass==0 ? Basis.TransformVectorNoScale(Step) : Yaw.RotateVector(Step);
                if (Delta.Equals(Expected,.5)) { Local=Step; ++Matches; }
            }
            if (Matches) return Matches==1;
        }
        return false;
    }
}
