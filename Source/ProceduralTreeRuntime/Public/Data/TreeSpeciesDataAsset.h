#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "Core/TreeCoreParams.h"
#include "TreeSpeciesDataAsset.generated.h"

class UMaterialInterface;
class UMaterialParameterCollection;
class UTexture2D;

UENUM(BlueprintType)
enum class ETreeArchitectureModelBP : uint8
{
	DecurrentMultiCrown UMETA(DisplayName = "Decurrent Multi-Crown (Oak / Maple)"),
	ExcurrentWhorlConifer UMETA(DisplayName = "Excurrent Whorl Conifer (Alpine Spruce / Fir)"),
	TieredCloudPine UMETA(DisplayName = "Tiered Cloud Pine (Huangshan / Cliff Pine)"),
	PendulousWeeping UMETA(DisplayName = "Pendulous Weeping (Weeping Willow)"),
	AncientBanyanAerial UMETA(DisplayName = "Ancient Banyan (Surface + Aerial Prop Roots)"),
	MultiStemSlender UMETA(DisplayName = "Multi-Stem Slender (Silver Birch)"),
	ArchingOrnamental UMETA(DisplayName = "Arching Ornamental (Sakura Cherry)"),
	WeatheredDeadwood UMETA(DisplayName = "Weathered Deadwood / Snag"),
	ColossalDragonPine UMETA(DisplayName = "Colossal Dragon Pine (太古擎天古松)"),
	FastigiateColumnar UMETA(DisplayName = "Fastigiate Columnar (Mediterranean Cypress / Poplar)"),
	FlatTopUmbrella UMETA(DisplayName = "Flat-Top Umbrella (Savanna Acacia)"),
	PalmRosette UMETA(DisplayName = "Palm Frond Rosette (Coconut Palm)"),
	SwollenCandelabra UMETA(DisplayName = "Swollen Bottle Candelabra (Ancient Baobab)"),
	TieredGiantConifer UMETA(DisplayName = "Tiered Giant Conifer (Coast Redwood)"),
	AiryFanDeciduous UMETA(DisplayName = "Airy Fan Deciduous (Ginkgo Biloba)"),
	GoldenErdtreeWonder UMETA(DisplayName = "Golden Sacred Erdtree (黄金圣树/奇观神树)"),
	XianxiaJianmuSpire UMETA(DisplayName = "Xianxia Celestial Jianmu (太古建木通天神树)"),
	ImmortalSpiritPeach UMETA(DisplayName = "Immortal Spirit Peach / Moon Sakura (瑶池仙桃/灵樱圣树)"),
	AstralCrystalWorldTree UMETA(DisplayName = "Astral Spirit World Tree (苍穹星灵圣树)")
};

UENUM(BlueprintType)
enum class ETrunkProfileStyleBP : uint8
{
	NaturalTapered UMETA(DisplayName = "Natural Pipe-Model Taper (自然锥形)"),
	SwollenBottle UMETA(DisplayName = "Swollen Bottle / Barrel (瓶状膨大 - 猴面包树)"),
	RingedPalmStem UMETA(DisplayName = "Ringed Palm Stem (环纹棕榈干)"),
	FlutedColumnar UMETA(DisplayName = "Fluted Giant Column (深沟槽巨柱 - 红杉)"),
	TwistedGnarled UMETA(DisplayName = "Twisted Gnarled (螺旋盘曲)"),
	MultiStemClump UMETA(DisplayName = "Multi-Stem Clump (多干丛生)")
};

UENUM(BlueprintType)
enum class EBranchFormStyleBP : uint8
{
	NaturalForking UMETA(DisplayName = "Natural Broadleaf Forking (自然分叉)"),
	SweepingHorizontal UMETA(DisplayName = "Sweeping Horizontal Tiers (层状平展)"),
	DroopingArch UMETA(DisplayName = "Drooping Fountain Arch (垂弧喷泉)"),
	FastigiateUpward UMETA(DisplayName = "Fastigiate Upward Hug (柱状抱干上扬)"),
	CandelabraStubby UMETA(DisplayName = "Candelabra Stubby Limbs (短粗烛台冠)"),
	UmbrellaFlatTop UMETA(DisplayName = "Umbrella Flat-Top Pads (平顶伞冠)"),
	PalmFrondRosette UMETA(DisplayName = "Palm Frond Rosette (顶生羽状叶冠)")
};

