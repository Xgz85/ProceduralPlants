#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "Core/TreeCoreParams.h"
#include "TreeSpeciesDataAsset.generated.h"

class UMaterialInterface;
class UMaterialParameterCollection;

UENUM(BlueprintType)
enum class ETreeSpeciesPresetBP : uint8
{
	BroadleafOak UMETA(DisplayName = "Broadleaf Oak / Ginkgo"),
	AncientPine UMETA(DisplayName = "Ancient Cliff Pine / Cedar"),
	AncientBanyan UMETA(DisplayName = "Ancient Buttress Banyan / Cypress"),
	DeadwoodSapling UMETA(DisplayName = "Deadwood / Understory Sapling")
};

UENUM(BlueprintType)
enum class ETreeCrownEnvelopeBP : uint8
{
	Spherical UMETA(DisplayName = "Spherical"),
	Umbrella UMETA(DisplayName = "Umbrella / Spreading"),
	Conical UMETA(DisplayName = "Conical / Spire"),
	CliffLeaning UMETA(DisplayName = "Cliff-Leaning / Windswept"),
	SpreadingBanyan UMETA(DisplayName = "Spreading Ancient Banyan")
};

UENUM(BlueprintType)
enum class ETreePhyllotaxisBP : uint8
{
	Alternate UMETA(DisplayName = "Alternate (互生)"),
	Opposite UMETA(DisplayName = "Opposite (对生)"),
	Whorled UMETA(DisplayName = "Whorled (轮生)"),
	SpiralGoldenAngle UMETA(DisplayName = "Spiral Golden Angle 137.5° (黄金角)"),
	ConiferNeedleCluster UMETA(DisplayName = "Conifer Needle Fascicles (针叶簇)")
};

UENUM(BlueprintType)
enum class ETreeLeafGeometryModeBP : uint8
{
	OpaqueSolidLeaf UMETA(DisplayName = "Opaque Solid Leaf (Zero Overdraw / Nanite)"),
	TightCutoutCard UMETA(DisplayName = "Tight Contour Cutout Card (Classic LOD)")
};

UENUM(BlueprintType)
enum class ETreeRenderPipelineModeBP : uint8
{
	ClassicMultiLODWithImpostor UMETA(DisplayName = "Classic Semantic LOD0-4 + Octahedral Impostor"),
	NaniteFoliage UMETA(DisplayName = "UE5.9 Nanite Foliage")
};

