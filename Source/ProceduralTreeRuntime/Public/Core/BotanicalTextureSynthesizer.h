#pragma once

#include "Core/TreeCoreParams.h"
#include "Core/TreeMathTypes.h"
#include <cstdint>
#include <vector>

namespace PFT
{
	/**
	 * Seamlessly tileable PBR bark texture set synthesized purely in C++ (zero external dependencies).
	 * Default 1024x1024: Albedo (sRGB RGBA8), Tangent Normal (DirectX/UE RGBA8), ORM (AO, Roughness, Height/Crevice).
	 */
	struct FPBRBarkTextureSet
	{
		int32_t Width = 0;
		int32_t Height = 0;
		/** sRGB RGBA8 Albedo (A = 255) */
		std::vector<uint8_t> AlbedoRGBA8;
		/** Linear Tangent-Space Normal Map RGBA8 (UE / DirectX tangent basis: +X = +U, +Y = +V, +Z = Out) */
		std::vector<uint8_t> NormalRGBA8;
		/** Linear ORM RGBA8: R = CavityAO, G = Roughness, B = Height/Ridge (0=deep fissure, 255=outer ridge), A = 255 */
		std::vector<uint8_t> ORMRGBA8;

		bool IsValid() const
		{
			const size_t Expected = static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4u;
			return Width > 0 && Height > 0
				&& AlbedoRGBA8.size() == Expected
				&& NormalRGBA8.size() == Expected
				&& ORMRGBA8.size() == Expected;
		}
	};

	/**
	 * High-detail botanical leaf-sprig / conifer needle / blossom PBR texture atlas.
	 * UV convention across all 8 styles:
	 *   (U = 0.5, V = 0.96) = woody stem attachment base
	 *   (U = 0.5, V = 0.04) = outer shoot tip
	 */
	struct FPBRFoliageSprigSet
	{
		int32_t Width = 0;
		int32_t Height = 0;
		/** sRGB BaseColor (RGB) + Linear Coverage Alpha (A) with mip-safe edge color dilation */
		std::vector<uint8_t> BaseColorOpacityRGBA8;
		/** Linear Tangent-Space Normal (RGB) + Subsurface Scattering Thickness (A: low on veins/stem, high on lamina) */
		std::vector<uint8_t> NormalSSSRGBA8;
		/** Linear Masks: R = Leaf Self-Shadow/Cavity AO, G = Roughness, B = LeafVsStemMask (0=woody stem, 255=leaf/petal), A = 255 */
		std::vector<uint8_t> RoughAORGBA8;

		bool IsValid() const
		{
			const size_t Expected = static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4u;
			return Width > 0 && Height > 0
				&& BaseColorOpacityRGBA8.size() == Expected
				&& NormalSSSRGBA8.size() == Expected
				&& RoughAORGBA8.size() == Expected;
		}
	};

	class PFT_CORE_API FBotanicalTextureSynthesizer
	{
	public:
		/** Synthesize seamlessly tileable 2D PBR bark maps (Albedo + Normal + ORM) */
		static FPBRBarkTextureSet SynthesizeBarkTextures(
			EBarkTextureStyle Style,
			int32_t Resolution = 1024,
			uint32_t Seed = 101u);

		/** Synthesize a botanical leaf-sprig / needle / blossom PBR atlas with 2x2 MSAA and edge dilation */
		static FPBRFoliageSprigSet SynthesizeFoliageSprigTextures(
			EFoliageSprigStyle Style,
			const FFoliageCoreParams& FoliageParams,
			int32_t Resolution = 1024,
			uint32_t Seed = 202u);

		/** Return the average linear reflectance of a synthesized bark style (used for artist tint normalization) */
		static Vec3 GetBarkStyleReferenceColor(EBarkTextureStyle Style);

		static uint8_t LinearToSRGBByte(float Linear);
		static float SRGBByteToLinear(uint8_t Byte);
		static Vec4 SampleRGBA8Bilinear(const std::vector<uint8_t>& Data, int32_t W, int32_t H, float U, float V, bool bWrap);
	};
} // namespace PFT
