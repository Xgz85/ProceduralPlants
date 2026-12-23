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
		Levels[0].LOD0RadialSegments = 16;

		// Level 1: Primary Scaffold Limbs
		Levels[1].BranchDensity = 0.65f;
		Levels[1].SplitAngleDeg = 48.0f;
		Levels[1].LengthDecay = 0.72f;
		Levels[1].Phototropism = 0.35f;
		Levels[1].GravitropismDroop = 0.16f;
		Levels[1].TipUpwardBias = 0.24f;
		Levels[1].BranchCollarFlare = 1.32f;
		Levels[1].LOD0RadialSegments = 10;

		// Level 2: Secondary Branches
		Levels[2].BranchDensity = 0.58f;
		Levels[2].SplitAngleDeg = 42.0f;
		Levels[2].LengthDecay = 0.68f;
		Levels[2].Phototropism = 0.30f;
		Levels[2].GravitropismDroop = 0.20f;
		Levels[2].TipUpwardBias = 0.26f;
		Levels[2].BranchCollarFlare = 1.24f;
		Levels[2].LOD0RadialSegments = 7;

		// Level 3: Terminal Twigs
		Levels[3].BranchDensity = 0.50f;
		Levels[3].SplitAngleDeg = 36.0f;
		Levels[3].LengthDecay = 0.58f;
		Levels[3].Phototropism = 0.38f;
		Levels[3].GravitropismDroop = 0.12f;
		Levels[3].TipUpwardBias = 0.32f;
		Levels[3].BranchCollarFlare = 1.15f;
		Levels[3].LOD0RadialSegments = 5;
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
			P.Trunk.LOD0RadialSegments = 18;
			P.Trunk.BarkStyle = EBarkTextureStyle::FissuredBroadleaf;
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
			P.Levels[2].GravitropismDroop = 0.22f;
			P.Levels[3].TipUpwardBias = 0.30f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::OakLobedSprig;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 74.0f;
			P.Foliage.LeafWidthCm = 62.0f;
			P.Foliage.LeafCurlAmount = 0.24f;
			P.Foliage.LeafMidribFold = 0.18f;
			P.Foliage.CanopyNormalTransferWeight = 0.74f;
			P.Foliage.FoliageDensity = 1.10f;
			P.Foliage.BlossomFruitRatio = 0.0f;
			P.Foliage.SummerLeafColor = {0.068f, 0.145f, 0.030f};
			P.Foliage.SpringLeafColor = {0.140f, 0.245f, 0.038f};
			P.Foliage.AutumnLeafColor = {0.390f, 0.125f, 0.014f};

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
			P.Trunk.BarkStyle = EBarkTextureStyle::PlatedConifer;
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

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::ConiferNeedleCluster;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::PineNeedleFan;
			P.Foliage.LeavesPerNode = 7;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 82.0f;
			P.Foliage.LeafWidthCm = 86.0f;
			P.Foliage.LeafCurlAmount = 0.14f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.25f;
			P.Foliage.SummerLeafColor = {0.045f, 0.105f, 0.036f};
			P.Foliage.SpringLeafColor = {0.068f, 0.145f, 0.042f};
			P.Foliage.AutumnLeafColor = {0.045f, 0.102f, 0.035f};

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
			P.Trunk.LOD0RadialSegments = 20;
			P.Trunk.BarkStyle = EBarkTextureStyle::FibrousAncient;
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
			P.Levels[2].GravitropismDroop = 0.26f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Opposite;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::BanyanLaurelSprig;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 72.0f;
			P.Foliage.LeafWidthCm = 62.0f;
			P.Foliage.LeafCurlAmount = 0.26f;
			P.Foliage.CanopyNormalTransferWeight = 0.78f;
			P.Foliage.FoliageDensity = 1.20f;
			P.Foliage.AerialRootCount = 20;
			P.Foliage.SummerLeafColor = {0.048f, 0.122f, 0.028f};
			P.Foliage.SpringLeafColor = {0.095f, 0.185f, 0.036f};
			P.Foliage.AutumnLeafColor = {0.260f, 0.145f, 0.024f};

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
			P.Trunk.LOD0RadialSegments = 14;
			P.Trunk.BarkStyle = EBarkTextureStyle::WeatheredDeadwood;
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

			P.Foliage.bGenerateFoliage = false; // Authentic deadwood snag
			P.Foliage.FoliageDensity = 0.0f;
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
			P.Trunk.LOD0RadialSegments = 14;
			P.Trunk.BarkStyle = EBarkTextureStyle::SmoothMaple;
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
			P.Levels[2].GravitropismDroop = 0.24f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Opposite;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::MaplePalmateSprig;
			P.Foliage.LeavesPerNode = 5;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 64.0f;
			P.Foliage.LeafWidthCm = 58.0f;
			P.Foliage.LeafCurlAmount = 0.22f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.15f;
			// Distinct ornamental reddish-green summer -> glowing scarlet-crimson autumn!
			P.Foliage.SummerLeafColor = {0.185f, 0.048f, 0.020f};
			P.Foliage.SpringLeafColor = {0.310f, 0.062f, 0.022f};
			P.Foliage.AutumnLeafColor = {0.560f, 0.038f, 0.008f};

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
			P.Trunk.LOD0RadialSegments = 14;
			P.Trunk.BarkStyle = EBarkTextureStyle::ScalySpruce;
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

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::ConiferNeedleCluster;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::SpruceNeedleSpray;
			P.Foliage.LeavesPerNode = 6;
			P.Foliage.MinFoliageBranchLevel = 1;
			P.Foliage.LeafLengthCm = 74.0f;
			P.Foliage.LeafWidthCm = 62.0f;
			P.Foliage.LeafCurlAmount = 0.18f;
			P.Foliage.CanopyNormalTransferWeight = 0.68f;
			P.Foliage.FoliageDensity = 1.30f;
			P.Foliage.SummerLeafColor = {0.038f, 0.098f, 0.036f};
			P.Foliage.SpringLeafColor = {0.060f, 0.135f, 0.042f};
			P.Foliage.AutumnLeafColor = {0.038f, 0.095f, 0.035f};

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
			P.Trunk.LOD0RadialSegments = 16;
			P.Trunk.BarkStyle = EBarkTextureStyle::RopeyWillow;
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
			P.Levels[2].GravitropismDroop = 0.45f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Alternate;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::WillowHangingFrond;
			P.Foliage.LeavesPerNode = 4;
			P.Foliage.MinFoliageBranchLevel = 3;
			P.Foliage.LeafLengthCm = 92.0f;
			P.Foliage.LeafWidthCm = 42.0f;
			P.Foliage.WeepingCurtainLengthCm = 410.0f;
			P.Foliage.CanopyNormalTransferWeight = 0.65f;
			P.Foliage.FoliageDensity = 1.15f;
			P.Foliage.SummerLeafColor = {0.095f, 0.195f, 0.038f};
			P.Foliage.SpringLeafColor = {0.165f, 0.275f, 0.042f};
			P.Foliage.AutumnLeafColor = {0.420f, 0.285f, 0.025f};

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
			P.Trunk.LOD0RadialSegments = 14;
			P.Trunk.BarkStyle = EBarkTextureStyle::PeelingBirch;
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
			P.Levels[2].GravitropismDroop = 0.28f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Alternate;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::BirchSerratedSprig;
			P.Foliage.LeavesPerNode = 6;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 64.0f;
			P.Foliage.LeafWidthCm = 54.0f;
			P.Foliage.CanopyNormalTransferWeight = 0.70f;
			P.Foliage.FoliageDensity = 1.15f;
			P.Foliage.SummerLeafColor = {0.088f, 0.180f, 0.034f};
			P.Foliage.SpringLeafColor = {0.155f, 0.265f, 0.042f};
			P.Foliage.AutumnLeafColor = {0.580f, 0.385f, 0.018f}; // Luminous birch gold!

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
			P.Trunk.LOD0RadialSegments = 16;
			P.Trunk.BarkStyle = EBarkTextureStyle::CherryLenticel;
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
			P.Levels[2].GravitropismDroop = 0.26f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::BotanicalSprigCluster;
			P.Foliage.SprigStyle = EFoliageSprigStyle::SakuraBlossomSprig;
			P.Foliage.LeavesPerNode = 6;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 70.0f;
			P.Foliage.LeafWidthCm = 62.0f;
			P.Foliage.CanopyNormalTransferWeight = 0.78f;
			P.Foliage.FoliageDensity = 1.25f;
			P.Foliage.BlossomFruitRatio = 0.0f; // Blossoms are baked richly right into the SakuraBlossomSprig atlas!
			// Spring: luminous Yoshino sakura pink-white, Summer: fresh cherry green, Autumn: warm burnt-orange!
			P.Foliage.SpringLeafColor = {0.85f, 0.45f, 0.54f};
			P.Foliage.SummerLeafColor = {0.075f, 0.155f, 0.035f};
			P.Foliage.AutumnLeafColor = {0.440f, 0.120f, 0.018f};
			P.Foliage.BlossomFruitColor = {0.82f, 0.46f, 0.54f};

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
			P.Foliage.LeavesPerNode = 10;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 2350.0f;   // 23.5m sweeping feathery needle-fan clusters
			P.Foliage.LeafWidthCm = 2650.0f;
			P.Foliage.LeafCurlAmount = 0.20f;
			P.Foliage.LeafMidribFold = 0.16f;
			P.Foliage.CanopyNormalTransferWeight = 0.72f;
			P.Foliage.FoliageDensity = 1.40f;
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
} // namespace PFT
