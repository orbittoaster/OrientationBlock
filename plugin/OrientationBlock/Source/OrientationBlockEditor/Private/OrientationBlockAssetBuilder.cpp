#include "OrientationBlockAssetBuilder.h"
#include "OrientationBlockActors.h"
#include "OrientationGeometry.h"

#include "Algo/Reverse.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Buildables/FGBuildable.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/StaticMesh.h"
#include "FGRecipe.h"
#include "ItemAmount.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "MeshDescription.h"
#include "Modules/ModuleManager.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/UnrealType.h"

namespace
{
    constexpr auto BlockContentPath = TEXT("/OrientationBlock/");
    using namespace OrientationGeometry;

    template<typename T>
    T* FindAsset(const TCHAR* Name)
    {
        return LoadObject<T>(nullptr, *(FString(BlockContentPath) + Name), nullptr, LOAD_NoWarn);
    }

    UBlueprint* Blueprint(const TCHAR* Name, UClass* Parent)
    {
        if (auto* Existing = FindAsset<UBlueprint>(Name))
        {
            return Existing;
        }
        auto* Asset = FKismetEditorUtilities::CreateBlueprint(Parent, CreatePackage(*(FString(BlockContentPath) + Name)),
            FName(Name), BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
        FAssetRegistryModule::AssetCreated(Asset);
        return Asset;
    }

    void TriangleFace(FMeshDescription& Mesh, FStaticMeshAttributes& Attr, FPolygonGroupID Group,
        const TArray<FVector>& Positions, const FVector& Normal, const FVector& Tangent,
        TFunctionRef<FVector2D(const FVector&)> Coordinates, int32 Tile)
    {
        TArray<FVertexInstanceID> Instances;
        for (const FVector& Point : Positions)
        {
            const FVertexID Vertex = Mesh.CreateVertex();
            Attr.GetVertexPositions()[Vertex] = FVector3f(Point);
            const FVertexInstanceID Instance = Mesh.CreateVertexInstance(Vertex);
            Attr.GetVertexInstanceNormals()[Instance] = FVector3f(Normal);
            Attr.GetVertexInstanceTangents()[Instance] = FVector3f(Tangent);
            Attr.GetVertexInstanceBinormalSigns()[Instance] = 1.0f;
            Attr.GetVertexInstanceColors()[Instance] = FVector4f(1, 1, 1, 1);
            const FVector2D UV = Coordinates(Point);
            Attr.GetVertexInstanceUVs().Set(Instance, 0,
                FVector2f(Tile % 2, Tile / 2) * 0.5f + FVector2f(UV) * (0.5f - 2.0f / 512.0f) + FVector2f(1.0f / 512.0f));
            Instances.Add(Instance);
        }
        // Unreal static meshes use clockwise winding as viewed from outside.
        if (FVector::DotProduct(FVector::CrossProduct(Positions[1] - Positions[0], Positions[2] - Positions[0]), Normal) > 0)
        {
            Algo::Reverse(Instances);
        }
        Mesh.CreatePolygon(Group, Instances);
    }

    UStaticMesh* BuildShape(int32 Slope, UMaterialInterface* Material)
    {
        const FString Name = FString::Printf(TEXT("SM_Block_%02d"), Slope);
        auto* Mesh = FindAsset<UStaticMesh>(*Name);
        if (!Mesh)
        {
            Mesh = NewObject<UStaticMesh>(CreatePackage(*(FString(BlockContentPath) + Name)), *Name, RF_Public | RF_Standalone);
            FAssetRegistryModule::AssetCreated(Mesh);
        }
        Mesh->GetStaticMaterials() = {FStaticMaterial(Material, TEXT("Block"), TEXT("Block"))};

        FMeshDescription Description;
        FStaticMeshAttributes Attr(Description);
        Attr.Register();
        Attr.GetVertexInstanceUVs().SetNumChannels(1);
        const FPolygonGroupID Group = Description.CreatePolygonGroup();
        Attr.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Block");

        const double Low = LowEdge(Slope);
        const FVector A(-HalfWidth, -HalfWidth, 0), B(HalfWidth, -HalfWidth, 0);
        const FVector C(HalfWidth, HalfWidth, 0), D(-HalfWidth, HalfWidth, 0);
        const FVector E(-HalfWidth, -HalfWidth, Height), F(HalfWidth, -HalfWidth, Low);
        const FVector G(HalfWidth, HalfWidth, Low), H(-HalfWidth, HalfWidth, Height);
        const FTransform Top = TopPlane(Slope);
        const auto Horizontal = [](const FVector& P) { return FVector2D((P.X + HalfWidth) / Height, (P.Y + HalfWidth) / Height); };
        const auto AlongX = [](const FVector& P) { return FVector2D((P.X + HalfWidth) / Height, 1 - P.Z / Height); };
        const auto AlongY = [](const FVector& P) { return FVector2D((P.Y + HalfWidth) / Height, 1 - P.Z / Height); };
        TriangleFace(Description, Attr, Group, {E, F, G, H}, Top.GetUnitAxis(EAxis::Z), Top.GetUnitAxis(EAxis::X), Horizontal, 0);
        TriangleFace(Description, Attr, Group, {A, B, C, D}, -FVector::UpVector, FVector::ForwardVector, Horizontal, 2);
        TriangleFace(Description, Attr, Group, {A, D, H, E}, -FVector::ForwardVector, FVector::RightVector, AlongY, 1);
        if (Slope == MaximumSlope)
        {
            TriangleFace(Description, Attr, Group, {A, B, E}, -FVector::RightVector, FVector::ForwardVector, AlongX, 1);
            TriangleFace(Description, Attr, Group, {D, C, H}, FVector::RightVector, FVector::ForwardVector, AlongX, 1);
        }
        else
        {
            TriangleFace(Description, Attr, Group, {A, B, F, E}, -FVector::RightVector, FVector::ForwardVector, AlongX, 1);
            TriangleFace(Description, Attr, Group, {D, C, G, H}, FVector::RightVector, FVector::ForwardVector, AlongX, 1);
            TriangleFace(Description, Attr, Group, {B, C, G, F}, FVector::ForwardVector, FVector::RightVector, AlongY, 1);
        }

        Mesh->SetNumSourceModels(1);
        auto& Settings = Mesh->GetSourceModel(0).BuildSettings;
        Settings.bRecomputeNormals = false;
        Settings.bRecomputeTangents = false;
        Settings.bGenerateLightmapUVs = false;
        Mesh->CreateMeshDescription(0, MoveTemp(Description));
        Mesh->CommitMeshDescription(0);
        Mesh->CreateBodySetup();
        auto* Body = Mesh->GetBodySetup();
        Body->AggGeom.EmptyElements();
        FKConvexElem& Hull = Body->AggGeom.ConvexElems.AddDefaulted_GetRef();
        Hull.VertexData = {A, B, C, D, E, H};
        if (Slope < MaximumSlope)
        {
            Hull.VertexData.Append({F, G});
        }
        Hull.UpdateElemBox();
        Body->CollisionTraceFlag = CTF_UseSimpleAndComplex;
        Body->InvalidatePhysicsData();
        Mesh->Build(true);
        Mesh->MarkPackageDirty();
        return Mesh;
    }

    bool SetObject(UObject* Object, const TCHAR* Name, UObject* Value)
    {
        auto* Property = FindFProperty<FObjectPropertyBase>(Object->GetClass(), Name);
        if (!Property || !Value)
        {
            return false;
        }
        Property->SetObjectPropertyValue_InContainer(Object, Value);
        return true;
    }

    bool SetText(UObject* Object, const TCHAR* Name, const FText& Value)
    {
        auto* Property = FindFProperty<FTextProperty>(Object->GetClass(), Name);
        if (!Property)
        {
            return false;
        }
        Property->SetPropertyValue_InContainer(Object, Value);
        return true;
    }

    UClass* GameClass(const TCHAR* Name)
    {
        return LoadObject<UClass>(nullptr, Name);
    }
}

bool UOrientationBlockAssetBuilder::BuildAssets()
{
    auto* Material = FindAsset<UMaterialInterface>(TEXT("M_Block"));
    auto* Icon = FindAsset<UObject>(TEXT("T_BlockIcon"));
    if (!Material || !Icon)
    {
        return false;
    }

    auto* Build = Blueprint(TEXT("Build_OrientationBlock"), AOrientationBlock::StaticClass());
    auto* Descriptor = Blueprint(TEXT("Desc_OrientationBlock"), GameClass(TEXT("/Script/FactoryGame.FGBuildingDescriptor")));
    auto* Recipe = Blueprint(TEXT("Recipe_OrientationBlock"), UFGRecipe::StaticClass());
    for (auto* Asset : {Build, Descriptor, Recipe})
    {
        FKismetEditorUtilities::CompileBlueprint(Asset);
        if (Asset->Status == BS_Error)
        {
            return false;
        }
    }

    auto* Block = Build->GeneratedClass->GetDefaultObject<AOrientationBlock>();
    Block->Shapes.Reset();
    for (int32 Slope = 0; Slope <= MaximumSlope; ++Slope)
    {
        Block->Shapes.Add(BuildShape(Slope, Material));
    }
    Block->Body->SetStaticMesh(Block->GetShape(0));

    auto* Desc = Descriptor->GeneratedClass->GetDefaultObject();
    auto* RecipeDefaults = Recipe->GeneratedClass->GetDefaultObject();
    const FText Name = NSLOCTEXT("OrientationBlock", "Name", "Orientation Block");
    const FText Description = NSLOCTEXT("OrientationBlock", "Description",
        "Start a build on a custom plane. Hold Left Shift + J and scroll to rotate the base. Hold Left Shift + K and scroll to tilt the top. Lock the hologram and hold Left Shift while nudging to move in 1 mm steps. Change rotation and slope controls in Mod Configuration.");
    auto* Category = GameClass(TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/BC_Organization.BC_Organization_C"));
    auto* Utility = GameClass(TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/Sub_Organisation/SC_Utility.SC_Utility_C"));
    if (!SetObject(Block, TEXT("mHologramClass"), AOrientationBlockHologram::StaticClass())
        || !SetText(Block, TEXT("mDisplayName"), Name) || !SetText(Desc, TEXT("mDisplayName"), Name)
        || !SetText(Desc, TEXT("mDescription"), Description) || !SetObject(Desc, TEXT("mCategory"), Category)
        || !SetObject(Desc, TEXT("mSmallIcon"), Icon) || !SetObject(Desc, TEXT("mPersistentBigIcon"), Icon)
        || !SetObject(Desc, TEXT("mBuildableClass"), Build->GeneratedClass))
    {
        return false;
    }

    auto* Subcategories = FindFProperty<FArrayProperty>(Desc->GetClass(), TEXT("mSubCategories"));
    auto* Subcategory = Subcategories ? CastField<FObjectPropertyBase>(Subcategories->Inner) : nullptr;
    auto* ProducedIn = FindFProperty<FArrayProperty>(RecipeDefaults->GetClass(), TEXT("mProducedIn"));
    auto* ProducerClass = ProducedIn ? CastField<FObjectPropertyBase>(ProducedIn->Inner) : nullptr;
    auto* PoleRecipe = GameClass(TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_PowerPoleMk1.Recipe_PowerPoleMk1_C"));
    auto* Plate = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Parts/IronPlate/Desc_IronPlate.Desc_IronPlate_C"));
    auto* Rod = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Parts/IronRod/Desc_IronRod.Desc_IronRod_C"));
    auto* Ingredients = FindFProperty<FArrayProperty>(RecipeDefaults->GetClass(), TEXT("mIngredients"));
    auto* Product = FindFProperty<FArrayProperty>(RecipeDefaults->GetClass(), TEXT("mProduct"));
    if (!Subcategory || !Utility || !ProducerClass || !PoleRecipe || !Plate || !Rod || !Ingredients || !Product)
    {
        return false;
    }

    FScriptArrayHelper SubcategoryValues(Subcategories, Subcategories->ContainerPtrToValuePtr<void>(Desc));
    SubcategoryValues.EmptyValues();
    Subcategory->SetObjectPropertyValue(SubcategoryValues.GetRawPtr(SubcategoryValues.AddValue()), Utility);
    ProducedIn->CopyCompleteValue(ProducedIn->ContainerPtrToValuePtr<void>(RecipeDefaults),
        ProducedIn->ContainerPtrToValuePtr<void>(PoleRecipe->GetDefaultObject()));
    *Ingredients->ContainerPtrToValuePtr<TArray<FItemAmount>>(RecipeDefaults) = {FItemAmount(Plate, 2), FItemAmount(Rod, 1)};
    *Product->ContainerPtrToValuePtr<TArray<FItemAmount>>(RecipeDefaults) = {FItemAmount(Descriptor->GeneratedClass.Get(), 1)};
    for (auto* Asset : {Build, Descriptor, Recipe})
    {
        Asset->MarkPackageDirty();
    }
    return true;
}

IMPLEMENT_MODULE(FDefaultModuleImpl, OrientationBlockEditor)
