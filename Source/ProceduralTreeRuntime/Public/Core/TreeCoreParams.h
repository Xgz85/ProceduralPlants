#pragma once

#include "Core/TreeMathTypes.h"
#include <array>
#include <cstdint>

namespace PFT
{
	enum class ECrownEnvelopeShape : uint8_t
	{
		Spherical = 0,
		Umbrella = 1,
		Conical = 2,
		CliffLeaning = 3,
		SpreadingBanyan = 4
	};

	enum class EPhyllotaxisMode : uint8_t
	{
		Alternate = 0,
		Opposite = 1,
		Whorled = 2,
		SpiralGoldenAngle = 3,
		ConiferNeedleCluster = 4
	};

	enum class ELeafGeometryMode : uint8_t
	{
		OpaqueSolidLeaf = 0,
		TightCutoutCard = 1
	};

	enum class ETreeRenderPipelineMode : uint8_t
	{
		ClassicMultiLODWithImpostor = 0,
		NaniteFoliage = 1
	};

	enum class ENanitePreservationChoice : uint8_t
	{
		Voxelize = 0,
		PreserveArea = 1,
		None = 2
	};

	enum class ETreeSpeciesPreset : uint8_t
	{
		BroadleafOak = 0,
		AncientPine = 1,
		AncientBanyan = 2,
		DeadwoodSapling = 3
	};

	struct FRootFlareCoreParams
	{
		bool bEnableRootFlare = true;
		int32_t ButtressCount = 5;
		float FlareHeightRatio = 0.20f;
		float FlareRadiusMultiplier = 1.85f;
		float ButtressRidgeSharpness = 0.65f;
		float RootNoiseAmplitude = 0.14f;
		/** Extra downward skirt depth (cm) so sloped terrain never exposes floating trunk bottom */
		float TerrainRootExtensionCm = 65.0f;
		/** Optional slope simulation angle (degrees) for cliff/slope root bias */
		float TerrainSlopeDegrees = 0.0f;
		float TerrainSlopeAzimuthDeg = 0.0f;
	};

	struct FTrunkCoreParams
	{
		/** Total target height in cm (UE units) */
		float TreeHeightCm = 1150.0f;
		/** Base trunk radius at breast height in cm */
		float BaseRadiusCm = 42.0f;
		/** Fraction of height before primary crown branching starts */
		float CrownBaseRatio = 0.30f;
		/** Da Vinci / Murray Pipe Model exponent (typically 2.0 - 2.4) */
		float PipeModelExponent = 2.15f;
		/** Minimum tip radius (cm) */
		float MinTipRadiusCm = 1.2f;
		/** Natural helical twist along trunk (degrees) */
		float TrunkTwistDeg = 28.0f;
		/** Natural organic wander / gnarliness */
		float TrunkGnarliness = 0.18f;
		/** Knot / burl bump strength (0..1) */
		float KnotBumpStrength = 0.12f;
		/** Number of trunk radial rings at LOD0 */
		int32_t LOD0RadialSegments = 16;
		/** Bark UV longitudinal repeat per meter */
		float BarkUVTilingPerMeter = 0.55f;
		/** Base bark linear RGB for procedural vertex/impostor baking */
		Vec3 BarkBaseColor{0.19f, 0.14f, 0.10f};
		/** Moss tint linear RGB */
		Vec3 MossColor{0.11f, 0.22f, 0.08f};
		float BarkMossHeightRatio = 0.28f;
		CurveLUT TaperCurve;
	};

	struct FCrownEnvelopeCoreParams
	{
		ECrownEnvelopeShape Shape = ECrownEnvelopeShape::Umbrella;
		float CrownRadiusCm = 480.0f;
		float CrownHeightCm = 820.0f;
		/** Horizontal offset for cliff-leaning / wind-swept trees (cm) */
		Vec2 CrownAsymmetryOffsetCm{0.0f, 0.0f};
		/** Space colonization attractor count */
		int32_t AttractorCount = 900;
		/** Radius of influence for attractors (cm) */
		float AttractionRadiusCm = 240.0f;
		/** Kill distance once a shoot reaches an attractor (cm) */
		float KillRadiusCm = 42.0f;
		/** Step length per growth iteration (cm) */
		float StepLengthCm = 32.0f;
		/** Maximum space colonization iterations */
		int32_t MaxIterations = 95;
		CurveLUT WidthProfileCurve;
	};

	struct FBranchLevelCoreParams
	{
		/** Branching density multiplier / child split probability */
		float BranchDensity = 0.55f;
		/** Preferred bifurcation angle in degrees */
		float SplitAngleDeg = 42.0f;
		/** Relative length decay compared to parent level */
		float LengthDecay = 0.72f;
		/** Phototropism strength (+Z & outward canopy light bias) */
		float Phototropism = 0.35f;
		/** Gravitropism / self-weight droop (positive pulls down) */
		float GravitropismDroop = 0.18f;
		/** Upward recovery at fine shoot tips */
		float TipUpwardBias = 0.22f;
		/** Branch collar flare scale at junction with parent */
		float BranchCollarFlare = 1.28f;
		/** Radial segments at LOD0 for this branch level */
		int32_t LOD0RadialSegments = 10;
	};