UENUM(BlueprintType)
enum class EBarkTextureStyleBP : uint8
{
	FissuredBroadleaf UMETA(DisplayName = "English Oak (Deeply Fissured)"),
	PlatedConifer UMETA(DisplayName = "Huangshan Pine (Flaky Terracotta Plates)"),
	PeelingBirch UMETA(DisplayName = "Silver Birch (Papery White + Lenticels)"),
	FibrousAncient UMETA(DisplayName = "Ancient Banyan (Fluted Fibrous)"),
	CherryLenticel UMETA(DisplayName = "Sakura Cherry (Mahogany + Lenticels)"),
	SmoothMaple UMETA(DisplayName = "Japanese Maple (Fine Olive-Gray)"),
	ScalySpruce UMETA(DisplayName = "Alpine Spruce (Small Scaly Plates)"),
	RopeyWillow UMETA(DisplayName = "Weeping Willow (Ropey Ridges)"),
	WeatheredDeadwood UMETA(DisplayName = "Deadwood Snag (Bleached Heartwood)"),
	GinkgoRidged UMETA(DisplayName = "Ginkgo Biloba (Corky Gray Ridged)"),
	CypressShreddy UMETA(DisplayName = "Mediterranean Cypress (Shreddy Vertical)"),
	AcaciaCracked UMETA(DisplayName = "Savanna Acacia (Dark Cracked Charcoal)"),
	PalmRinged UMETA(DisplayName = "Coconut Palm (Ringed Leaf-Scar Tan)"),
	BaobabSmoothBottle UMETA(DisplayName = "Ancient Baobab (Smooth Silver Bottle)"),
	RedwoodCinnamon UMETA(DisplayName = "Coast Redwood (Deep Cinnamon Fibrous)")
};

UENUM(BlueprintType)
enum class EFoliageSprigStyleBP : uint8
{
	OakLobedSprig UMETA(DisplayName = "Oak Lobed Leaf Sprig"),
	MaplePalmateSprig UMETA(DisplayName = "Japanese Maple Palmate Sprig"),
	PineNeedleFan UMETA(DisplayName = "Pine Needle Fascicle Fan"),
	SpruceNeedleSpray UMETA(DisplayName = "Alpine Spruce Feathery Spray"),
	WillowHangingFrond UMETA(DisplayName = "Weeping Willow Hanging Frond"),
	BirchSerratedSprig UMETA(DisplayName = "Silver Birch Serrated Sprig"),
	BanyanLaurelSprig UMETA(DisplayName = "Banyan Glossy Laurel Sprig"),
	SakuraBlossomSprig UMETA(DisplayName = "Sakura Cherry Blossom Sprig"),
	GinkgoFanSprig UMETA(DisplayName = "Ginkgo Notched Fan Sprig (银杏扇叶)"),
	CypressScaleSpray UMETA(DisplayName = "Cypress Feathery Scale Spray (柏树鳞叶)"),
	AcaciaBipinnateSpray UMETA(DisplayName = "Acacia Bipinnate Feather Spray (金合欢羽叶)"),
	PalmFrond UMETA(DisplayName = "Coconut Palm Pinnate Frond (椰子羽状叶)"),
	BaobabCompoundSprig UMETA(DisplayName = "Baobab Digitate Compound Sprig (猴面包复叶)"),
	RedwoodFlatSpray UMETA(DisplayName = "Coast Redwood Flat Needle Spray (红杉扁针叶)")
};

