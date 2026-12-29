#pragma once

#include "Core/TreeMathTypes.h"
#include <array>
#include <cstdint>

namespace PFT
{
	/** Botanical tree architectural models (inspired by Halle & Oldeman + Weber-Penn) */
	enum class ETreeArchitectureModel : uint8_t
	{
		DecurrentMultiCrown = 0, // Broadleaf Oak / Maple: multi-scaffold limbs + multi-lobe cloud crown with sky gaps
		ExcurrentWhorlConifer = 1, // Alpine Spruce / Fir: straight continuous leader trunk + tiered horizontal whorls
		TieredCloudPine = 2,     // Huangshan Pine: gnarled S-curve trunk + dramatic asymmetric limbs + flat cloud needle pads
		PendulousWeeping = 3,    // Weeping Willow: wide arching fountain boughs + long vertical hanging foliage curtains
		AncientBanyanAerial = 4, // Ancient Banyan: massive sprawling 3D surface roots + multi-stem crown + hanging aerial prop roots
		MultiStemSlender = 5,    // Silver Birch: slender 1-3 curved papery stems + delicate fine drooping twigs
		ArchingOrnamental = 6,   // Sakura Cherry: graceful vase-shaped arching umbrella boughs + dense blossom sprays
		WeatheredDeadwood = 7,   // Weathered Snag: twisted broken dead limbs & sparse understory shoots
		ColossalDragonPine = 8,  // Mythic Ancient Sacred Pine (太古神松): colossal dragon-coiled twin-leader trunk + dramatic sprawling horizontal needle-cloud tiers
		FastigiateColumnar = 9,  // Mediterranean Cypress / Lombardy Poplar: tall flame-like column with steep upward-hugging limbs
		FlatTopUmbrella = 10,    // Savanna Acacia: crisp bare V-forking limbs opening into wide flat-top umbrella pads
		PalmRosette = 11,        // Tropical Coconut Palm: curved slender ringed stem + terminal rosette of arching 3D feathered fronds
		SwollenCandelabra = 12,  // Ancient Baobab: massive barrel-swollen bottle trunk + thick stubby candelabra limbs
		TieredGiantConifer = 13, // Coast Redwood / Cedar: towering fluted straight column + airy horizontal tiered boughs
		AiryFanDeciduous = 14,   // Ginkgo Biloba: open airy irregular pyramidal crown with sparse fan-leaf spur twigs
		GoldenErdtreeWonder = 15,    // Mythic Golden Sacred Tree (黄金圣树/Erdtree): braided cathedral trunk, walkable root arches, radiant golden canopy & light-curtains
		XianxiaJianmuSpire = 16,     // Xianxia Celestial Jianmu (太古建木通天神树): towering coiled jade-veined dragon spire + layered immortal cloud-pavilion tiers
		ImmortalSpiritPeach = 17,    // Yaochi Immortal Spirit Peach / Moon Sakura (瑶池仙桃/灵樱神树): sweeping arched twin trunk, glowing blossom waterfalls & spirit peaches
		AstralCrystalWorldTree = 18  // Astral Spirit World Tree (苍穹星灵圣树): hollow silver lantern-cage braided trunk, weeping starlight veil & floating astral crystals
	};

	inline bool IsMythicWonderArchitecture(ETreeArchitectureModel Arch)
	{
		return Arch == ETreeArchitectureModel::GoldenErdtreeWonder
			|| Arch == ETreeArchitectureModel::XianxiaJianmuSpire
			|| Arch == ETreeArchitectureModel::ImmortalSpiritPeach
			|| Arch == ETreeArchitectureModel::AstralCrystalWorldTree;
	}

	enum class ETrunkProfileStyle : uint8_t
	{
		NaturalTapered = 0,   // Smooth classic Da Vinci pipe-model taper
		SwollenBottle = 1,    // Barrel-swollen Baobab / bottle-tree trunk tapering abruptly at crown
		RingedPalmStem = 2,   // Slender curved stem with periodic horizontal leaf-scar rings
		FlutedColumnar = 3,   // Towering deeply fluted Coast Redwood / ancient pillar column
		TwistedGnarled = 4,   // Pronounced helical cord ribs and gnarled torque
		MultiStemClump = 5    // Converging basal multi-stem clump profile
	};

