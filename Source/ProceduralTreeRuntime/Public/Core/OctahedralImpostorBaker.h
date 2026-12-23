#pragma once

#include "Core/BotanicalTextureSynthesizer.h"
#include "Core/TreeCoreParams.h"
#include "Core/TreeMathTypes.h"
#include "Core/TreeMeshData.h"

#include <cstdint>
#include <vector>

namespace PFT
{
	struct FImpostorAtlasData
	{
		int32_t Width = 0;
		int32_t Height = 0;
		int32_t GridSize = 8;
		bool bHemisphere = true;

		Vec3 BoundingSphereCenter{0.0f, 0.0f, 0.0f};
		float BoundingSphereRadius = 100.0f;

		/** RGBA8 (linear-to-sRGB BaseColor in RGB, antialiased coverage Opacity in A) */
		std::vector<uint8_t> BaseColorOpacityRGBA8;
		/** RGBA8 (Object-space Normal*0.5+0.5 in RGB, normalized orthographic Depth in A) */
		std::vector<uint8_t> NormalDepthRGBA8;
		/** RGBA8 (R=MaterialMask [0=Bark, 0.5=Leaf, 1.0=Blossom], G=SSSWeight, B=PhenologyOrder/AO, A=UpwardSnowMask) */
		std::vector<uint8_t> MaskSSSRGBA8;

		bool IsValid() const
		{
			const size_t Expected = static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4ULL;
			return Width > 0 && Height > 0
				&& BaseColorOpacityRGBA8.size() == Expected
				&& NormalDepthRGBA8.size() == Expected
				&& MaskSSSRGBA8.size() == Expected;
		}
	};

	/**
	 * Deterministic self-contained CPU software GBuffer rasterizer for:
	 *  - LOD3/LOD4 8x8 or 12x12 Octahedral Impostor atlases (Hemi or Full Octahedron)
	 *  - LOD2 Twig Cluster Card atlases rendered from the species' own LOD0 twig mesh
	 * Produces lighting-free, mipmap-dilated, bounding-sphere-exact atlases with a Bark/Leaf
	 * phenology channel so distant Impostors change season, shed leaves, and catch snow seamlessly.
	 */
	class PFT_CORE_API FOctahedralImpostorBaker
	{
	public:
		/** Hemi-octahedron mapping: GridUV [0..1]^2 <-> unit direction (Z >= 0) */
		static Vec3 HemiOctGridToDir(const Vec2& GridUV);
		static Vec2 DirToHemiOctGrid(const Vec3& Dir);

		/** Full-octahedron mapping: GridUV [0..1]^2 <-> full unit sphere direction */
		static Vec3 FullOctGridToDir(const Vec2& GridUV);
		static Vec2 DirToFullOctGrid(const Vec3& Dir);

		/** Bake an 8x8 or 12x12 Octahedral Impostor GBuffer atlas from LOD0 mesh (sampling synthesized or photographic PBR bark & sprig textures when supplied) */
		static FImpostorAtlasData BakeOctahedralImpostor(
			const FTreeMeshData& SourceLOD0Mesh,
			const FTreeCoreParams& Params,
			int32_t GridSize = 8,
			int32_t AtlasResolution = 1024,
			bool bHemisphere = true,
			const FPBRBarkTextureSet* BarkTextures = nullptr,
			const FPBRFoliageSprigSet* FoliageTextures = nullptr,
			bool bPhotoFoliageColor = false);

		/** Bake a single front-projected Twig Cluster Card GBuffer atlas for LOD2 */
		static FImpostorAtlasData BakeTwigClusterAtlas(
			const FTreeMeshData& RepresentativeTwigMesh,
			const FTreeCoreParams& Params,
			int32_t AtlasResolution = 512,
			const FPBRBarkTextureSet* BarkTextures = nullptr,
			const FPBRFoliageSprigSet* FoliageTextures = nullptr,
			bool bPhotoFoliageColor = false);

		/**
		 * Build strictly bounds-aligned Impostor mesh:
		 *  - PlaneCount = 1: 2-tri single billboard card
		 *  - PlaneCount = 2: 4-tri orthogonal cross (0°, 90°) — ultra-far LOD4 horizon
		 *  - PlaneCount = 3: 6-tri radial star (0°, 60°, 120°) — mid-far LOD3 (max oblique angle 30°!)
		 * Vertex UV1 carries (BoundingSphereRadius, BoundingSphereCenter.Z), Color.R encodes 3-plane star flag (1.0f = 3-plane, 0.0f = 2-plane).
		 */
		static FTreeMeshData BuildImpostorLODMesh(
			const Vec3& BoundingSphereCenter,
			float BoundingSphereRadius,
			int32_t LODIndex,
			bool bCrossedFourTriangles,
			int32_t PlaneCount = 0);
	};
} // namespace PFT