UENUM(BlueprintType)
enum class ETreeNanitePreservationBP : uint8
{
	Voxelize UMETA(DisplayName = "Voxelize (UE5.9 Foliage Recommended)"),
	PreserveArea UMETA(DisplayName = "Preserve Area"),
	None UMETA(DisplayName = "None")
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeRootFlareSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare")
	bool bEnableRootFlare = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "3", ClampMax = "12"))
	int32 ButtressCount = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "0.05", ClampMax = "0.50"))
	float FlareHeightRatio = 0.20f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "1.0", ClampMax = "3.5"))
	float FlareRadiusMultiplier = 1.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float ButtressRidgeSharpness = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float RootNoiseAmplitude = 0.14f;

	/** Downward root extension below Z=0 so trees planted on steep terrain never float */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "0.0", ClampMax = "300.0"))
	float TerrainRootExtensionCm = 70.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "0.0", ClampMax = "55.0"))
	float TerrainSlopeDegrees = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "0.0", ClampMax = "360.0"))
	float TerrainSlopeAzimuthDeg = 0.0f;
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeTrunkSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "150.0", ClampMax = "4500.0"))
	float TreeHeightCm = 1280.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "5.0", ClampMax = "300.0"))
	float BaseRadiusCm = 48.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "0.10", ClampMax = "0.75"))
	float CrownBaseRatio = 0.30f;

	/** Da Vinci Pipe Model cross-sectional area conservation exponent (2.0..2.5) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "1.8", ClampMax = "2.6"))
	float PipeModelExponent = 2.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "0.4", ClampMax = "10.0"))
	float MinTipRadiusCm = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "-180.0", ClampMax = "180.0"))
	float TrunkTwistDeg = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TrunkGnarliness = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "0.0", ClampMax = "0.6"))
	float KnotBumpStrength = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "6", ClampMax = "32"))
	int32 LOD0RadialSegments = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "0.1", ClampMax = "4.0"))
	float BarkUVTilingPerMeter = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk")
	FLinearColor BarkBaseColor = FLinearColor(0.20f, 0.15f, 0.11f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk")
	FLinearColor MossColor = FLinearColor(0.11f, 0.22f, 0.08f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BarkMossHeightRatio = 0.26f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk")
	FRuntimeFloatCurve TrunkTaperCurve;
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeCrownEnvelopeSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope")
	ETreeCrownEnvelopeBP Shape = ETreeCrownEnvelopeBP::Umbrella;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope", meta = (ClampMin = "50.0", ClampMax = "2500.0"))
	float CrownRadiusCm = 540.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope", meta = (ClampMin = "80.0", ClampMax = "3000.0"))
	float CrownHeightCm = 860.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope")
	FVector2D CrownAsymmetryOffsetCm = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Space Colonization", meta = (ClampMin = "100", ClampMax = "4000"))
	int32 AttractorCount = 950;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Space Colonization", meta = (ClampMin = "40.0", ClampMax = "800.0"))
	float AttractionRadiusCm = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Space Colonization", meta = (ClampMin = "10.0", ClampMax = "200.0"))
	float KillRadiusCm = 46.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Space Colonization", meta = (ClampMin = "8.0", ClampMax = "120.0"))
	float StepLengthCm = 34.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Space Colonization", meta = (ClampMin = "15", ClampMax = "250"))
	int32 MaxIterations = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope")
	FRuntimeFloatCurve CrownWidthProfileCurve;
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeBranchLevelSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch Level", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float BranchDensity = 0.60f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch Level", meta = (ClampMin = "10.0", ClampMax = "88.0"))
	float SplitAngleDeg = 46.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch Level", meta = (ClampMin = "0.25", ClampMax = "0.95"))
	float LengthDecay = 0.72f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch Level", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float Phototropism = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch Level", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GravitropismDroop = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch Level", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TipUpwardBias = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch Level", meta = (ClampMin = "1.0", ClampMax = "2.0"))
	float BranchCollarFlare = 1.28f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch Level", meta = (ClampMin = "4", ClampMax = "24"))
	int32 LOD0RadialSegments = 10;
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeFoliageSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	bool bGenerateFoliage = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	ETreePhyllotaxisBP Phyllotaxis = ETreePhyllotaxisBP::SpiralGoldenAngle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	ETreeLeafGeometryModeBP GeometryMode = ETreeLeafGeometryModeBP::OpaqueSolidLeaf;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "1", ClampMax = "16"))
	int32 LeavesPerNode = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MinFoliageBranchLevel = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "2.0", ClampMax = "60.0"))
	float LeafLengthCm = 16.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "1.0", ClampMax = "45.0"))
	float LeafWidthCm = 10.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LeafCurlAmount = 0.26f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LeafMidribFold = 0.20f;

	/** Blends smooth radial canopy normal into leaf vertices for soft volumetric lighting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CanopyNormalTransferWeight = 0.80f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float FoliageDensity = 1.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blossoms & Fruits", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlossomFruitRatio = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blossoms & Fruits", meta = (ClampMin = "1.0", ClampMax = "25.0"))
	float BlossomSizeCm = 5.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colors")
	FLinearColor SummerLeafColor = FLinearColor(0.10f, 0.26f, 0.06f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colors")
	FLinearColor SpringLeafColor = FLinearColor(0.28f, 0.46f, 0.08f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colors")
	FLinearColor AutumnLeafColor = FLinearColor(0.64f, 0.24f, 0.03f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colors")
	FLinearColor BlossomFruitColor = FLinearColor(0.85f, 0.65f, 0.22f, 1.0f);
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreePhenologySettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phenology")
	bool bIsEvergreen = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phenology", meta = (ClampMin = "-10.0", ClampMax = "30.0"))
	float BudburstTempC = 11.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phenology", meta = (ClampMin = "-10.0", ClampMax = "30.0"))
	float AutumnStartTempC = 14.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phenology", meta = (ClampMin = "-30.0", ClampMax = "20.0"))
	float LeafDropTempC = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phenology", meta = (ClampMin = "0.0", ClampMax = "2.5"))
	float SnowRetentionFactor = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phenology", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DefaultVitality = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phenology", meta = (ClampMin = "0.0", ClampMax = "365.0"))
	float BlossomPeakDay = 105.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Phenology")
	FRuntimeFloatCurve AutumnColorRampCurve;
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeLODPipelineSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LOD Pipeline")
	ETreeRenderPipelineModeBP PipelineMode = ETreeRenderPipelineModeBP::ClassicMultiLODWithImpostor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nanite")
	ETreeNanitePreservationBP NaniteShapePreservation = ETreeNanitePreservationBP::Voxelize;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic LOD", meta = (ClampMin = "0.0", ClampMax = "0.9"))
	float LOD1InteriorPruneRatio = 0.48f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic LOD", meta = (ClampMin = "1.0", ClampMax = "2.0"))
	float LOD1MaxAreaCompensationScale = 1.38f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Semantic LOD")
	TArray<float> LODScreenSizes = {1.0f, 0.45f, 0.20f, 0.08f, 0.025f};

	/** 8 = 8x8 octahedral views (64), 12 = 12x12 octahedral views (144) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Octahedral Impostor", meta = (ClampMin = "4", ClampMax = "16"))
	int32 ImpostorGridSize = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Octahedral Impostor", meta = (ClampMin = "256", ClampMax = "4096"))
	int32 ImpostorAtlasResolution = 1024;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Octahedral Impostor")
	bool bHemisphereOctahedron = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LOD2 Twig Cards", meta = (ClampMin = "128", ClampMax = "1024"))
	int32 TwigCardAtlasResolution = 512;
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeWindSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float TrunkSwayAmplitude = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float BranchBendAmplitude = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float LeafFlutterAmplitude = 1.0f;

	/** Hard WPO cutoff distance (cm) to avoid Virtual Shadow Maps page cache invalidation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VSM Protection", meta = (ClampMin = "500", ClampMax = "25000"))
	int32 WPODisableDistanceCm = 4000;
};

/**
 * Botanical species recipe asset driving deterministic procedural tree generation,
 * semantic LOD/Impostor/Nanite baking, and GPU phenology thresholds.
 */
