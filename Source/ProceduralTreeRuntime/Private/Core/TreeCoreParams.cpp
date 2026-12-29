#include "Core/TreeCoreParams.h"

namespace PFT
{
	FTreeCoreParams::FTreeCoreParams()
	{
		Trunk.TaperCurve.FillLinear(1.0f, 0.14f);
		Crown.WidthProfileCurve.FillLinear(0.75f, 0.45f);

		// Level 0: Trunk
		Levels[0].BranchDensity = 0.70f;
		Levels[0].SplitAngleDeg = 38.0f;
		Levels[0].LengthDecay = 0.85f;
		Levels[0].Phototropism = 0.55f;
		Levels[0].GravitropismDroop = 0.04f;
		Levels[0].TipUpwardBias = 0.35f;
		Levels[0].BranchCollarFlare = 1.0f;
		Levels[0].LOD0RadialSegments = 20;

		// Level 1: Primary Scaffold Limbs
		Levels[1].BranchDensity = 0.65f;
		Levels[1].SplitAngleDeg = 48.0f;
		Levels[1].LengthDecay = 0.72f;
		Levels[1].Phototropism = 0.35f;
		Levels[1].GravitropismDroop = 0.16f;
		Levels[1].TipUpwardBias = 0.24f;
		Levels[1].BranchCollarFlare = 1.44f;
		Levels[1].LOD0RadialSegments = 14;

		// Level 2: Secondary Branches
		Levels[2].BranchDensity = 0.58f;
		Levels[2].SplitAngleDeg = 42.0f;
		Levels[2].LengthDecay = 0.68f;
		Levels[2].Phototropism = 0.30f;
		Levels[2].GravitropismDroop = 0.20f;
		Levels[2].TipUpwardBias = 0.26f;
		Levels[2].BranchCollarFlare = 1.32f;
		Levels[2].LOD0RadialSegments = 9;

		// Level 3: Terminal Twigs
		Levels[3].BranchDensity = 0.50f;
		Levels[3].SplitAngleDeg = 36.0f;
		Levels[3].LengthDecay = 0.58f;
		Levels[3].Phototropism = 0.38f;
		Levels[3].GravitropismDroop = 0.12f;
		Levels[3].TipUpwardBias = 0.32f;
		Levels[3].BranchCollarFlare = 1.18f;
		Levels[3].LOD0RadialSegments = 6;
	}