	enum class EBranchFormStyle : uint8_t
	{
		NaturalForking = 0,     // Balanced broadleaf space-colonization forking
		SweepingHorizontal = 1, // Tiered horizontal spreading boughs (Redwood / Cedar / Pine)
		DroopingArch = 2,       // Graceful arching fountain limbs with pendulous tips
		FastigiateUpward = 3,   // Steeply ascending narrow columnar branches (Cypress / Poplar)
		CandelabraStubby = 4,   // Short thick stubby upward candelabra limbs (Baobab)
		UmbrellaFlatTop = 5,    // Bare V-forked limbs fanning into wide flat-top canopy layers (Acacia)
		PalmFrondRosette = 6    // Zero lateral branches; terminal crown rosette of arched 3D frond ribbons
	};

	enum class EBarkTextureStyle : uint8_t
	{
		FissuredBroadleaf = 0, // Deeply fissured dark-brown oak bark
		PlatedConifer = 1,     // Flaky reddish-terracotta & charcoal pine bark
		PeelingBirch = 2,      // Chalk-white papery peeling birch bark with horizontal dark lenticels
		FibrousAncient = 3,    // Braided fluted fibrous ancient banyan bark
		CherryLenticel = 4,    // Smooth dark mahogany cherry bark with horizontal copper-tan lenticels
		SmoothMaple = 5,       // Fine striated olive-gray / taupe Japanese maple bark
		ScalySpruce = 6,       // Dense small rounded scaly gray-brown alpine spruce bark
		RopeyWillow = 7,       // Interlacing craggy ropey gray-brown willow bark
		WeatheredDeadwood = 8, // Sun-bleached silver-gray weathered deadwood heartwood
		GinkgoRidged = 9,      // Corky gray-brown deeply ridged ginkgo bark
		CypressShreddy = 10,   // Fine vertical shreddy peeling silver-brown cypress bark
		AcaciaCracked = 11,    // Coarse dark charcoal-sepia fissured savanna acacia bark
		PalmRinged = 12,       // Pale tan-gray fibrous palm stem with horizontal leaf-scar rings
		BaobabSmoothBottle = 13, // Smooth silvery-taupe elephant-skin dimpled baobab bark
		RedwoodCinnamon = 14   // Thick fibrous reddish-cinnamon furrowed giant redwood bark
	};

	enum class EFoliageSprigStyle : uint8_t
	{
		OakLobedSprig = 0,        // Deeply lobed serrated oak leaves on woody twig
		MaplePalmateSprig = 1,    // 5-lobed palmate serrated maple leaves with slender petioles
		PineNeedleFan = 2,        // Radiating fine slender conifer needle fascicles
		SpruceNeedleSpray = 3,    // Feathery comb-like spruce/fir needle sprays
		WillowHangingFrond = 4,   // Long pendulous willow shoot with narrow lanceolate leaves
		BirchSerratedSprig = 5,   // Delicate serrated diamond-ovate birch leaves on slender dark twig
		BanyanLaurelSprig = 6,    // Glossy elliptic tropical banyan/laurel leaves
		SakuraBlossomSprig = 7,   // Soft 5-petal notched cherry blossoms with golden stamens + young leaves
		GinkgoFanSprig = 8,       // Notched pleated two-lobed ginkgo fan leaves on spur twigs
		CypressScaleSpray = 9,    // Dense feathery deep blue-green scale-needle cypress sprays
		AcaciaBipinnateSpray = 10,// Airy feathery bipinnate compound savanna acacia leaflets
		PalmFrond = 11,           // Long arching pinnate coconut palm frond with separated leaflets
		BaobabCompoundSprig = 12, // Palmately 5-7 leaflet digitate glossy baobab compound leaves
		RedwoodFlatSpray = 13     // Flat two-ranked linear coast redwood needle sprays
	};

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
		/** Curved 3D multi-plane botanical sprig clusters textured with 1024x1024 veined leaf/needle/blossom atlases (Photorealistic Default) */
		BotanicalSprigCluster = 0,
		/** Pure opaque 3D micro-blade geometry (zero alpha overdraw for strict Opaque Nanite) */
		OpaqueSolidLeaf = 1,
		/** Lightweight 4-triangle tight contour card */
		TightCutoutCard = 2,
		/** True 3D individual contoured leaves / cupped 5-petal blossom bouquets for UE 5.9 Nanite Voxelize */
		Nanite3DMicroCluster = 3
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