UCLASS(BlueprintType)
class PROCEDURALTREERUNTIME_API UTreeSpeciesDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UTreeSpeciesDataAsset();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	ETreeSpeciesPresetBP SpeciesPreset = ETreeSpeciesPresetBP::BroadleafOak;

	/** Normalized tree age: 0.0 = sapling, 0.7 = mature, 1.0 = ancient */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DefaultAgeNormalized = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	int32 DefaultSeed = 4201;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth Forces", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SelfPruningStrength = 0.45f;

	/** Optional environmental wind/cliff lean vector */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth Forces")
	FVector EnvironmentalBias = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk & Bark")
	FTreeTrunkSettings Trunk;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare")
	FTreeRootFlareSettings RootFlare;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown & Space Colonization")
	FTreeCrownEnvelopeSettings Crown;

	/** Branch parameters for Level 0 (Trunk), Level 1 (Primary), Level 2 (Secondary), Level 3 (Twigs) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Branch Levels")
	TArray<FTreeBranchLevelSettings> BranchLevels;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage & Blossoms")
	FTreeFoliageSettings Foliage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate & Phenology")
	FTreePhenologySettings Phenology;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LOD, Nanite & Impostor")
	FTreeLODPipelineSettings LODPipeline;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind & VSM")
	FTreeWindSettings Wind;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> BarkMasterMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> FoliageMasterMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> BlossomFruitMasterMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Materials")
	TSoftObjectPtr<UMaterialInterface> ImpostorMasterMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Materials")
	TSoftObjectPtr<UMaterialParameterCollection> ClimateMPC;

	/** Populate all parameters from one of the 4 built-in botanical presets */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Presets")
	void ApplyPreset(ETreeSpeciesPresetBP InPreset);

	/** Thread-safe POD snapshot sampled from this asset (safe to send to worker threads) */
	PFT::FTreeCoreParams ToCoreParams(float AgeOverride = -1.0f, bool bFastPreview = false) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
