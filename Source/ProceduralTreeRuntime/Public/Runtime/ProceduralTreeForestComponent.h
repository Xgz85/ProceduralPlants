#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "ProceduralTreeForestComponent.generated.h"

class UInstancedStaticMeshComponent;
class UTreeVariantPoolAsset;

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeInstanceSpawnRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FTransform WorldTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	int32 VariantIndex = 0;

	/** PID[0..7] packed per-instance climate, vitality, and visual individualization floats */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	float ColorSeed01 = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	float WindPhaseRad = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	float LocalTempOffsetC = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	float PhenologyOffset = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	float HealthVitality = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	float SnowExposure = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	float NormalizedAge = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	float BarkMossOverride = 0.6f;
};

/**
 * Zero-Tick large-scale instanced forest cluster component.
 * Automatically instantiates one ISM (for UE 5.9 Nanite variants) or HISM (for Classic Multi-LOD variants)
 * per StaticMesh in VariantPool, packs 8 Per-Instance Custom Data floats (PID[0..7]), and enforces VSM protection.
 */
UCLASS(ClassGroup = (Foliage), meta = (BlueprintSpawnableComponent))
class PROCEDURALTREERUNTIME_API UProceduralTreeForestComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UProceduralTreeForestComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Forest Pool")
	TObjectPtr<UTreeVariantPoolAsset> VariantPool;

	/** When true, Nanite-enabled variant meshes spawn plain ISM (GPU Scene culling, zero HISM CPU overhead) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	bool bUseISMForNaniteVariants = true;

	/** Optional override for VSM WPO disable distance (<=0 uses VariantPool/CVar default) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 OverrideWPODisableDistanceCm = 0;

	/** Batch-populate tens of thousands of tree instances in a single fast pass */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Instancing")
	int32 PopulateInstancesBatch(const TArray<FTreeInstanceSpawnRecord>& Records, bool bClearExisting = true);

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Instancing")
	void ClearAllInstances();

	UFUNCTION(BlueprintPure, Category = "Procedural Tree|Instancing")
	int32 GetTotalInstanceCount() const;

	const TArray<TObjectPtr<UInstancedStaticMeshComponent>>& GetVariantISMComponents() const { return VariantComponents; }

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;

private:
	UInstancedStaticMeshComponent* EnsureVariantComponent(int32 VariantIdx);

	UPROPERTY(VisibleInstanceOnly, Category = "Forest Pool")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> VariantComponents;
};