UENUM(BlueprintType)
enum class ETreeSpeciesPresetBP : uint8
{
	BroadleafOak UMETA(DisplayName = "Broadleaf Oak (阔叶橡树)"),
	AncientPine UMETA(DisplayName = "Ancient Cliff Pine (黄山古松)"),
	AncientBanyan UMETA(DisplayName = "Ancient Buttress Banyan (千年板根古榕)"),
	DeadwoodSapling UMETA(DisplayName = "Weathered Deadwood Snag (枯木/风化桩)"),
	JapaneseMaple UMETA(DisplayName = "Japanese Maple (红叶鸡爪槭)"),
	AlpineSpruce UMETA(DisplayName = "Alpine Spruce (高山云杉)"),
	WeepingWillow UMETA(DisplayName = "Weeping Willow (垂柳)"),
	SilverBirch UMETA(DisplayName = "Silver Birch (多干白桦)"),
	SakuraCherry UMETA(DisplayName = "Sakura Cherry (染井吉野樱)"),
	ColossalSacredPine UMETA(DisplayName = "Colossal Sacred Pine (太古擎天迎客神松)"),
	GinkgoBiloba UMETA(DisplayName = "Ginkgo Biloba (金秋银杏)"),
	MediterraneanCypress UMETA(DisplayName = "Mediterranean Cypress (意大利柱柏)"),
	SavannaAcacia UMETA(DisplayName = "Savanna Acacia (草原平顶金合欢)"),
	TropicalCoconutPalm UMETA(DisplayName = "Tropical Coconut Palm (热带椰子树)"),
	AncientBaobab UMETA(DisplayName = "Ancient Baobab (猴面包树)"),
	CoastRedwood UMETA(DisplayName = "Coast Redwood (北美海岸红杉)"),
	GoldenSacredErdtree UMETA(DisplayName = "Golden Sacred Erdtree (黄金圣树 - 世界奇观)"),
	XianxiaJianmuWorldTree UMETA(DisplayName = "Xianxia Jianmu World Tree (太古建木通天神树)"),
	ImmortalSpiritPeachTree UMETA(DisplayName = "Immortal Spirit Peach Tree (瑶池仙桃灵樱神树)"),
	AstralSpiritWorldTree UMETA(DisplayName = "Astral Spirit World Tree (苍穹星灵碧晶圣树)")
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
	BotanicalSprigCluster UMETA(DisplayName = "Botanical 3D Sprig Cluster (Photorealistic Default)"),
	OpaqueSolidLeaf UMETA(DisplayName = "Opaque Solid Leaf (Zero Overdraw / Nanite)"),
	TightCutoutCard UMETA(DisplayName = "Tight Contour Cutout Card (Classic LOD)"),
	Nanite3DMicroCluster UMETA(DisplayName = "Nanite 3D Single Leaf / Blossom Bouquets (UE5.9 Hero)")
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
	float RootNoiseAmplitude = 0.16f;

