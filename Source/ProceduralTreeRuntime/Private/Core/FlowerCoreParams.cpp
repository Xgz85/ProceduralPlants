#include "Core/FlowerCoreParams.h"

namespace PFT
{
	const char* GetFlowerPresetName(EFlowerSpeciesPreset Preset)
	{
		switch (Preset)
		{
		case EFlowerSpeciesPreset::Rose:                  return "Rose";
		case EFlowerSpeciesPreset::Peony:                 return "Peony";
		case EFlowerSpeciesPreset::Tulip:                 return "Tulip";
		case EFlowerSpeciesPreset::Lotus:                 return "Lotus";
		case EFlowerSpeciesPreset::Sunflower:             return "Sunflower";
		case EFlowerSpeciesPreset::Lily:                  return "Lily";
		case EFlowerSpeciesPreset::Orchid:                return "Orchid";
		case EFlowerSpeciesPreset::MorningGlory:          return "MorningGlory";
		case EFlowerSpeciesPreset::LilyOfTheValley:       return "LilyOfTheValley";
		case EFlowerSpeciesPreset::Lavender:              return "Lavender";
		case EFlowerSpeciesPreset::Hydrangea:             return "Hydrangea";
		case EFlowerSpeciesPreset::Daisy:                 return "Daisy";
		case EFlowerSpeciesPreset::Poppy:                 return "Poppy";
		case EFlowerSpeciesPreset::SpiderLily:            return "SpiderLily";
		case EFlowerSpeciesPreset::NinePetalSpiritLotus:  return "NinePetalSpiritLotus";
		case EFlowerSpeciesPreset::StarlightSpiritOrchid: return "StarlightSpiritOrchid";
		case EFlowerSpeciesPreset::NetherworldSpiritLily: return "NetherworldSpiritLily";
		default:                                          return "Rose";
		}
	}

	bool IsSpiritFlowerPreset(EFlowerSpeciesPreset Preset)
	{
		return Preset == EFlowerSpeciesPreset::NinePetalSpiritLotus
			|| Preset == EFlowerSpeciesPreset::StarlightSpiritOrchid
			|| Preset == EFlowerSpeciesPreset::NetherworldSpiritLily;
	}

