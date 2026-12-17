#pragma once

#include "CoreMinimal.h"
#include "PCGElement.h"
#include "PCGSettings.h"
#include "PCGFoliageTreeSpawner.generated.h"

class UTreeVariantPoolAsset;

/**
 * Custom UE 5.9 PCG Spawner Node:
 * Spawns managed HISM (Classic Multi-LOD + Impostor) or ISM (UE 5.9 Nanite Foliage) components
 * from a UTreeVariantPoolAsset, packs all 8 Per-Instance Custom Data floats (PID[0..7]),
 * enforces Virtual Shadow Maps WPO disable distance, and registers with UProceduralTreeBudgetSubsystem.
 */
UCLASS(BlueprintType, ClassGroup = (Procedural))
class PROCEDURALTREERUNTIME_API UPCGFoliageTreeSpawnerSettings : public UPCGSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings", meta = (PCG_Overridable))
	TObjectPtr<UTreeVariantPoolAsset> VariantPool;

	/** Prefer plain UInstancedStaticMeshComponent for Nanite variants (faster GPU Scene culling) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance", meta = (PCG_Overridable))
	bool bPreferISMForNanite = true;

	/** Override VSM WPO disable distance (cm); <=0 uses VariantPool & r.ProceduralTree.WPODisableDistance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance", meta = (PCG_Overridable))
	int32 OverrideWPODisableDistanceCm = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance", meta = (PCG_Overridable))
	bool bIncludeInHLOD = true;

#if WITH_EDITOR
	virtual FName GetDefaultNodeName() const override { return FName(TEXT("ProceduralFoliageTreeSpawner")); }
	virtual FText GetDefaultNodeTitle() const override;
	virtual EPCGSettingsType GetType() const override { return EPCGSettingsType::Spawner; }
#endif

	virtual bool UseSeed() const override { return true; }

protected:
	virtual TArray<FPCGPinProperties> InputPinProperties() const override;
	virtual TArray<FPCGPinProperties> OutputPinProperties() const override;
	virtual FPCGElementPtr CreateElement() const override;
};

class FPCGFoliageTreeSpawnerElement : public IPCGElement
{
public:
	virtual bool CanExecuteOnlyOnMainThread(FPCGContext* Context) const override { return true; }
	virtual bool IsCacheable(const UPCGSettings* InSettings) const override { return false; }

protected:
	virtual bool ExecuteInternal(FPCGContext* Context) const override;
};