	FTreeCoreParams MakePresetParams(ETreeSpeciesPreset Preset)
	{
		FTreeCoreParams P;
		P.Preset = Preset;

		switch (Preset)
		{
		case ETreeSpeciesPreset::BroadleafOak:
		{
			// Centuries-old English / White Oak: massive gnarled scaffold boughs, sprawling 3D surface roots,
			// multi-lobe cloud canopy with sky gaps, deeply fissured bark, lobed oak leaf sprigs.
			P.Architecture = ETreeArchitectureModel::DecurrentMultiCrown;
			P.AgeNormalized = 0.80f;
			P.SelfPruningStrength = 0.50f;

			P.Trunk.TreeHeightCm = 1420.0f;
			P.Trunk.BaseRadiusCm = 56.0f;
			P.Trunk.CrownBaseRatio = 0.26f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.15f;
			P.Trunk.MinTipRadiusCm = 0.55f;
			P.Trunk.TrunkTwistDeg = 28.0f;
			P.Trunk.TrunkGnarliness = 0.24f;
			P.Trunk.KnotBumpStrength = 0.20f;
			P.Trunk.LOD0RadialSegments = 26;
			P.Trunk.BarkStyle = EBarkTextureStyle::FissuredBroadleaf;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::NaturalTapered;
			P.Trunk.BranchForm = EBranchFormStyle::NaturalForking;
			P.Trunk.BarkBaseColor = {0.135f, 0.104f, 0.079f};
			P.Trunk.MossColor = {0.042f, 0.082f, 0.022f};
			P.Trunk.BarkMossHeightRatio = 0.22f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 6;
			P.Root.FlareHeightRatio = 0.15f;
			P.Root.FlareRadiusMultiplier = 1.65f;
			P.Root.ButtressRidgeSharpness = 0.72f;
			P.Root.SurfaceRootCount = 6;
			P.Root.SurfaceRootReachMultiplier = 4.0f;
			P.Root.TerrainRootExtensionCm = 75.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 620.0f;
			P.Crown.CrownHeightCm = 940.0f;
			P.Crown.SubCrownLobeCount = 8;
			P.Crown.AttractorCount = 1050;
			P.Crown.AttractionRadiusCm = 270.0f;
			P.Crown.KillRadiusCm = 46.0f;
			P.Crown.StepLengthCm = 36.0f;
			P.Crown.MaxIterations = 105;

			P.Levels[1].SplitAngleDeg = 52.0f;
			P.Levels[1].GravitropismDroop = 0.20f;
			P.Levels[2].BranchDensity = 0.95f;
			P.Levels[2].GravitropismDroop = 0.22f;
			P.Levels[3].BranchDensity = 1.15f;
			P.Levels[3].TipUpwardBias = 0.30f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::OakLobedSprig;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 68.0f;
			P.Foliage.LeafWidthCm = 58.0f;
			P.Foliage.LeafCurlAmount = 0.24f;
			P.Foliage.LeafMidribFold = 0.18f;
			P.Foliage.CanopyNormalTransferWeight = 0.74f;
			P.Foliage.FoliageDensity = 0.96f;
			P.Foliage.FoliageDensityMinMultiplier = 0.72f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.32f;
			P.Foliage.CrownAiriness = 0.18f;
			P.Foliage.MinLightExposureForLeaves = 0.16f;
			P.Foliage.BlossomFruitRatio = 0.0f;
			P.Foliage.SummerLeafColor = {0.068f, 0.145f, 0.030f};
			P.Foliage.SpringLeafColor = {0.140f, 0.245f, 0.038f};
			P.Foliage.AutumnLeafColor = {0.390f, 0.125f, 0.014f};

			P.Wind.TrunkSwayAmplitude = 0.72f;
			P.Wind.BranchBendAmplitude = 1.00f;
			P.Wind.LeafFlutterAmplitude = 1.12f;

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 11.0f;
			P.Phenology.AutumnStartTempC = 14.5f;
			P.Phenology.LeafDropTempC = 3.0f;
			P.Phenology.SnowRetentionFactor = 0.85f;
			break;
		}
		case ETreeSpeciesPreset::AncientPine:
		{
			// Huangshan Cliff Pine (迎客松): sculptural S-curved leaning trunk, plated red-brown scaly bark,
			// dramatic horizontal sweeping limbs with flat tiered needle cloud-pads & visible bare undersides.
			P.Architecture = ETreeArchitectureModel::TieredCloudPine;
			P.AgeNormalized = 0.88f;
			P.SelfPruningStrength = 0.62f;
			P.EnvironmentalBias = {0.32f, 0.08f, 0.0f};

			P.Trunk.TreeHeightCm = 1320.0f;
			P.Trunk.BaseRadiusCm = 42.0f;
			P.Trunk.CrownBaseRatio = 0.42f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.08f;
			P.Trunk.MinTipRadiusCm = 0.60f;
			P.Trunk.TrunkTwistDeg = 48.0f;
			P.Trunk.TrunkGnarliness = 0.34f;
			P.Trunk.KnotBumpStrength = 0.24f;
			P.Trunk.LOD0RadialSegments = 22;
			P.Trunk.BarkStyle = EBarkTextureStyle::PlatedConifer;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::TwistedGnarled;
			P.Trunk.BranchForm = EBranchFormStyle::SweepingHorizontal;
			P.Trunk.BarkUVTilingPerMeter = 0.72f;
			P.Trunk.BarkBaseColor = {0.227f, 0.133f, 0.102f};
			P.Trunk.MossColor = {0.04f, 0.075f, 0.025f};
			P.Trunk.BarkMossHeightRatio = 0.16f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 5;
			P.Root.FlareHeightRatio = 0.14f;
			P.Root.FlareRadiusMultiplier = 1.60f;
			P.Root.SurfaceRootCount = 5;
			P.Root.SurfaceRootReachMultiplier = 4.2f;
			P.Root.TerrainRootExtensionCm = 95.0f;

			P.Crown.Shape = ECrownEnvelopeShape::CliffLeaning;
			P.Crown.CrownRadiusCm = 540.0f;
			P.Crown.CrownHeightCm = 800.0f;
			P.Crown.WhorlTierCount = 10;
			P.Crown.CrownAsymmetryOffsetCm = {240.0f, 45.0f};
			P.Crown.AttractorCount = 720;
			P.Crown.AttractionRadiusCm = 240.0f;
			P.Crown.KillRadiusCm = 44.0f;
			P.Crown.StepLengthCm = 34.0f;
			P.Crown.MaxIterations = 90;

			P.Levels[1].SplitAngleDeg = 76.0f;
			P.Levels[1].Phototropism = 0.10f;
			P.Levels[1].GravitropismDroop = 0.22f;
			P.Levels[1].TipUpwardBias = 0.45f;
			P.Levels[2].BranchDensity = 0.85f;
			P.Levels[3].BranchDensity = 0.95f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::ConiferNeedleCluster;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::PineNeedleFan;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 70.0f;
			P.Foliage.LeafWidthCm = 74.0f;
			P.Foliage.LeafCurlAmount = 0.14f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.00f;
			P.Foliage.FoliageDensityMinMultiplier = 0.78f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.26f;
			P.Foliage.CrownAiriness = 0.16f;
			P.Foliage.MinLightExposureForLeaves = 0.15f;
			P.Foliage.SummerLeafColor = {0.045f, 0.105f, 0.036f};
			P.Foliage.SpringLeafColor = {0.068f, 0.145f, 0.042f};
			P.Foliage.AutumnLeafColor = {0.045f, 0.102f, 0.035f};

			P.Wind.TrunkSwayAmplitude = 0.68f;
			P.Wind.BranchBendAmplitude = 0.92f;
			P.Wind.LeafFlutterAmplitude = 0.96f;

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = 6.0f;
			P.Phenology.AutumnStartTempC = 4.0f;
			P.Phenology.LeafDropTempC = -28.0f;
			P.Phenology.SnowRetentionFactor = 1.55f;
			break;
		}
		case ETreeSpeciesPreset::AncientBanyan:
		{
			// Ancient Banyan (古榕): multi-stem fused fluted trunk, dramatic sprawling 3D surface roots,
			// vertical hanging aerial prop roots descending from thick horizontal boughs, glossy deep canopy.
			P.Architecture = ETreeArchitectureModel::AncientBanyanAerial;
			P.AgeNormalized = 0.96f;
			P.SelfPruningStrength = 0.38f;

			P.Trunk.TreeHeightCm = 1220.0f;
			P.Trunk.BaseRadiusCm = 74.0f;
			P.Trunk.CrownBaseRatio = 0.22f;
			P.Trunk.MainStemCount = 2;
			P.Trunk.PipeModelExponent = 2.22f;
			P.Trunk.MinTipRadiusCm = 0.65f;
			P.Trunk.TrunkTwistDeg = 55.0f;
			P.Trunk.TrunkGnarliness = 0.34f;
			P.Trunk.KnotBumpStrength = 0.30f;
			P.Trunk.LOD0RadialSegments = 28;
			P.Trunk.BarkStyle = EBarkTextureStyle::FibrousAncient;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::FlutedColumnar;
			P.Trunk.BranchForm = EBranchFormStyle::NaturalForking;
			P.Trunk.BarkBaseColor = {0.189f, 0.145f, 0.097f};
			P.Trunk.MossColor = {0.035f, 0.078f, 0.022f};
			P.Trunk.BarkMossHeightRatio = 0.36f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 8;
			P.Root.FlareHeightRatio = 0.24f;
			P.Root.FlareRadiusMultiplier = 2.20f;
			P.Root.ButtressRidgeSharpness = 0.86f;
			P.Root.SurfaceRootCount = 8;
			P.Root.SurfaceRootReachMultiplier = 5.2f;
			P.Root.TerrainRootExtensionCm = 110.0f;

			P.Crown.Shape = ECrownEnvelopeShape::SpreadingBanyan;
			P.Crown.CrownRadiusCm = 780.0f;
			P.Crown.CrownHeightCm = 780.0f;
			P.Crown.SubCrownLobeCount = 9;
			P.Crown.AttractorCount = 1150;
			P.Crown.AttractionRadiusCm = 300.0f;
			P.Crown.KillRadiusCm = 50.0f;
			P.Crown.StepLengthCm = 38.0f;
			P.Crown.MaxIterations = 105;

			P.Levels[1].SplitAngleDeg = 60.0f;
			P.Levels[1].GravitropismDroop = 0.25f;
			P.Levels[2].BranchDensity = 1.00f;
			P.Levels[2].GravitropismDroop = 0.26f;
			P.Levels[3].BranchDensity = 1.15f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Opposite;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::BanyanLaurelSprig;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 66.0f;
			P.Foliage.LeafWidthCm = 58.0f;
			P.Foliage.LeafCurlAmount = 0.26f;
			P.Foliage.CanopyNormalTransferWeight = 0.78f;
			P.Foliage.FoliageDensity = 1.05f;
			P.Foliage.FoliageDensityMinMultiplier = 0.74f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.32f;
			P.Foliage.CrownAiriness = 0.14f;
			P.Foliage.MinLightExposureForLeaves = 0.14f;
			P.Foliage.AerialRootCount = 20;
			P.Foliage.SummerLeafColor = {0.048f, 0.122f, 0.028f};
			P.Foliage.SpringLeafColor = {0.095f, 0.185f, 0.036f};
			P.Foliage.AutumnLeafColor = {0.260f, 0.145f, 0.024f};

			P.Wind.TrunkSwayAmplitude = 0.55f;
			P.Wind.BranchBendAmplitude = 0.90f;
			P.Wind.LeafFlutterAmplitude = 1.08f;

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 14.0f;
			P.Phenology.AutumnStartTempC = 11.0f;
			P.Phenology.LeafDropTempC = 4.5f;
			P.Phenology.SnowRetentionFactor = 0.65f;
			break;
		}
		case ETreeSpeciesPreset::DeadwoodSapling:
		{
			// Weathered Deadwood Snag: twisted silver-gray bleached wood, jagged snapped boughs, sparse moss/twigs
			P.Architecture = ETreeArchitectureModel::WeatheredDeadwood;
			P.AgeNormalized = 0.65f;
			P.SelfPruningStrength = 0.78f;

			P.Trunk.TreeHeightCm = 860.0f;
			P.Trunk.BaseRadiusCm = 32.0f;
			P.Trunk.CrownBaseRatio = 0.30f;
			P.Trunk.PipeModelExponent = 2.08f;
			P.Trunk.MinTipRadiusCm = 0.85f;
			P.Trunk.TrunkTwistDeg = 62.0f;
			P.Trunk.TrunkGnarliness = 0.42f;
			P.Trunk.KnotBumpStrength = 0.32f;
			P.Trunk.LOD0RadialSegments = 18;
			P.Trunk.BarkStyle = EBarkTextureStyle::WeatheredDeadwood;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::TwistedGnarled;
			P.Trunk.BranchForm = EBranchFormStyle::NaturalForking;
			P.Trunk.BarkBaseColor = {0.355f, 0.310f, 0.273f};
			P.Trunk.MossColor = {0.055f, 0.085f, 0.032f};
			P.Trunk.BarkMossHeightRatio = 0.28f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 5;
			P.Root.FlareHeightRatio = 0.16f;
			P.Root.FlareRadiusMultiplier = 1.65f;
			P.Root.SurfaceRootCount = 5;
			P.Root.SurfaceRootReachMultiplier = 3.8f;
			P.Root.TerrainRootExtensionCm = 60.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Spherical;
			P.Crown.CrownRadiusCm = 340.0f;
			P.Crown.CrownHeightCm = 560.0f;
			P.Crown.SubCrownLobeCount = 4;
			P.Crown.AttractorCount = 320;
			P.Crown.AttractionRadiusCm = 190.0f;
			P.Crown.KillRadiusCm = 42.0f;
			P.Crown.StepLengthCm = 32.0f;
			P.Crown.MaxIterations = 65;

			P.Levels[2].BranchDensity = 0.35f;
			P.Levels[3].BranchDensity = 0.22f;
			P.Foliage.bGenerateFoliage = false; // Authentic deadwood snag
			P.Foliage.FoliageDensity = 0.0f;
			P.Foliage.FoliageDensityMinMultiplier = 0.0f;
			P.Foliage.FoliageDensityMaxMultiplier = 0.0f;
			P.Wind.TrunkSwayAmplitude = 0.55f;
			P.Wind.BranchBendAmplitude = 0.72f;
			P.Wind.LeafFlutterAmplitude = 0.0f;
			P.Phenology.DefaultVitality = 0.15f;
			P.Phenology.SnowRetentionFactor = 0.70f;
			break;
		}
		case ETreeSpeciesPreset::JapaneseMaple:
		{
			// Japanese Red Maple (鸡爪槭/红枫): graceful sculpted low-branching tiered dome,
			// 5-lobed palmate serrated maple sprigs, brilliant crimson-scarlet autumn glory.
			P.Architecture = ETreeArchitectureModel::DecurrentMultiCrown;
			P.AgeNormalized = 0.72f;
			P.SelfPruningStrength = 0.52f;

			P.Trunk.TreeHeightCm = 880.0f;
			P.Trunk.BaseRadiusCm = 28.0f;
			P.Trunk.CrownBaseRatio = 0.24f;
			P.Trunk.MainStemCount = 2;
			P.Trunk.PipeModelExponent = 2.12f;
			P.Trunk.MinTipRadiusCm = 0.45f;
			P.Trunk.TrunkTwistDeg = 30.0f;
			P.Trunk.TrunkGnarliness = 0.28f;
			P.Trunk.KnotBumpStrength = 0.14f;
			P.Trunk.LOD0RadialSegments = 18;
			P.Trunk.BarkStyle = EBarkTextureStyle::SmoothMaple;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::MultiStemClump;
			P.Trunk.BranchForm = EBranchFormStyle::NaturalForking;
			P.Trunk.BarkBaseColor = {0.229f, 0.193f, 0.139f};
			P.Trunk.MossColor = {0.045f, 0.090f, 0.025f};
			P.Trunk.BarkMossHeightRatio = 0.24f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 5;
			P.Root.FlareHeightRatio = 0.14f;
			P.Root.FlareRadiusMultiplier = 1.55f;
			P.Root.SurfaceRootCount = 5;
			P.Root.SurfaceRootReachMultiplier = 3.5f;
			P.Root.TerrainRootExtensionCm = 55.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 480.0f;
			P.Crown.CrownHeightCm = 620.0f;
			P.Crown.SubCrownLobeCount = 7;
			P.Crown.AttractorCount = 860;
			P.Crown.AttractionRadiusCm = 220.0f;
			P.Crown.KillRadiusCm = 38.0f;
			P.Crown.StepLengthCm = 28.0f;
			P.Crown.MaxIterations = 95;

			P.Levels[1].SplitAngleDeg = 54.0f;
			P.Levels[1].GravitropismDroop = 0.22f;
			P.Levels[2].BranchDensity = 1.05f;
			P.Levels[2].GravitropismDroop = 0.24f;
			P.Levels[3].BranchDensity = 1.35f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Opposite;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::MaplePalmateSprig;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 62.0f;
			P.Foliage.LeafWidthCm = 56.0f;
			P.Foliage.LeafCurlAmount = 0.22f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.02f;
			P.Foliage.FoliageDensityMinMultiplier = 0.72f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.32f;
			P.Foliage.CrownAiriness = 0.14f;
			P.Foliage.MinLightExposureForLeaves = 0.14f;
			// Distinct ornamental reddish-green summer -> glowing scarlet-crimson autumn!
			P.Foliage.SummerLeafColor = {0.185f, 0.048f, 0.020f};
			P.Foliage.SpringLeafColor = {0.310f, 0.062f, 0.022f};
			P.Foliage.AutumnLeafColor = {0.560f, 0.038f, 0.008f};

			P.Wind.TrunkSwayAmplitude = 0.90f;
			P.Wind.BranchBendAmplitude = 1.15f;
			P.Wind.LeafFlutterAmplitude = 1.25f;

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 10.0f;
			P.Phenology.AutumnStartTempC = 16.0f;
			P.Phenology.LeafDropTempC = 3.5f;
			P.Phenology.SnowRetentionFactor = 0.80f;
			break;
		}
		case ETreeSpeciesPreset::AlpineSpruce:
		{
			// Tall Alpine Norway Spruce / Douglas Fir (高山云杉): razor-straight monopodial leader trunk,
			// 15 symmetrical-yet-organic radial branch whorls drooping & curving up at tips, pointed spire.
			P.Architecture = ETreeArchitectureModel::ExcurrentWhorlConifer;
			P.AgeNormalized = 0.80f;
			P.SelfPruningStrength = 0.35f;

			P.Trunk.TreeHeightCm = 1780.0f;
			P.Trunk.BaseRadiusCm = 38.0f;
			P.Trunk.CrownBaseRatio = 0.11f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.06f;
			P.Trunk.MinTipRadiusCm = 0.45f;
			P.Trunk.TrunkTwistDeg = 18.0f;
			P.Trunk.TrunkGnarliness = 0.07f;
			P.Trunk.KnotBumpStrength = 0.14f;
			P.Trunk.LOD0RadialSegments = 18;
			P.Trunk.BarkStyle = EBarkTextureStyle::ScalySpruce;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::NaturalTapered;
			P.Trunk.BranchForm = EBranchFormStyle::SweepingHorizontal;
			P.Trunk.BarkUVTilingPerMeter = 0.75f;
			P.Trunk.BarkBaseColor = {0.164f, 0.119f, 0.100f};
			P.Trunk.MossColor = {0.035f, 0.072f, 0.022f};
			P.Trunk.BarkMossHeightRatio = 0.14f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 5;
			P.Root.FlareHeightRatio = 0.10f;
			P.Root.FlareRadiusMultiplier = 1.50f;
			P.Root.SurfaceRootCount = 5;
			P.Root.SurfaceRootReachMultiplier = 3.4f;
			P.Root.TerrainRootExtensionCm = 80.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Conical;
			P.Crown.CrownRadiusCm = 410.0f;
			P.Crown.CrownHeightCm = 1580.0f;
			P.Crown.WhorlTierCount = 22;
			P.Crown.StepLengthCm = 36.0f;

			P.Levels[1].SplitAngleDeg = 74.0f;
			P.Levels[1].GravitropismDroop = 0.34f;
			P.Levels[1].TipUpwardBias = 0.42f;
			P.Levels[2].BranchDensity = 0.95f;
			P.Levels[3].BranchDensity = 1.05f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::ConiferNeedleCluster;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::SpruceNeedleSpray;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 1;
			P.Foliage.LeafLengthCm = 66.0f;
			P.Foliage.LeafWidthCm = 56.0f;
			P.Foliage.LeafCurlAmount = 0.18f;
			P.Foliage.CanopyNormalTransferWeight = 0.68f;
			P.Foliage.FoliageDensity = 1.05f;
			P.Foliage.FoliageDensityMinMultiplier = 0.78f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.26f;
			P.Foliage.CrownAiriness = 0.14f;
			P.Foliage.MinLightExposureForLeaves = 0.12f;
			P.Foliage.SummerLeafColor = {0.038f, 0.098f, 0.036f};
			P.Foliage.SpringLeafColor = {0.060f, 0.135f, 0.042f};
			P.Foliage.AutumnLeafColor = {0.038f, 0.095f, 0.035f};

			P.Wind.TrunkSwayAmplitude = 0.82f;
			P.Wind.BranchBendAmplitude = 0.98f;
			P.Wind.LeafFlutterAmplitude = 0.90f;

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = 5.0f;
			P.Phenology.AutumnStartTempC = 2.0f;
			P.Phenology.LeafDropTempC = -35.0f;
			P.Phenology.SnowRetentionFactor = 1.75f;
			break;
		}
		case ETreeSpeciesPreset::WeepingWillow:
		{
			// Weeping Willow (江南垂柳): stout leaning fissured trunk, wide graceful fountain arches,
			// dense 3-4m long vertical cascading emerald foliage curtains!
			P.Architecture = ETreeArchitectureModel::PendulousWeeping;
			P.AgeNormalized = 0.80f;
			P.SelfPruningStrength = 0.42f;

			P.Trunk.TreeHeightCm = 1280.0f;
			P.Trunk.BaseRadiusCm = 52.0f;
			P.Trunk.CrownBaseRatio = 0.25f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.14f;
			P.Trunk.MinTipRadiusCm = 0.35f;
			P.Trunk.TrunkTwistDeg = 32.0f;
			P.Trunk.TrunkGnarliness = 0.26f;
			P.Trunk.KnotBumpStrength = 0.22f;
			P.Trunk.LOD0RadialSegments = 22;
			P.Trunk.BarkStyle = EBarkTextureStyle::RopeyWillow;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::NaturalTapered;
			P.Trunk.BranchForm = EBranchFormStyle::DroopingArch;
			P.Trunk.BarkBaseColor = {0.118f, 0.094f, 0.066f};
			P.Trunk.MossColor = {0.048f, 0.095f, 0.026f};
			P.Trunk.BarkMossHeightRatio = 0.28f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 6;
			P.Root.FlareHeightRatio = 0.16f;
			P.Root.FlareRadiusMultiplier = 1.72f;
			P.Root.SurfaceRootCount = 6;
			P.Root.SurfaceRootReachMultiplier = 4.2f;
			P.Root.TerrainRootExtensionCm = 75.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 580.0f;
			P.Crown.CrownHeightCm = 860.0f;
			P.Crown.SubCrownLobeCount = 6;
			P.Crown.AttractorCount = 650;
			P.Crown.AttractionRadiusCm = 260.0f;
			P.Crown.KillRadiusCm = 52.0f;
			P.Crown.StepLengthCm = 38.0f;
			P.Crown.MaxIterations = 80;

			P.Levels[1].SplitAngleDeg = 46.0f;
			P.Levels[1].GravitropismDroop = 0.28f;
			P.Levels[2].BranchDensity = 1.00f;
			P.Levels[2].GravitropismDroop = 0.45f;
			P.Levels[3].BranchDensity = 1.45f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Alternate;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::WillowHangingFrond;
			P.Foliage.LeavesPerNode = 4;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 88.0f;
			P.Foliage.LeafWidthCm = 42.0f;
			P.Foliage.WeepingCurtainLengthCm = 420.0f;
			P.Foliage.CanopyNormalTransferWeight = 0.65f;
			P.Foliage.FoliageDensity = 0.98f;
			P.Foliage.FoliageDensityMinMultiplier = 0.72f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.32f;
			P.Foliage.CrownAiriness = 0.18f;
			P.Foliage.MinLightExposureForLeaves = 0.14f;
			P.Foliage.SummerLeafColor = {0.095f, 0.195f, 0.038f};
			P.Foliage.SpringLeafColor = {0.165f, 0.275f, 0.042f};
			P.Foliage.AutumnLeafColor = {0.420f, 0.285f, 0.025f};

			P.Wind.TrunkSwayAmplitude = 1.15f;
			P.Wind.BranchBendAmplitude = 1.45f;
			P.Wind.LeafFlutterAmplitude = 1.38f;

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 9.0f;
			P.Phenology.AutumnStartTempC = 13.5f;
			P.Phenology.LeafDropTempC = 2.0f;
			P.Phenology.SnowRetentionFactor = 0.65f;
			break;
		}
		case ETreeSpeciesPreset::SilverBirch:
		{
			// Silver Birch (多干白桦): slender multi-stem chalk-white peeling papery bark with dark horizontal lenticels,
			// airy delicate fine twigs, luminous golden-yellow autumn foliage!
			P.Architecture = ETreeArchitectureModel::MultiStemSlender;
			P.AgeNormalized = 0.70f;
			P.SelfPruningStrength = 0.55f;

			P.Trunk.TreeHeightCm = 1480.0f;
			P.Trunk.BaseRadiusCm = 20.0f;
			P.Trunk.CrownBaseRatio = 0.34f;
			P.Trunk.MainStemCount = 3;
			P.Trunk.PipeModelExponent = 2.10f;
			P.Trunk.MinTipRadiusCm = 0.35f;
			P.Trunk.TrunkTwistDeg = 14.0f;
			P.Trunk.TrunkGnarliness = 0.14f;
			P.Trunk.KnotBumpStrength = 0.08f;
			P.Trunk.LOD0RadialSegments = 18;
			P.Trunk.BarkStyle = EBarkTextureStyle::PeelingBirch;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::MultiStemClump;
			P.Trunk.BranchForm = EBranchFormStyle::DroopingArch;
			P.Trunk.BarkBaseColor = {0.599f, 0.562f, 0.500f}; // Chalk-white birch bark (darkened at crevices by texture!)
			P.Trunk.MossColor = {0.045f, 0.075f, 0.025f};
			P.Trunk.BarkMossHeightRatio = 0.12f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 4;
			P.Root.FlareHeightRatio = 0.10f;
			P.Root.FlareRadiusMultiplier = 1.42f;
			P.Root.SurfaceRootCount = 4;
			P.Root.SurfaceRootReachMultiplier = 2.8f;
			P.Root.TerrainRootExtensionCm = 55.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Spherical;
			P.Crown.CrownRadiusCm = 390.0f;
			P.Crown.CrownHeightCm = 960.0f;
			P.Crown.SubCrownLobeCount = 6;
			P.Crown.AttractorCount = 920;
			P.Crown.AttractionRadiusCm = 220.0f;
			P.Crown.KillRadiusCm = 38.0f;
			P.Crown.StepLengthCm = 30.0f;
			P.Crown.MaxIterations = 92;

			P.Levels[1].SplitAngleDeg = 38.0f;
			P.Levels[1].Phototropism = 0.45f;
			P.Levels[1].GravitropismDroop = 0.14f;
			P.Levels[2].BranchDensity = 1.15f;
			P.Levels[2].GravitropismDroop = 0.28f;
			P.Levels[3].BranchDensity = 1.55f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Alternate;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::BirchSerratedSprig;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 62.0f;
			P.Foliage.LeafWidthCm = 54.0f;
			P.Foliage.CanopyNormalTransferWeight = 0.70f;
			P.Foliage.FoliageDensity = 1.04f;
			P.Foliage.FoliageDensityMinMultiplier = 0.72f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.32f;
			P.Foliage.CrownAiriness = 0.12f;
			P.Foliage.MinLightExposureForLeaves = 0.12f;
			P.Foliage.SummerLeafColor = {0.088f, 0.180f, 0.034f};
			P.Foliage.SpringLeafColor = {0.155f, 0.265f, 0.042f};
			P.Foliage.AutumnLeafColor = {0.580f, 0.385f, 0.018f}; // Luminous birch gold!

			P.Wind.TrunkSwayAmplitude = 1.28f;
			P.Wind.BranchBendAmplitude = 1.35f;
			P.Wind.LeafFlutterAmplitude = 1.42f;

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 8.5f;
			P.Phenology.AutumnStartTempC = 14.0f;
			P.Phenology.LeafDropTempC = 2.0f;
			P.Phenology.SnowRetentionFactor = 0.70f;
			break;
		}
		case ETreeSpeciesPreset::SakuraCherry:
		{
			// Japanese Sakura / Cherry Blossom (重瓣樱花): dark horizontal-lenticel trunk,
			// wide graceful arching umbrella boughs covered in dense clouds of pink-white spring blossoms!
			P.Architecture = ETreeArchitectureModel::ArchingOrnamental;
			P.AgeNormalized = 0.78f;
			P.SelfPruningStrength = 0.48f;

			P.Trunk.TreeHeightCm = 1020.0f;
			P.Trunk.BaseRadiusCm = 38.0f;
			P.Trunk.CrownBaseRatio = 0.25f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.12f;
			P.Trunk.MinTipRadiusCm = 0.45f;
			P.Trunk.TrunkTwistDeg = 22.0f;
			P.Trunk.TrunkGnarliness = 0.22f;
			P.Trunk.KnotBumpStrength = 0.16f;
			P.Trunk.LOD0RadialSegments = 22;
			P.Trunk.BarkStyle = EBarkTextureStyle::CherryLenticel;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::NaturalTapered;
			P.Trunk.BranchForm = EBranchFormStyle::DroopingArch;
			P.Trunk.BarkBaseColor = {0.123f, 0.066f, 0.048f}; // Dark cherry mahogany bark
			P.Trunk.MossColor = {0.042f, 0.080f, 0.025f};
			P.Trunk.BarkMossHeightRatio = 0.18f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 5;
			P.Root.FlareHeightRatio = 0.14f;
			P.Root.FlareRadiusMultiplier = 1.58f;
			P.Root.SurfaceRootCount = 5;
			P.Root.SurfaceRootReachMultiplier = 3.5f;
			P.Root.TerrainRootExtensionCm = 60.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 580.0f;
			P.Crown.CrownHeightCm = 680.0f;
			P.Crown.SubCrownLobeCount = 8;
			P.Crown.AttractorCount = 920;
			P.Crown.AttractionRadiusCm = 240.0f;
			P.Crown.KillRadiusCm = 42.0f;
			P.Crown.StepLengthCm = 32.0f;
			P.Crown.MaxIterations = 95;

			P.Levels[1].SplitAngleDeg = 54.0f;
			P.Levels[1].GravitropismDroop = 0.22f;
			P.Levels[2].BranchDensity = 1.00f;
			P.Levels[2].GravitropismDroop = 0.26f;
			P.Levels[3].BranchDensity = 1.30f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::SakuraBlossomSprig;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 66.0f;
			P.Foliage.LeafWidthCm = 58.0f;
			P.Foliage.CanopyNormalTransferWeight = 0.78f;
			P.Foliage.FoliageDensity = 1.08f;
			P.Foliage.FoliageDensityMinMultiplier = 0.72f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.32f;
			P.Foliage.CrownAiriness = 0.12f;
			P.Foliage.MinLightExposureForLeaves = 0.14f;
			P.Foliage.BlossomFruitRatio = 0.0f; // Blossoms are baked richly right into the SakuraBlossomSprig atlas!
			// Spring: luminous Yoshino sakura pink-white, Summer: fresh cherry green, Autumn: warm burnt-orange!
			P.Foliage.SpringLeafColor = {0.85f, 0.45f, 0.54f};
			P.Foliage.SummerLeafColor = {0.075f, 0.155f, 0.035f};
			P.Foliage.AutumnLeafColor = {0.440f, 0.120f, 0.018f};
			P.Foliage.BlossomFruitColor = {0.82f, 0.46f, 0.54f};

			P.Wind.TrunkSwayAmplitude = 0.92f;
			P.Wind.BranchBendAmplitude = 1.15f;
			P.Wind.LeafFlutterAmplitude = 1.25f;

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 10.5f;
			P.Phenology.AutumnStartTempC = 14.5f;
			P.Phenology.LeafDropTempC = 3.0f;
			P.Phenology.BlossomPeakDay = 100.0f;
			P.Phenology.SnowRetentionFactor = 0.85f;
			break;
		}
		case ETreeSpeciesPreset::ColossalSacredPine:
		{
			// Mythic Colossal Ancient Dragon Pine (太古擎天迎客神松): 540m soaring gnarled dragon-curved
			// twin-leader trunk, massive 130m+ sprawling dragon buttress roots, 20 sweeping asymmetric
			// horizontal Huangshan pine boughs with layered feathery needle-cloud pads & immortal evergreen foliage.
			P.Architecture = ETreeArchitectureModel::ColossalDragonPine;
			P.AgeNormalized = 1.0f;
			P.SelfPruningStrength = 0.25f;
			P.EnvironmentalBias = {0.28f, -0.14f, 0.0f};

			P.Trunk.TreeHeightCm = 58000.0f;    // 580 meters tall!
			P.Trunk.BaseRadiusCm = 3800.0f;     // 38m radius (76m base diameter!)
			P.Trunk.CrownBaseRatio = 0.27f;     // Clean architectural clearance above Sovereign Palace!
			P.Trunk.MainStemCount = 2;          // Dramatic co-dominant twin-forked ancient summit!
			P.Trunk.PipeModelExponent = 2.08f;
			P.Trunk.MinTipRadiusCm = 46.0f;
			P.Trunk.TrunkTwistDeg = 92.0f;
			P.Trunk.TrunkGnarliness = 0.46f;
			P.Trunk.KnotBumpStrength = 0.38f;
			P.Trunk.LOD0RadialSegments = 28;
			P.Trunk.BarkStyle = EBarkTextureStyle::PlatedConifer;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::TwistedGnarled;
			P.Trunk.BranchForm = EBranchFormStyle::SweepingHorizontal;
			P.Trunk.BarkUVTilingPerMeter = 0.16f;
			P.Trunk.BarkBaseColor = {0.165f, 0.098f, 0.068f};
			P.Trunk.MossColor = {0.036f, 0.074f, 0.024f};
			P.Trunk.BarkMossHeightRatio = 0.24f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 10;
			P.Root.FlareHeightRatio = 0.19f;
			P.Root.FlareRadiusMultiplier = 2.05f;
			P.Root.ButtressRidgeSharpness = 0.86f;
			P.Root.RootNoiseAmplitude = 0.25f;
			P.Root.SurfaceRootCount = 14;
			P.Root.SurfaceRootReachMultiplier = 4.0f;
			P.Root.TerrainRootExtensionCm = 3600.0f;

			P.Crown.Shape = ECrownEnvelopeShape::CliffLeaning;
			P.Crown.CrownRadiusCm = 29000.0f;   // 290m radius (~620m sprawling dragon span!)
			P.Crown.CrownHeightCm = 43000.0f;
			P.Crown.WhorlTierCount = 22;
			P.Crown.CrownAsymmetryOffsetCm = {5400.0f, -1200.0f};
			P.Crown.StepLengthCm = 1500.0f;     // 15m skeleton stride

			P.Levels[0].LOD0RadialSegments = 28;
			P.Levels[1].SplitAngleDeg = 74.0f;
			P.Levels[1].Phototropism = 0.20f;
			P.Levels[1].GravitropismDroop = 0.22f;
			P.Levels[1].TipUpwardBias = 0.52f;
			P.Levels[1].BranchCollarFlare = 1.42f;
			P.Levels[1].LOD0RadialSegments = 14;
			P.Levels[2].LOD0RadialSegments = 8;
			P.Levels[3].LOD0RadialSegments = 5;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::ConiferNeedleCluster;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::PineNeedleFan;
			P.Foliage.LeavesPerNode = 7;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 2350.0f;   // 23.5m sweeping feathery needle-fan clusters
			P.Foliage.LeafWidthCm = 2650.0f;
			P.Foliage.LeafCurlAmount = 0.20f;
			P.Foliage.LeafMidribFold = 0.16f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.12f;
			P.Foliage.CrownAiriness = 0.22f;
			P.Foliage.MinLightExposureForLeaves = 0.22f;
			P.Foliage.SummerLeafColor = {0.036f, 0.095f, 0.034f};
			P.Foliage.SpringLeafColor = {0.056f, 0.132f, 0.040f};
			P.Foliage.AutumnLeafColor = {0.036f, 0.092f, 0.033f};

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = 5.0f;
			P.Phenology.AutumnStartTempC = 2.0f;
			P.Phenology.LeafDropTempC = -40.0f;
			P.Phenology.SnowRetentionFactor = 1.65f;
			break;
		}
		case ETreeSpeciesPreset::GinkgoBiloba:
		{
			// Ginkgo Biloba (金秋银杏): upright slightly irregular pyramidal crown with sparse airy tiered limbs,
			// deeply corky gray-brown ridged bark, luminous notched fan leaves turning brilliant golden-yellow in autumn!
			P.Architecture = ETreeArchitectureModel::AiryFanDeciduous;
			P.AgeNormalized = 0.80f;
			P.SelfPruningStrength = 0.56f;

			P.Trunk.TreeHeightCm = 1520.0f;
			P.Trunk.BaseRadiusCm = 42.0f;
			P.Trunk.CrownBaseRatio = 0.28f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.12f;
			P.Trunk.MinTipRadiusCm = 0.50f;
			P.Trunk.TrunkTwistDeg = 22.0f;
			P.Trunk.TrunkGnarliness = 0.14f;
			P.Trunk.KnotBumpStrength = 0.18f;
			P.Trunk.LOD0RadialSegments = 20;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::NaturalTapered;
			P.Trunk.BranchForm = EBranchFormStyle::SweepingHorizontal;
			P.Trunk.BarkStyle = EBarkTextureStyle::GinkgoRidged;
			P.Trunk.BarkBaseColor = {0.137f, 0.119f, 0.091f};
			P.Trunk.MossColor = {0.045f, 0.085f, 0.024f};
			P.Trunk.BarkMossHeightRatio = 0.18f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 5;
			P.Root.FlareHeightRatio = 0.14f;
			P.Root.FlareRadiusMultiplier = 1.62f;
			P.Root.SurfaceRootCount = 5;
			P.Root.SurfaceRootReachMultiplier = 3.6f;
			P.Root.TerrainRootExtensionCm = 70.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Conical;
			P.Crown.CrownRadiusCm = 460.0f;
			P.Crown.CrownHeightCm = 1120.0f;
			P.Crown.WhorlTierCount = 10;
			P.Crown.SubCrownLobeCount = 6;
			P.Crown.StepLengthCm = 34.0f;

			P.Levels[1].SplitAngleDeg = 46.0f;
			P.Levels[1].Phototropism = 0.42f;
			P.Levels[1].GravitropismDroop = 0.10f;
			P.Levels[1].TipUpwardBias = 0.36f;
			P.Levels[2].BranchDensity = 0.72f;
			P.Levels[3].BranchDensity = 0.78f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::GinkgoFanSprig;
			P.Foliage.LeavesPerNode = 6;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 74.0f;
			P.Foliage.LeafWidthCm = 72.0f;
			P.Foliage.LeafCurlAmount = 0.18f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.22f;
			P.Foliage.FoliageDensityMinMultiplier = 0.68f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.28f;
			P.Foliage.CrownAiriness = 0.12f;
			P.Foliage.MinLightExposureForLeaves = 0.10f;
			P.Foliage.SummerLeafColor = {0.115f, 0.220f, 0.036f};
			P.Foliage.SpringLeafColor = {0.190f, 0.305f, 0.048f};
			P.Foliage.AutumnLeafColor = {0.720f, 0.480f, 0.024f};

			P.Wind.TrunkSwayAmplitude = 0.95f;
			P.Wind.BranchBendAmplitude = 1.05f;
			P.Wind.LeafFlutterAmplitude = 1.25f;

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 10.5f;
			P.Phenology.AutumnStartTempC = 15.5f;
			P.Phenology.LeafDropTempC = 2.5f;
			P.Phenology.SnowRetentionFactor = 0.75f;
			break;
		}
		case ETreeSpeciesPreset::MediterraneanCypress:
		{
			// Mediterranean / Italian Cypress (意大利柱柏): unmistakable tall narrow flame/column silhouette,
			// steeply ascending trunk-hugging branches, vertical shreddy silver-brown bark, deep feathery scale sprays.
			P.Architecture = ETreeArchitectureModel::FastigiateColumnar;
			P.AgeNormalized = 0.82f;
			P.SelfPruningStrength = 0.30f;

			P.Trunk.TreeHeightCm = 1650.0f;
			P.Trunk.BaseRadiusCm = 28.0f;
			P.Trunk.CrownBaseRatio = 0.10f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.08f;
			P.Trunk.MinTipRadiusCm = 0.45f;
			P.Trunk.TrunkTwistDeg = 16.0f;
			P.Trunk.TrunkGnarliness = 0.06f;
			P.Trunk.KnotBumpStrength = 0.12f;
			P.Trunk.LOD0RadialSegments = 18;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::NaturalTapered;
			P.Trunk.BranchForm = EBranchFormStyle::FastigiateUpward;
			P.Trunk.BarkStyle = EBarkTextureStyle::CypressShreddy;
			P.Trunk.BarkUVTilingPerMeter = 0.68f;
			P.Trunk.BarkBaseColor = {0.173f, 0.136f, 0.104f};
			P.Trunk.MossColor = {0.036f, 0.070f, 0.024f};
			P.Trunk.BarkMossHeightRatio = 0.12f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 5;
			P.Root.FlareHeightRatio = 0.09f;
			P.Root.FlareRadiusMultiplier = 1.42f;
			P.Root.SurfaceRootCount = 4;
			P.Root.SurfaceRootReachMultiplier = 2.8f;
			P.Root.TerrainRootExtensionCm = 65.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Conical;
			P.Crown.CrownRadiusCm = 175.0f;
			P.Crown.CrownHeightCm = 1480.0f;
			P.Crown.WhorlTierCount = 28;
			P.Crown.StepLengthCm = 34.0f;

			P.Levels[1].SplitAngleDeg = 18.0f;
			P.Levels[1].Phototropism = 0.85f;
			P.Levels[1].GravitropismDroop = 0.04f;
			P.Levels[1].TipUpwardBias = 0.72f;
			P.Levels[2].BranchDensity = 1.00f;
			P.Levels[3].BranchDensity = 1.20f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::ConiferNeedleCluster;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::CypressScaleSpray;
			P.Foliage.LeavesPerNode = 6;
			P.Foliage.MinFoliageBranchLevel = 1;
			P.Foliage.LeafLengthCm = 78.0f;
			P.Foliage.LeafWidthCm = 68.0f;
			P.Foliage.LeafCurlAmount = 0.16f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.50f;
			P.Foliage.FoliageDensityMinMultiplier = 0.80f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.24f;
			P.Foliage.CrownAiriness = 0.06f;
			P.Foliage.MinLightExposureForLeaves = 0.05f;
			P.Foliage.SummerLeafColor = {0.036f, 0.090f, 0.042f};
			P.Foliage.SpringLeafColor = {0.052f, 0.122f, 0.048f};
			P.Foliage.AutumnLeafColor = {0.036f, 0.088f, 0.040f};

			P.Wind.TrunkSwayAmplitude = 1.20f;
			P.Wind.BranchBendAmplitude = 0.90f;
			P.Wind.LeafFlutterAmplitude = 0.95f;

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = 6.0f;
			P.Phenology.AutumnStartTempC = 3.0f;
			P.Phenology.LeafDropTempC = -20.0f;
			P.Phenology.SnowRetentionFactor = 0.90f;
			break;
		}
		case ETreeSpeciesPreset::SavannaAcacia:
		{
			// African Savanna Umbrella Thorn Acacia (非洲草原平顶金合欢): iconic tall bare V-forking limbs
			// spreading into an ultra-wide crisp flat-top umbrella layered with feathery airy bipinnate leaf pads!
			P.Architecture = ETreeArchitectureModel::FlatTopUmbrella;
			P.AgeNormalized = 0.85f;
			P.SelfPruningStrength = 0.58f;

			P.Trunk.TreeHeightCm = 1120.0f;
			P.Trunk.BaseRadiusCm = 42.0f;
			P.Trunk.CrownBaseRatio = 0.44f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.16f;
			P.Trunk.MinTipRadiusCm = 0.55f;
			P.Trunk.TrunkTwistDeg = 32.0f;
			P.Trunk.TrunkGnarliness = 0.24f;
			P.Trunk.KnotBumpStrength = 0.20f;
			P.Trunk.LOD0RadialSegments = 20;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::TwistedGnarled;
			P.Trunk.BranchForm = EBranchFormStyle::UmbrellaFlatTop;
			P.Trunk.BarkStyle = EBarkTextureStyle::AcaciaCracked;
			P.Trunk.BarkBaseColor = {0.060f, 0.043f, 0.030f};
			P.Trunk.MossColor = {0.060f, 0.072f, 0.025f};
			P.Trunk.BarkMossHeightRatio = 0.08f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 5;
			P.Root.FlareHeightRatio = 0.14f;
			P.Root.FlareRadiusMultiplier = 1.58f;
			P.Root.SurfaceRootCount = 5;
			P.Root.SurfaceRootReachMultiplier = 3.8f;
			P.Root.TerrainRootExtensionCm = 70.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 860.0f;
			P.Crown.CrownHeightCm = 420.0f;
			P.Crown.SubCrownLobeCount = 7;
			P.Crown.StepLengthCm = 36.0f;

			P.Levels[1].SplitAngleDeg = 60.0f;
			P.Levels[1].Phototropism = 0.28f;
			P.Levels[1].GravitropismDroop = 0.08f;
			P.Levels[1].TipUpwardBias = 0.20f;
			P.Levels[2].BranchDensity = 0.90f;
			P.Levels[3].BranchDensity = 1.10f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Alternate;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::AcaciaBipinnateSpray;
			P.Foliage.LeavesPerNode = 6;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 90.0f;
			P.Foliage.LeafWidthCm = 84.0f;
			P.Foliage.LeafCurlAmount = 0.12f;
			P.Foliage.CanopyNormalTransferWeight = 0.78f;
			P.Foliage.FoliageDensity = 1.30f;
			P.Foliage.FoliageDensityMinMultiplier = 0.68f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.28f;
			P.Foliage.CrownAiriness = 0.10f;
			P.Foliage.MinLightExposureForLeaves = 0.08f;
			P.Foliage.SummerLeafColor = {0.095f, 0.155f, 0.036f};
			P.Foliage.SpringLeafColor = {0.145f, 0.220f, 0.044f};
			P.Foliage.AutumnLeafColor = {0.420f, 0.260f, 0.040f};

			P.Wind.TrunkSwayAmplitude = 0.80f;
			P.Wind.BranchBendAmplitude = 1.10f;
			P.Wind.LeafFlutterAmplitude = 1.22f;

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 15.0f;
			P.Phenology.AutumnStartTempC = 10.0f;
			P.Phenology.LeafDropTempC = 2.0f;
			P.Phenology.SnowRetentionFactor = 0.35f;
			break;
		}
		case ETreeSpeciesPreset::TropicalCoconutPalm:
		{
			// Tropical Coconut Palm (热带椰子树): gracefully curving slender ringed trunk with leaf-scar ridges,
			// terminal crown rosette of 15 arching 3D feathered pinnate palm fronds + coconut cluster!
			P.Architecture = ETreeArchitectureModel::PalmRosette;
			P.AgeNormalized = 0.80f;
			P.SelfPruningStrength = 0.0f;

			P.Trunk.TreeHeightCm = 1380.0f;
			P.Trunk.BaseRadiusCm = 24.0f;
			P.Trunk.CrownBaseRatio = 0.90f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.0f;
			P.Trunk.MinTipRadiusCm = 13.5f;
			P.Trunk.TrunkTwistDeg = 8.0f;
			P.Trunk.TrunkGnarliness = 0.18f;
			P.Trunk.KnotBumpStrength = 0.08f;
			P.Trunk.LOD0RadialSegments = 18;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::RingedPalmStem;
			P.Trunk.BranchForm = EBranchFormStyle::PalmFrondRosette;
			P.Trunk.BarkStyle = EBarkTextureStyle::PalmRinged;
			P.Trunk.BarkUVTilingPerMeter = 0.72f;
			P.Trunk.BarkBaseColor = {0.179f, 0.139f, 0.096f};
			P.Trunk.MossColor = {0.060f, 0.085f, 0.032f};
			P.Trunk.BarkMossHeightRatio = 0.08f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 8;
			P.Root.FlareHeightRatio = 0.09f;
			P.Root.FlareRadiusMultiplier = 1.52f;
			P.Root.ButtressRidgeSharpness = 0.35f;
			P.Root.SurfaceRootCount = 0; // Authentic fibrous root-ball swell instead of oak buttress claws
			P.Root.TerrainRootExtensionCm = 65.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 460.0f;
			P.Crown.CrownHeightCm = 260.0f;
			P.Crown.WhorlTierCount = 16;
			P.Crown.CrownAsymmetryOffsetCm = {160.0f, 65.0f};
			P.Crown.StepLengthCm = 42.0f;
			P.Levels[2].BranchDensity = 0.0f;
			P.Levels[3].BranchDensity = 0.0f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Whorled;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::PalmFrond;
			P.Foliage.LeavesPerNode = 1;
			P.Foliage.MinFoliageBranchLevel = 1;
			P.Foliage.LeafLengthCm = 410.0f;
			P.Foliage.LeafWidthCm = 148.0f;
			P.Foliage.LeafCurlAmount = 0.45f;
			P.Foliage.LeafMidribFold = 0.36f;
			P.Foliage.CanopyNormalTransferWeight = 0.45f;
			P.Foliage.FoliageDensity = 1.0f;
			P.Foliage.FoliageDensityMinMultiplier = 0.80f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.25f;
			P.Foliage.CrownAiriness = 0.0f;
			P.Foliage.MinLightExposureForLeaves = 0.0f;
			P.Foliage.SummerLeafColor = {0.075f, 0.165f, 0.032f};
			P.Foliage.SpringLeafColor = {0.105f, 0.205f, 0.036f};
			P.Foliage.AutumnLeafColor = {0.095f, 0.165f, 0.032f};

			P.Wind.TrunkSwayAmplitude = 1.35f;
			P.Wind.BranchBendAmplitude = 1.50f;
			P.Wind.LeafFlutterAmplitude = 1.35f;

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = 18.0f;
			P.Phenology.AutumnStartTempC = 5.0f;
			P.Phenology.LeafDropTempC = -5.0f;
			P.Phenology.SnowRetentionFactor = 0.25f;
			break;
		}
		case ETreeSpeciesPreset::AncientBaobab:
		{
			// Ancient African Baobab (猴面包树): colossal swollen smooth elephant-skin bottle trunk tapering sharply
			// into stubby thick candelabra arms crowned with sparse airy digitate compound leaf tufts!
			P.Architecture = ETreeArchitectureModel::SwollenCandelabra;
			P.AgeNormalized = 0.94f;
			P.SelfPruningStrength = 0.48f;

			P.Trunk.TreeHeightCm = 1280.0f;
			P.Trunk.BaseRadiusCm = 128.0f;
			P.Trunk.CrownBaseRatio = 0.62f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.18f;
			P.Trunk.MinTipRadiusCm = 1.8f;
			P.Trunk.TrunkTwistDeg = 14.0f;
			P.Trunk.TrunkGnarliness = 0.14f;
			P.Trunk.KnotBumpStrength = 0.22f;
			P.Trunk.LOD0RadialSegments = 26;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::SwollenBottle;
			P.Trunk.BranchForm = EBranchFormStyle::CandelabraStubby;
			P.Trunk.BarkStyle = EBarkTextureStyle::BaobabSmoothBottle;
			P.Trunk.BarkUVTilingPerMeter = 0.38f;
			P.Trunk.BarkBaseColor = {0.246f, 0.204f, 0.165f};
			P.Trunk.MossColor = {0.065f, 0.075f, 0.035f};
			P.Trunk.BarkMossHeightRatio = 0.06f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 7;
			P.Root.FlareHeightRatio = 0.18f;
			P.Root.FlareRadiusMultiplier = 1.48f;
			P.Root.ButtressRidgeSharpness = 0.42f;
			P.Root.SurfaceRootCount = 5;
			P.Root.SurfaceRootReachMultiplier = 2.4f;
			P.Root.TerrainRootExtensionCm = 95.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 520.0f;
			P.Crown.CrownHeightCm = 460.0f;
			P.Crown.WhorlTierCount = 7;
			P.Crown.StepLengthCm = 38.0f;

			P.Levels[1].SplitAngleDeg = 48.0f;
			P.Levels[1].Phototropism = 0.48f;
			P.Levels[1].GravitropismDroop = 0.10f;
			P.Levels[1].TipUpwardBias = 0.46f;
			P.Levels[2].BranchDensity = 0.62f;
			P.Levels[3].BranchDensity = 0.65f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::BaobabCompoundSprig;
			P.Foliage.LeavesPerNode = 6;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 86.0f;
			P.Foliage.LeafWidthCm = 78.0f;
			P.Foliage.LeafCurlAmount = 0.22f;
			P.Foliage.CanopyNormalTransferWeight = 0.68f;
			P.Foliage.FoliageDensity = 1.20f;
			P.Foliage.FoliageDensityMinMultiplier = 0.68f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.28f;
			P.Foliage.CrownAiriness = 0.10f;
			P.Foliage.MinLightExposureForLeaves = 0.06f;
			P.Foliage.SummerLeafColor = {0.088f, 0.168f, 0.036f};
			P.Foliage.SpringLeafColor = {0.140f, 0.235f, 0.044f};
			P.Foliage.AutumnLeafColor = {0.380f, 0.240f, 0.032f};

			P.Wind.TrunkSwayAmplitude = 0.38f;
			P.Wind.BranchBendAmplitude = 0.65f;
			P.Wind.LeafFlutterAmplitude = 1.05f;

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 16.0f;
			P.Phenology.AutumnStartTempC = 11.0f;
			P.Phenology.LeafDropTempC = 3.0f;
			P.Phenology.SnowRetentionFactor = 0.35f;
			break;
		}
		case ETreeSpeciesPreset::CoastRedwood:
		{
			// Coast Redwood (北美海岸红杉): towering straight colossal fluted reddish-cinnamon trunk,
			// tall clean lower bole, airy layered horizontal flat-needle boughs tapering high into a cathedral spire!
			P.Architecture = ETreeArchitectureModel::TieredGiantConifer;
			P.AgeNormalized = 0.92f;
			P.SelfPruningStrength = 0.45f;

			P.Trunk.TreeHeightCm = 2480.0f;
			P.Trunk.BaseRadiusCm = 78.0f;
			P.Trunk.CrownBaseRatio = 0.34f;
			P.Trunk.MainStemCount = 1;
			P.Trunk.PipeModelExponent = 2.08f;
			P.Trunk.MinTipRadiusCm = 0.55f;
			P.Trunk.TrunkTwistDeg = 12.0f;
			P.Trunk.TrunkGnarliness = 0.05f;
			P.Trunk.KnotBumpStrength = 0.18f;
			P.Trunk.LOD0RadialSegments = 26;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::FlutedColumnar;
			P.Trunk.BranchForm = EBranchFormStyle::SweepingHorizontal;
			P.Trunk.BarkStyle = EBarkTextureStyle::RedwoodCinnamon;
			P.Trunk.BarkUVTilingPerMeter = 0.58f;
			P.Trunk.BarkBaseColor = {0.106f, 0.052f, 0.034f};
			P.Trunk.MossColor = {0.038f, 0.072f, 0.022f};
			P.Trunk.BarkMossHeightRatio = 0.18f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 9;
			P.Root.FlareHeightRatio = 0.14f;
			P.Root.FlareRadiusMultiplier = 1.72f;
			P.Root.ButtressRidgeSharpness = 0.85f;
			P.Root.SurfaceRootCount = 6;
			P.Root.SurfaceRootReachMultiplier = 3.2f;
			P.Root.TerrainRootExtensionCm = 110.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Conical;
			P.Crown.CrownRadiusCm = 390.0f;
			P.Crown.CrownHeightCm = 1620.0f;
			P.Crown.WhorlTierCount = 20;
			P.Crown.StepLengthCm = 46.0f;

			P.Levels[1].SplitAngleDeg = 82.0f;
			P.Levels[1].GravitropismDroop = 0.24f;
			P.Levels[1].TipUpwardBias = 0.30f;
			P.Levels[2].BranchDensity = 0.78f;
			P.Levels[3].BranchDensity = 0.88f;
			P.Levels[3].LOD0RadialSegments = 4;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::ConiferNeedleCluster;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::RedwoodFlatSpray;
			P.Foliage.LeavesPerNode = 4;
			P.Foliage.MinFoliageBranchLevel = 1;
			P.Foliage.LeafLengthCm = 70.0f;
			P.Foliage.LeafWidthCm = 58.0f;
			P.Foliage.LeafCurlAmount = 0.16f;
			P.Foliage.CanopyNormalTransferWeight = 0.68f;
			P.Foliage.FoliageDensity = 1.02f;
			P.Foliage.FoliageDensityMinMultiplier = 0.78f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.26f;
			P.Foliage.CrownAiriness = 0.15f;
			P.Foliage.MinLightExposureForLeaves = 0.12f;
			P.Foliage.SummerLeafColor = {0.036f, 0.095f, 0.034f};
			P.Foliage.SpringLeafColor = {0.056f, 0.132f, 0.042f};
			P.Foliage.AutumnLeafColor = {0.036f, 0.092f, 0.033f};

			P.Wind.TrunkSwayAmplitude = 0.48f;
			P.Wind.BranchBendAmplitude = 0.80f;
			P.Wind.LeafFlutterAmplitude = 0.88f;

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = 6.0f;
			P.Phenology.AutumnStartTempC = 2.0f;
			P.Phenology.LeafDropTempC = -25.0f;
			P.Phenology.SnowRetentionFactor = 1.25f;
			break;
		}
		case ETreeSpeciesPreset::GoldenSacredErdtree:
		{
			// Golden Sacred Erdtree (黄金圣树 / 奇观世界树):
			// 135m-tall colossal braided cathedral trunk with walkable hollow golden root-arches,
			// burnished bronze-gold fluted bark glowing with molten solar spirit veins, sweeping vaulted boughs,
			// billowing luminous golden foliage clouds, hanging golden light-curtains & orbiting golden runic orbs!
			P.Architecture = ETreeArchitectureModel::GoldenErdtreeWonder;
			P.AgeNormalized = 0.98f;
			P.SelfPruningStrength = 0.0f;

			P.Trunk.TreeHeightCm = 13500.0f; // 135m default world-wonder landmark (scalable up to 1000m!)
			P.Trunk.BaseRadiusCm = 820.0f;   // 8.2m monument base radius (~16.4m braided cathedral base)
			P.Trunk.CrownBaseRatio = 0.44f;
			P.Trunk.MainStemCount = 4;
			P.Trunk.PipeModelExponent = 2.15f;
			P.Trunk.MinTipRadiusCm = 14.0f;
			P.Trunk.TrunkTwistDeg = 110.0f;
			P.Trunk.TrunkGnarliness = 0.24f;
			P.Trunk.KnotBumpStrength = 0.28f;
			P.Trunk.LOD0RadialSegments = 22;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::TwistedGnarled;
			P.Trunk.BranchForm = EBranchFormStyle::NaturalForking;
			P.Trunk.BarkStyle = EBarkTextureStyle::FibrousAncient;
			P.Trunk.BarkUVTilingPerMeter = 0.22f;
			P.Trunk.BarkBaseColor = {0.34f, 0.23f, 0.095f}; // Warm burnished antique bronze-gold bark
			P.Trunk.MossColor = {0.26f, 0.19f, 0.05f};
			P.Trunk.BarkMossHeightRatio = 0.08f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 8;
			P.Root.FlareHeightRatio = 0.20f;
			P.Root.FlareRadiusMultiplier = 1.75f;
			P.Root.ButtressRidgeSharpness = 0.80f;
			P.Root.RootNoiseAmplitude = 0.18f;
			P.Root.SurfaceRootCount = 10;
			P.Root.SurfaceRootReachMultiplier = 4.2f;
			P.Root.TerrainRootExtensionCm = 650.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 7400.0f; // ~148m dramatic golden crown diameter
			P.Crown.CrownHeightCm = 8200.0f;
			P.Crown.SubCrownLobeCount = 9;
			P.Crown.WhorlTierCount = 5;
			P.Crown.StepLengthCm = 420.0f;

			P.Levels[0].LOD0RadialSegments = 22;
			P.Levels[1].BranchDensity = 1.0f;
			P.Levels[1].SplitAngleDeg = 46.0f;
			P.Levels[1].LOD0RadialSegments = 14;
			P.Levels[2].BranchDensity = 1.0f;
			P.Levels[2].LOD0RadialSegments = 9;
			P.Levels[3].BranchDensity = 1.0f;
			P.Levels[3].LOD0RadialSegments = 6;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::GinkgoFanSprig;
			P.Foliage.LeavesPerNode = 7;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 780.0f;
			P.Foliage.LeafWidthCm = 720.0f;
			P.Foliage.LeafCurlAmount = 0.24f;
			P.Foliage.LeafMidribFold = 0.18f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.18f;
			P.Foliage.FoliageDensityMinMultiplier = 0.88f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.18f;
			P.Foliage.CrownAiriness = 0.08f;
			P.Foliage.MinLightExposureForLeaves = 0.05f;
			P.Foliage.BlossomFruitRatio = 0.0f;
			P.Foliage.BlossomSizeCm = 110.0f;
			P.Foliage.SummerLeafColor = {0.96f, 0.64f, 0.10f};
			P.Foliage.SpringLeafColor = {1.00f, 0.76f, 0.18f};
			P.Foliage.AutumnLeafColor = {0.98f, 0.54f, 0.07f};
			P.Foliage.BlossomFruitColor = {1.00f, 0.84f, 0.34f};

			P.LOD.PipelineMode = ETreeRenderPipelineMode::NaniteFoliage;
			P.LOD.NaniteShapePreservation = ENanitePreservationChoice::Voxelize;

			P.Wind.TrunkSwayAmplitude = 0.08f;
			P.Wind.BranchBendAmplitude = 0.24f;
			P.Wind.LeafFlutterAmplitude = 0.92f;
			P.Wind.WPODisableDistanceCm = 18000;

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = -40.0f;
			P.Phenology.AutumnStartTempC = -40.0f;
			P.Phenology.LeafDropTempC = -90.0f;
			P.Phenology.SnowRetentionFactor = 0.12f;

			P.Mythic.bEnableMythicWonder = true;
			P.Mythic.BraidedTrunkStrandCount = 4;
			P.Mythic.BraidHelixDegrees = 310.0f;
			P.Mythic.bRandomizeTwistChirality = true;
			P.Mythic.HollowCoreRadiusRatio = 1.55f;
			P.Mythic.RootArchCount = 4;
			P.Mythic.RootArchHeightRatio = 0.21f;
			P.Mythic.CloudTierCount = 4;
			P.Mythic.BarkEmissiveColor = {3.2f, 1.65f, 0.22f};
			P.Mythic.BarkEmissiveStrength = 1.15f;
			P.Mythic.BarkMetallic = 0.34f;
			P.Mythic.SpiritVeinScale = 1.0f;
			P.Mythic.FoliageMythicAlbedoColor = {0.92f, 0.56f, 0.09f};
			P.Mythic.FoliageMythicColorMix = 0.95f;
			P.Mythic.FoliageEmissiveColor = {2.10f, 1.18f, 0.16f};
			P.Mythic.FoliageEmissiveStrength = 0.62f;
			P.Mythic.HangingSpiritRibbonCount = 56;
			P.Mythic.HangingSpiritRibbonLengthCm = 2700.0f;
			P.Mythic.SpiritOrbCount = 120;
			P.Mythic.SpiritOrbRadiusCm = 52.0f;
			P.Mythic.SpiritOrbStyle = 0; // Golden runic orbs
			P.Mythic.SpiritAuraColor = {1.00f, 0.84f, 0.36f};
			P.Mythic.SpiritAuraEmissiveColor = {3.6f, 2.25f, 0.45f};
			P.Mythic.SpiritAuraEmissiveStrength = 2.6f;
			P.Mythic.SpiritPulseSpeed = 0.65f;
			break;
		}
		case ETreeSpeciesPreset::XianxiaJianmuWorldTree:
		{
			// Xianxia Celestial Jianmu (太古建木通天神树):
			// 155m soaring dragon-coiled jade-bronze world pillar rising into the heavens with 5 dramatic
			// horizontal immortal cloud-pavilion bough tiers (凌云仙枝), glowing emerald-jade spirit meridians,
			// serpentine dragon-claw buttress roots, hanging jade-gold spirit curtains & floating jade crystals!
			P.Architecture = ETreeArchitectureModel::XianxiaJianmuSpire;
			P.AgeNormalized = 1.0f;
			P.SelfPruningStrength = 0.0f;

			P.Trunk.TreeHeightCm = 15500.0f; // 155m sky-piercing Xianxia world-pillar!
			P.Trunk.BaseRadiusCm = 760.0f;
			P.Trunk.CrownBaseRatio = 0.32f;
			P.Trunk.MainStemCount = 3;
			P.Trunk.PipeModelExponent = 2.12f;
			P.Trunk.MinTipRadiusCm = 14.0f;
			P.Trunk.TrunkTwistDeg = 145.0f;
			P.Trunk.TrunkGnarliness = 0.32f;
			P.Trunk.KnotBumpStrength = 0.30f;
			P.Trunk.LOD0RadialSegments = 22;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::TwistedGnarled;
			P.Trunk.BranchForm = EBranchFormStyle::SweepingHorizontal;
			P.Trunk.BarkStyle = EBarkTextureStyle::PlatedConifer;
			P.Trunk.BarkUVTilingPerMeter = 0.22f;
			P.Trunk.BarkBaseColor = {0.11f, 0.14f, 0.13f}; // Ancient weathered dark bronze-jade bark
			P.Trunk.MossColor = {0.06f, 0.22f, 0.14f};
			P.Trunk.BarkMossHeightRatio = 0.32f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 9;
			P.Root.FlareHeightRatio = 0.19f;
			P.Root.FlareRadiusMultiplier = 1.85f;
			P.Root.ButtressRidgeSharpness = 0.86f;
			P.Root.RootNoiseAmplitude = 0.20f;
			P.Root.SurfaceRootCount = 12;
			P.Root.SurfaceRootReachMultiplier = 4.6f;
			P.Root.TerrainRootExtensionCm = 700.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Conical;
			P.Crown.CrownRadiusCm = 6800.0f;
			P.Crown.CrownHeightCm = 10800.0f;
			P.Crown.SubCrownLobeCount = 8;
			P.Crown.WhorlTierCount = 5;
			P.Crown.StepLengthCm = 440.0f;

			P.Levels[0].LOD0RadialSegments = 22;
			P.Levels[1].BranchDensity = 1.0f;
			P.Levels[1].SplitAngleDeg = 76.0f;
			P.Levels[1].LOD0RadialSegments = 14;
			P.Levels[2].BranchDensity = 1.0f;
			P.Levels[2].LOD0RadialSegments = 9;
			P.Levels[3].BranchDensity = 1.0f;
			P.Levels[3].LOD0RadialSegments = 6;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::ConiferNeedleCluster;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::PineNeedleFan;
			P.Foliage.LeavesPerNode = 7;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 860.0f;
			P.Foliage.LeafWidthCm = 800.0f;
			P.Foliage.LeafCurlAmount = 0.18f;
			P.Foliage.LeafMidribFold = 0.16f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.24f;
			P.Foliage.FoliageDensityMinMultiplier = 0.90f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.18f;
			P.Foliage.CrownAiriness = 0.06f;
			P.Foliage.MinLightExposureForLeaves = 0.04f;
			P.Foliage.BlossomFruitRatio = 0.0f;
			P.Foliage.BlossomSizeCm = 120.0f;
			P.Foliage.SummerLeafColor = {0.06f, 0.42f, 0.30f}; // Deep immortal celadon-emerald jade
			P.Foliage.SpringLeafColor = {0.10f, 0.52f, 0.36f};
			P.Foliage.AutumnLeafColor = {0.08f, 0.44f, 0.32f};
			P.Foliage.BlossomFruitColor = {0.42f, 0.98f, 0.78f};

			P.LOD.PipelineMode = ETreeRenderPipelineMode::NaniteFoliage;
			P.LOD.NaniteShapePreservation = ENanitePreservationChoice::Voxelize;

			P.Wind.TrunkSwayAmplitude = 0.06f;
			P.Wind.BranchBendAmplitude = 0.22f;
			P.Wind.LeafFlutterAmplitude = 0.85f;
			P.Wind.WPODisableDistanceCm = 20000;

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = -40.0f;
			P.Phenology.AutumnStartTempC = -40.0f;
			P.Phenology.LeafDropTempC = -90.0f;
			P.Phenology.SnowRetentionFactor = 0.45f;

			P.Mythic.bEnableMythicWonder = true;
			P.Mythic.BraidedTrunkStrandCount = 3;
			P.Mythic.BraidHelixDegrees = 380.0f;
			P.Mythic.bRandomizeTwistChirality = true;
			P.Mythic.HollowCoreRadiusRatio = 1.35f;
			P.Mythic.RootArchCount = 3;
			P.Mythic.RootArchHeightRatio = 0.17f;
			P.Mythic.CloudTierCount = 5;
			P.Mythic.BarkEmissiveColor = {0.22f, 2.55f, 1.75f}; // Flowing celestial jade-turquoise spirit veins!
			P.Mythic.BarkEmissiveStrength = 1.25f;
			P.Mythic.BarkMetallic = 0.16f;
			P.Mythic.SpiritVeinScale = 1.15f;
			P.Mythic.FoliageMythicAlbedoColor = {0.07f, 0.42f, 0.30f};
			P.Mythic.FoliageMythicColorMix = 0.88f;
			P.Mythic.FoliageEmissiveColor = {0.18f, 1.40f, 0.98f};
			P.Mythic.FoliageEmissiveStrength = 0.38f;
			P.Mythic.HangingSpiritRibbonCount = 60;
			P.Mythic.HangingSpiritRibbonLengthCm = 2900.0f;
			P.Mythic.SpiritOrbCount = 128;
			P.Mythic.SpiritOrbRadiusCm = 62.0f;
			P.Mythic.SpiritOrbStyle = 1; // Faceted celestial jade crystals
			P.Mythic.SpiritAuraColor = {0.58f, 1.00f, 0.82f};
			P.Mythic.SpiritAuraEmissiveColor = {0.72f, 3.10f, 2.35f};
			P.Mythic.SpiritAuraEmissiveStrength = 2.45f;
			P.Mythic.SpiritPulseSpeed = 0.55f;
			break;
		}
		case ETreeSpeciesPreset::ImmortalSpiritPeachTree:
		{
			// Yaochi Immortal Spirit Peach / Moon-Blossom Sacred Tree (瑶池仙桃/灵樱神树):
			// 98m romantic sculptural arching twin/triple gnarled mahogany-silver trunk over a shrine arch,
			// billowing luminous pearlescent peach-pink blossom clouds, cascading blossom-curtain waterfalls
			// & glowing warm amber-gold Immortal Spirit Peaches (千年蟠桃)!
			P.Architecture = ETreeArchitectureModel::ImmortalSpiritPeach;
			P.AgeNormalized = 0.96f;
			P.SelfPruningStrength = 0.0f;

			P.Trunk.TreeHeightCm = 9800.0f; // 98m monumental immortal peach sanctuary tree
			P.Trunk.BaseRadiusCm = 680.0f;
			P.Trunk.CrownBaseRatio = 0.38f;
			P.Trunk.MainStemCount = 3;
			P.Trunk.PipeModelExponent = 2.16f;
			P.Trunk.MinTipRadiusCm = 12.0f;
			P.Trunk.TrunkTwistDeg = 95.0f;
			P.Trunk.TrunkGnarliness = 0.36f;
			P.Trunk.KnotBumpStrength = 0.24f;
			P.Trunk.LOD0RadialSegments = 22;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::TwistedGnarled;
			P.Trunk.BranchForm = EBranchFormStyle::DroopingArch;
			P.Trunk.BarkStyle = EBarkTextureStyle::CherryLenticel;
			P.Trunk.BarkUVTilingPerMeter = 0.26f;
			P.Trunk.BarkBaseColor = {0.16f, 0.085f, 0.095f}; // Deep ancient rose-mahogany / obsidian-plum bark
			P.Trunk.MossColor = {0.22f, 0.12f, 0.16f};
			P.Trunk.BarkMossHeightRatio = 0.14f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 7;
			P.Root.FlareHeightRatio = 0.18f;
			P.Root.FlareRadiusMultiplier = 1.72f;
			P.Root.ButtressRidgeSharpness = 0.72f;
			P.Root.RootNoiseAmplitude = 0.18f;
			P.Root.SurfaceRootCount = 9;
			P.Root.SurfaceRootReachMultiplier = 4.0f;
			P.Root.TerrainRootExtensionCm = 550.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 6900.0f; // Wide ~138m sweeping immortal blossom dome
			P.Crown.CrownHeightCm = 6200.0f;
			P.Crown.SubCrownLobeCount = 8;
			P.Crown.WhorlTierCount = 4;
			P.Crown.StepLengthCm = 360.0f;

			P.Levels[0].LOD0RadialSegments = 22;
			P.Levels[1].BranchDensity = 1.0f;
			P.Levels[1].SplitAngleDeg = 56.0f;
			P.Levels[1].LOD0RadialSegments = 14;
			P.Levels[2].BranchDensity = 1.0f;
			P.Levels[2].LOD0RadialSegments = 9;
			P.Levels[3].BranchDensity = 1.0f;
			P.Levels[3].LOD0RadialSegments = 6;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::SakuraBlossomSprig;
			P.Foliage.LeavesPerNode = 7;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 740.0f;
			P.Foliage.LeafWidthCm = 680.0f;
			P.Foliage.LeafCurlAmount = 0.24f;
			P.Foliage.LeafMidribFold = 0.16f;
			P.Foliage.CanopyNormalTransferWeight = 0.76f;
			P.Foliage.FoliageDensity = 1.24f;
			P.Foliage.FoliageDensityMinMultiplier = 0.90f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.18f;
			P.Foliage.CrownAiriness = 0.06f;
			P.Foliage.MinLightExposureForLeaves = 0.04f;
			P.Foliage.BlossomFruitRatio = 0.0f;
			P.Foliage.BlossomSizeCm = 110.0f;
			P.Foliage.SummerLeafColor = {0.98f, 0.56f, 0.70f};
			P.Foliage.SpringLeafColor = {1.00f, 0.68f, 0.78f};
			P.Foliage.AutumnLeafColor = {0.96f, 0.52f, 0.64f};
			P.Foliage.BlossomFruitColor = {1.00f, 0.72f, 0.42f};

			P.LOD.PipelineMode = ETreeRenderPipelineMode::NaniteFoliage;
			P.LOD.NaniteShapePreservation = ENanitePreservationChoice::Voxelize;

			P.Wind.TrunkSwayAmplitude = 0.09f;
			P.Wind.BranchBendAmplitude = 0.28f;
			P.Wind.LeafFlutterAmplitude = 1.05f;
			P.Wind.WPODisableDistanceCm = 16000;

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = -40.0f;
			P.Phenology.AutumnStartTempC = -40.0f;
			P.Phenology.LeafDropTempC = -90.0f;
			P.Phenology.SnowRetentionFactor = 0.15f;

			P.Mythic.bEnableMythicWonder = true;
			P.Mythic.BraidedTrunkStrandCount = 3;
			P.Mythic.BraidHelixDegrees = 240.0f;
			P.Mythic.bRandomizeTwistChirality = true;
			P.Mythic.HollowCoreRadiusRatio = 1.48f;
			P.Mythic.RootArchCount = 3;
			P.Mythic.RootArchHeightRatio = 0.22f;
			P.Mythic.CloudTierCount = 3;
			P.Mythic.BarkEmissiveColor = {2.6f, 0.78f, 1.18f}; // Warm rose-gold spirit veins
			P.Mythic.BarkEmissiveStrength = 0.95f;
			P.Mythic.BarkMetallic = 0.12f;
			P.Mythic.SpiritVeinScale = 1.05f;
			P.Mythic.FoliageMythicAlbedoColor = {0.96f, 0.50f, 0.66f};
			P.Mythic.FoliageMythicColorMix = 0.82f;
			P.Mythic.FoliageEmissiveColor = {1.75f, 0.72f, 1.05f};
			P.Mythic.FoliageEmissiveStrength = 0.42f;
			P.Mythic.HangingSpiritRibbonCount = 64;
			P.Mythic.HangingSpiritRibbonLengthCm = 2400.0f;
			P.Mythic.SpiritOrbCount = 110;
			P.Mythic.SpiritOrbRadiusCm = 54.0f;
			P.Mythic.SpiritOrbStyle = 2; // Glowing Immortal Spirit Peaches!
			P.Mythic.SpiritAuraColor = {1.00f, 0.76f, 0.56f};
			P.Mythic.SpiritAuraEmissiveColor = {3.2f, 1.55f, 1.25f};
			P.Mythic.SpiritAuraEmissiveStrength = 2.35f;
			P.Mythic.SpiritPulseSpeed = 0.60f;
			break;
		}
		case ETreeSpeciesPreset::AstralSpiritWorldTree:
		{
			// Astral Spirit World Tree (苍穹星灵圣树 / 幽冥碧晶古树):
			// 122m moonlight-silver hollow lantern-cage braided trunk (5 sweeping strands), vivid cyan-sapphire
			// bioluminescent spirit veins, sweeping weeping starlight fountain arches, ethereal cerulean canopy,
			// cascading glowing starlight curtains & hovering faceted astral spirit crystals!
			P.Architecture = ETreeArchitectureModel::AstralCrystalWorldTree;
			P.AgeNormalized = 0.98f;
			P.SelfPruningStrength = 0.0f;

			P.Trunk.TreeHeightCm = 12200.0f; // 122m ethereal astral sanctuary world tree
			P.Trunk.BaseRadiusCm = 790.0f;
			P.Trunk.CrownBaseRatio = 0.42f;
			P.Trunk.MainStemCount = 5;
			P.Trunk.PipeModelExponent = 2.15f;
			P.Trunk.MinTipRadiusCm = 13.0f;
			P.Trunk.TrunkTwistDeg = 135.0f;
			P.Trunk.TrunkGnarliness = 0.28f;
			P.Trunk.KnotBumpStrength = 0.22f;
			P.Trunk.LOD0RadialSegments = 22;
			P.Trunk.TrunkProfile = ETrunkProfileStyle::FlutedColumnar;
			P.Trunk.BranchForm = EBranchFormStyle::DroopingArch;
			P.Trunk.BarkStyle = EBarkTextureStyle::WeatheredDeadwood;
			P.Trunk.BarkUVTilingPerMeter = 0.24f;
			P.Trunk.BarkBaseColor = {0.42f, 0.48f, 0.62f}; // Pale moonlit silver-alabaster & starlight indigo bark
			P.Trunk.MossColor = {0.08f, 0.24f, 0.34f};
			P.Trunk.BarkMossHeightRatio = 0.16f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 8;
			P.Root.FlareHeightRatio = 0.20f;
			P.Root.FlareRadiusMultiplier = 1.75f;
			P.Root.ButtressRidgeSharpness = 0.78f;
			P.Root.RootNoiseAmplitude = 0.16f;
			P.Root.SurfaceRootCount = 10;
			P.Root.SurfaceRootReachMultiplier = 4.3f;
			P.Root.TerrainRootExtensionCm = 620.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 7200.0f;
			P.Crown.CrownHeightCm = 7400.0f;
			P.Crown.SubCrownLobeCount = 9;
			P.Crown.WhorlTierCount = 5;
			P.Crown.StepLengthCm = 390.0f;

			P.Levels[0].LOD0RadialSegments = 22;
			P.Levels[1].BranchDensity = 1.0f;
			P.Levels[1].SplitAngleDeg = 58.0f;
			P.Levels[1].LOD0RadialSegments = 14;
			P.Levels[2].BranchDensity = 1.0f;
			P.Levels[2].LOD0RadialSegments = 9;
			P.Levels[3].BranchDensity = 1.0f;
			P.Levels[3].LOD0RadialSegments = 6;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::BanyanLaurelSprig;
			P.Foliage.LeavesPerNode = 7;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 760.0f;
			P.Foliage.LeafWidthCm = 690.0f;
			P.Foliage.LeafCurlAmount = 0.28f;
			P.Foliage.LeafMidribFold = 0.18f;
			P.Foliage.CanopyNormalTransferWeight = 0.74f;
			P.Foliage.FoliageDensity = 1.20f;
			P.Foliage.FoliageDensityMinMultiplier = 0.88f;
			P.Foliage.FoliageDensityMaxMultiplier = 1.18f;
			P.Foliage.CrownAiriness = 0.08f;
			P.Foliage.MinLightExposureForLeaves = 0.05f;
			P.Foliage.BlossomFruitRatio = 0.0f;
			P.Foliage.BlossomSizeCm = 115.0f;
			P.Foliage.SummerLeafColor = {0.14f, 0.56f, 0.92f};
			P.Foliage.SpringLeafColor = {0.24f, 0.72f, 0.98f};
			P.Foliage.AutumnLeafColor = {0.32f, 0.44f, 0.96f};
			P.Foliage.BlossomFruitColor = {0.58f, 0.94f, 1.00f};

			P.LOD.PipelineMode = ETreeRenderPipelineMode::NaniteFoliage;
			P.LOD.NaniteShapePreservation = ENanitePreservationChoice::Voxelize;

			P.Wind.TrunkSwayAmplitude = 0.08f;
			P.Wind.BranchBendAmplitude = 0.26f;
			P.Wind.LeafFlutterAmplitude = 1.00f;
			P.Wind.WPODisableDistanceCm = 18000;

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = -40.0f;
			P.Phenology.AutumnStartTempC = -40.0f;
			P.Phenology.LeafDropTempC = -90.0f;
			P.Phenology.SnowRetentionFactor = 0.25f;

			P.Mythic.bEnableMythicWonder = true;
			P.Mythic.BraidedTrunkStrandCount = 5;
			P.Mythic.BraidHelixDegrees = 330.0f;
			P.Mythic.bRandomizeTwistChirality = true;
			P.Mythic.HollowCoreRadiusRatio = 1.85f; // Wide dramatic luminous lantern-cage cathedral hollow!
			P.Mythic.RootArchCount = 5;
			P.Mythic.RootArchHeightRatio = 0.24f;
			P.Mythic.CloudTierCount = 4;
			P.Mythic.BarkEmissiveColor = {0.26f, 1.95f, 3.85f}; // Radiant astral sapphire-cyan veins!
			P.Mythic.BarkEmissiveStrength = 1.30f;
			P.Mythic.BarkMetallic = 0.24f;
			P.Mythic.SpiritVeinScale = 1.10f;
			P.Mythic.FoliageMythicAlbedoColor = {0.12f, 0.54f, 0.92f};
			P.Mythic.FoliageMythicColorMix = 0.94f;
			P.Mythic.FoliageEmissiveColor = {0.26f, 1.38f, 2.55f};
			P.Mythic.FoliageEmissiveStrength = 0.56f;
			P.Mythic.HangingSpiritRibbonCount = 78; // Dense glowing starlight veil draping the entire perimeter!
			P.Mythic.HangingSpiritRibbonLengthCm = 3200.0f;
			P.Mythic.SpiritOrbCount = 140;
			P.Mythic.SpiritOrbRadiusCm = 58.0f;
			P.Mythic.SpiritOrbStyle = 1; // Faceted luminous astral crystals
			P.Mythic.SpiritAuraColor = {0.62f, 0.95f, 1.00f};
			P.Mythic.SpiritAuraEmissiveColor = {0.72f, 2.70f, 4.20f};
			P.Mythic.SpiritAuraEmissiveStrength = 2.85f;
			P.Mythic.SpiritPulseSpeed = 0.72f;
			break;
		}
		}

		return P;
	}

