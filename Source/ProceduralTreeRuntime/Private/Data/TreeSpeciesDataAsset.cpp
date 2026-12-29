#include "Data/TreeSpeciesDataAsset.h"

namespace
{
	void InitDefaultCurve(FRuntimeFloatCurve& Curve, float StartValue, float MidValue, float EndValue)
	{
		FRichCurve* Rich = Curve.GetRichCurve();
		if (Rich && Rich->GetNumKeys() == 0)
		{
			Rich->AddKey(0.0f, StartValue);
			Rich->AddKey(0.5f, MidValue);
			Rich->AddKey(1.0f, EndValue);
		}
	}

	PFT::CurveLUT SampleCurveToLUT(const FRuntimeFloatCurve& Curve, float FallbackStart, float FallbackEnd)
	{
		PFT::CurveLUT LUT;
		const FRichCurve* Rich = Curve.GetRichCurveConst();
		if (Rich && Rich->GetNumKeys() > 0)
		{
			for (int32 i = 0; i < PFT::CurveLUT::NumSamples; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(PFT::CurveLUT::NumSamples - 1);
				LUT.Values[static_cast<size_t>(i)] = Rich->Eval(T);
			}
		}
		else
		{
			LUT.FillLinear(FallbackStart, FallbackEnd);
		}
		return LUT;
	}
}

UTreeSpeciesDataAsset::UTreeSpeciesDataAsset()
{
	InitDefaultCurve(Trunk.TrunkTaperCurve, 1.0f, 0.52f, 0.12f);
	InitDefaultCurve(Crown.CrownWidthProfileCurve, 0.55f, 1.0f, 0.45f);
	InitDefaultCurve(Phenology.AutumnColorRampCurve, 0.0f, 0.45f, 1.0f);
	ApplyPreset(ETreeSpeciesPresetBP::BroadleafOak);
}

