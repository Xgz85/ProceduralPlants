#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ProceduralTreeBudgetSubsystem.generated.h"

class UInstancedStaticMeshComponent;

UENUM(BlueprintType)
enum class ETreePerformanceTier : uint8
{
	Low UMETA(DisplayName = "Low (Aggressive Culling / Short WPO)"),
	Medium UMETA(DisplayName = "Medium"),
	High UMETA(DisplayName = "High (Default Open World)"),
	Epic UMETA(DisplayName = "Epic"),
	Cinematic UMETA(DisplayName = "Cinematic")
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FProceduralTreeWorldStats
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 TotalInstances = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 RegisteredComponents = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 NaniteISMComponents = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 ClassicHISMComponents = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 VSMNonCompliantComponents = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 ActiveWPODisableDistanceCm = 4000;
};

/**
 * Centralized zero-per-tree-Tick runtime coordinator for large-scale forests.
 * Enforces UE5 Virtual Shadow Maps (VSM) WPO cutoff redlines, scalability cull distances,
 * and distance-driven material feature cutoffs across all spawned HISM/ISM forest components.
 */
UCLASS()
class PROCEDURALTREERUNTIME_API UProceduralTreeBudgetSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RegisterForestISMComponent(UInstancedStaticMeshComponent* Component, int32 BaseStartCullCm, int32 BaseEndCullCm, int32 SpeciesWPODisableCm);
	void UnregisterForestISMComponent(UInstancedStaticMeshComponent* Component);

	/** Apply VSM-safe WPO disable distance, shadow cache behavior, and scaled cull distances to one component */
	static void EnforceVSMAndCullSettings(
		UInstancedStaticMeshComponent* Component,
		int32 BaseStartCullCm,
		int32 BaseEndCullCm,
		int32 SpeciesWPODisableCm);

	/** Re-apply current CVar / scalability limits to all registered forest components */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Performance")
	void RefreshAllRegisteredComponents();

	/** Apply a named scalability tier (adjusts WPO, SSS, Normal fade, and Cull distance scale) */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Performance")
	void ApplyScalabilityTier(ETreePerformanceTier Tier);

	/** Collect live instancing, drawcall-group, and VSM compliance metrics */
	UFUNCTION(BlueprintPure, Category = "Procedural Tree|Performance")
	FProceduralTreeWorldStats CollectWorldStats() const;

private:
	struct FTrackedComponent
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
		int32 BaseStartCullCm = 65000;
		int32 BaseEndCullCm = 90000;
		int32 SpeciesWPODisableCm = 4000;
	};

	TArray<FTrackedComponent> TrackedComponents;
};
