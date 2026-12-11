#include "OrientationBlockConfig.h"

#include "Configuration/ConfigManager.h"
#include "Configuration/Properties/ConfigPropertyBool.h"
#include "Engine/GameInstance.h"
#include "Configuration/Properties/ConfigPropertyInteger.h"
#include "Configuration/Properties/ConfigPropertyString.h"
#include "FGRecipe.h"
#include "FGRecipeManager.h"
#include "Registry/ModContentRegistry.h"

FConfigId UOrientationBlockConfig::Id()
{
    FConfigId Id;
    Id.ModReference = TEXT("OrientationBlock");
    return Id;
}

bool UOrientationBlockConfig::CenterBuildables(const UWorld* World)
{
    const auto* Instance = World ? World->GetGameInstance() : nullptr;
    const auto* Manager = Instance ? Instance->GetSubsystem<UConfigManager>() : nullptr;
    const auto* Root = Manager ? Manager->GetConfigurationRootSection(Id()) : nullptr;
    const auto* Setting = Root
        ? Cast<UConfigPropertyBool>(Root->SectionProperties.FindRef(TEXT("CenterBuildables")).Get()) : nullptr;
    return Setting && Setting->Value;
}

UOrientationBlockConfig::UOrientationBlockConfig()
{
    ConfigId = Id();
    DisplayName = NSLOCTEXT("OrientationBlock", "SettingsTitle", "Orientation Block");
    RootSection = CreateDefaultSubobject<UConfigPropertySection>(TEXT("Settings"));

    auto* Center = CreateDefaultSubobject<UConfigPropertyBool>(TEXT("CenterBuildables"));
    Center->DisplayName = NSLOCTEXT("OrientationBlock", "CenterBuildables", "Center buildables on block");
    Center->Tooltip = NSLOCTEXT("OrientationBlock", "CenterBuildablesHelp",
        "When off, pieces snap near the edge of the block face that you aim at.");
    Center->DefaultValue = false;
    Center->Value = false;
    RootSection->SectionProperties.Add(TEXT("CenterBuildables"), Center);

    const auto AddStep = [this](const TCHAR* Name, const FText& Label, const FText& Tooltip)
    {
        auto* Step = CreateDefaultSubobject<UConfigPropertyInteger>(FName(Name));
        Step->DisplayName = Label;
        Step->Tooltip = Tooltip;
        Step->DefaultValue = 1;
        Step->Value = 1;
        RootSection->SectionProperties.Add(Name, Step);
    };
    const auto AddKey = [this](const TCHAR* Name, const FText& Label, const TCHAR* DefaultKey)
    {
        auto* Key = CreateDefaultSubobject<UConfigPropertyString>(FName(Name));
        Key->DisplayName = Label;
        Key->Tooltip = NSLOCTEXT("OrientationBlock", "KeyHelp", "Hold Left Shift and this key while scrolling. Enter a key name such as J or K.");
        Key->DefaultValue = DefaultKey;
        Key->Value = DefaultKey;
        RootSection->SectionProperties.Add(Name, Key);
    };

    AddKey(TEXT("RotationKey"), NSLOCTEXT("OrientationBlock", "RotationKey", "Rotate around center key"), TEXT("J"));
    AddKey(TEXT("CornerRotationKey"), NSLOCTEXT("OrientationBlock", "CornerRotationKey", "Rotate around corner key"), TEXT("L"));
    auto* PivotKey = CreateDefaultSubobject<UConfigPropertyString>(TEXT("PivotCornerKey"));
    PivotKey->DisplayName = NSLOCTEXT("OrientationBlock", "PivotCornerKey", "Choose pivot corner key");
    PivotKey->Tooltip = NSLOCTEXT("OrientationBlock", "PivotCornerKeyHelp", "Hold Left Shift and tap this key to cycle through the four corners.");
    PivotKey->DefaultValue = TEXT("I");
    PivotKey->Value = PivotKey->DefaultValue;
    RootSection->SectionProperties.Add(TEXT("PivotCornerKey"), PivotKey);
    AddKey(TEXT("SlopeKey"), NSLOCTEXT("OrientationBlock", "SlopeKey", "Adjust slope key"), TEXT("K"));
    AddStep(TEXT("RotationStep"), NSLOCTEXT("OrientationBlock", "RotationStep", "Rotation step (degrees)"),
        NSLOCTEXT("OrientationBlock", "RotationStepHelp", "Degrees per scroll notch, from 1 to 359."));
    AddStep(TEXT("SlopeStep"), NSLOCTEXT("OrientationBlock", "SlopeStep", "Slope step (degrees)"),
        NSLOCTEXT("OrientationBlock", "SlopeStepHelp", "Degrees per scroll notch, from 1 to 45."));
}

UOrientationBlockInstance::UOrientationBlockInstance()
{
    bRootModule = true;
    ModConfigurations.Add(UOrientationBlockConfig::StaticClass());
}

UOrientationBlockWorld::UOrientationBlockWorld()
{
    bRootModule = true;
}

void UOrientationBlockWorld::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    Super::DispatchLifecycleEvent(Phase);
    if (Phase == ELifecyclePhase::INITIALIZATION)
    {
        BlockRecipe = LoadClass<UFGRecipe>(nullptr,
            TEXT("/OrientationBlock/Recipe_OrientationBlock.Recipe_OrientationBlock_C"));
        if (auto* Registry = UModContentRegistry::Get(GetWorld()); Registry && BlockRecipe)
        {
            Registry->RegisterRecipe(TEXT("OrientationBlock"), BlockRecipe);
        }
    }
    if (Phase == ELifecyclePhase::POST_INITIALIZATION && BlockRecipe)
    {
        if (auto* Manager = AFGRecipeManager::Get(GetWorld()); Manager && !Manager->IsRecipeAvailable(BlockRecipe))
        {
            Manager->AddAvailableRecipe(BlockRecipe);
        }
    }
}