void UTreeSpeciesDataAsset::ApplyPreset(ETreeSpeciesPresetBP InPreset)
{
	SpeciesPreset = InPreset;
	const PFT::FTreeCoreParams Core = PFT::MakePresetParams(static_cast<PFT::ETreeSpeciesPreset>(InPreset));

	DefaultAgeNormalized = Core.AgeNormalized;
	Architecture = static_cast<ETreeArchitectureModelBP>(Core.Architecture);
	SelfPruningStrength = Core.SelfPruningStrength;
	EnvironmentalBias = PFT::ToFVector(Core.EnvironmentalBias);

	Trunk.TreeHeightCm = Core.Trunk.TreeHeightCm;
	Trunk.BaseRadiusCm = Core.Trunk.BaseRadiusCm;
	Trunk.CrownBaseRatio = Core.Trunk.CrownBaseRatio;
	Trunk.MainStemCount = Core.Trunk.MainStemCount;
	Trunk.PipeModelExponent = Core.Trunk.PipeModelExponent;
	Trunk.MinTipRadiusCm = Core.Trunk.MinTipRadiusCm;
	Trunk.TrunkTwistDeg = Core.Trunk.TrunkTwistDeg;
	Trunk.TrunkGnarliness = Core.Trunk.TrunkGnarliness;
	Trunk.KnotBumpStrength = Core.Trunk.KnotBumpStrength;
	Trunk.LOD0RadialSegments = Core.Trunk.LOD0RadialSegments;
	Trunk.BarkUVTilingPerMeter = Core.Trunk.BarkUVTilingPerMeter;
	Trunk.TrunkProfile = static_cast<ETrunkProfileStyleBP>(Core.Trunk.TrunkProfile);
	Trunk.BranchForm = static_cast<EBranchFormStyleBP>(Core.Trunk.BranchForm);
	Trunk.BarkStyle = static_cast<EBarkTextureStyleBP>(Core.Trunk.BarkStyle);
	Trunk.BarkBaseColor = FLinearColor(Core.Trunk.BarkBaseColor.X, Core.Trunk.BarkBaseColor.Y, Core.Trunk.BarkBaseColor.Z, 1.0f);
	Trunk.MossColor = FLinearColor(Core.Trunk.MossColor.X, Core.Trunk.MossColor.Y, Core.Trunk.MossColor.Z, 1.0f);
	Trunk.BarkMossHeightRatio = Core.Trunk.BarkMossHeightRatio;

	RootFlare.bEnableRootFlare = Core.Root.bEnableRootFlare;
	RootFlare.ButtressCount = Core.Root.ButtressCount;
	RootFlare.FlareHeightRatio = Core.Root.FlareHeightRatio;
	RootFlare.FlareRadiusMultiplier = Core.Root.FlareRadiusMultiplier;
	RootFlare.ButtressRidgeSharpness = Core.Root.ButtressRidgeSharpness;
	RootFlare.RootNoiseAmplitude = Core.Root.RootNoiseAmplitude;
	RootFlare.SurfaceRootCount = Core.Root.SurfaceRootCount;
	RootFlare.SurfaceRootReachMultiplier = Core.Root.SurfaceRootReachMultiplier;
	RootFlare.TerrainRootExtensionCm = Core.Root.TerrainRootExtensionCm;
	RootFlare.TerrainSlopeDegrees = Core.Root.TerrainSlopeDegrees;
	RootFlare.TerrainSlopeAzimuthDeg = Core.Root.TerrainSlopeAzimuthDeg;

	Crown.Shape = static_cast<ETreeCrownEnvelopeBP>(Core.Crown.Shape);
	Crown.CrownRadiusCm = Core.Crown.CrownRadiusCm;
	Crown.CrownHeightCm = Core.Crown.CrownHeightCm;
	Crown.SubCrownLobeCount = Core.Crown.SubCrownLobeCount;
	Crown.WhorlTierCount = Core.Crown.WhorlTierCount;
	Crown.CrownAsymmetryOffsetCm = FVector2D(Core.Crown.CrownAsymmetryOffsetCm.X, Core.Crown.CrownAsymmetryOffsetCm.Y);
	Crown.AttractorCount = Core.Crown.AttractorCount;
	Crown.AttractionRadiusCm = Core.Crown.AttractionRadiusCm;
	Crown.KillRadiusCm = Core.Crown.KillRadiusCm;
	Crown.StepLengthCm = Core.Crown.StepLengthCm;
	Crown.MaxIterations = Core.Crown.MaxIterations;

	BranchLevels.SetNum(4);
	for (int32 i = 0; i < 4; ++i)
	{
		const PFT::FBranchLevelCoreParams& Src = Core.Levels[static_cast<size_t>(i)];
		BranchLevels[i].BranchDensity = Src.BranchDensity;
		BranchLevels[i].SplitAngleDeg = Src.SplitAngleDeg;
		BranchLevels[i].LengthDecay = Src.LengthDecay;
		BranchLevels[i].Phototropism = Src.Phototropism;
		BranchLevels[i].GravitropismDroop = Src.GravitropismDroop;
		BranchLevels[i].TipUpwardBias = Src.TipUpwardBias;
		BranchLevels[i].BranchCollarFlare = Src.BranchCollarFlare;
		BranchLevels[i].LOD0RadialSegments = Src.LOD0RadialSegments;
	}

	Foliage.bGenerateFoliage = Core.Foliage.bGenerateFoliage;
	Foliage.Phyllotaxis = static_cast<ETreePhyllotaxisBP>(Core.Foliage.Phyllotaxis);
	Foliage.GeometryMode = static_cast<ETreeLeafGeometryModeBP>(Core.Foliage.GeometryMode);
	Foliage.SprigStyle = static_cast<EFoliageSprigStyleBP>(Core.Foliage.SprigStyle);
	Foliage.LeavesPerNode = Core.Foliage.LeavesPerNode;
	Foliage.MinFoliageBranchLevel = Core.Foliage.MinFoliageBranchLevel;
	Foliage.LeafLengthCm = Core.Foliage.LeafLengthCm;
	Foliage.LeafWidthCm = Core.Foliage.LeafWidthCm;
	Foliage.LeafCurlAmount = Core.Foliage.LeafCurlAmount;
	Foliage.LeafMidribFold = Core.Foliage.LeafMidribFold;
	Foliage.CanopyNormalTransferWeight = Core.Foliage.CanopyNormalTransferWeight;
	Foliage.FoliageDensity = Core.Foliage.FoliageDensity;
	Foliage.FoliageDensityMinMultiplier = Core.Foliage.FoliageDensityMinMultiplier;
	Foliage.FoliageDensityMaxMultiplier = Core.Foliage.FoliageDensityMaxMultiplier;
	Foliage.FoliageDensityOverrideMultiplier = Core.Foliage.FoliageDensityOverrideMultiplier;
	Foliage.CrownAiriness = Core.Foliage.CrownAiriness;
	Foliage.MinLightExposureForLeaves = Core.Foliage.MinLightExposureForLeaves;
	Foliage.WeepingCurtainLengthCm = Core.Foliage.WeepingCurtainLengthCm;
	Foliage.AerialRootCount = Core.Foliage.AerialRootCount;
	Foliage.BlossomFruitRatio = Core.Foliage.BlossomFruitRatio;
	Foliage.BlossomSizeCm = Core.Foliage.BlossomSizeCm;
	Foliage.SummerLeafColor = FLinearColor(Core.Foliage.SummerLeafColor.X, Core.Foliage.SummerLeafColor.Y, Core.Foliage.SummerLeafColor.Z, 1.0f);
	Foliage.SpringLeafColor = FLinearColor(Core.Foliage.SpringLeafColor.X, Core.Foliage.SpringLeafColor.Y, Core.Foliage.SpringLeafColor.Z, 1.0f);
	Foliage.AutumnLeafColor = FLinearColor(Core.Foliage.AutumnLeafColor.X, Core.Foliage.AutumnLeafColor.Y, Core.Foliage.AutumnLeafColor.Z, 1.0f);
	Foliage.BlossomFruitColor = FLinearColor(Core.Foliage.BlossomFruitColor.X, Core.Foliage.BlossomFruitColor.Y, Core.Foliage.BlossomFruitColor.Z, 1.0f);

	Phenology.bIsEvergreen = Core.Phenology.bIsEvergreen;
	Phenology.BudburstTempC = Core.Phenology.BudburstTempC;
	Phenology.AutumnStartTempC = Core.Phenology.AutumnStartTempC;
	Phenology.LeafDropTempC = Core.Phenology.LeafDropTempC;
	Phenology.SnowRetentionFactor = Core.Phenology.SnowRetentionFactor;
	Phenology.DefaultVitality = Core.Phenology.DefaultVitality;
	Phenology.BlossomPeakDay = Core.Phenology.BlossomPeakDay;

	LODPipeline.PipelineMode = static_cast<ETreeRenderPipelineModeBP>(Core.LOD.PipelineMode);
	LODPipeline.NaniteShapePreservation = static_cast<ETreeNanitePreservationBP>(Core.LOD.NaniteShapePreservation);
	LODPipeline.LOD1InteriorPruneRatio = Core.LOD.LOD1InteriorPruneRatio;
	LODPipeline.LOD1MaxAreaCompensationScale = Core.LOD.LOD1MaxAreaCompensationScale;
	LODPipeline.LODScreenSizes = {
		Core.LOD.LODScreenSizes[0], Core.LOD.LODScreenSizes[1], Core.LOD.LODScreenSizes[2],
		Core.LOD.LODScreenSizes[3], Core.LOD.LODScreenSizes[4]
	};
	LODPipeline.ImpostorGridSize = Core.LOD.ImpostorGridSize;
	LODPipeline.ImpostorAtlasResolution = Core.LOD.ImpostorAtlasResolution;
	LODPipeline.bHemisphereOctahedron = Core.LOD.bHemisphereOctahedron;
	LODPipeline.bLOD3ThreePlaneStar = Core.LOD.bLOD3ThreePlaneStar;
	LODPipeline.bLOD4CastShadow = Core.LOD.bLOD4CastShadow;
	LODPipeline.TwigCardAtlasResolution = Core.LOD.TwigCardAtlasResolution;

	Wind.TrunkSwayAmplitude = Core.Wind.TrunkSwayAmplitude;
	Wind.BranchBendAmplitude = Core.Wind.BranchBendAmplitude;
	Wind.LeafFlutterAmplitude = Core.Wind.LeafFlutterAmplitude;
	Wind.WPODisableDistanceCm = Core.Wind.WPODisableDistanceCm;

	MythicWonder.bEnableMythicWonder = Core.Mythic.bEnableMythicWonder;
	MythicWonder.BraidedTrunkStrandCount = Core.Mythic.BraidedTrunkStrandCount;
	MythicWonder.BraidHelixDegrees = Core.Mythic.BraidHelixDegrees;
	MythicWonder.bRandomizeTwistChirality = Core.Mythic.bRandomizeTwistChirality;
	MythicWonder.HollowCoreRadiusRatio = Core.Mythic.HollowCoreRadiusRatio;
	MythicWonder.RootArchCount = Core.Mythic.RootArchCount;
	MythicWonder.RootArchHeightRatio = Core.Mythic.RootArchHeightRatio;
	MythicWonder.CloudTierCount = Core.Mythic.CloudTierCount;
	MythicWonder.BarkEmissiveColor = FLinearColor(Core.Mythic.BarkEmissiveColor.X, Core.Mythic.BarkEmissiveColor.Y, Core.Mythic.BarkEmissiveColor.Z, 1.0f);
	MythicWonder.BarkEmissiveStrength = Core.Mythic.BarkEmissiveStrength;
	MythicWonder.BarkMetallic = Core.Mythic.BarkMetallic;
	MythicWonder.SpiritVeinScale = Core.Mythic.SpiritVeinScale;
	MythicWonder.FoliageMythicAlbedoColor = FLinearColor(Core.Mythic.FoliageMythicAlbedoColor.X, Core.Mythic.FoliageMythicAlbedoColor.Y, Core.Mythic.FoliageMythicAlbedoColor.Z, 1.0f);
	MythicWonder.FoliageMythicColorMix = Core.Mythic.FoliageMythicColorMix;
	MythicWonder.FoliageEmissiveColor = FLinearColor(Core.Mythic.FoliageEmissiveColor.X, Core.Mythic.FoliageEmissiveColor.Y, Core.Mythic.FoliageEmissiveColor.Z, 1.0f);
	MythicWonder.FoliageEmissiveStrength = Core.Mythic.FoliageEmissiveStrength;
	MythicWonder.HangingSpiritRibbonCount = Core.Mythic.HangingSpiritRibbonCount;
	MythicWonder.HangingSpiritRibbonLengthCm = Core.Mythic.HangingSpiritRibbonLengthCm;
	MythicWonder.SpiritOrbCount = Core.Mythic.SpiritOrbCount;
	MythicWonder.SpiritOrbRadiusCm = Core.Mythic.SpiritOrbRadiusCm;
	MythicWonder.SpiritOrbStyle = Core.Mythic.SpiritOrbStyle;
	MythicWonder.SpiritAuraColor = FLinearColor(Core.Mythic.SpiritAuraColor.X, Core.Mythic.SpiritAuraColor.Y, Core.Mythic.SpiritAuraColor.Z, 1.0f);
	MythicWonder.SpiritAuraEmissiveColor = FLinearColor(Core.Mythic.SpiritAuraEmissiveColor.X, Core.Mythic.SpiritAuraEmissiveColor.Y, Core.Mythic.SpiritAuraEmissiveColor.Z, 1.0f);
	MythicWonder.SpiritAuraEmissiveStrength = Core.Mythic.SpiritAuraEmissiveStrength;
	MythicWonder.SpiritPulseSpeed = Core.Mythic.SpiritPulseSpeed;
}

