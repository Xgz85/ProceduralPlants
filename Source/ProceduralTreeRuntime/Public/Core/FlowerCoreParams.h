#pragma once

#include "Core/TreeMathTypes.h"

#include <array>
#include <cstdint>

namespace PFT
{
	/** 17 procedural flower presets: 14 realistic botanical & Eastern classics + 3 Xianxia/Mythic Spirit Flowers */
	enum class EFlowerSpeciesPreset : uint8_t
	{
		Rose = 0,                  // M1+M2+M3: Logarithmic spiral involute-curled double petals + compound rose leaves
		Peony = 1,                 // M2+M3+M6: Deeply ruffled silk-buckled double petals + golden stamen heart
		Tulip = 2,                 // M1:       6 smooth double-whorl cupped petals + clasping strap leaves
		Lotus = 3,                 // M1+M3+M6: Multi-tier pointed lotus petals + conical seedpod + peltate lotus pads
		Sunflower = 4,             // M1+M6:    Double-ring yellow ray petals + Vogel Fibonacci seed disc + heart leaves
		Lily = 5,                  // M1+M2+M4+M6: 6 recurved trumpet tepals + nectar speckles + 6 arching stamens
		Orchid = 6,                // M5+M6:    Zygomorphic Moth Orchid (sepals + broad wings + sculpted labellum lip)
		MorningGlory = 7,          // M4:       Seamless 5-ribbed flared trumpet revolution surface
		LilyOfTheValley = 8,       // M4+M6:    Arching raceme of hanging scalloped white bell florets + lance basal leaves
		Lavender = 9,              // M5+M6:    Tall whorled floral spike of bilabiate violet florets + silver-green leaves
		Hydrangea = 10,            // M1+M6:    Hemispherical corymb umbel of 4-petal star florets with pH blue-violet-pink shift
		Daisy = 11,                // M1+M6:    Crisp white ray petals around golden Vogel domed disc (meadow hero)
		Poppy = 12,                // M1+M2+M6: 4 crinkly scarlet silk-buckled petals + dark velvet throat blotch
		SpiderLily = 13,           // M1+M4+M6: Radiant umbel of narrow strongly recurved crimson tepals + ultra-long stamens
		// --- 3 Xianxia / Mythic Luminous Spirit Flowers ---
		NinePetalSpiritLotus = 14, // M1+M3+M6: 九瓣金莲 — Luminous gilded-jade 9-petal tiers + spirit veins + floating spirit orbs
		StarlightSpiritOrchid = 15,// M5+M6:    星辉幽兰 — Bioluminescent sapphire-cyan translucent orchid wings + starlight motes
		NetherworldSpiritLily = 16,// M1+M2+M4+M6: 九幽彼岸灵花 — Ethereal glowing crimson-violet spider lily + floating ember motes
		Count = 17
	};

	/** Core geometric petal construction method (M1..M5) */
	enum class EPetalGeometryMethod : uint8_t
	{
		ParametricCupped = 0,   // M1: Parametric width profile + dual longitudinal/transverse curvature grid
		RuffledBuckled = 1,     // M2: M1 + multi-frequency differential edge buckling / silk ruffles
		SpiralInvolute = 2,     // M3: Logarithmic golden-angle multi-tier layering + involute edge roll
		TrumpetBellLoft = 3,    // M4: Seamless polar surface of revolution (flared trumpet / hanging bell)
		ZygomorphicOrchid = 4   // M5: Strictly bilateral symmetry (dorsal/lateral sepals + broad wings + sculpted labellum lip)
	};

