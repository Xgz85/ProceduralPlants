#include "Core/TreeCoreParams.h"

namespace PFT
{
	FTreeCoreParams::FTreeCoreParams()
	{
		Trunk.TaperCurve.FillLinear(1.0f, 0.12f);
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
		Levels[1].SplitAngleDeg = 46.0f;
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
		Levels[2].GravitropismDroop = 0.22f;
		Levels[2].TipUpwardBias = 0.28f;
		Levels[2].BranchCollarFlare = 1.24f;
		Levels[2].LOD0RadialSegments = 7;

		// Level 3: Terminal Twigs
		Levels[3].BranchDensity = 0.50f;
		Levels[3].SplitAngleDeg = 36.0f;
		Levels[3].LengthDecay = 0.60f;
		Levels[3].Phototropism = 0.40f;
		Levels[3].GravitropismDroop = 0.12f;
		Levels[3].TipUpwardBias = 0.35f;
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
			// Tall majestic Oak / Ginkgo-style broadleaf with umbrella crown & vivid 4-season phenology
			P.AgeNormalized = 0.75f;
			P.SelfPruningStrength = 0.45f;
			P.Trunk.TreeHeightCm = 1280.0f;
			P.Trunk.BaseRadiusCm = 48.0f;
			P.Trunk.CrownBaseRatio = 0.30f;
			P.Trunk.PipeModelExponent = 2.15f;
			P.Trunk.TrunkTwistDeg = 25.0f;
			P.Trunk.TrunkGnarliness = 0.18f;
			P.Trunk.KnotBumpStrength = 0.15f;
			P.Trunk.BarkBaseColor = {0.20f, 0.15f, 0.11f};
			P.Trunk.BarkMossHeightRatio = 0.26f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 5;
			P.Root.FlareHeightRatio = 0.20f;
			P.Root.FlareRadiusMultiplier = 1.85f;
			P.Root.ButtressRidgeSharpness = 0.65f;
			P.Root.TerrainRootExtensionCm = 70.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Umbrella;
			P.Crown.CrownRadiusCm = 540.0f;
			P.Crown.CrownHeightCm = 860.0f;
			P.Crown.AttractorCount = 950;
			P.Crown.AttractionRadiusCm = 260.0f;
			P.Crown.KillRadiusCm = 46.0f;
			P.Crown.StepLengthCm = 34.0f;
			P.Crown.MaxIterations = 100;

			P.Levels[1].SplitAngleDeg = 48.0f;
			P.Levels[1].GravitropismDroop = 0.18f;
			P.Levels[2].GravitropismDroop = 0.22f;
			P.Levels[3].TipUpwardBias = 0.32f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::SpiralGoldenAngle;
			P.Foliage.GeometryMode = ELeafGeometryMode::OpaqueSolidLeaf;
			P.Foliage.LeavesPerNode = 10;
			P.Foliage.MinFoliageBranchLevel = 1;
			P.Foliage.LeafLengthCm = 32.0f;
			P.Foliage.LeafWidthCm = 22.0f;
			P.Foliage.LeafCurlAmount = 0.28f;
			P.Foliage.LeafMidribFold = 0.22f;
			P.Foliage.CanopyNormalTransferWeight = 0.82f;
			P.Foliage.FoliageDensity = 1.25f;
			P.Foliage.BlossomFruitRatio = 0.10f;
			P.Foliage.BlossomSizeCm = 11.0f;
			P.Foliage.SummerLeafColor = {0.09f, 0.26f, 0.05f};
			P.Foliage.SpringLeafColor = {0.26f, 0.48f, 0.07f};
			P.Foliage.AutumnLeafColor = {0.72f, 0.20f, 0.02f};
			P.Foliage.BlossomFruitColor = {0.92f, 0.62f, 0.72f};

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 11.0f;
			P.Phenology.AutumnStartTempC = 14.5f;
			P.Phenology.LeafDropTempC = 3.0f;
			P.Phenology.SnowRetentionFactor = 0.85f;
			P.Phenology.DefaultVitality = 1.0f;
			break;
		}
		case ETreeSpeciesPreset::AncientPine:
		{
			// Huangshan Pine / Cedar: windswept cliff-leaning silhouette, tiered needle fascicles, evergreen snow-bearing
			P.AgeNormalized = 0.82f;
			P.SelfPruningStrength = 0.55f;
			P.EnvironmentalBias = {0.22f, 0.06f, 0.0f};
			P.Trunk.TreeHeightCm = 1380.0f;
			P.Trunk.BaseRadiusCm = 40.0f;
			P.Trunk.CrownBaseRatio = 0.36f;
			P.Trunk.PipeModelExponent = 2.08f;
			P.Trunk.TrunkTwistDeg = 42.0f;
			P.Trunk.TrunkGnarliness = 0.26f;
			P.Trunk.KnotBumpStrength = 0.22f;
			P.Trunk.BarkBaseColor = {0.24f, 0.15f, 0.11f};
			P.Trunk.BarkMossHeightRatio = 0.18f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 4;
			P.Root.FlareHeightRatio = 0.18f;
			P.Root.FlareRadiusMultiplier = 1.75f;
			P.Root.ButtressRidgeSharpness = 0.72f;
			P.Root.TerrainRootExtensionCm = 95.0f;

			P.Crown.Shape = ECrownEnvelopeShape::CliffLeaning;
			P.Crown.CrownRadiusCm = 430.0f;
			P.Crown.CrownHeightCm = 880.0f;
			P.Crown.CrownAsymmetryOffsetCm = {160.0f, 35.0f};
			P.Crown.AttractorCount = 820;
			P.Crown.AttractionRadiusCm = 240.0f;
			P.Crown.KillRadiusCm = 44.0f;
			P.Crown.StepLengthCm = 34.0f;
			P.Crown.MaxIterations = 95;

			P.Levels[1].SplitAngleDeg = 68.0f;
			P.Levels[1].Phototropism = 0.16f;
			P.Levels[1].GravitropismDroop = 0.28f;
			P.Levels[1].TipUpwardBias = 0.42f;
			P.Levels[2].SplitAngleDeg = 52.0f;
			P.Levels[2].GravitropismDroop = 0.18f;
			P.Levels[3].TipUpwardBias = 0.45f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::ConiferNeedleCluster;
			P.Foliage.GeometryMode = ELeafGeometryMode::OpaqueSolidLeaf;
			P.Foliage.LeavesPerNode = 11;
			P.Foliage.MinFoliageBranchLevel = 1;
			P.Foliage.LeafLengthCm = 30.0f;
			P.Foliage.LeafWidthCm = 14.0f;
			P.Foliage.LeafCurlAmount = 0.14f;
			P.Foliage.LeafMidribFold = 0.15f;
			P.Foliage.CanopyNormalTransferWeight = 0.75f;
			P.Foliage.FoliageDensity = 1.30f;
			P.Foliage.BlossomFruitRatio = 0.04f;
			P.Foliage.SummerLeafColor = {0.04f, 0.17f, 0.05f};
			P.Foliage.SpringLeafColor = {0.09f, 0.26f, 0.07f};
			P.Foliage.AutumnLeafColor = {0.05f, 0.16f, 0.05f};
			P.Foliage.BlossomFruitColor = {0.28f, 0.18f, 0.10f};

			P.Phenology.bIsEvergreen = true;
			P.Phenology.BudburstTempC = 6.0f;
			P.Phenology.AutumnStartTempC = 4.0f;
			P.Phenology.LeafDropTempC = -25.0f;
			P.Phenology.SnowRetentionFactor = 1.45f;
			P.Phenology.DefaultVitality = 1.0f;
			break;
		}
		case ETreeSpeciesPreset::AncientBanyan:
		{
			// Gnarled Ancient Banyan / Old Cypress: dramatic buttress roots, wide spreading crown, thick moss
			P.AgeNormalized = 0.95f;
			P.SelfPruningStrength = 0.35f;
			P.Trunk.TreeHeightCm = 1120.0f;
			P.Trunk.BaseRadiusCm = 76.0f;
			P.Trunk.CrownBaseRatio = 0.22f;
			P.Trunk.PipeModelExponent = 2.25f;
			P.Trunk.TrunkTwistDeg = 54.0f;
			P.Trunk.TrunkGnarliness = 0.34f;
			P.Trunk.KnotBumpStrength = 0.30f;
			P.Trunk.LOD0RadialSegments = 20;
			P.Trunk.BarkBaseColor = {0.17f, 0.15f, 0.12f};
			P.Trunk.BarkMossHeightRatio = 0.52f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 8;
			P.Root.FlareHeightRatio = 0.34f;
			P.Root.FlareRadiusMultiplier = 2.65f;
			P.Root.ButtressRidgeSharpness = 0.88f;
			P.Root.RootNoiseAmplitude = 0.22f;
			P.Root.TerrainRootExtensionCm = 110.0f;

			P.Crown.Shape = ECrownEnvelopeShape::SpreadingBanyan;
			P.Crown.CrownRadiusCm = 720.0f;
			P.Crown.CrownHeightCm = 760.0f;
			P.Crown.AttractorCount = 1150;
			P.Crown.AttractionRadiusCm = 300.0f;
			P.Crown.KillRadiusCm = 50.0f;
			P.Crown.StepLengthCm = 36.0f;
			P.Crown.MaxIterations = 105;

			P.Levels[1].SplitAngleDeg = 58.0f;
			P.Levels[1].GravitropismDroop = 0.26f;
			P.Levels[2].GravitropismDroop = 0.30f;
			P.Levels[3].TipUpwardBias = 0.16f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Opposite;
			P.Foliage.GeometryMode = ELeafGeometryMode::OpaqueSolidLeaf;
			P.Foliage.LeavesPerNode = 10;
			P.Foliage.MinFoliageBranchLevel = 1;
			P.Foliage.LeafLengthCm = 34.0f;
			P.Foliage.LeafWidthCm = 24.0f;
			P.Foliage.LeafCurlAmount = 0.30f;
			P.Foliage.LeafMidribFold = 0.22f;
			P.Foliage.CanopyNormalTransferWeight = 0.84f;
			P.Foliage.FoliageDensity = 1.35f;
			P.Foliage.SummerLeafColor = {0.06f, 0.22f, 0.05f};
			P.Foliage.SpringLeafColor = {0.18f, 0.36f, 0.08f};
			P.Foliage.AutumnLeafColor = {0.48f, 0.26f, 0.05f};

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 14.0f;
			P.Phenology.AutumnStartTempC = 12.0f;
			P.Phenology.LeafDropTempC = 5.0f;
			P.Phenology.SnowRetentionFactor = 0.65f;
			P.Phenology.DefaultVitality = 0.95f;
			break;
		}
		case ETreeSpeciesPreset::DeadwoodSapling:
		{
			// Sparse sapling / weathered deadwood tree for forest understory & alpine treeline
			P.AgeNormalized = 0.30f;
			P.SelfPruningStrength = 0.65f;
			P.Trunk.TreeHeightCm = 620.0f;
			P.Trunk.BaseRadiusCm = 19.0f;
			P.Trunk.CrownBaseRatio = 0.34f;
			P.Trunk.PipeModelExponent = 2.05f;
			P.Trunk.TrunkTwistDeg = 35.0f;
			P.Trunk.TrunkGnarliness = 0.30f;
			P.Trunk.KnotBumpStrength = 0.24f;
			P.Trunk.LOD0RadialSegments = 12;
			P.Trunk.BarkBaseColor = {0.26f, 0.24f, 0.21f};
			P.Trunk.BarkMossHeightRatio = 0.32f;

			P.Root.bEnableRootFlare = true;
			P.Root.ButtressCount = 4;
			P.Root.FlareHeightRatio = 0.16f;
			P.Root.FlareRadiusMultiplier = 1.55f;
			P.Root.ButtressRidgeSharpness = 0.55f;
			P.Root.TerrainRootExtensionCm = 50.0f;

			P.Crown.Shape = ECrownEnvelopeShape::Spherical;
			P.Crown.CrownRadiusCm = 230.0f;
			P.Crown.CrownHeightCm = 410.0f;
			P.Crown.AttractorCount = 380;
			P.Crown.AttractionRadiusCm = 175.0f;
			P.Crown.KillRadiusCm = 35.0f;
			P.Crown.StepLengthCm = 26.0f;
			P.Crown.MaxIterations = 70;

			P.Levels[1].SplitAngleDeg = 44.0f;
			P.Levels[1].GravitropismDroop = 0.10f;
			P.Levels[2].GravitropismDroop = 0.15f;

			P.Foliage.bGenerateFoliage = true;
			P.Foliage.Phyllotaxis = EPhyllotaxisMode::Alternate;
			P.Foliage.GeometryMode = ELeafGeometryMode::TightCutoutCard;
			P.Foliage.LeavesPerNode = 4;
			P.Foliage.MinFoliageBranchLevel = 2;
			P.Foliage.LeafLengthCm = 22.0f;
			P.Foliage.LeafWidthCm = 14.0f;
			P.Foliage.CanopyNormalTransferWeight = 0.70f;
			P.Foliage.FoliageDensity = 0.35f; // sparse twigs / deadwood feel
			P.Foliage.SummerLeafColor = {0.22f, 0.25f, 0.09f};
			P.Foliage.SpringLeafColor = {0.30f, 0.36f, 0.11f};
			P.Foliage.AutumnLeafColor = {0.42f, 0.22f, 0.06f};

			P.Phenology.bIsEvergreen = false;
			P.Phenology.BudburstTempC = 12.0f;
			P.Phenology.AutumnStartTempC = 16.0f;
			P.Phenology.LeafDropTempC = 6.0f;
			P.Phenology.SnowRetentionFactor = 0.55f;
			P.Phenology.DefaultVitality = 0.35f;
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

		// Reference age is 0.70 (mature); scale height/radius/gnarliness smoothly
		const float HeightScale = Lerp(0.32f, 1.28f, std::pow(Age, 0.75f));
		const float RadiusScale = Lerp(0.24f, 1.48f, std::pow(Age, 1.15f));
		const float CrownScale = Lerp(0.35f, 1.32f, std::pow(Age, 0.85f));
		const float GnarlScale = Lerp(0.40f, 1.45f, Age);

		Out.Trunk.TreeHeightCm = std::max(180.0f, Base.Trunk.TreeHeightCm * HeightScale);
		Out.Trunk.BaseRadiusCm = std::max(4.5f, Base.Trunk.BaseRadiusCm * RadiusScale);
		Out.Trunk.TrunkGnarliness = Clamp(Base.Trunk.TrunkGnarliness * GnarlScale, 0.02f, 0.85f);
		Out.Trunk.KnotBumpStrength = Clamp(Base.Trunk.KnotBumpStrength * GnarlScale, 0.0f, 0.65f);

		Out.Root.FlareRadiusMultiplier = Lerp(1.18f, Base.Root.FlareRadiusMultiplier * 1.12f, Age);

		Out.Crown.CrownRadiusCm = std::max(80.0f, Base.Crown.CrownRadiusCm * CrownScale);
		Out.Crown.CrownHeightCm = std::max(120.0f, Base.Crown.CrownHeightCm * HeightScale);
		Out.Crown.AttractorCount = std::max(120, static_cast<int32_t>(std::round(Base.Crown.AttractorCount * Lerp(0.42f, 1.18f, Age))));
		Out.Crown.StepLengthCm = std::max(12.0f, Base.Crown.StepLengthCm * Lerp(0.65f, 1.10f, Age));
		Out.Crown.AttractionRadiusCm = std::max(60.0f, Base.Crown.AttractionRadiusCm * CrownScale);
		Out.Crown.KillRadiusCm = std::max(16.0f, Base.Crown.KillRadiusCm * Lerp(0.65f, 1.10f, Age));

		// Mature/ancient trees droop more on heavy limbs
		for (int32_t L = 1; L < 4; ++L)
		{
			Out.Levels[static_cast<size_t>(L)].GravitropismDroop = Clamp(
				Base.Levels[static_cast<size_t>(L)].GravitropismDroop * Lerp(0.45f, 1.35f, Age),
				0.0f, 0.85f);
		}

		return Out;
	}
} // namespace PFT