PFT::FTreeCoreParams UTreeSpeciesDataAsset::ToCoreParams(float AgeOverride, bool bFastPreview) const
{
	PFT::FTreeCoreParams Out;
	Out.Preset = static_cast<PFT::ETreeSpeciesPreset>(SpeciesPreset);
	Out.Architecture = static_cast<PFT::ETreeArchitectureModel>(Architecture);
	Out.AgeNormalized = (AgeOverride >= 0.0f) ? FMath::Clamp(AgeOverride, 0.0f, 1.0f) : DefaultAgeNormalized;
	Out.SelfPruningStrength = SelfPruningStrength;
	Out.EnvironmentalBias = PFT::FromFVector(EnvironmentalBias);
	Out.bFastPreview = bFastPreview;

	Out.Trunk.TreeHeightCm = Trunk.TreeHeightCm;
	Out.Trunk.BaseRadiusCm = Trunk.BaseRadiusCm;
	Out.Trunk.CrownBaseRatio = Trunk.CrownBaseRatio;
	Out.Trunk.MainStemCount = Trunk.MainStemCount;
	Out.Trunk.PipeModelExponent = Trunk.PipeModelExponent;
	Out.Trunk.MinTipRadiusCm = Trunk.MinTipRadiusCm;
	Out.Trunk.TrunkTwistDeg = Trunk.TrunkTwistDeg;
	Out.Trunk.TrunkGnarliness = Trunk.TrunkGnarliness;
	Out.Trunk.KnotBumpStrength = Trunk.KnotBumpStrength;
	Out.Trunk.LOD0RadialSegments = Trunk.LOD0RadialSegments;
	Out.Trunk.BarkUVTilingPerMeter = Trunk.BarkUVTilingPerMeter;
	Out.Trunk.TrunkProfile = static_cast<PFT::ETrunkProfileStyle>(Trunk.TrunkProfile);
	Out.Trunk.BranchForm = static_cast<PFT::EBranchFormStyle>(Trunk.BranchForm);
	Out.Trunk.BarkStyle = static_cast<PFT::EBarkTextureStyle>(Trunk.BarkStyle);
	Out.Trunk.BarkBaseColor = {Trunk.BarkBaseColor.R, Trunk.BarkBaseColor.G, Trunk.BarkBaseColor.B};
	Out.Trunk.MossColor = {Trunk.MossColor.R, Trunk.MossColor.G, Trunk.MossColor.B};
	Out.Trunk.BarkMossHeightRatio = Trunk.BarkMossHeightRatio;
	Out.Trunk.TaperCurve = SampleCurveToLUT(Trunk.TrunkTaperCurve, 1.0f, 0.12f);

	Out.Root.bEnableRootFlare = RootFlare.bEnableRootFlare;
	Out.Root.ButtressCount = RootFlare.ButtressCount;
	Out.Root.FlareHeightRatio = RootFlare.FlareHeightRatio;
	Out.Root.FlareRadiusMultiplier = RootFlare.FlareRadiusMultiplier;
	Out.Root.ButtressRidgeSharpness = RootFlare.ButtressRidgeSharpness;
	Out.Root.RootNoiseAmplitude = RootFlare.RootNoiseAmplitude;
	Out.Root.SurfaceRootCount = RootFlare.SurfaceRootCount;
	Out.Root.SurfaceRootReachMultiplier = RootFlare.SurfaceRootReachMultiplier;
	Out.Root.TerrainRootExtensionCm = RootFlare.TerrainRootExtensionCm;
	Out.Root.TerrainSlopeDegrees = RootFlare.TerrainSlopeDegrees;
	Out.Root.TerrainSlopeAzimuthDeg = RootFlare.TerrainSlopeAzimuthDeg;

	Out.Crown.Shape = static_cast<PFT::ECrownEnvelopeShape>(Crown.Shape);
	Out.Crown.CrownRadiusCm = Crown.CrownRadiusCm;
	Out.Crown.CrownHeightCm = Crown.CrownHeightCm;
	Out.Crown.SubCrownLobeCount = Crown.SubCrownLobeCount;
	Out.Crown.WhorlTierCount = Crown.WhorlTierCount;
	Out.Crown.CrownAsymmetryOffsetCm = {static_cast<float>(Crown.CrownAsymmetryOffsetCm.X), static_cast<float>(Crown.CrownAsymmetryOffsetCm.Y)};
	Out.Crown.AttractorCount = Crown.AttractorCount;
	Out.Crown.AttractionRadiusCm = Crown.AttractionRadiusCm;
	Out.Crown.KillRadiusCm = Crown.KillRadiusCm;
	Out.Crown.StepLengthCm = Crown.StepLengthCm;
	Out.Crown.MaxIterations = Crown.MaxIterations;
	Out.Crown.WidthProfileCurve = SampleCurveToLUT(Crown.CrownWidthProfileCurve, 0.65f, 0.45f);

	for (int32 i = 0; i < 4; ++i)
	{
		if (BranchLevels.IsValidIndex(i))
		{
			const FTreeBranchLevelSettings& Src = BranchLevels[i];
			PFT::FBranchLevelCoreParams& Dst = Out.Levels[static_cast<size_t>(i)];
			Dst.BranchDensity = Src.BranchDensity;
			Dst.SplitAngleDeg = Src.SplitAngleDeg;
			Dst.LengthDecay = Src.LengthDecay;
			Dst.Phototropism = Src.Phototropism;
			Dst.GravitropismDroop = Src.GravitropismDroop;
			Dst.TipUpwardBias = Src.TipUpwardBias;
			Dst.BranchCollarFlare = Src.BranchCollarFlare;
			Dst.LOD0RadialSegments = Src.LOD0RadialSegments;
		}
	}

	Out.Foliage.bGenerateFoliage = Foliage.bGenerateFoliage;
	Out.Foliage.Phyllotaxis = static_cast<PFT::EPhyllotaxisMode>(Foliage.Phyllotaxis);
	Out.Foliage.GeometryMode = static_cast<PFT::ELeafGeometryMode>(Foliage.GeometryMode);
	Out.Foliage.SprigStyle = static_cast<PFT::EFoliageSprigStyle>(Foliage.SprigStyle);
	Out.Foliage.LeavesPerNode = Foliage.LeavesPerNode;
	Out.Foliage.MinFoliageBranchLevel = Foliage.MinFoliageBranchLevel;
	Out.Foliage.LeafLengthCm = Foliage.LeafLengthCm;
	Out.Foliage.LeafWidthCm = Foliage.LeafWidthCm;
	Out.Foliage.LeafCurlAmount = Foliage.LeafCurlAmount;
	Out.Foliage.LeafMidribFold = Foliage.LeafMidribFold;
	Out.Foliage.CanopyNormalTransferWeight = Foliage.CanopyNormalTransferWeight;
	Out.Foliage.FoliageDensity = Foliage.FoliageDensity;
	Out.Foliage.FoliageDensityMinMultiplier = Foliage.FoliageDensityMinMultiplier;
	Out.Foliage.FoliageDensityMaxMultiplier = Foliage.FoliageDensityMaxMultiplier;
	Out.Foliage.FoliageDensityOverrideMultiplier = Foliage.FoliageDensityOverrideMultiplier;
	Out.Foliage.CrownAiriness = Foliage.CrownAiriness;
	Out.Foliage.MinLightExposureForLeaves = Foliage.MinLightExposureForLeaves;
	Out.Foliage.WeepingCurtainLengthCm = Foliage.WeepingCurtainLengthCm;
	Out.Foliage.AerialRootCount = Foliage.AerialRootCount;
	Out.Foliage.BlossomFruitRatio = Foliage.BlossomFruitRatio;
	Out.Foliage.BlossomSizeCm = Foliage.BlossomSizeCm;
	Out.Foliage.SummerLeafColor = {Foliage.SummerLeafColor.R, Foliage.SummerLeafColor.G, Foliage.SummerLeafColor.B};
	Out.Foliage.SpringLeafColor = {Foliage.SpringLeafColor.R, Foliage.SpringLeafColor.G, Foliage.SpringLeafColor.B};
	Out.Foliage.AutumnLeafColor = {Foliage.AutumnLeafColor.R, Foliage.AutumnLeafColor.G, Foliage.AutumnLeafColor.B};
	Out.Foliage.BlossomFruitColor = {Foliage.BlossomFruitColor.R, Foliage.BlossomFruitColor.G, Foliage.BlossomFruitColor.B};

	Out.Phenology.bIsEvergreen = Phenology.bIsEvergreen;
	Out.Phenology.BudburstTempC = Phenology.BudburstTempC;
	Out.Phenology.AutumnStartTempC = Phenology.AutumnStartTempC;
	Out.Phenology.LeafDropTempC = Phenology.LeafDropTempC;
	Out.Phenology.SnowRetentionFactor = Phenology.SnowRetentionFactor;
	Out.Phenology.DefaultVitality = Phenology.DefaultVitality;
	Out.Phenology.BlossomPeakDay = Phenology.BlossomPeakDay;

	Out.LOD.PipelineMode = static_cast<PFT::ETreeRenderPipelineMode>(LODPipeline.PipelineMode);
	Out.LOD.NaniteShapePreservation = static_cast<PFT::ENanitePreservationChoice>(LODPipeline.NaniteShapePreservation);
	Out.LOD.LOD1InteriorPruneRatio = LODPipeline.LOD1InteriorPruneRatio;
	Out.LOD.LOD1MaxAreaCompensationScale = LODPipeline.LOD1MaxAreaCompensationScale;
	for (int32 i = 0; i < 5; ++i)
	{
		if (LODPipeline.LODScreenSizes.IsValidIndex(i))
		{
			Out.LOD.LODScreenSizes[static_cast<size_t>(i)] = LODPipeline.LODScreenSizes[i];
		}
	}
	Out.LOD.ImpostorGridSize = LODPipeline.ImpostorGridSize;
	Out.LOD.ImpostorAtlasResolution = LODPipeline.ImpostorAtlasResolution;
	Out.LOD.bHemisphereOctahedron = LODPipeline.bHemisphereOctahedron;
	Out.LOD.bLOD3ThreePlaneStar = LODPipeline.bLOD3ThreePlaneStar;
	Out.LOD.bLOD4CastShadow = LODPipeline.bLOD4CastShadow;
	Out.LOD.TwigCardAtlasResolution = LODPipeline.TwigCardAtlasResolution;

	Out.Wind.TrunkSwayAmplitude = Wind.TrunkSwayAmplitude;
	Out.Wind.BranchBendAmplitude = Wind.BranchBendAmplitude;
	Out.Wind.LeafFlutterAmplitude = Wind.LeafFlutterAmplitude;
	Out.Wind.WPODisableDistanceCm = Wind.WPODisableDistanceCm;

	Out.Mythic.bEnableMythicWonder = MythicWonder.bEnableMythicWonder;
	Out.Mythic.BraidedTrunkStrandCount = MythicWonder.BraidedTrunkStrandCount;
	Out.Mythic.BraidHelixDegrees = MythicWonder.BraidHelixDegrees;
	Out.Mythic.bRandomizeTwistChirality = MythicWonder.bRandomizeTwistChirality;
	Out.Mythic.HollowCoreRadiusRatio = MythicWonder.HollowCoreRadiusRatio;
	Out.Mythic.RootArchCount = MythicWonder.RootArchCount;
	Out.Mythic.RootArchHeightRatio = MythicWonder.RootArchHeightRatio;
	Out.Mythic.CloudTierCount = MythicWonder.CloudTierCount;
	Out.Mythic.BarkEmissiveColor = {MythicWonder.BarkEmissiveColor.R, MythicWonder.BarkEmissiveColor.G, MythicWonder.BarkEmissiveColor.B};
	Out.Mythic.BarkEmissiveStrength = MythicWonder.BarkEmissiveStrength;
	Out.Mythic.BarkMetallic = MythicWonder.BarkMetallic;
	Out.Mythic.SpiritVeinScale = MythicWonder.SpiritVeinScale;
	Out.Mythic.FoliageMythicAlbedoColor = {MythicWonder.FoliageMythicAlbedoColor.R, MythicWonder.FoliageMythicAlbedoColor.G, MythicWonder.FoliageMythicAlbedoColor.B};
	Out.Mythic.FoliageMythicColorMix = MythicWonder.FoliageMythicColorMix;
	Out.Mythic.FoliageEmissiveColor = {MythicWonder.FoliageEmissiveColor.R, MythicWonder.FoliageEmissiveColor.G, MythicWonder.FoliageEmissiveColor.B};
	Out.Mythic.FoliageEmissiveStrength = MythicWonder.FoliageEmissiveStrength;
	Out.Mythic.HangingSpiritRibbonCount = MythicWonder.HangingSpiritRibbonCount;
	Out.Mythic.HangingSpiritRibbonLengthCm = MythicWonder.HangingSpiritRibbonLengthCm;
	Out.Mythic.SpiritOrbCount = MythicWonder.SpiritOrbCount;
	Out.Mythic.SpiritOrbRadiusCm = MythicWonder.SpiritOrbRadiusCm;
	Out.Mythic.SpiritOrbStyle = MythicWonder.SpiritOrbStyle;
	Out.Mythic.SpiritAuraColor = {MythicWonder.SpiritAuraColor.R, MythicWonder.SpiritAuraColor.G, MythicWonder.SpiritAuraColor.B};
	Out.Mythic.SpiritAuraEmissiveColor = {MythicWonder.SpiritAuraEmissiveColor.R, MythicWonder.SpiritAuraEmissiveColor.G, MythicWonder.SpiritAuraEmissiveColor.B};
	Out.Mythic.SpiritAuraEmissiveStrength = MythicWonder.SpiritAuraEmissiveStrength;
	Out.Mythic.SpiritPulseSpeed = MythicWonder.SpiritPulseSpeed;

	if (AgeOverride >= 0.0f)
	{
		return PFT::ApplyAgeModulation(Out, AgeOverride);
	}
	return Out;
}

FPrimaryAssetId UTreeSpeciesDataAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(FPrimaryAssetType(TEXT("TreeSpecies")), GetFName());
}
