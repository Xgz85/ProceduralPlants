#pragma once

#include "Core/TreeCoreParams.h"
#include "Core/TreeSkeleton.h"

namespace PFT
{
	/**
	 * Hybrid Botanical Skeleton Generator:
	 *  - 3D Crown Envelope Attractor Cloud (Spherical, Umbrella, Conical, CliffLeaning, Banyan)
	 *  - Spatial-Hash Accelerated Space Colonization (Runions et al.)
	 *  - Phototropism + Gravitropism Droop + Tip Upward Recovery + Obstacle Avoidance
	 *  - Canopy Light Exposure Estimation & Self-Pruning (+ LOD1 interior twig tagging)
	 *  - Exact Da Vinci / Murray Pipe Model Cross-Sectional Area Conservation
	 */
	class PFT_CORE_API FTreeSkeletonGenerator
	{
	public:
		static FTreeSkeleton Generate(
			const FTreeCoreParams& Params,
			uint64_t Seed,
			const ITreeObstacleQuery* ObstacleQuery = nullptr);
	};
} // namespace PFT