	struct FFoliageCoreParams
	{
		bool bGenerateFoliage = true;
		EPhyllotaxisMode Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
		ELeafGeometryMode GeometryMode = ELeafGeometryMode::OpaqueSolidLeaf;
		/** Leaves per terminal shoot / twig node */
		int32_t LeavesPerNode = 5;
		/** Minimum branch level that carries foliage (usually 2 or 3) */
		int32_t MinFoliageBranchLevel = 2;
		float LeafLengthCm = 14.5f;
		float LeafWidthCm = 8.5f;
		/** Natural longitudinal curl / cup curvature */
		float LeafCurlAmount = 0.25f;
		/** Midrib V-fold crease depth */
		float LeafMidribFold = 0.18f;
		/** Blend weight [0..1] transferring smooth spherical canopy normal onto leaf vertices */
		float CanopyNormalTransferWeight = 0.78f;
		/** Foliage density multiplier [0..2] */
		float FoliageDensity = 1.0f;
		/** Optional blossoms/fruits ratio [0..1] */
		float BlossomFruitRatio = 0.0f;
		float BlossomSizeCm = 5.5f;
		/** Base healthy summer leaf linear RGB */
		Vec3 SummerLeafColor{0.11f, 0.27f, 0.07f};
		/** Spring young bud linear RGB */
		Vec3 SpringLeafColor{0.26f, 0.44f, 0.09f};
		/** Autumn senescence peak linear RGB */
		Vec3 AutumnLeafColor{0.58f, 0.22f, 0.04f};
		/** Blossom or fruit linear RGB */
		Vec3 BlossomFruitColor{0.82f, 0.54f, 0.62f};
	};

	struct FPhenologyCoreParams
	{
		/** True for conifers / evergreens that keep needles in winter */
		bool bIsEvergreen = false;
		/** Temperature threshold (°C) where spring budburst completes */
		float BudburstTempC = 11.0f;
		/** Temperature threshold (°C) where autumn coloration starts */
		float AutumnStartTempC = 14.0f;
		/** Temperature threshold (°C) where deciduous leaves finish abscission */
		float LeafDropTempC = 3.5f;
		/** Snow accumulation multiplier on branches/foliage */
		float SnowRetentionFactor = 1.0f;
		/** Deadwood / withered vitality default [0..1] */
		float DefaultVitality = 1.0f;
		/** Spring blossom day-of-year center (0..365) */
		float BlossomPeakDay = 105.0f;
	};

	struct FLODCoreParams
	{
		ETreeRenderPipelineMode PipelineMode = ETreeRenderPipelineMode::ClassicMultiLODWithImpostor;
		ENanitePreservationChoice NaniteShapePreservation = ENanitePreservationChoice::Voxelize;
		/** Fraction of interior thin twigs pruned in LOD1 [0..0.9] */
		float LOD1InteriorPruneRatio = 0.48f;
		/** Area preservation leaf scale cap in LOD1 */
		float LOD1MaxAreaCompensationScale = 1.38f;
		/** Screen size thresholds for LOD0..LOD4 */
		std::array<float, 5> LODScreenSizes{1.0f, 0.45f, 0.20f, 0.08f, 0.025f};
		/** Octahedral Impostor grid dimension (8 for 8x8, 12 for 12x12) */
		int32_t ImpostorGridSize = 8;
		/** Full atlas resolution in pixels (e.g. 1024 or 2048) */
		int32_t ImpostorAtlasResolution = 1024;
		/** Use upper hemisphere octahedron (2x pixel density for ground trees) vs full sphere */
		bool bHemisphereOctahedron = true;
		/** LOD2 twig cluster card atlas resolution */
		int32_t TwigCardAtlasResolution = 512;
	};

	struct FWindCoreParams
	{
		float TrunkSwayAmplitude = 1.0f;
		float BranchBendAmplitude = 1.0f;
		float LeafFlutterAmplitude = 1.0f;
		/** Distance in cm beyond which WPO is forced off to preserve VSM page cache */
		int32_t WPODisableDistanceCm = 4000;
	};

	struct PFT_CORE_API FTreeCoreParams
	{
		ETreeSpeciesPreset Preset = ETreeSpeciesPreset::BroadleafOak;
		/** Normalized age: 0 = sapling, 0.65 = mature, 1.0 = ancient */
		float AgeNormalized = 0.72f;
		/** Self-pruning interior occlusion threshold [0..1] */
		float SelfPruningStrength = 0.45f;
		/** Directional wind/cliff lean vector */
		Vec3 EnvironmentalBias{0.0f, 0.0f, 0.0f};
		/** Optional fast preview scale factor (<1 reduces attractor/ring counts for interactive dragging) */
		bool bFastPreview = false;

		FRootFlareCoreParams Root;
		FTrunkCoreParams Trunk;
		FCrownEnvelopeCoreParams Crown;
		/** Levels 0 (Trunk/Apex), 1 (Primary), 2 (Secondary), 3 (Twigs) */
		std::array<FBranchLevelCoreParams, 4> Levels{};
		FFoliageCoreParams Foliage;
		FPhenologyCoreParams Phenology;
		FLODCoreParams LOD;
		FWindCoreParams Wind;

		FTreeCoreParams();
	};

	/** Build one of the 4 realistic built-in botanical presets */
	PFT_CORE_API FTreeCoreParams MakePresetParams(ETreeSpeciesPreset Preset);

	/** Apply age scaling (sapling -> mature -> ancient) cleanly to a copy of core params */
	PFT_CORE_API FTreeCoreParams ApplyAgeModulation(const FTreeCoreParams& Base, float AgeNormalized);
} // namespace PFT
