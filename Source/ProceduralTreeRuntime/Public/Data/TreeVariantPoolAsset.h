#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TreeVariantPoolAsset.generated.h"

class UMaterialInterface;
class UMaterialParameterCollection;
class UStaticMesh;
class UTreeSpeciesDataAsset;

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeVariantEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Variant")
	TSoftObjectPtr<UStaticMesh> StaticMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Variant")
	int32 Seed = 1001;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Variant", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AgeNormalized = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Variant", meta = (ClampMin = "0.01", ClampMax = "10.0"))
	float SelectionWeight = 1.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Variant")
	float CanopyRadiusCm = 450.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Variant")
	float TreeHeightCm = 1100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Variant")
	bool bUsesNanite = false;
};

/**
 * Baked static mesh variant pool for a tree species (N age/seed morphologies).
 * Consumed by PCG Spawner & HISM/ISM forest components for zero-CPU-tick massive instancing.
 */
UCLASS(BlueprintType)
class PROCEDURALTREERUNTIME_API UTreeVariantPoolAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	TObjectPtr<UTreeSpeciesDataAsset> Species;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Variants")
	TArray<FTreeVariantEntry> Variants;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shared Materials")
	TSoftObjectPtr<UMaterialInterface> SharedBarkMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shared Materials")
	TSoftObjectPtr<UMaterialInterface> SharedFoliageMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shared Materials")
	TSoftObjectPtr<UMaterialInterface> SharedBlossomFruitMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shared Materials")
	TSoftObjectPtr<UMaterialInterface> SharedImpostorMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shared Materials")
	TSoftObjectPtr<UMaterialParameterCollection> ClimateMPC;

	/** Default cull start distance (cm) for HISM/ISM instances (3.2 km for far-horizon LOD4 forests) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance", meta = (ClampMin = "1000", ClampMax = "800000"))
	int32 InstanceStartCullDistanceCm = 320000;

	/** Default cull end distance (cm) for HISM/ISM instances (4.5 km horizon fade-out) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance", meta = (ClampMin = "1000", ClampMax = "1000000"))
	int32 InstanceEndCullDistanceCm = 450000;

	/** Hard WPO cutoff distance (cm) protecting Virtual Shadow Maps cache pages */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance", meta = (ClampMin = "500", ClampMax = "25000"))
	int32 WPODisableDistanceCm = 4000;

	/** Select a deterministic variant index weighted by SelectionWeight */
	int32 SelectVariantIndex(uint32 DeterministicHash) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
