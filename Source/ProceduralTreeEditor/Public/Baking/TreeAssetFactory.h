#pragma once

#include "CoreMinimal.h"
#include "Core/TreeCoreParams.h"

class UMaterial;
class UMaterialParameterCollection;
class UTexture2D;
class UTreeSpeciesDataAsset;

struct PROCEDURALTREEEDITOR_API FTreeBarkTextureAssetSet
{
	TObjectPtr<UTexture2D> Albedo = nullptr;
	TObjectPtr<UTexture2D> Normal = nullptr;
	TObjectPtr<UTexture2D> ORM = nullptr;
};

struct PROCEDURALTREEEDITOR_API FTreeFoliageTextureAssetSet
{
	TObjectPtr<UTexture2D> BaseColorAlpha = nullptr;
	TObjectPtr<UTexture2D> NormalSSS = nullptr;
	TObjectPtr<UTexture2D> RoughAO = nullptr;
};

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
 * Programmatic Editor Asset Factory that synthesizes & manages all production plugin assets:
 *  - MPC_ClimateSeason (13 scalars + 1 vector matching UClimateSeasonSubsystem)
 *  - 4 seamless 1024x1024 PBR Bark Texture Sets (Albedo + DirectX Normal + ORM)
 *  - 8 botanical 1024x1024 PBR Leaf-Sprig / Needle / Blossom Atlases (BC+A + Veined Normal+SSS + RoughAO+StemMask)
 *  - PBR Master Materials (M_TreeBark_Master, M_TreeFoliage_Master, M_TreeBlossomFruit_Master, M_TreeImpostor_Master)
 *  - 9 Real-World Preset UTreeSpeciesDataAsset recipes pre-wired to matching PBR textures
 */
namespace PFT
{
	struct FPBRBarkTextureSet;
	struct FPBRFoliageSprigSet;
}

class PROCEDURALTREEEDITOR_API FTreeAssetFactory
{
public:
	static FTreeCoreAssetBundle InitializeOrRebuildCoreAssets(const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"));

	/** Load plugin-bundled photographic 1024x1024 Bark PNG set (returns false if any PNG is missing) */
	static bool LoadBundledBarkTextureSet(PFT::EBarkTextureStyle Style, PFT::FPBRBarkTextureSet& OutSet);

	/** Load plugin-bundled photographic/high-detail 1024x1024 Foliage Sprig PNG set (returns false if any PNG is missing) */
	static bool LoadBundledFoliageTextureSet(PFT::EFoliageSprigStyle Style, PFT::FPBRFoliageSprigSet& OutSet);

	/** Load plugin-bundled photographic single-leaf / single-blossom PNG set (e.g. "OakLeaf", "SakuraBlossom", "CherryLeaf") */
	static bool LoadBundledSingleLeafTextureSet(const FString& NameTag, PFT::FPBRFoliageSprigSet& OutSet);

	/** Return shader IsPreTintedCard / PhotoColorMode code for a sprig style (2=Green Photo, 3=Crimson Maple Photo, 4=Sakura Blossom Photo) */
	static float GetSprigPhotoColorMode(PFT::EFoliageSprigStyle Style);

	/** Return the T_Single_<Tag>_* texture tag for Nanite3DMicroCluster mode (or nullptr to fall back to T_Sprig_*) */
	static const TCHAR* GetSingleLeafTextureTag(PFT::EFoliageSprigStyle Style);

	/** Species-accurate young L2/L3 twig bark transition (e.g., chalk-white Birch -> glossy dark mahogany twigs!) */
	static void GetYoungTwigBarkParams(
		PFT::EBarkTextureStyle Style,
		FLinearColor& OutColor,
		float& OutRoughness,
		float& OutStrength);

	static FTreeBarkTextureAssetSet GetOrSynthesizeBarkTextureSet(
		PFT::EBarkTextureStyle Style,
		const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"),
		int32 Resolution = 1024,
		bool bForceRegenerate = false);

	static FTreeFoliageTextureAssetSet GetOrSynthesizeFoliageTextureSet(
		PFT::EFoliageSprigStyle Style,
		const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"),
		int32 Resolution = 1024,
		bool bForceRegenerate = false);

	static FTreeFoliageTextureAssetSet GetOrLoadSingleLeafTextureSet(
		const FString& NameTag,
		const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"),
		bool bForceRegenerate = false);

	static UMaterialParameterCollection* CreateOrUpdateClimateMPC(const FString& PackagePath);
	static UMaterial* CreateOrUpdateBarkMasterMaterial(
		const FString& PackagePath,
		UMaterialParameterCollection* MPC,
		const FTreeBarkTextureAssetSet& DefaultBarkTextures);
	static UMaterial* CreateOrUpdateFoliageMasterMaterial(
		const FString& PackagePath,
		UMaterialParameterCollection* MPC,
		const FTreeFoliageTextureAssetSet& DefaultFoliageTextures,
		bool bIsBlossomVariant);
	static UMaterial* CreateOrUpdateImpostorMasterMaterial(
		const FString& PackagePath,
		UMaterialParameterCollection* MPC,
		const FTreeFoliageTextureAssetSet& DefaultPlaceholderTextures = FTreeFoliageTextureAssetSet());
};
