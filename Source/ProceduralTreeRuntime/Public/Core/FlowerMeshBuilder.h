#pragma once

#include "Core/FlowerCoreParams.h"
#include "Core/TreeMeshData.h"

#include <cstdint>

namespace PFT
{
	/**
	 * Pure-C++ multi-method 3D procedural flower mesh builder (M1..M7):
	 *   Material Slot 0 (Bark)         -> Stems, pedicels, calyx sepals & 3D botanical leaves
	 *   Material Slot 1 (Foliage)      -> Pure-geometry 3D petals & trumpet/bell corollas (0 alpha overdraw!)
	 *   Material Slot 2 (BlossomFruit) -> Vogel Fibonacci seed discs, stamens, anthers & luminous spirit orbs
	 */
	class PFT_CORE_API FFlowerMeshBuilder
	{
	public:
		/** Build Hero LOD0 (100% pure 3D geometry, crisp silhouette & analytical smooth normals) */
		static FTreeMeshData BuildFlowerLOD0(const FFlowerCoreParams& Params, uint64_t Seed);

		/** Build Mid-distance Semantic LOD1 (~30-45% triangles, preserved botanical silhouette & flower head volume) */
		static FTreeMeshData BuildFlowerLOD1(const FFlowerCoreParams& Params, uint64_t Seed);

		/** Build Far Meadow / LandscapeGrass LOD2 (~24-110 tris, ultra-fast pure-3D clusters with zero alpha overdraw) */
		static FTreeMeshData BuildFlowerLOD2(const FFlowerCoreParams& Params, uint64_t Seed);

		/**
		 * Build a natural multi-plant flower clump (3..7 varied stems/heights/openness packed into one StaticMesh)
		 * at the requested LOD index (0, 1, or 2) for ultra-efficient meadow & garden bed instancing!
		 */
		static FTreeMeshData BuildFlowerClumpLOD(
			const FFlowerCoreParams& Params,
			uint64_t Seed,
			int32_t LODIndex,
			int32_t PlantCount = 5,
			float ClumpRadiusCm = 24.0f);
	};
} // namespace PFT
