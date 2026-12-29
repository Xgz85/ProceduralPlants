#pragma once

#include "CoreMinimal.h"
#include "Data/FlowerSpeciesDataAsset.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Data/TreeSpeciesDataAsset.h"
#include "ProceduralTreeEditorLibrary.generated.h"

class AActor;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;
class UTreeVariantPoolAsset;

/**
 * Blueprint & Unreal Python callable Editor automation library for ProceduralFoliageTree.
 * Enables automated asset initialization, StaticMesh/VariantPool baking, 20k-tree benchmarking,
 * shader compilation sync, and UE 5.9 Editor viewport/window screenshot capture.
 */
UCLASS()
class PROCEDURALTREEEDITOR_API UProceduralTreeEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static bool InitializeCoreTreeAssets(const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"));

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static UStaticMesh* BakeSingleSpeciesTree(
		UTreeSpeciesDataAsset* SpeciesAsset,
		int32 Seed = 4201,
		const FString& OutputPackageFolder = TEXT("/Game/ProceduralTrees/Baked"),
		const FString& BaseAssetName = TEXT("Tree_Baked"));

	/**
	 * Seed-driven generator & Nanite baker for Mythic / Xianxia / Fantasy Colossal Wonder Trees
	 * (GoldenSacredErdtree, XianxiaJianmuWorldTree, ImmortalSpiritPeachTree, AstralSpiritWorldTree).
	 * Pass TargetHeightMeters <= 0 to use the archetype's monumental default height (98m - 155m),
	 * or any custom scale (e.g. 60m - 1000m) for world-scale landmarks!
	 */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Mythic Wonders")
	static UStaticMesh* GenerateAndBakeMythicWonderTree(
		ETreeSpeciesPresetBP WonderPreset = ETreeSpeciesPresetBP::GoldenSacredErdtree,
		int32 Seed = 7777,
		float TargetHeightMeters = 0.0f,
		const FString& OutputPackageFolder = TEXT("/Game/ProceduralTrees/Baked/MythicWonders"),
		const FString& BaseAssetName = TEXT("Wonder_GoldenErdtree_S7777"));

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static UTreeVariantPoolAsset* BakeSpeciesVariantPool(
		UTreeSpeciesDataAsset* SpeciesAsset,
		int32 VariantCount = 4,
		int32 BaseSeed = 1001,
		const FString& OutputPackageFolder = TEXT("/Game/ProceduralTrees/Baked"),
		const FString& PoolAssetName = TEXT("Pool_Baked"));

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation", meta = (WorldContext = "WorldContextObject"))
	static AActor* SpawnBenchmarkForest(
		UObject* WorldContextObject,
		int32 TargetTreeCount = 20000,
		float AreaSizeMeters = 1600.0f,
		float MaxElevationMeters = 450.0f,
		bool bUseNanitePipeline = false);

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation", meta = (WorldContext = "WorldContextObject"))
	static FString GeneratePerformanceAuditReport(UObject* WorldContextObject);

	/** Block until all pending UE 5.9 material shaders finish compiling */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static void WaitForAllShaderCompilation();

	/** Move the active Level Editor perspective viewport camera cleanly */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static bool SetEditorViewportCamera(FVector Location, FRotator Rotation, float FOVDeg = 60.0f);

	/** Toggle Game View (hides editor sun/fog icons for clean viewport renders) */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static bool SetViewportGameView(bool bEnableGameView);

	/** Execute an Editor viewport console command (e.g. 'stat unit', 'stat rhi', 'stat shadowrendering') */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static bool ExecViewportCommand(const FString& Command);

	/** Capture active Level Editor viewport pixels directly to a PNG file (with optional HUD/stat UI) */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static bool CaptureActiveViewportToPng(const FString& OutputPngPath);

	/** Capture the entire top-level UE 5.9 Editor Slate window (Viewport + Outliner + Details) to PNG */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static bool CaptureEditorWindowToPng(const FString& OutputPngPath);

	/** Force a discrete LOD index (1 = LOD0 .. 5 = LOD4, 0 = Auto) and recreate its render state immediately */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static bool ForceStaticMeshComponentLOD(UStaticMeshComponent* StaticMeshComponent, int32 ForcedLodModel);

	/** Export any baked Texture2D asset (e.g. Octahedral Impostor atlas) straight to a PNG for inspection */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation")
	static bool ExportTexture2DToPng(UTexture2D* Texture, const FString& OutputPngPath);

	/** Build PBR ground ecology assets (grass, ferns, wildflowers, boulders, leaf litter, root mask) & populate active level via HISM */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation", meta = (WorldContext = "WorldContextObject"))
	static bool BuildAndPopulateGroundEcology(
		UObject* WorldContextObject,
		const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"));

	/** Replace legacy procedural terrain in L_Benchmark_20kForest with a real UE 5.9 ALandscape + 4-biome photo-PBR material + GPU-streamed LandscapeGrass */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Editor Automation", meta = (WorldContext = "WorldContextObject"))
	static bool BuildBenchmarkLandscapeAndGrass(
		UObject* WorldContextObject,
		float AreaSizeMeters = 1600.0f,
		float MaxElevationMeters = 450.0f,
		const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"));

	/** Bake any of the 17 procedural flower presets (14 botanical/Eastern + 3 Xianxia Spirit Flowers) into a multi-LOD pure-3D StaticMesh */
	UFUNCTION(BlueprintCallable, Category = "Procedural Flower|Baking")
	static UStaticMesh* BakeFlowerPresetMesh(
		EFlowerSpeciesPresetBP SpeciesPreset,
		int32 Seed = 5001,
		bool bBuildClump = false,
		float BloomOpenness = -1.0f,
		const FString& OutputPackageFolder = TEXT("/Game/ProceduralTrees/Flowers"),
		const FString& AssetBaseName = TEXT(""));

	/** Bake all 17 flower species and build the permanent Botanical & Spirit Flower Showcase Garden in the active world */
	UFUNCTION(BlueprintCallable, Category = "Procedural Flower|Editor Automation", meta = (WorldContext = "WorldContextObject"))
	static bool BuildFlowersShowcaseLevel(
		UObject* WorldContextObject,
		const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"));
};
