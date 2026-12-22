#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Data/TreeSpeciesDataAsset.h"
#include "ProceduralTreePreviewActor.generated.h"

class UProceduralMeshComponent;

namespace PFT
{
	struct FTreeMeshData;
	struct FTreeSkeleton;
}

/**
 * EDITOR-ONLY interactive tree authoring & preview actor.
 * Uses ProceduralMeshComponent strictly for instant slider feedback in Editor viewports;
 * NEVER spawn this actor for large-scale runtime forests (bake to UStaticMesh + PCG/HISM instead).
 */
UCLASS(Blueprintable, HideCategories = (Replication, Collision, Input, Actor, HLOD, Cooking))
class PROCEDURALTREEEDITOR_API AProceduralTreePreviewActor : public AActor
{
	GENERATED_BODY()

public:
	AProceduralTreePreviewActor();

	/** Optional external species asset. If null, uses the inline PreviewSpeciesPreset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tree Preview")
	TObjectPtr<UTreeSpeciesDataAsset> SpeciesAsset;

	/** Quick built-in preset used when SpeciesAsset is null (or applied via Details button) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tree Preview")
	ETreeSpeciesPresetBP FallbackPreset = ETreeSpeciesPresetBP::BroadleafOak;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tree Preview")
	int32 PreviewSeed = 4201;

	/** Override tree age [0=Sapling, 0.7=Mature, 1.0=Ancient]; <0 uses SpeciesAsset default */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tree Preview", meta = (ClampMin = "-0.1", ClampMax = "1.0"))
	float AgeOverride = -0.1f;

	/** When true, uses lightweight fast preview settings for real-time slider dragging */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tree Preview")
	bool bFastPreviewMode = true;

	/** Inspect semantic LOD0, LOD1 (area-compensated), or LOD2 (crossed twig cluster cards) live */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tree Preview", meta = (ClampMin = "0", ClampMax = "2"))
	int32 PreviewLODIndex = 0;

	/** Optional world obstacle sweep avoidance during skeleton growth (cliff/wall hugging) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment Interaction")
	bool bAvoidWorldObstacles = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Environment Interaction")
	bool bDrawSkeletonDebug = false;

	/** Live climate/season preview sliders pushed straight to UClimateSeasonSubsystem / MPC */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate Live Preview", meta = (ClampMin = "0.0", ClampMax = "365.0"))
	float PreviewDayOfYear = 172.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate Live Preview", meta = (ClampMin = "-30.0", ClampMax = "45.0"))
	float PreviewTemperatureC = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate Live Preview", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PreviewSnowAccumulation = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate Live Preview", meta = (ClampMin = "0.0", ClampMax = "30.0"))
	float PreviewWindSpeedMps = 4.5f;

	/** Output package folder for Bake StaticMesh & Batch Variant Pool */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bake & Export")
	FString ExportPackageFolder = TEXT("/Game/ProceduralTrees/Baked");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bake & Export", meta = (ClampMin = "1", ClampMax = "32"))
	int32 VariantPoolCount = 6;

	/** Live diagnostics */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview Diagnostics")
	float LastGenerationTimeMs = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview Diagnostics")
	int32 LastVertexCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview Diagnostics")
	int32 LastTriangleCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview Diagnostics")
	int32 LastBranchCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview Diagnostics")
	float LastLeafAreaSqMeters = 0.0f;

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Tree Preview")
	void RebuildPreviewAsync();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Climate Live Preview")
	void SyncClimatePreviewToWorld();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Bake & Export")
	void BakeHighResStaticMesh();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Bake & Export")
	void BakeVariantSeedPool();

	/** Resolve current active core params snapshot safely on game thread */
	PFT::FTreeCoreParams BuildActiveCoreParams(bool bForceHighRes = false) const;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostRegisterAllComponents() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProceduralMeshComponent> PreviewMeshComponent;

private:
	void ApplyGeneratedMeshOnGameThread(
		uint64 Token,
		const PFT::FTreeMeshData& MeshData,
		const PFT::FTreeSkeleton& Skeleton,
		double ElapsedMs);

	TAtomic<uint64> GenerationToken{0};
};
