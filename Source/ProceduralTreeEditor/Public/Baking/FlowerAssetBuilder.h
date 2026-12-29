#pragma once

#include "Core/FlowerCoreParams.h"
#include "CoreMinimal.h"

class UMaterial;
class UMaterialParameterCollection;
class UStaticMesh;
class UWorld;

struct PROCEDURALTREEEDITOR_API FFlowerMasterMaterialSet
{
	UMaterial* PetalMaster = nullptr;
	UMaterial* StemLeafMaster = nullptr;
	UMaterial* StamenAuraMaster = nullptr;
	UMaterialParameterCollection* ClimateMPC = nullptr;
};

struct PROCEDURALTREEEDITOR_API FFlowerBakeResult
{
	bool bSuccess = false;
	UStaticMesh* StaticMesh = nullptr;
	int32 LOD0Tris = 0;
	int32 LOD1Tris = 0;
	int32 LOD2Tris = 0;
};

/**
 * Editor asset factory & showcase builder for the 17 multi-method procedural flowers
 * (14 realistic/Eastern botanical species + 3 Xianxia Luminous Spirit Flowers).
 */
class PROCEDURALTREEEDITOR_API FFlowerAssetBuilder
{
public:
	/** Create or update the 3 procedural flower master materials (Petal, StemLeaf, StamenAura) */
	static FFlowerMasterMaterialSet InitializeOrRebuildFlowerMaterials(
		const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"));

	/** Bake a single multi-LOD (LOD0/LOD1/LOD2) pure-3D geometric flower StaticMesh + species MICs */
	static FFlowerBakeResult BakeFlowerStaticMesh(
		const PFT::FFlowerCoreParams& Params,
		int32 Seed,
		bool bBuildClump,
		int32 ClumpPlantCount,
		float ClumpRadiusCm,
		const FString& OutputPackageFolder,
		const FString& AssetBaseName,
		const FFlowerMasterMaterialSet* InMasterSet = nullptr);

	/** Bake all 17 flower species (Hero + Bud + Multi-Plant Clump) & construct the permanent Botanical & Spirit Flower Showcase Garden */
	static bool BuildFlowersShowcaseLevel(
		UWorld* World,
		const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"));
};