	/** Whole-plant inflorescence arrangement (M6) */
	enum class EInflorescenceType : uint8_t
	{
		Solitary = 0,           // Single hero flower on curved stem (Rose, Peony, Tulip, Lotus, Sunflower, Poppy)
		ClusterUmbel = 1,       // Radial umbel / multi-head cluster at stem summit (SpiderLily, Lily, SpiritLotus)
		HemisphereCorymb = 2,   // Dome-shaped globe of dozens of florets (Hydrangea)
		SpikeWhorled = 3,       // Multi-node vertical spike of whorled florets (Lavender)
		ArchingRaceme = 4,      // Gracefully arching flower stalk with alternating blossoms (Orchid, LilyOfTheValley)
		ClumpMultiStem = 5      // Multi-stem meadow clump (Daisy, MorningGlory)
	};

	/** 3D botanical leaf silhouette style for flower foliage */
	enum class EFlowerLeafStyle : uint8_t
	{
		StrapClasping = 0,      // Long curving strap leaves clasping lower stem (Tulip, LilyOfTheValley, SpiderLily)
		CordateHeart = 1,       // Broad heart-shaped blade with deep basal notch (Sunflower, MorningGlory)
		PeltateLotusPad = 2,    // Circular undulating lotus pad with radial veins & central attachment (Lotus, SpiritLotus)
		SerratedOvate = 3,      // Broad toothed ovate foliage (Hydrangea, Peony, Poppy)
		LanceolateSlender = 4,  // Narrow upright silver-green blades (Lavender, Lily, Daisy)
		CompoundRose = 5        // Trifoliate / pinnate serrated rose leaflets on petiole (Rose)
	};

	struct PFT_CORE_API FFlowerCoreParams
	{
		EFlowerSpeciesPreset Species = EFlowerSpeciesPreset::Rose;
		EPetalGeometryMethod PetalMethod = EPetalGeometryMethod::SpiralInvolute;
		EInflorescenceType Inflorescence = EInflorescenceType::Solitary;
		EFlowerLeafStyle LeafStyle = EFlowerLeafStyle::CompoundRose;

		/** Overall bloom stage: 0.0 = tight closed bud, 1.0 = full radiant bloom */
		float BloomOpenness = 0.88f;

		/** Whole-plant macro dimensions (cm) */
		float PlantHeightCm = 52.0f;
		float StemBaseRadiusCm = 0.52f;
		float StemTipRadiusCm = 0.30f;
		float StemCurveAmount = 0.22f;
		int32_t StemCount = 1;
		int32_t FloretCount = 1;
		float InflorescenceSpreadCm = 6.5f;

		/** Petal & corolla geometry parameters (M1..M5) */
		int32_t PetalLayers = 5;
		int32_t PetalsPerLayer = 6;
		float PetalLengthCm = 6.5f;
		float PetalWidthCm = 5.4f;
		/** Width profile exponent w(u) ~ u^A * (1 - u)^B (lower A = wider base, lower B = broader rounded tip) */
		float PetalShapePowerA = 0.45f;
		float PetalShapePowerB = 0.32f;
		/** Apical heart-notch depth [0..0.35] at tip u=1, v=0 (e.g. Rose/Cherry/Cosmos) */
		float TipNotchDepth = 0.08f;
		/** Transverse cupping concavity [-0.5..0.8] (+ = concave bowl, - = convex recurved) */
		float CupCurvature = 0.32f;
		/** Longitudinal pitch/curl along petal from base to tip (degrees; + = outward flare/recurve, - = inward cup) */
		float LongitudinalCurlDeg = 42.0f;
		/** Base tilt angle from vertical flower axis for outer layer (degrees) */
		float OuterTiltDeg = 68.0f;
		/** Base tilt angle for innermost layer (degrees) */
		float InnerTiltDeg = 14.0f;
		/** Outer edge involute backward roll [0..1] (signature rose petal curl!) */
		float InvoluteEdgeCurl = 0.55f;
		/** Transverse midrib V-fold [-0.3..0.5] */
		float MidribFold = 0.10f;
		/** M2 differential edge buckling / silk ruffle amplitude (cm) & wave frequency */
		float RuffleAmplitudeCm = 0.45f;
		float RuffleFrequency = 4.5f;
		/** M4 trumpet/bell parameters */
		float TrumpetTubeRadiusCm = 0.65f;
		float TrumpetFlarePower = 2.1f;
		int32_t TrumpetLobeCount = 5;
		float TrumpetLobeAmplitude = 0.14f;
		/** M5 zygomorphic orchid lip color & scale boost */
		float LabellumScale = 1.0f;