	/** 20 built-in species archetypes: 0..15 real-world botanical species (preserving exact enum indices) + 16..19 Mythic/Xianxia Colossal Wonders */
	enum class ETreeSpeciesPreset : uint8_t
	{
		BroadleafOak = 0,
		AncientPine = 1,
		AncientBanyan = 2,
		DeadwoodSapling = 3,
		JapaneseMaple = 4,
		AlpineSpruce = 5,
		WeepingWillow = 6,
		SilverBirch = 7,
		SakuraCherry = 8,
		ColossalSacredPine = 9,
		GinkgoBiloba = 10,
		MediterraneanCypress = 11,
		SavannaAcacia = 12,
		TropicalCoconutPalm = 13,
		AncientBaobab = 14,
		CoastRedwood = 15,
		GoldenSacredErdtree = 16,     // 黄金圣树 (Erdtree-inspired colossal luminous world wonder)
		XianxiaJianmuWorldTree = 17,  // 太古建木神树 (Xianxia sky-piercing cloud-pavilion world tree)
		ImmortalSpiritPeachTree = 18, // 瑶池仙灵神树 (Immortal Peach / Moon-Blossom sacred tree)
		AstralSpiritWorldTree = 19    // 苍穹星灵圣树 (Bioluminescent silver-cyan astral world tree)
	};

	struct FRootFlareCoreParams
	{
		bool bEnableRootFlare = true;
		int32_t ButtressCount = 6;
		float FlareHeightRatio = 0.16f;
		float FlareRadiusMultiplier = 1.65f;
		float ButtressRidgeSharpness = 0.72f;
		float RootNoiseAmplitude = 0.16f;
		/** Number of 3D sprawling surface root limbs (Level -1) snaking outward into the soil */
		int32_t SurfaceRootCount = 5;
		/** Radial reach of 3D surface roots as multiple of BaseRadiusCm */
		float SurfaceRootReachMultiplier = 3.6f;
		/** Extra downward skirt depth (cm) so sloped terrain never exposes floating trunk bottom */
		float TerrainRootExtensionCm = 70.0f;
		float TerrainSlopeDegrees = 0.0f;
		float TerrainSlopeAzimuthDeg = 0.0f;
	};

	struct FTrunkCoreParams
	{
		/** Total target height in cm (UE units) */
		float TreeHeightCm = 1350.0f;
		/** Base trunk radius at breast height in cm */
		float BaseRadiusCm = 46.0f;
		/** Fraction of height before primary crown branching starts */
		float CrownBaseRatio = 0.28f;
		/** Number of fused/diverging main stems (1 for most trees, 2-3 for Silver Birch / Banyan clusters) */
		int32_t MainStemCount = 1;
		/** Da Vinci / Murray Pipe Model exponent (2.0 - 2.4) */
		float PipeModelExponent = 2.15f;
		/** Fine natural terminal twig radius (cm) */
		float MinTipRadiusCm = 0.55f;
		/** Natural helical twist along trunk (degrees) */
		float TrunkTwistDeg = 28.0f;
		/** Natural organic wander / gnarliness */
		float TrunkGnarliness = 0.22f;
		/** Knot / burl bump strength (0..1) */
		float KnotBumpStrength = 0.16f;
		/** Number of trunk radial rings at LOD0 */
		int32_t LOD0RadialSegments = 16;
		/** Bark UV longitudinal repeat per meter */
		float BarkUVTilingPerMeter = 0.45f;
		ETrunkProfileStyle TrunkProfile = ETrunkProfileStyle::NaturalTapered;
		EBranchFormStyle BranchForm = EBranchFormStyle::NaturalForking;
		EBarkTextureStyle BarkStyle = EBarkTextureStyle::FissuredBroadleaf;
		/** Physically calibrated linear base bark tint */
		Vec3 BarkBaseColor{0.16f, 0.12f, 0.09f};
		/** Physically calibrated dark forest olive moss tint (applied organically in crevices, never uniform paint) */
		Vec3 MossColor{0.045f, 0.085f, 0.025f};
		float BarkMossHeightRatio = 0.22f;
		CurveLUT TaperCurve;
	};

	struct FCrownEnvelopeCoreParams
	{
		ECrownEnvelopeShape Shape = ECrownEnvelopeShape::Umbrella;
		float CrownRadiusCm = 560.0f;
		float CrownHeightCm = 920.0f;
		/** Number of distinct sub-crown foliage clouds for natural negative-space sky gaps (broadleaf) */
		int32_t SubCrownLobeCount = 7;
		/** Number of vertical whorls for excurrent conifers / cloud-pad tiers for pines */
		int32_t WhorlTierCount = 12;
		/** Horizontal offset for cliff-leaning / wind-swept trees (cm) */
		Vec2 CrownAsymmetryOffsetCm{0.0f, 0.0f};
		/** Space colonization attractor count */
		int32_t AttractorCount = 1000;
		float AttractionRadiusCm = 260.0f;
		float KillRadiusCm = 46.0f;
		float StepLengthCm = 34.0f;
		int32_t MaxIterations = 100;
		CurveLUT WidthProfileCurve;
	};

