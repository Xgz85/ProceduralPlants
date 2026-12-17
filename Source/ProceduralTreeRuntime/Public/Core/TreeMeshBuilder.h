#pragma once

#include "Core/TreeCoreParams.h"
#include "Core/TreeMeshData.h"
#include "Core/TreeSkeleton.h"

namespace PFT
{
	/**
	 * Botanical Geometry & Semantic LOD Mesh Builder:
	 *  - Parallel-transport tubular bark geometry with continuous seamless cylindrical UVs
	 *  - Multi-lobe root flare & buttress roots + terrain-slope downward root skirt
	 *  - Branch Collar / Weld junction flare & normal blending (zero "stuck-in-stick" look)
	 *  - Natural trunk twist & knot/burl bumps
	 *  - Real phyllotaxis foliage (Alternate, Opposite, Whorled, Golden Angle 137.5°, Conifer Fascicle)
	 *  - Dual leaf geometry: OpaqueSolidLeaf (Nanite) & TightCutoutCard (Classic LOD)
	 *  - Canopy Normal Transfer for fluffy volumetric lighting
	 *  - Complete VertexColor + UV1..UV3 hierarchical wind & phenology attribute encoding
	 *  - Topology-aware Semantic LOD0, LOD1 (with area compensation), and LOD2 (crossed Twig Cluster Cards)
	 */
	class PFT_CORE_API FTreeMeshBuilder
	{
	public:
		static FTreeMeshData BuildLOD0(
			const FTreeSkeleton& Skeleton,
			const FTreeCoreParams& Params,
			uint64_t Seed);

		static FTreeMeshData BuildSemanticLOD1(
			const FTreeSkeleton& Skeleton,
			const FTreeCoreParams& Params,
			uint64_t Seed,
			float TargetLOD0LeafAreaCm2 = -1.0f);

		static FTreeMeshData BuildSemanticLOD2(
			const FTreeSkeleton& Skeleton,
			const FTreeCoreParams& Params,
			uint64_t Seed);

		/**
		 * Builds a standalone miniature representative twig + phyllotaxis leaf cluster centered at origin,
		 * used by FOctahedralImpostorBaker::BakeTwigClusterAtlas to generate matching LOD2 card textures.
		 */
		static FTreeMeshData BuildRepresentativeTwigCluster(
			const FTreeCoreParams& Params,
			uint64_t Seed);
	};
} // namespace PFT
