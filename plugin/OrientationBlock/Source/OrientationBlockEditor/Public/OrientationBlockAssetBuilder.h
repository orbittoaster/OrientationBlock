#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "OrientationBlockAssetBuilder.generated.h"

UCLASS()
class UOrientationBlockAssetBuilder : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable)
    static bool BuildAssets();

    UFUNCTION(BlueprintCallable)
    static bool VerifyGeometry();

    UFUNCTION(BlueprintCallable)
    static int32 InspectBuildable(const FString& ClassPath);
};