		/** M6 receptacle, calyx, Vogel disc & stamens */
		bool bGenerateCalyx = true;
		int32_t CalyxSepalCount = 5;
		float DiscRadiusCm = 1.2f;
		float DiscDomeHeightCm = 0.45f;
		int32_t DiscSeedCount = 0;        // >0 builds Vogel Fibonacci seed/floret disc (Sunflower, Daisy, Lotus pod)
		int32_t StamenCount = 16;         // >0 builds curved tubular filaments + bilobed anthers
		float StamenLengthCm = 2.4f;
		float StamenSpreadDeg = 28.0f;

		/** Basal & cauline 3D botanical leaves */
		int32_t LeafCount = 5;
		float LeafLengthCm = 11.0f;
		float LeafWidthCm = 5.5f;
		float LeafCurlDeg = 32.0f;

		/** Physically calibrated linear botanical colors (base/throat -> mid -> outer tip/edge) */
		Vec3 PetalBaseColor{0.34f, 0.015f, 0.035f};
		Vec3 PetalMidColor{0.62f, 0.035f, 0.075f};
		Vec3 PetalEdgeColor{0.78f, 0.11f, 0.16f};
		Vec3 LabellumColor{0.58f, 0.06f, 0.24f};
		Vec3 StamenColor{0.72f, 0.50f, 0.04f};
		Vec3 StemLeafColor{0.045f, 0.135f, 0.032f};
		/** Per-floret hue/value spread (strong on Hydrangea blue->violet->pink & meadow patches!) */
		float HueVariationStrength = 0.14f;
		Vec3 AltHueColor{0.68f, 0.06f, 0.14f};

		/** Procedural petal & leaf cuticle shading parameters */
		float PetalRoughness = 0.50f;
		float VelvetSheen = 0.45f;
		float Translucency = 0.72f;
		float VeinStrength = 0.48f;
		float SpeckleStrength = 0.0f;
		float ThroatBlotchStrength = 0.0f;
		float LeafRoughness = 0.60f;
		float LeafSpecular = 0.15f;

		/** Xianxia / Mythic Luminous Spirit Flower parameters (zero cost on realistic species) */
		bool bIsSpiritFlower = false;
		Vec3 SpiritEmissiveColor{2.8f, 1.85f, 0.35f};
		float SpiritEmissiveStrength = 0.0f;
		Vec3 SpiritOrbColor{1.0f, 0.88f, 0.42f};
		int32_t SpiritOrbCount = 0;
		float SpiritPulseSpeed = 0.85f;

		/** LOD screen size thresholds (LOD0 hero -> LOD1 mid -> LOD2 meadow cluster) */
		std::array<float, 3> LODScreenSizes{1.0f, 0.24f, 0.08f};
		float WindSwayAmplitude = 1.0f;
	};

	/** Build one of the 17 built-in procedural flower presets (14 realistic/Eastern + 3 Xianxia Spirit Flowers) */
	PFT_CORE_API FFlowerCoreParams MakeFlowerPresetParams(EFlowerSpeciesPreset Preset);

	/** Human-readable ASCII identifier for asset naming & logs */
	PFT_CORE_API const char* GetFlowerPresetName(EFlowerSpeciesPreset Preset);

	/** True for NinePetalSpiritLotus, StarlightSpiritOrchid, NetherworldSpiritLily */
	PFT_CORE_API bool IsSpiritFlowerPreset(EFlowerSpeciesPreset Preset);
} // namespace PFT
