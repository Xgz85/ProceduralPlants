#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"
#include "Core/TreeCoreParams.h"
#include "Core/TreeMeshData.h"
#include "Core/TreeSkeleton.h"

class UMaterialInterface;
class UStaticMesh;

struct PROCEDURALTREERUNTIME_API FTreeStaticMeshMaterialSet
{
	TObjectPtr<UMaterialInterface> BarkMaterial = nullptr;
	TObjectPtr<UMaterialInterface> FoliageMaterial = nullptr;
	TObjectPtr<UMaterialInterface> BlossomFruitMaterial = nullptr;
	TObjectPtr<UMaterialInterface> TwigCardMaterial = nullptr;
	TObjectPtr<UMaterialInterface> ImpostorMaterial = nullptr;
};

/**
 * Converts pure-C++ botanical FTreeMeshData LODs (LOD0..LOD4) into a production UE 5.9 UStaticMesh
 * with 4 UV channels, linear vertex-color wind/phenology encoding, simple capsule trunk collision,
 * and either UE 5.9 Nanite Foliage (Voxelize / PreserveArea) or Classic Semantic Multi-LOD + Impostor.
 */
class PROCEDURALTREERUNTIME_API FTreeStaticMeshBuilder
{
public:
	static FName GetMaterialSlotName(PFT::ETreeMaterialSlot Slot);

	/**
	 * Populates an existing or newly created UStaticMesh from LODMeshes (index 0 = LOD0, etc.).
	 * Must be called on the Game Thread (with Editor data available for asset baking).
	 */
	static bool PopulateStaticMeshFromLODs(
		UStaticMesh* TargetStaticMesh,
		const TArray<PFT::FTreeMeshData>& LODMeshes,
		const PFT::FTreeSkeleton& Skeleton,
		const PFT::FTreeCoreParams& Params,
		const FTreeStaticMeshMaterialSet& Materials,
		bool bMarkPackageDirty = true);
};