	/** Number of 3D sprawling surface root limbs snaking radially along and into the ground */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "0", ClampMax = "20"))
	int32 SurfaceRootCount = 5;

	/** Radial reach of sprawling 3D surface roots as a multiple of BaseRadiusCm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "1.0", ClampMax = "8.0"))
	float SurfaceRootReachMultiplier = 3.6f;

	/** Downward root extension below Z=0 so trees planted on steep terrain never float */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Root Flare", meta = (ClampMin = "0.0", ClampMax = "8000.0"))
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "150.0", ClampMax = "100000.0"))
	float TreeHeightCm = 1280.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "5.0", ClampMax = "8000.0"))
	float BaseRadiusCm = 48.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "0.10", ClampMax = "0.75"))
	float CrownBaseRatio = 0.28f;

	/** Number of fused/diverging main stems (1 for most trees, 2-3 for Silver Birch / multi-stem clusters) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "1", ClampMax = "4"))
	int32 MainStemCount = 1;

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
	float BarkUVTilingPerMeter = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk")
	ETrunkProfileStyleBP TrunkProfile = ETrunkProfileStyleBP::NaturalTapered;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk")
	EBranchFormStyleBP BranchForm = EBranchFormStyleBP::NaturalForking;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk")
	EBarkTextureStyleBP BarkStyle = EBarkTextureStyleBP::FissuredBroadleaf;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk")
	FLinearColor BarkBaseColor = FLinearColor(0.16f, 0.12f, 0.09f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk")
	FLinearColor MossColor = FLinearColor(0.045f, 0.085f, 0.025f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BarkMossHeightRatio = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trunk")
	FRuntimeFloatCurve TrunkTaperCurve;
};

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeCrownEnvelopeSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope")
	ETreeCrownEnvelopeBP Shape = ETreeCrownEnvelopeBP::Umbrella;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope", meta = (ClampMin = "50.0", ClampMax = "60000.0"))
	float CrownRadiusCm = 540.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope", meta = (ClampMin = "80.0", ClampMax = "80000.0"))
	float CrownHeightCm = 920.0f;

	/** Distinct sub-crown foliage lobes creating organic negative-space sky gaps */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope", meta = (ClampMin = "1", ClampMax = "16"))
	int32 SubCrownLobeCount = 7;

	/** Vertical branch whorl tiers (conifers) or cloud-pad tiers (pines) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope", meta = (ClampMin = "3", ClampMax = "28"))
	int32 WhorlTierCount = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crown Envelope")
	FVector2D CrownAsymmetryOffsetCm = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Space Colonization", meta = (ClampMin = "100", ClampMax = "4000"))
	int32 AttractorCount = 950;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Space Colonization", meta = (ClampMin = "40.0", ClampMax = "800.0"))
	float AttractionRadiusCm = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Space Colonization", meta = (ClampMin = "10.0", ClampMax = "200.0"))
	float KillRadiusCm = 46.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Space Colonization", meta = (ClampMin = "8.0", ClampMax = "3000.0"))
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
	ETreeLeafGeometryModeBP GeometryMode = ETreeLeafGeometryModeBP::BotanicalSprigCluster;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	EFoliageSprigStyleBP SprigStyle = EFoliageSprigStyleBP::OakLobedSprig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "1", ClampMax = "48"))
	int32 LeavesPerNode = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MinFoliageBranchLevel = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "2.0", ClampMax = "6000.0"))
	float LeafLengthCm = 62.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "1.0", ClampMax = "6000.0"))
	float LeafWidthCm = 52.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LeafCurlAmount = 0.26f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LeafMidribFold = 0.18f;

	/** Blends smooth radial canopy normal into leaf vertices for soft volumetric lighting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CanopyNormalTransferWeight = 0.76f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "2.5"))
	float FoliageDensity = 0.95f;

	/** Minimum per-seed random multiplier controlling sparse individuals (recommended 0.68-0.80) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage|Random Variation", meta = (ClampMin = "0.25", ClampMax = "2.0"))
	float FoliageDensityMinMultiplier = 0.72f;

	/** Maximum per-seed random multiplier controlling lush individuals (recommended 1.25-1.35) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage|Random Variation", meta = (ClampMin = "0.25", ClampMax = "2.0"))
	float FoliageDensityMaxMultiplier = 1.32f;

	/** Fixed leaf-density multiplier override (>= 0 disables per-seed randomization; < 0 = auto random from Seed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage|Random Variation", meta = (ClampMin = "-1.0", ClampMax = "2.5"))
	float FoliageDensityOverrideMultiplier = -1.0f;

	/** Interior non-terminal sprig skip probability (0 = dense, 0.45+ = airy transparent crown revealing branches) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "0.85"))
	float CrownAiriness = 0.18f;

	/** Minimum interior node light exposure [0..0.7] required to grow leaves on non-terminal nodes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage", meta = (ClampMin = "0.0", ClampMax = "0.70"))
	float MinLightExposureForLeaves = 0.16f;

	/** Hanging foliage curtain length (cm) for PendulousWeeping architecture (Weeping Willow) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Special Botanical Features", meta = (ClampMin = "0.0", ClampMax = "900.0"))
	float WeepingCurtainLengthCm = 340.0f;

	/** Hanging aerial prop roots for AncientBanyanAerial architecture */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Special Botanical Features", meta = (ClampMin = "0", ClampMax = "64"))
	int32 AerialRootCount = 18;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blossoms & Fruits", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlossomFruitRatio = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blossoms & Fruits", meta = (ClampMin = "1.0", ClampMax = "60.0"))
	float BlossomSizeCm = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colors")
	FLinearColor SummerLeafColor = FLinearColor(0.048f, 0.105f, 0.024f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colors")
	FLinearColor SpringLeafColor = FLinearColor(0.105f, 0.195f, 0.032f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colors")
	FLinearColor AutumnLeafColor = FLinearColor(0.340f, 0.095f, 0.012f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colors")
	FLinearColor BlossomFruitColor = FLinearColor(0.620f, 0.320f, 0.380f, 1.0f);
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
	TArray<float> LODScreenSizes = {1.0f, 0.24f, 0.105f, 0.048f, 0.014f};

	/** 8 = 8x8 octahedral views (64), 12 = 12x12 octahedral views (144) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Octahedral Impostor", meta = (ClampMin = "4", ClampMax = "16"))
	int32 ImpostorGridSize = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Octahedral Impostor", meta = (ClampMin = "256", ClampMax = "4096"))
	int32 ImpostorAtlasResolution = 1024;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Octahedral Impostor")
	bool bHemisphereOctahedron = true;

	/** Use 8-triangle 3-vertical-plane + horizontal top-crown cap star for mid-far LOD3 (zero aerial squashing across 0-90° elevation) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Octahedral Impostor")
	bool bLOD3ThreePlaneStar = true;

	/** Disable VSM shadow casting on ultra-far LOD4 horizon Impostors to eliminate far shadow-page cost & self-shadow seams */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Octahedral Impostor")
	bool bLOD4CastShadow = false;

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

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeMythicWonderSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder")
	bool bEnableMythicWonder = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Architecture", meta = (ClampMin = "2", ClampMax = "6"))
	int32 BraidedTrunkStrandCount = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Architecture", meta = (ClampMin = "0.0", ClampMax = "720.0"))
	float BraidHelixDegrees = 290.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Architecture")
	bool bRandomizeTwistChirality = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Architecture", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float HollowCoreRadiusRatio = 1.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Architecture", meta = (ClampMin = "0", ClampMax = "8"))
	int32 RootArchCount = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Architecture", meta = (ClampMin = "0.08", ClampMax = "0.40"))
	float RootArchHeightRatio = 0.21f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Architecture", meta = (ClampMin = "2", ClampMax = "8"))
	int32 CloudTierCount = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Luminous Bark")
	FLinearColor BarkEmissiveColor = FLinearColor(3.6f, 2.0f, 0.35f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Luminous Bark", meta = (ClampMin = "0.0", ClampMax = "12.0"))
	float BarkEmissiveStrength = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Luminous Bark", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BarkMetallic = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Luminous Bark", meta = (ClampMin = "0.2", ClampMax = "4.0"))
	float SpiritVeinScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Radiant Canopy")
	FLinearColor FoliageMythicAlbedoColor = FLinearColor(0.92f, 0.64f, 0.14f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Radiant Canopy", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FoliageMythicColorMix = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Radiant Canopy")
	FLinearColor FoliageEmissiveColor = FLinearColor(2.1f, 1.35f, 0.24f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Radiant Canopy", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float FoliageEmissiveStrength = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Spirit Curtains & Orbs", meta = (ClampMin = "0", ClampMax = "160"))
	int32 HangingSpiritRibbonCount = 48;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Spirit Curtains & Orbs", meta = (ClampMin = "100.0", ClampMax = "12000.0"))
	float HangingSpiritRibbonLengthCm = 2400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Spirit Curtains & Orbs", meta = (ClampMin = "0", ClampMax = "300"))
	int32 SpiritOrbCount = 96;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Spirit Curtains & Orbs", meta = (ClampMin = "8.0", ClampMax = "400.0"))
	float SpiritOrbRadiusCm = 55.0f;

	/** 0 = Golden Runic Orb, 1 = Faceted Jade/Astral Crystal, 2 = Immortal Spirit Peach, 3 = Luminous Blossom Star */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Spirit Curtains & Orbs", meta = (ClampMin = "0", ClampMax = "3"))
	int32 SpiritOrbStyle = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Spirit Curtains & Orbs")
	FLinearColor SpiritAuraColor = FLinearColor(1.0f, 0.84f, 0.36f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Spirit Curtains & Orbs")
	FLinearColor SpiritAuraEmissiveColor = FLinearColor(3.4f, 2.15f, 0.48f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Spirit Curtains & Orbs", meta = (ClampMin = "0.0", ClampMax = "12.0"))
	float SpiritAuraEmissiveStrength = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic Wonder|Animation", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float SpiritPulseSpeed = 0.65f;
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	ETreeArchitectureModelBP Architecture = ETreeArchitectureModelBP::DecurrentMultiCrown;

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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mythic / Xianxia Wonder")
	FTreeMythicWonderSettings MythicWonder;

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

	/** Optional PBR texture overrides (leave null to auto-bind built-in synthesized 1024x1024 botanical PBR textures) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PBR Textures")
	TSoftObjectPtr<UTexture2D> BarkAlbedoTex;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PBR Textures")
	TSoftObjectPtr<UTexture2D> BarkNormalTex;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PBR Textures")
	TSoftObjectPtr<UTexture2D> BarkORMTex;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PBR Textures")
	TSoftObjectPtr<UTexture2D> FoliageBaseColorAlphaTex;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PBR Textures")
	TSoftObjectPtr<UTexture2D> FoliageNormalSSSTex;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PBR Textures")
	TSoftObjectPtr<UTexture2D> FoliageRoughAOTex;

	/** Populate all parameters from one of the 16 built-in real-world botanical presets */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Presets")
	void ApplyPreset(ETreeSpeciesPresetBP InPreset);

	/** Thread-safe POD snapshot sampled from this asset (safe to send to worker threads) */
	PFT::FTreeCoreParams ToCoreParams(float AgeOverride = -1.0f, bool bFastPreview = false) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
