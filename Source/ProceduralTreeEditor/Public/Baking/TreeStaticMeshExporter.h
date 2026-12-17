#pragma once

#include "CoreMinimal.h"
#include "Core/TreeCoreParams.h"

class UStaticMesh;
class UTexture2D;
class UTreeSpeciesDataAsset;
class UTreeVariantPoolAsset;

namespace PFT
{
	struct FImpostorAtlasData;
}

struct PROCEDURALTREEEDITOR_API FTreeBakeResult
{
	bool bSuccess = false;
	TObjectPtr<UStaticMesh> BakedStaticMesh = nullptr;
	TObjectPtr<UTexture2D> ImpostorBaseColorTex = nullptr;
	TObjectPtr<UTexture2D> ImpostorNormalDepthTex = nullptr;
	TObjectPtr<UTexture2D> ImpostorMaskSSSTex = nullptr;
	TObjectPtr<UTexture2D> TwigCardBaseColorTex = nullptr;
	float CanopyRadiusCm = 0.0f;
	float TreeHeightCm = 0.0f;
	int32 LOD0Triangles = 0;
	int32 LOD1Triangles = 0;
	int32 LOD2Triangles = 0;
	int32 LOD3Triangles = 0;
	int32 LOD4Triangles = 0;
	double BakeDurationMs = 0.0;
};

/**
 * High-resolution Editor Baker & Asset Exporter:
 *  - Generates full botanical LOD0..LOD4 (or UE 5.9 Nanite Foliage)
 *  - Offscreen-bakes LOD2 Twig Cluster Cards and LOD3/LOD4 8x8/12x12 Octahedral Impostor atlases
 *  - Creates Species Material Instances synced to MPC_ClimateSeason
 *  - Exports production UStaticMesh assets and batch N-variant UTreeVariantPoolAsset pools
 */
class PROCEDURALTREEEDITOR_API FTreeStaticMeshExporter
{
public:
	static UTexture2D* SaveAtlasToTexture2D(
		const FString& PackageFolder,
		const FString& AssetName,
		int32 Width,
		int32 Height,
		const std::vector<uint8_t>& RGBA8Data,
		bool bSRGB);

	static FTreeBakeResult BakeSingleTreeAsset(
		const UTreeSpeciesDataAsset* SpeciesAsset,
		const PFT::FTreeCoreParams& CoreParams,
		int32 Seed,
		const FString& OutputPackageFolder,
		const FString& BaseAssetName);

	static UTreeVariantPoolAsset* BakeVariantPoolAsset(
		UTreeSpeciesDataAsset* SpeciesAsset,
		int32 VariantCount,
		int32 BaseSeed,
		const FString& OutputPackageFolder,
		const FString& PoolAssetName);
};