	struct FBranchLevelCoreParams
	{
		float BranchDensity = 0.60f;
		float SplitAngleDeg = 44.0f;
		float LengthDecay = 0.72f;
		float Phototropism = 0.35f;
		float GravitropismDroop = 0.18f;
		float TipUpwardBias = 0.24f;
		float BranchCollarFlare = 1.28f;
		int32_t LOD0RadialSegments = 10;
	};

	struct FFoliageCoreParams
	{
		bool bGenerateFoliage = true;
		EPhyllotaxisMode Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
		ELeafGeometryMode GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
		EFoliageSprigStyle SprigStyle = EFoliageSprigStyle::OakLobedSprig;
		/** Sprig clusters (or solid leaves) per terminal shoot node */
		int32_t LeavesPerNode = 5;
		int32_t MinFoliageBranchLevel = 2;
		/** Length & width of each leaf or botanical sprig cluster (cm) */
		float LeafLengthCm = 62.0f;
		float LeafWidthCm = 52.0f;
		float LeafCurlAmount = 0.26f;
		float LeafMidribFold = 0.18f;
		float CanopyNormalTransferWeight = 0.76f;
		float FoliageDensity = 0.95f;
		/** Per-seed deterministic random leaf-count multiplier range (Min..Max, triangularly centered around mean) */
		float FoliageDensityMinMultiplier = 0.72f;
		float FoliageDensityMaxMultiplier = 1.32f;
		/** Optional fixed override (>= 0 disables randomization for exact preview/art-direction control; < 0 = auto per-seed) */
		float FoliageDensityOverrideMultiplier = -1.0f;
		/** Probability [0..0.85] to skip interior non-terminal sprigs so trunks & branches stay clearly visible */
		float CrownAiriness = 0.18f;
		/** Minimum per-node light exposure [0..0.7] required to emit leaves on non-terminal interior nodes */
		float MinLightExposureForLeaves = 0.16f;
		/** Length (cm) of hanging willow curtain shoots when Architecture == PendulousWeeping */
		float WeepingCurtainLengthCm = 340.0f;
		/** Number of hanging aerial prop roots when Architecture == AncientBanyanAerial */
		int32_t AerialRootCount = 18;
		float BlossomFruitRatio = 0.0f;
		float BlossomSizeCm = 18.0f;
		/** Physically calibrated linear chlorophyll / pigment colors (realistic 0.03-0.12 linear green!) */
		Vec3 SummerLeafColor{0.048f, 0.105f, 0.024f};
		Vec3 SpringLeafColor{0.105f, 0.195f, 0.032f};
		Vec3 AutumnLeafColor{0.340f, 0.095f, 0.012f};
		Vec3 BlossomFruitColor{0.620f, 0.320f, 0.380f};
	};

	struct FPhenologyCoreParams
	{
		bool bIsEvergreen = false;
		float BudburstTempC = 11.0f;
		float AutumnStartTempC = 14.5f;
		float LeafDropTempC = 3.0f;
		float SnowRetentionFactor = 0.90f;
		float DefaultVitality = 1.0f;
		float BlossomPeakDay = 105.0f;
	};

	struct FLODCoreParams
	{
		ETreeRenderPipelineMode PipelineMode = ETreeRenderPipelineMode::ClassicMultiLODWithImpostor;
		ENanitePreservationChoice NaniteShapePreservation = ENanitePreservationChoice::Voxelize;
		float LOD1InteriorPruneRatio = 0.45f;
		float LOD1MaxAreaCompensationScale = 1.35f;
		std::array<float, 5> LODScreenSizes{1.0f, 0.24f, 0.105f, 0.048f, 0.014f};
		int32_t ImpostorGridSize = 8;
		int32_t ImpostorAtlasResolution = 1024;
		bool bHemisphereOctahedron = true;
		/** Use 8-triangle 3-vertical-plane + horizontal top-crown cap star for mid-far LOD3 (zero aerial squashing across 0-90° elevation) */
		bool bLOD3ThreePlaneStar = true;
		/** Disable dynamic shadow casting on ultra-far LOD4 horizon Impostors (>800m–4.5km) to save VSM pages & prevent card self-shadows */
		bool bLOD4CastShadow = false;
		int32_t TwigCardAtlasResolution = 512;
	};

	struct FWindCoreParams
	{
		float TrunkSwayAmplitude = 1.0f;
		float BranchBendAmplitude = 1.0f;
		float LeafFlutterAmplitude = 1.0f;
		int32_t WPODisableDistanceCm = 4000;
	};