	FTreeCoreParams ApplyAgeModulation(const FTreeCoreParams& Base, float AgeNormalized)
	{
		FTreeCoreParams Out = Base;
		const float Age = Saturate(AgeNormalized);
		Out.AgeNormalized = Age;

		const float HeightScale = Lerp(0.35f, 1.26f, std::pow(Age, 0.75f));
		const float RadiusScale = Lerp(0.26f, 1.45f, std::pow(Age, 1.12f));
		const float CrownScale = Lerp(0.38f, 1.30f, std::pow(Age, 0.85f));
		const float GnarlScale = Lerp(0.42f, 1.42f, Age);

		Out.Trunk.TreeHeightCm = std::max(180.0f, Base.Trunk.TreeHeightCm * HeightScale);
		Out.Trunk.BaseRadiusCm = std::max(4.5f, Base.Trunk.BaseRadiusCm * RadiusScale);
		Out.Trunk.TrunkGnarliness = Clamp(Base.Trunk.TrunkGnarliness * GnarlScale, 0.02f, 0.85f);
		Out.Trunk.KnotBumpStrength = Clamp(Base.Trunk.KnotBumpStrength * GnarlScale, 0.0f, 0.65f);

		Out.Root.FlareRadiusMultiplier = Lerp(1.16f, Base.Root.FlareRadiusMultiplier * 1.10f, Age);
		Out.Root.SurfaceRootReachMultiplier = Lerp(1.5f, Base.Root.SurfaceRootReachMultiplier, Age);

		Out.Crown.CrownRadiusCm = std::max(80.0f, Base.Crown.CrownRadiusCm * CrownScale);
		Out.Crown.CrownHeightCm = std::max(120.0f, Base.Crown.CrownHeightCm * HeightScale);
		Out.Crown.AttractorCount = std::max(120, static_cast<int32_t>(std::round(Base.Crown.AttractorCount * Lerp(0.45f, 1.16f, Age))));
		Out.Crown.StepLengthCm = std::max(12.0f, Base.Crown.StepLengthCm * Lerp(0.68f, 1.08f, Age));
		Out.Crown.AttractionRadiusCm = std::max(60.0f, Base.Crown.AttractionRadiusCm * CrownScale);
		Out.Crown.KillRadiusCm = std::max(16.0f, Base.Crown.KillRadiusCm * Lerp(0.68f, 1.08f, Age));

		for (int32_t L = 1; L < 4; ++L)
		{
			Out.Levels[static_cast<size_t>(L)].GravitropismDroop = Clamp(
				Base.Levels[static_cast<size_t>(L)].GravitropismDroop * Lerp(0.48f, 1.32f, Age),
				0.0f, 0.85f);
		}
		return Out;
	}

