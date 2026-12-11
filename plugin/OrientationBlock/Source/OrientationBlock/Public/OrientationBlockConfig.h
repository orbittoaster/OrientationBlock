#pragma once

#include "CoreMinimal.h"
#include "Configuration/ModConfiguration.h"
#include "Module/GameInstanceModule.h"
#include "Module/GameWorldModule.h"
#include "OrientationBlockConfig.generated.h"

class UFGRecipe;

UCLASS()
class ORIENTATIONBLOCK_API UOrientationBlockConfig : public UModConfiguration
{
    GENERATED_BODY()

public:
    UOrientationBlockConfig();
    static FConfigId Id();
    static bool CenterBuildables(const UWorld* World);
};

UCLASS()
class ORIENTATIONBLOCK_API UOrientationBlockInstance : public UGameInstanceModule
{
    GENERATED_BODY()

public:
    UOrientationBlockInstance();
};

UCLASS()
class ORIENTATIONBLOCK_API UOrientationBlockWorld : public UGameWorldModule
{
    GENERATED_BODY()

public:
    UOrientationBlockWorld();
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;

private:
    UPROPERTY()
    TSubclassOf<UFGRecipe> BlockRecipe;
};