	/** Mythic / Xianxia / Fantasy Colossal Wonder Tree parameters (zero cost & disabled by default on realistic botanical species) */
	struct FMythicWonderCoreParams
	{
		bool bEnableMythicWonder = false;
		/** Number of intertwined colossal helical trunk strands (2..6) */
		int32_t BraidedTrunkStrandCount = 4;
		/** Total helical revolution along braided trunk (degrees) */
		float BraidHelixDegrees = 290.0f;
		/** Randomize clockwise vs counter-clockwise braid chirality per seed */
		bool bRandomizeTwistChirality = true;
		/** Hollow cathedral shrine opening radius at base as multiple of BaseRadiusCm (0 = solid core) */
		float HollowCoreRadiusRatio = 1.55f;
		/** Number of walkable vaulted root cathedral arches around base (0..8) */
		int32_t RootArchCount = 4;
		/** Height of root cathedral arches as fraction of TreeHeightCm */
		float RootArchHeightRatio = 0.21f;
		/** Number of distinct cloud-pavilion canopy tiers (for Jianmu & layered wonders) */
		int32_t CloudTierCount = 5;

		/** Glowing spirit-meridian veins in bark crevices + optional gilded metallic ridge sheen */
		Vec3 BarkEmissiveColor{3.6f, 2.0f, 0.35f};
		float BarkEmissiveStrength = 0.0f;
		float BarkMetallic = 0.0f;
		float SpiritVeinScale = 1.0f;

		/** Mythic foliage recolor (preserves photographic leaf alpha & vein detail) + radiant canopy HDR glow */
		Vec3 FoliageMythicAlbedoColor{0.92f, 0.64f, 0.14f};
		float FoliageMythicColorMix = 0.0f;
		Vec3 FoliageEmissiveColor{2.1f, 1.35f, 0.24f};
		float FoliageEmissiveStrength = 0.0f;

		/** Hanging luminous spirit ribbons / blossom waterfalls & floating 3D orbs/crystals/immortal fruits (Slot 2) */
		int32_t HangingSpiritRibbonCount = 48;
		float HangingSpiritRibbonLengthCm = 2400.0f;
		int32_t SpiritOrbCount = 96;
		float SpiritOrbRadiusCm = 55.0f;
		/** 0 = Golden Runic Orb, 1 = Faceted Jade/Astral Crystal, 2 = Immortal Spirit Peach, 3 = Luminous Blossom Star */
		int32_t SpiritOrbStyle = 0;
		Vec3 SpiritAuraColor{1.0f, 0.84f, 0.36f};
		Vec3 SpiritAuraEmissiveColor{3.4f, 2.15f, 0.48f};
		float SpiritAuraEmissiveStrength = 0.0f;

		/** Ethereal animated energy pulse frequency */
		float SpiritPulseSpeed = 0.65f;
	};

	struct PFT_CORE_API FTreeCoreParams
	{
		ETreeSpeciesPreset Preset = ETreeSpeciesPreset::BroadleafOak;
		ETreeArchitectureModel Architecture = ETreeArchitectureModel::DecurrentMultiCrown;
		float AgeNormalized = 0.75f;
		float SelfPruningStrength = 0.48f;
		Vec3 EnvironmentalBias{0.0f, 0.0f, 0.0f};
		bool bFastPreview = false;

		FRootFlareCoreParams Root;
		FTrunkCoreParams Trunk;
		FCrownEnvelopeCoreParams Crown;
		std::array<FBranchLevelCoreParams, 4> Levels{};
		FFoliageCoreParams Foliage;
		FPhenologyCoreParams Phenology;
		FLODCoreParams LOD;
		FWindCoreParams Wind;
		FMythicWonderCoreParams Mythic;

		FTreeCoreParams();
	};

	/** Build one of the 20 built-in presets (16 realistic botanical species + 4 Mythic/Xianxia Colossal Wonders) */
	PFT_CORE_API FTreeCoreParams MakePresetParams(ETreeSpeciesPreset Preset);

	/** Apply smooth age scaling (sapling -> mature -> ancient) */
	PFT_CORE_API FTreeCoreParams ApplyAgeModulation(const FTreeCoreParams& Base, float AgeNormalized);

	/** Proportionally rescale an entire tree recipe (including colossal wonder proportions) to a target height in cm */
	PFT_CORE_API FTreeCoreParams ScaleTreeParamsToHeight(const FTreeCoreParams& Base, float TargetHeightCm);
} // namespace PFT