	FTreeCoreParams ScaleTreeParamsToHeight(const FTreeCoreParams& Base, float TargetHeightCm)
	{
		if (TargetHeightCm <= 100.0f || Base.Trunk.TreeHeightCm <= 10.0f)
		{
			return Base;
		}
		FTreeCoreParams Out = Base;
		const float S = Clamp(TargetHeightCm / Base.Trunk.TreeHeightCm, 0.15f, 12.0f);
		Out.Trunk.TreeHeightCm = Base.Trunk.TreeHeightCm * S;
		Out.Trunk.BaseRadiusCm = Base.Trunk.BaseRadiusCm * S;
		Out.Trunk.MinTipRadiusCm = std::max(0.45f, Base.Trunk.MinTipRadiusCm * S);
		Out.Trunk.BarkUVTilingPerMeter = Clamp(Base.Trunk.BarkUVTilingPerMeter / std::pow(S, 0.45f), 0.06f, 2.5f);
		Out.Root.TerrainRootExtensionCm = Base.Root.TerrainRootExtensionCm * S;
		Out.Crown.CrownRadiusCm = Base.Crown.CrownRadiusCm * S;
		Out.Crown.CrownHeightCm = Base.Crown.CrownHeightCm * S;
		Out.Crown.StepLengthCm = std::max(14.0f, Base.Crown.StepLengthCm * S);
		Out.Crown.AttractionRadiusCm = Base.Crown.AttractionRadiusCm * S;
		Out.Crown.KillRadiusCm = Base.Crown.KillRadiusCm * S;
		Out.Foliage.LeafLengthCm = Base.Foliage.LeafLengthCm * S;
		Out.Foliage.LeafWidthCm = Base.Foliage.LeafWidthCm * S;
		Out.Foliage.WeepingCurtainLengthCm = Base.Foliage.WeepingCurtainLengthCm * S;
		Out.Foliage.BlossomSizeCm = Base.Foliage.BlossomSizeCm * S;
		Out.Mythic.HangingSpiritRibbonLengthCm = Base.Mythic.HangingSpiritRibbonLengthCm * S;
		Out.Mythic.SpiritOrbRadiusCm = Base.Mythic.SpiritOrbRadiusCm * S;
		Out.Mythic.SpiritVeinScale = Clamp(Base.Mythic.SpiritVeinScale / std::pow(S, 0.45f), 0.18f, 4.0f);
		Out.Wind.WPODisableDistanceCm = static_cast<int32_t>(std::round(static_cast<float>(Base.Wind.WPODisableDistanceCm) * std::max(1.0f, S)));
		return Out;
	}
} // namespace PFT
