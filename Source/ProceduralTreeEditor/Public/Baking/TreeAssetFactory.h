#pragma once

#include "CoreMinimal.h"

class UMaterial;
class UMaterialParameterCollection;
class UTreeSpeciesDataAsset;

struct PROCEDURALTREEEDITOR_API FTreeCoreAssetBundle
{
	TObjectPtr<UMaterialParameterCollection> ClimateMPC = nullptr;
	TObjectPtr<UMaterial> BarkMasterMaterial = nullptr;
	TObjectPtr<UMaterial> FoliageMasterMaterial = nullptr;
	TObjectPtr<UMaterial> BlossomFruitMasterMaterial = nullptr;
	TObjectPtr<UMaterial> ImpostorMasterMaterial = nullptr;
	TArray<TObjectPtr<UTreeSpeciesDataAsset>> PresetSpeciesAssets;
};

/**
 * Programmatic Editor Asset Factory that creates all production-ready plugin assets:
 *  - MPC_ClimateSeason (13 scalars + 1 vector matching UClimateSeasonSubsystem)
 *  - M_TreeBark_Master, M_TreeFoliage_Master, M_TreeBlossomFruit_Master, M_TreeImpostor_Master
 *    (wired to /Plugin/ProceduralFoliageTree/Private .ush shaders with DitheredLODTransition = true)
 *  - 4 Preset UTreeSpeciesDataAsset recipes (BroadleafOak, AncientPine, AncientBanyan, DeadwoodSapling)
 */
class PROCEDURALTREEEDITOR_API FTreeAssetFactory
{
public:
	static FTreeCoreAssetBundle InitializeOrRebuildCoreAssets(const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"));

	static UMaterialParameterCollection* CreateOrUpdateClimateMPC(const FString& PackagePath);
	static UMaterial* CreateOrUpdateBarkMasterMaterial(const FString& PackagePath, UMaterialParameterCollection* MPC);
	static UMaterial* CreateOrUpdateFoliageMasterMaterial(const FString& PackagePath, UMaterialParameterCollection* MPC, bool bIsBlossomVariant);
	static UMaterial* CreateOrUpdateImpostorMasterMaterial(const FString& PackagePath, UMaterialParameterCollection* MPC);
};