	FFlowerCoreParams MakeFlowerPresetParams(EFlowerSpeciesPreset Preset)
	{
		FFlowerCoreParams P;
		P.Species = Preset;

		switch (Preset)
		{
		case EFlowerSpeciesPreset::Rose:
		{
			// Velvet Crimson Garden Rose (M1+M2+M3): tight spiral heart flaring to involute-rolled outer petals
			P.PetalMethod = EPetalGeometryMethod::SpiralInvolute;
			P.Inflorescence = EInflorescenceType::Solitary;
			P.LeafStyle = EFlowerLeafStyle::CompoundRose;
			P.BloomOpenness = 0.86f;
			P.PlantHeightCm = 54.0f;
			P.StemBaseRadiusCm = 0.55f;
			P.StemTipRadiusCm = 0.34f;
			P.StemCurveAmount = 0.20f;
			P.PetalLayers = 7;
			P.PetalsPerLayer = 5;
			P.PetalLengthCm = 7.8f;
			P.PetalWidthCm = 6.8f;
			P.PetalShapePowerA = 0.42f;
			P.PetalShapePowerB = 0.26f;
			P.TipNotchDepth = 0.06f;
			P.CupCurvature = 0.48f;
			P.LongitudinalCurlDeg = -18.0f; // High-centered cupped goblet heart with involute rolled outer lips!
			P.InnerTiltDeg = 7.0f;
			P.OuterTiltDeg = 58.0f;
			P.InvoluteEdgeCurl = 0.92f;
			P.MidribFold = 0.05f;
			P.RuffleAmplitudeCm = 0.26f;
			P.RuffleFrequency = 3.2f;
			P.CalyxSepalCount = 5;
			P.DiscRadiusCm = 0.68f;
			P.StamenCount = 0; // Hidden inside dense spiral rose heart
			P.LeafCount = 5;
			P.LeafLengthCm = 12.5f;
			P.LeafWidthCm = 7.5f;
			P.PetalBaseColor = {0.28f, 0.010f, 0.025f};
			P.PetalMidColor  = {0.64f, 0.026f, 0.062f};
			P.PetalEdgeColor = {0.84f, 0.095f, 0.145f};
			P.AltHueColor    = {0.72f, 0.14f, 0.22f};
			P.StemLeafColor  = {0.036f, 0.115f, 0.028f};
			P.PetalRoughness = 0.58f;
			P.VelvetSheen = 0.78f;
			P.Translucency = 0.62f;
			P.VeinStrength = 0.42f;
			P.LeafRoughness = 0.54f;
			P.LeafSpecular = 0.18f;
			break;
		}
		case EFlowerSpeciesPreset::Peony:
		{
			// Imperial Silk Peony (牡丹, M2+M3+M6): lavish ruffled silk double-petals + rich golden stamen crown
			P.PetalMethod = EPetalGeometryMethod::RuffledBuckled;
			P.Inflorescence = EInflorescenceType::Solitary;
			P.LeafStyle = EFlowerLeafStyle::SerratedOvate;
			P.BloomOpenness = 0.92f;
			P.PlantHeightCm = 60.0f;
			P.StemBaseRadiusCm = 0.68f;
			P.StemTipRadiusCm = 0.45f;
			P.StemCurveAmount = 0.18f;
			P.PetalLayers = 6;
			P.PetalsPerLayer = 7;
			P.PetalLengthCm = 9.2f;
			P.PetalWidthCm = 8.4f;
			P.PetalShapePowerA = 0.38f;
			P.PetalShapePowerB = 0.24f;
			P.TipNotchDepth = 0.12f;
			P.CupCurvature = 0.28f;
			P.LongitudinalCurlDeg = 32.0f;
			P.InnerTiltDeg = 22.0f;
			P.OuterTiltDeg = 84.0f;
			P.InvoluteEdgeCurl = 0.22f;
			P.MidribFold = 0.06f;
			P.RuffleAmplitudeCm = 0.95f;
			P.RuffleFrequency = 6.5f;
			P.CalyxSepalCount = 5;
			P.DiscRadiusCm = 1.65f;
			P.DiscDomeHeightCm = 0.55f;
			P.StamenCount = 34;
			P.StamenLengthCm = 3.2f;
			P.StamenSpreadDeg = 34.0f;
			P.LeafCount = 6;
			P.LeafLengthCm = 15.0f;
			P.LeafWidthCm = 9.2f;
			P.PetalBaseColor = {0.52f, 0.045f, 0.16f};
			P.PetalMidColor  = {0.82f, 0.22f, 0.42f};
			P.PetalEdgeColor = {0.96f, 0.68f, 0.78f};
			P.AltHueColor    = {0.92f, 0.36f, 0.52f};
			P.StamenColor    = {0.88f, 0.64f, 0.04f};
			P.StemLeafColor  = {0.045f, 0.132f, 0.036f};
			P.PetalRoughness = 0.52f;
			P.VelvetSheen = 0.58f;
			P.Translucency = 0.82f;
			P.VeinStrength = 0.55f;
			P.LeafRoughness = 0.64f;
			P.LeafSpecular = 0.14f;
			break;
		}
		case EFlowerSpeciesPreset::Tulip:
		{
			// Dutch Cupped Tulip (M1): 6 sleek waxy double-whorl cupped petals + clasping glaucous strap leaves
			P.PetalMethod = EPetalGeometryMethod::ParametricCupped;
			P.Inflorescence = EInflorescenceType::Solitary;
			P.LeafStyle = EFlowerLeafStyle::StrapClasping;
			P.BloomOpenness = 0.72f;
			P.PlantHeightCm = 44.0f;
			P.StemBaseRadiusCm = 0.55f;
			P.StemTipRadiusCm = 0.42f;
			P.StemCurveAmount = 0.12f;
			P.PetalLayers = 2;
			P.PetalsPerLayer = 3;
			P.PetalLengthCm = 9.5f;
			P.PetalWidthCm = 6.2f;
			P.PetalShapePowerA = 0.40f;
			P.PetalShapePowerB = 0.36f;
			P.TipNotchDepth = 0.0f;
			P.CupCurvature = 0.52f;
			P.LongitudinalCurlDeg = -26.0f; // Inward goblet cup (tightens cleanly in buds, opens gracefully in full bloom!)
			P.InnerTiltDeg = 28.0f;
			P.OuterTiltDeg = 46.0f;
			P.InvoluteEdgeCurl = 0.0f;
			P.MidribFold = 0.08f;
			P.RuffleAmplitudeCm = 0.06f;
			P.RuffleFrequency = 2.0f;
			P.bGenerateCalyx = false; // Tulips have 6 tepals, no green outer calyx!
			P.DiscRadiusCm = 0.75f;
			P.StamenCount = 6;
			P.StamenLengthCm = 3.8f;
			P.StamenSpreadDeg = 14.0f;
			P.LeafCount = 3;
			P.LeafLengthCm = 24.0f;
			P.LeafWidthCm = 6.2f;
			P.LeafCurlDeg = 24.0f;
			P.PetalBaseColor = {0.72f, 0.42f, 0.02f};  // Sunburst golden base!
			P.PetalMidColor  = {0.82f, 0.12f, 0.03f};  // Flame scarlet body
			P.PetalEdgeColor = {0.94f, 0.54f, 0.05f};  // Flame amber rim
			P.AltHueColor    = {0.86f, 0.68f, 0.06f};
			P.StamenColor    = {0.10f, 0.07f, 0.04f};  // Dark tulip anthers
			P.StemLeafColor  = {0.062f, 0.155f, 0.068f}; // Glaucous blue-green tulip leaf
			P.PetalRoughness = 0.38f;
			P.VelvetSheen = 0.25f;
			P.Translucency = 0.68f;
			P.VeinStrength = 0.35f;
			P.LeafRoughness = 0.56f;
			P.LeafSpecular = 0.16f;
			break;
		}
		case EFlowerSpeciesPreset::Lotus:
		{
			// Sacred Pink Water Lotus (荷花, M1+M3+M6): pointed layered petals + conical golden seedpod + floating peltate pads
			P.PetalMethod = EPetalGeometryMethod::SpiralInvolute;
			P.Inflorescence = EInflorescenceType::Solitary;
			P.LeafStyle = EFlowerLeafStyle::PeltateLotusPad;
			P.BloomOpenness = 0.90f;
			P.PlantHeightCm = 64.0f;
			P.StemBaseRadiusCm = 0.72f;
			P.StemTipRadiusCm = 0.58f;
			P.StemCurveAmount = 0.14f;
			P.PetalLayers = 4;
			P.PetalsPerLayer = 6;
			P.PetalLengthCm = 11.8f;
			P.PetalWidthCm = 5.6f;
			P.PetalShapePowerA = 0.48f;
			P.PetalShapePowerB = 0.72f; // Classic pointed boat-shaped lotus petal!
			P.TipNotchDepth = 0.0f;
			P.CupCurvature = 0.44f;
			P.LongitudinalCurlDeg = -18.0f;
			P.InnerTiltDeg = 24.0f;
			P.OuterTiltDeg = 76.0f;
			P.InvoluteEdgeCurl = 0.05f;
			P.MidribFold = 0.16f;
			P.RuffleAmplitudeCm = 0.16f;
			P.RuffleFrequency = 3.0f;
			P.CalyxSepalCount = 4;
			P.DiscRadiusCm = 2.6f;
			P.DiscDomeHeightCm = 2.4f;
			P.DiscSeedCount = 19; // Sculpted conical lotus seedpod receptacle!
			P.StamenCount = 32;
			P.StamenLengthCm = 3.4f;
			P.StamenSpreadDeg = 32.0f;
			P.LeafCount = 3;
			P.LeafLengthCm = 28.0f;
			P.LeafWidthCm = 28.0f;
			P.PetalBaseColor = {0.94f, 0.88f, 0.74f}; // Creamy ivory base
			P.PetalMidColor  = {0.92f, 0.52f, 0.64f}; // Soft lotus blush
			P.PetalEdgeColor = {0.82f, 0.18f, 0.38f}; // Rich magenta-pink pointed tips!
			P.AltHueColor    = {0.96f, 0.78f, 0.84f};
			P.StamenColor    = {0.84f, 0.66f, 0.06f};
			P.StemLeafColor  = {0.048f, 0.145f, 0.045f};
			P.PetalRoughness = 0.48f;
			P.VelvetSheen = 0.32f;
			P.Translucency = 0.85f;
			P.VeinStrength = 0.62f;
			P.LeafRoughness = 0.80f; // Superhydrophobic velvety Lotus Effect pads!
			P.LeafSpecular = 0.09f;
			break;
		}
		case EFlowerSpeciesPreset::Sunflower:
		{
			// Giant Golden Sunflower (向日葵, M1+M6): Vogel Fibonacci spiral seed disc + double-ring golden ray petals
			P.PetalMethod = EPetalGeometryMethod::ParametricCupped;
			P.Inflorescence = EInflorescenceType::Solitary;
			P.LeafStyle = EFlowerLeafStyle::CordateHeart;
			P.BloomOpenness = 0.95f;
			P.PlantHeightCm = 135.0f;
			P.StemBaseRadiusCm = 1.65f;
			P.StemTipRadiusCm = 1.15f;
			P.StemCurveAmount = 0.28f; // Classic gently nodding sunflower neck
			P.PetalLayers = 2;
			P.PetalsPerLayer = 21; // Fibonacci 21-ray outer + 21-ray inner!
			P.PetalLengthCm = 11.2f;
			P.PetalWidthCm = 3.6f;
			P.PetalShapePowerA = 0.36f;
			P.PetalShapePowerB = 0.68f;
			P.TipNotchDepth = 0.0f;
			P.CupCurvature = 0.14f;
			P.LongitudinalCurlDeg = 22.0f;
			P.InnerTiltDeg = 76.0f;
			P.OuterTiltDeg = 88.0f;
			P.MidribFold = 0.20f;
			P.RuffleAmplitudeCm = 0.22f;
			P.RuffleFrequency = 3.5f;
			P.CalyxSepalCount = 14;
			P.DiscRadiusCm = 9.2f;
			P.DiscDomeHeightCm = 2.6f;
			P.DiscSeedCount = 160; // Real 3D Vogel Fibonacci phyllotaxis disc florets!
			P.StamenCount = 0;
			P.LeafCount = 6;
			P.LeafLengthCm = 22.0f;
			P.LeafWidthCm = 18.0f;
			P.LeafCurlDeg = 38.0f;
			P.PetalBaseColor = {0.72f, 0.32f, 0.01f};  // Warm amber base ring
			P.PetalMidColor  = {0.94f, 0.66f, 0.02f};  // Iconic sunflower gold
			P.PetalEdgeColor = {0.98f, 0.80f, 0.08f};  // Bright sunlit tips
			P.AltHueColor    = {0.88f, 0.52f, 0.02f};
			P.StamenColor    = {0.075f, 0.042f, 0.018f}; // Rich espresso-brown seed disc!
			P.StemLeafColor  = {0.058f, 0.145f, 0.030f};
			P.PetalRoughness = 0.54f;
			P.VelvetSheen = 0.35f;
			P.Translucency = 0.76f;
			P.VeinStrength = 0.58f;
			P.LeafRoughness = 0.72f; // Pubescent/hairy matte sunflower heart leaves!
			P.LeafSpecular = 0.12f;
			break;
		}
		case EFlowerSpeciesPreset::Lily:
		{
			// Oriental Stargazer / Casablanca Lily (百合, M1+M2+M4+M6): 6 recurved speckled tepals + 6 arching stamens
			P.PetalMethod = EPetalGeometryMethod::RuffledBuckled;
			P.Inflorescence = EInflorescenceType::ClusterUmbel;
			P.LeafStyle = EFlowerLeafStyle::LanceolateSlender;
			P.BloomOpenness = 0.90f;
			P.PlantHeightCm = 76.0f;
			P.StemBaseRadiusCm = 0.62f;
			P.StemTipRadiusCm = 0.40f;
			P.StemCurveAmount = 0.15f;
			P.FloretCount = 3;
			P.InflorescenceSpreadCm = 8.5f;
			P.PetalLayers = 2;
			P.PetalsPerLayer = 3;
			P.PetalLengthCm = 13.5f;
			P.PetalWidthCm = 5.4f;
			P.PetalShapePowerA = 0.52f;
			P.PetalShapePowerB = 0.68f;
			P.CupCurvature = -0.18f; // Gently convex recurved tepals!
			P.LongitudinalCurlDeg = 82.0f; // Classic lily flare-and-recurve!
			P.InnerTiltDeg = 38.0f;
			P.OuterTiltDeg = 52.0f;
			P.MidribFold = 0.22f;
			P.RuffleAmplitudeCm = 0.42f;
			P.RuffleFrequency = 5.5f;
			P.bGenerateCalyx = false;
			P.DiscRadiusCm = 0.85f;
			P.StamenCount = 6;
			P.StamenLengthCm = 9.2f;
			P.StamenSpreadDeg = 22.0f;
			P.LeafCount = 10;
			P.LeafLengthCm = 14.5f;
			P.LeafWidthCm = 3.2f;
			P.PetalBaseColor = {0.26f, 0.48f, 0.08f};  // Fresh chartreuse-lime throat!
			P.PetalMidColor  = {0.95f, 0.92f, 0.90f};  // Pure porcelain white
			P.PetalEdgeColor = {0.92f, 0.54f, 0.68f};  // Delicate blush-rose margin
			P.AltHueColor    = {0.96f, 0.95f, 0.92f};
			P.StamenColor    = {0.42f, 0.11f, 0.02f};  // Cinnamon-rust lily pollen anthers!
			P.StemLeafColor  = {0.042f, 0.135f, 0.032f};
			P.PetalRoughness = 0.42f;
			P.VelvetSheen = 0.22f;
			P.Translucency = 0.78f;
			P.VeinStrength = 0.48f;
			P.SpeckleStrength = 0.65f; // Authentic crimson nectar papillae speckles!
			P.LeafRoughness = 0.50f;
			P.LeafSpecular = 0.20f;
			break;
		}
		case EFlowerSpeciesPreset::Orchid:
		{
			// Phalaenopsis Moth Orchid (蝴蝶兰, M5+M6): strict bilateral symmetry along a graceful arching flower spike
			P.PetalMethod = EPetalGeometryMethod::ZygomorphicOrchid;
			P.Inflorescence = EInflorescenceType::ArchingRaceme;
			P.LeafStyle = EFlowerLeafStyle::StrapClasping;
			P.BloomOpenness = 0.94f;
			P.PlantHeightCm = 62.0f;
			P.StemBaseRadiusCm = 0.44f;
			P.StemTipRadiusCm = 0.22f;
			P.StemCurveAmount = 0.65f; // Iconic fountain-arching orchid spike!
			P.FloretCount = 6;
			P.InflorescenceSpreadCm = 24.0f;
			P.PetalLengthCm = 5.4f;
			P.PetalWidthCm = 5.8f;
			P.CupCurvature = 0.16f;
			P.LongitudinalCurlDeg = 22.0f;
			P.RuffleAmplitudeCm = 0.18f;
			P.RuffleFrequency = 3.0f;
			P.LabellumScale = 1.05f;
			P.bGenerateCalyx = false;
			P.StamenCount = 0; // Orchid column built directly inside M5 builder
			P.LeafCount = 4;
			P.LeafLengthCm = 18.0f;
			P.LeafWidthCm = 7.4f;
			P.LeafCurlDeg = 42.0f;
			P.PetalBaseColor = {0.92f, 0.62f, 0.76f};
			P.PetalMidColor  = {0.96f, 0.90f, 0.94f};  // Silk pearl-blush wings
			P.PetalEdgeColor = {0.98f, 0.96f, 0.98f};
			P.LabellumColor  = {0.62f, 0.04f, 0.26f};  // Vivid magenta-burgundy orchid lip!
			P.StamenColor    = {0.92f, 0.68f, 0.08f};  // Golden throat crest
			P.StemLeafColor  = {0.042f, 0.125f, 0.036f};
			P.PetalRoughness = 0.40f;
			P.VelvetSheen = 0.36f;
			P.Translucency = 0.80f;
			P.VeinStrength = 0.52f;
			P.SpeckleStrength = 0.42f;
			P.LeafRoughness = 0.48f; // Thick waxy-satin Phalaenopsis strap leaves
			P.LeafSpecular = 0.22f;
			break;
		}
		case EFlowerSpeciesPreset::MorningGlory:
		{
			// Heavenly Blue Morning Glory (牵牛花, M4): seamless 5-ribbed polar trumpet loft
			P.PetalMethod = EPetalGeometryMethod::TrumpetBellLoft;
			P.Inflorescence = EInflorescenceType::ClumpMultiStem;
			P.LeafStyle = EFlowerLeafStyle::CordateHeart;
			P.BloomOpenness = 0.94f;
			P.PlantHeightCm = 46.0f;
			P.StemBaseRadiusCm = 0.34f;
			P.StemTipRadiusCm = 0.20f;
			P.StemCurveAmount = 0.42f;
			P.StemCount = 3;
			P.FloretCount = 4;
			P.InflorescenceSpreadCm = 14.0f;
			P.PetalLengthCm = 8.4f;
			P.PetalWidthCm = 8.8f;
			P.TrumpetTubeRadiusCm = 0.55f;
			P.TrumpetFlarePower = 2.45f;
			P.TrumpetLobeCount = 5;
			P.TrumpetLobeAmplitude = 0.09f;
			P.LongitudinalCurlDeg = 68.0f;
			P.CalyxSepalCount = 5;
			P.StamenCount = 5;
			P.StamenLengthCm = 3.6f;
			P.StamenSpreadDeg = 8.0f;
			P.LeafCount = 6;
			P.LeafLengthCm = 11.5f;
			P.LeafWidthCm = 9.8f;
			P.PetalBaseColor = {0.96f, 0.94f, 0.72f};  // Luminous cream-yellow throat star!
			P.PetalMidColor  = {0.14f, 0.26f, 0.86f};  // Heavenly cobalt-azure blue!
			P.PetalEdgeColor = {0.26f, 0.16f, 0.78f};  // Violet-blue flared rim
			P.AltHueColor    = {0.42f, 0.12f, 0.72f};
			P.StamenColor    = {0.94f, 0.92f, 0.78f};
			P.StemLeafColor  = {0.052f, 0.155f, 0.036f};
			P.PetalRoughness = 0.44f;
			P.VelvetSheen = 0.40f;
			P.Translucency = 0.84f;
			P.VeinStrength = 0.65f; // Crisp 5-star pleat ribs!
			P.LeafRoughness = 0.66f;
			P.LeafSpecular = 0.13f;
			break;
		}
		case EFlowerSpeciesPreset::LilyOfTheValley:
		{
			// Lily of the Valley (铃兰, M4+M6): arching stalk of hanging scalloped white bell blossoms + twin broad basal leaves
			P.PetalMethod = EPetalGeometryMethod::TrumpetBellLoft;
			P.Inflorescence = EInflorescenceType::ArchingRaceme;
			P.LeafStyle = EFlowerLeafStyle::StrapClasping;
			P.BloomOpenness = 0.86f;
			P.PlantHeightCm = 32.0f;
			P.StemBaseRadiusCm = 0.26f;
			P.StemTipRadiusCm = 0.14f;
			P.StemCurveAmount = 0.58f;
			P.FloretCount = 9;
			P.InflorescenceSpreadCm = 14.0f;
			P.PetalLengthCm = 2.4f;
			P.PetalWidthCm = 2.2f;
			P.TrumpetTubeRadiusCm = 0.48f;
			P.TrumpetFlarePower = 0.62f; // Rounded inverted bell shape!
			P.TrumpetLobeCount = 6;
			P.TrumpetLobeAmplitude = 0.18f;
			P.LongitudinalCurlDeg = 22.0f;
			P.bGenerateCalyx = false;
			P.StamenCount = 0;
			P.LeafCount = 3;
			P.LeafLengthCm = 22.0f;
			P.LeafWidthCm = 7.6f;
			P.LeafCurlDeg = 26.0f;
			P.PetalBaseColor = {0.82f, 0.90f, 0.78f};  // Pale celadon calyx crown
			P.PetalMidColor  = {0.96f, 0.96f, 0.94f};  // Pure waxy snow-white bell
			P.PetalEdgeColor = {0.99f, 0.99f, 0.98f};
			P.AltHueColor    = {0.94f, 0.96f, 0.94f};
			P.StemLeafColor  = {0.044f, 0.150f, 0.038f};
			P.PetalRoughness = 0.40f;
			P.VelvetSheen = 0.20f;
			P.Translucency = 0.88f;
			P.VeinStrength = 0.25f;
			P.LeafRoughness = 0.52f;
			P.LeafSpecular = 0.18f;
			break;
		}
		case EFlowerSpeciesPreset::Lavender:
		{
			// French Provence Lavender (薰衣草, M5+M6): multi-stem whorled floral spikes of bilabiate violet florets
			P.PetalMethod = EPetalGeometryMethod::ZygomorphicOrchid;
			P.Inflorescence = EInflorescenceType::SpikeWhorled;
			P.LeafStyle = EFlowerLeafStyle::LanceolateSlender;
			P.BloomOpenness = 0.88f;
			P.PlantHeightCm = 56.0f;
			P.StemBaseRadiusCm = 0.26f;
			P.StemTipRadiusCm = 0.14f;
			P.StemCurveAmount = 0.20f;
			P.StemCount = 5;
			P.FloretCount = 36; // 6 verticillaster whorls x 6 florets per stem!
			P.InflorescenceSpreadCm = 16.0f;
			P.PetalLengthCm = 1.65f;
			P.PetalWidthCm = 1.05f;
			P.CupCurvature = 0.22f;
			P.LongitudinalCurlDeg = 28.0f;
			P.CalyxSepalCount = 4;
			P.StamenCount = 0;
			P.LeafCount = 12;
			P.LeafLengthCm = 13.0f;
			P.LeafWidthCm = 1.4f;
			P.LeafCurlDeg = 18.0f;
			P.PetalBaseColor = {0.14f, 0.06f, 0.34f};  // Deep indigo calyx tube
			P.PetalMidColor  = {0.34f, 0.14f, 0.72f};  // Rich Provence lavender-violet
			P.PetalEdgeColor = {0.56f, 0.34f, 0.88f};  // Sunlit lilac tips
			P.LabellumColor  = {0.26f, 0.09f, 0.58f};
			P.AltHueColor    = {0.42f, 0.20f, 0.82f};
			P.StemLeafColor  = {0.095f, 0.165f, 0.105f}; // Silvery-sage lavender foliage!
			P.HueVariationStrength = 0.20f;
			P.PetalRoughness = 0.66f;
			P.VelvetSheen = 0.55f;
			P.Translucency = 0.58f;
			P.VeinStrength = 0.30f;
			P.LeafRoughness = 0.76f; // Silvery-velvet pubescent Mediterranean lavender foliage!
			P.LeafSpecular = 0.10f;
			break;
		}
		case EFlowerSpeciesPreset::Hydrangea:
		{
			// Endless Summer Hydrangea (绣球花, M1+M6): lush hemispherical corymb dome of 4-petal star florets with blue-violet-pink pH shift
			P.PetalMethod = EPetalGeometryMethod::ParametricCupped;
			P.Inflorescence = EInflorescenceType::HemisphereCorymb;
			P.LeafStyle = EFlowerLeafStyle::SerratedOvate;
			P.BloomOpenness = 0.94f;
			P.PlantHeightCm = 62.0f;
			P.StemBaseRadiusCm = 0.65f;
			P.StemTipRadiusCm = 0.44f;
			P.StemCurveAmount = 0.14f;
			P.FloretCount = 42; // 42 4-petal florets packed across hemispherical umbel!
			P.InflorescenceSpreadCm = 11.5f;
			P.PetalLayers = 1;
			P.PetalsPerLayer = 4;
			P.PetalLengthCm = 2.65f;
			P.PetalWidthCm = 2.35f;
			P.PetalShapePowerA = 0.44f;
			P.PetalShapePowerB = 0.36f;
			P.CupCurvature = 0.24f;
			P.LongitudinalCurlDeg = 18.0f;
			P.OuterTiltDeg = 74.0f;
			P.MidribFold = 0.12f;
			P.bGenerateCalyx = false;
			P.DiscRadiusCm = 0.28f;
			P.StamenCount = 0;
			P.LeafCount = 6;
			P.LeafLengthCm = 17.0f;
			P.LeafWidthCm = 12.5f;
			P.LeafCurlDeg = 28.0f;
			P.PetalBaseColor = {0.74f, 0.84f, 0.96f};
			P.PetalMidColor  = {0.22f, 0.48f, 0.92f};  // Sky-cerulean hydrangea blue
			P.PetalEdgeColor = {0.38f, 0.34f, 0.88f};  // Periwinkle rim
			P.AltHueColor    = {0.68f, 0.28f, 0.78f};  // Natural pH violet-pink companion florets!
			P.HueVariationStrength = 0.48f;            // Iconic multi-tone blue/lilac/pink hydrangea globe!
			P.StamenColor    = {0.82f, 0.88f, 0.96f};
			P.StemLeafColor  = {0.042f, 0.135f, 0.032f};
			P.PetalRoughness = 0.56f;
			P.VelvetSheen = 0.28f;
			P.Translucency = 0.74f;
			P.VeinStrength = 0.52f;
			P.LeafRoughness = 0.60f;
			P.LeafSpecular = 0.15f;
			break;
		}
		case EFlowerSpeciesPreset::Daisy:
		{
			// Meadow Oxeye Daisy Clump (雏菊, M1+M6): multi-stem meadow clump with crisp white ray petals & golden Vogel disc
			P.PetalMethod = EPetalGeometryMethod::ParametricCupped;
			P.Inflorescence = EInflorescenceType::ClumpMultiStem;
			P.LeafStyle = EFlowerLeafStyle::LanceolateSlender;
			P.BloomOpenness = 0.96f;
			P.PlantHeightCm = 36.0f;
			P.StemBaseRadiusCm = 0.26f;
			P.StemTipRadiusCm = 0.16f;
			P.StemCurveAmount = 0.26f;
			P.StemCount = 5;
			P.FloretCount = 5;
			P.InflorescenceSpreadCm = 14.0f;
			P.PetalLayers = 1;
			P.PetalsPerLayer = 16;
			P.PetalLengthCm = 4.4f;
			P.PetalWidthCm = 1.25f;
			P.PetalShapePowerA = 0.34f;
			P.PetalShapePowerB = 0.38f;
			P.TipNotchDepth = 0.05f;
			P.CupCurvature = 0.08f;
			P.LongitudinalCurlDeg = 14.0f;
			P.OuterTiltDeg = 86.0f;
			P.MidribFold = 0.10f;
			P.CalyxSepalCount = 8;
			P.DiscRadiusCm = 1.65f;
			P.DiscDomeHeightCm = 0.72f;
			P.DiscSeedCount = 52;
			P.StamenCount = 0;
			P.LeafCount = 8;
			P.LeafLengthCm = 11.0f;
			P.LeafWidthCm = 2.8f;
			P.PetalBaseColor = {0.96f, 0.92f, 0.68f};
			P.PetalMidColor  = {0.98f, 0.98f, 0.96f};  // Crisp snow-white daisy rays
			P.PetalEdgeColor = {0.99f, 0.99f, 0.99f};
			P.AltHueColor    = {0.98f, 0.92f, 0.94f};
			P.StamenColor    = {0.94f, 0.66f, 0.02f};  // Sun-gold daisy button disc!
			P.StemLeafColor  = {0.055f, 0.155f, 0.036f};
			P.PetalRoughness = 0.52f;
			P.VelvetSheen = 0.24f;
			P.Translucency = 0.80f;
			P.VeinStrength = 0.36f;
			P.LeafRoughness = 0.68f;
			P.LeafSpecular = 0.12f;
			break;
		}
		case EFlowerSpeciesPreset::Poppy:
		{
			// Field Silk Poppy (虞美人, M1+M2+M6): 4 paper-thin crinkly scarlet silk petals + dark ink throat blotch
			P.PetalMethod = EPetalGeometryMethod::RuffledBuckled;
			P.Inflorescence = EInflorescenceType::ClumpMultiStem;
			P.LeafStyle = EFlowerLeafStyle::SerratedOvate;
			P.BloomOpenness = 0.90f;
			P.PlantHeightCm = 48.0f;
			P.StemBaseRadiusCm = 0.30f;
			P.StemTipRadiusCm = 0.18f;
			P.StemCurveAmount = 0.32f;
			P.StemCount = 3;
			P.FloretCount = 3;
			P.InflorescenceSpreadCm = 13.0f;
			P.PetalLayers = 2;
			P.PetalsPerLayer = 2; // Iconic 2+2 overlapping wide fan silk petals!
			P.PetalLengthCm = 6.8f;
			P.PetalWidthCm = 8.2f;
			P.PetalShapePowerA = 0.50f;
			P.PetalShapePowerB = 0.18f; // Very broad fan-shaped poppy petal!
			P.CupCurvature = 0.38f;
			P.LongitudinalCurlDeg = 20.0f;
			P.InnerTiltDeg = 46.0f;
			P.OuterTiltDeg = 64.0f;
			P.RuffleAmplitudeCm = 0.78f;
			P.RuffleFrequency = 7.5f; // Tissue-paper crinkle!
			P.bGenerateCalyx = false;
			P.DiscRadiusCm = 1.15f;
			P.DiscDomeHeightCm = 0.95f;
			P.DiscSeedCount = 12;
			P.StamenCount = 26;
			P.StamenLengthCm = 2.4f;
			P.StamenSpreadDeg = 38.0f;
			P.LeafCount = 6;
			P.LeafLengthCm = 13.0f;
			P.LeafWidthCm = 5.4f;
			P.PetalBaseColor = {0.015f, 0.008f, 0.012f}; // Iconic pitch-black poppy throat blotch!
			P.PetalMidColor  = {0.84f, 0.045f, 0.018f};  // Blazing vermilion-scarlet
			P.PetalEdgeColor = {0.96f, 0.12f, 0.032f};
			P.AltHueColor    = {0.92f, 0.18f, 0.04f};
			P.StamenColor    = {0.03f, 0.025f, 0.04f};   // Dark indigo-black poppy stamens!
			P.StemLeafColor  = {0.062f, 0.145f, 0.042f};
			P.ThroatBlotchStrength = 0.92f;
			P.PetalRoughness = 0.52f;
			P.VelvetSheen = 0.62f;
			P.Translucency = 0.90f; // Tissue-thin backlit scarlet glow!
			P.VeinStrength = 0.54f;
			P.LeafRoughness = 0.72f;
			P.LeafSpecular = 0.11f;
			break;
		}
		case EFlowerSpeciesPreset::SpiderLily:
		{
			// Red Spider Lily / Higanbana (彼岸花 / 曼珠沙华, M1+M4+M6): radial umbel of narrow strongly recurved ruffled crimson tepals + dramatic long arching stamens!
			P.PetalMethod = EPetalGeometryMethod::RuffledBuckled;
			P.Inflorescence = EInflorescenceType::ClusterUmbel;
			P.LeafStyle = EFlowerLeafStyle::StrapClasping;
			P.BloomOpenness = 0.96f;
			P.PlantHeightCm = 52.0f;
			P.StemBaseRadiusCm = 0.48f;
			P.StemTipRadiusCm = 0.34f;
			P.StemCurveAmount = 0.12f;
			P.FloretCount = 6; // 6-floret spherical radial umbel crown!
			P.InflorescenceSpreadCm = 4.5f;
			P.PetalLayers = 1;
			P.PetalsPerLayer = 6;
			P.PetalLengthCm = 7.4f;
			P.PetalWidthCm = 1.45f; // Narrow ribbon tepals!
			P.PetalShapePowerA = 0.30f;
			P.PetalShapePowerB = 0.55f;
			P.CupCurvature = -0.22f;
			P.LongitudinalCurlDeg = 135.0f; // Dramatic backward recurve!
			P.OuterTiltDeg = 64.0f;
			P.RuffleAmplitudeCm = 0.46f;
			P.RuffleFrequency = 8.5f; // Crisp crinkled spider-lily edge!
			P.bGenerateCalyx = false;
			P.DiscRadiusCm = 0.35f;
			P.StamenCount = 6;
			P.StamenLengthCm = 10.5f; // Iconic ultra-long gracefully upswept crimson filaments!
			P.StamenSpreadDeg = 20.0f;
			P.LeafCount = 0; // Authentic botanical detail: Spider Lily blooms leafless ("花叶永不相见")!
			P.PetalBaseColor = {0.54f, 0.012f, 0.022f};
			P.PetalMidColor  = {0.86f, 0.028f, 0.036f};
			P.PetalEdgeColor = {0.96f, 0.085f, 0.075f};
			P.AltHueColor    = {0.92f, 0.04f, 0.05f};
			P.StamenColor    = {0.92f, 0.06f, 0.08f};
			P.StemLeafColor  = {0.048f, 0.132f, 0.035f};
			P.PetalRoughness = 0.46f;
			P.VelvetSheen = 0.48f;
			P.Translucency = 0.86f;
			P.VeinStrength = 0.42f;
			P.LeafRoughness = 0.56f;
			P.LeafSpecular = 0.16f;
			break;
		}
		case EFlowerSpeciesPreset::NinePetalSpiritLotus:
		{
			// 灵花 1: 九瓣金莲 (Xianxia Sacred Nine-Petal Golden Spirit Lotus)
			// 3x9 luminous gilded-jade lotus petals, radiant meridian veins, golden spirit seedpod & hovering spirit-dew orbs!
			P.PetalMethod = EPetalGeometryMethod::SpiralInvolute;
			P.Inflorescence = EInflorescenceType::Solitary;
			P.LeafStyle = EFlowerLeafStyle::PeltateLotusPad;
			P.BloomOpenness = 0.94f;
			P.PlantHeightCm = 76.0f;
			P.StemBaseRadiusCm = 0.88f;
			P.StemTipRadiusCm = 0.66f;
			P.StemCurveAmount = 0.10f;
			P.PetalLayers = 3;
			P.PetalsPerLayer = 9; // Sacred 9-petal tiers!
			P.PetalLengthCm = 15.5f;
			P.PetalWidthCm = 6.8f;
			P.PetalShapePowerA = 0.44f;
			P.PetalShapePowerB = 0.78f;
			P.CupCurvature = 0.42f;
			P.LongitudinalCurlDeg = -14.0f;
			P.InnerTiltDeg = 22.0f;
			P.OuterTiltDeg = 82.0f;
			P.InvoluteEdgeCurl = 0.12f;
			P.MidribFold = 0.18f;
			P.RuffleAmplitudeCm = 0.24f;
			P.RuffleFrequency = 4.0f;
			P.CalyxSepalCount = 6;
			P.DiscRadiusCm = 3.2f;
			P.DiscDomeHeightCm = 2.8f;
			P.DiscSeedCount = 24;
			P.StamenCount = 36;
			P.StamenLengthCm = 4.8f;
			P.StamenSpreadDeg = 30.0f;
			P.LeafCount = 4;
			P.LeafLengthCm = 32.0f;
			P.LeafWidthCm = 32.0f;
			P.PetalBaseColor = {0.96f, 0.84f, 0.34f};
			P.PetalMidColor  = {0.98f, 0.74f, 0.18f};
			P.PetalEdgeColor = {1.00f, 0.96f, 0.72f};
			P.AltHueColor    = {0.94f, 0.86f, 0.42f};
			P.StamenColor    = {1.00f, 0.86f, 0.22f};
			P.StemLeafColor  = {0.032f, 0.165f, 0.125f}; // Celestial emerald-jade pads
			P.PetalRoughness = 0.36f;
			P.VelvetSheen = 0.65f;
			P.Translucency = 0.92f;
			P.VeinStrength = 0.78f;
			P.LeafRoughness = 0.66f;
			P.LeafSpecular = 0.15f;
			P.bIsSpiritFlower = true;
			P.SpiritEmissiveColor = {1.35f, 0.82f, 0.08f};
			P.SpiritEmissiveStrength = 1.15f;
			P.SpiritOrbColor = {1.0f, 0.90f, 0.36f};
			P.SpiritOrbCount = 12;
			P.SpiritPulseSpeed = 0.75f;
			break;
		}
		case EFlowerSpeciesPreset::StarlightSpiritOrchid:
		{
			// 灵花 2: 星辉幽兰 (Bioluminescent Astral Sapphire Spirit Orchid)
			// Arching luminous jade raceme bearing crystalline sapphire-cyan orchid wings & drifting starlight motes!
			P.PetalMethod = EPetalGeometryMethod::ZygomorphicOrchid;
			P.Inflorescence = EInflorescenceType::ArchingRaceme;
			P.LeafStyle = EFlowerLeafStyle::StrapClasping;
			P.BloomOpenness = 0.96f;
			P.PlantHeightCm = 74.0f;
			P.StemBaseRadiusCm = 0.48f;
			P.StemTipRadiusCm = 0.24f;
			P.StemCurveAmount = 0.68f;
			P.FloretCount = 7;
			P.InflorescenceSpreadCm = 28.0f;
			P.PetalLengthCm = 6.8f;
			P.PetalWidthCm = 7.0f;
			P.CupCurvature = 0.18f;
			P.LongitudinalCurlDeg = 28.0f;
			P.RuffleAmplitudeCm = 0.32f;
			P.RuffleFrequency = 4.2f;
			P.LabellumScale = 1.18f;
			P.bGenerateCalyx = false;
			P.LeafCount = 5;
			P.LeafLengthCm = 22.0f;
			P.LeafWidthCm = 6.8f;
			P.LeafCurlDeg = 38.0f;
			P.PetalBaseColor = {0.06f, 0.14f, 0.56f};
			P.PetalMidColor  = {0.14f, 0.54f, 0.96f};
			P.PetalEdgeColor = {0.62f, 0.96f, 1.00f};
			P.LabellumColor  = {0.42f, 0.16f, 0.94f};
			P.AltHueColor    = {0.22f, 0.72f, 0.98f};
			P.StamenColor    = {0.72f, 0.96f, 1.00f};
			P.StemLeafColor  = {0.025f, 0.095f, 0.125f}; // Midnight teal spirit foliage
			P.PetalRoughness = 0.34f;
			P.VelvetSheen = 0.72f;
			P.Translucency = 0.94f;
			P.VeinStrength = 0.82f;
			P.SpeckleStrength = 0.55f;
			P.LeafRoughness = 0.50f;
			P.LeafSpecular = 0.20f;
			P.bIsSpiritFlower = true;
			P.SpiritEmissiveColor = {0.10f, 0.72f, 1.55f};
			P.SpiritEmissiveStrength = 1.15f;
			P.SpiritOrbColor = {0.58f, 0.94f, 1.00f};
			P.SpiritOrbCount = 16;
			P.SpiritPulseSpeed = 0.95f;
			break;
		}
		case EFlowerSpeciesPreset::NetherworldSpiritLily:
		{
			// 灵花 3: 九幽彼岸灵花 (Ethereal Crimson-Violet Netherworld Spirit Spider Lily)
			// Radiant crown of fiercely recurved crimson-magenta spirit ribbons + ultra-long glowing filaments + drifting soul embers!
			P.PetalMethod = EPetalGeometryMethod::RuffledBuckled;
			P.Inflorescence = EInflorescenceType::ClusterUmbel;
			P.LeafStyle = EFlowerLeafStyle::StrapClasping;
			P.BloomOpenness = 0.98f;
			P.PlantHeightCm = 68.0f;
			P.StemBaseRadiusCm = 0.56f;
			P.StemTipRadiusCm = 0.36f;
			P.StemCurveAmount = 0.16f;
			P.FloretCount = 7;
			P.InflorescenceSpreadCm = 6.0f;
			P.PetalLayers = 1;
			P.PetalsPerLayer = 6;
			P.PetalLengthCm = 9.4f;
			P.PetalWidthCm = 1.85f;
			P.PetalShapePowerA = 0.28f;
			P.PetalShapePowerB = 0.58f;
			P.CupCurvature = -0.24f;
			P.LongitudinalCurlDeg = 142.0f;
			P.OuterTiltDeg = 66.0f;
			P.RuffleAmplitudeCm = 0.58f;
			P.RuffleFrequency = 9.0f;
			P.bGenerateCalyx = false;
			P.DiscRadiusCm = 0.45f;
			P.StamenCount = 6;
			P.StamenLengthCm = 13.5f;
			P.StamenSpreadDeg = 24.0f;
			P.LeafCount = 0;
			P.PetalBaseColor = {0.28f, 0.015f, 0.22f};
			P.PetalMidColor  = {0.92f, 0.045f, 0.18f};
			P.PetalEdgeColor = {1.00f, 0.32f, 0.58f};
			P.AltHueColor    = {0.72f, 0.06f, 0.42f};
			P.StamenColor    = {1.00f, 0.42f, 0.68f};
			P.StemLeafColor  = {0.065f, 0.032f, 0.068f}; // Obsidian-plum spirit stalk
			P.PetalRoughness = 0.38f;
			P.VelvetSheen = 0.68f;
			P.Translucency = 0.94f;
			P.VeinStrength = 0.72f;
			P.LeafRoughness = 0.58f;
			P.LeafSpecular = 0.15f;
			P.bIsSpiritFlower = true;
			P.SpiritEmissiveColor = {1.65f, 0.16f, 0.58f};
			P.SpiritEmissiveStrength = 1.25f;
			P.SpiritOrbColor = {1.00f, 0.46f, 0.74f};
			P.SpiritOrbCount = 18;
			P.SpiritPulseSpeed = 1.10f;
			break;
		}
		default:
			break;
		}

		return P;
	}
} // namespace PFT
