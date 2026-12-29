#pragma once

#include "Core/TreeMathTypes.h"
#include <cstdint>
#include <vector>

namespace PFT
{
	/** Optional environment obstacle query (cliffs, buildings, terrain) for asymmetric avoidance growth */
	class ITreeObstacleQuery
	{
	public:
		virtual ~ITreeObstacleQuery() = default;
		virtual bool QueryObstacleRepulsion(
			const Vec3& Pos,
			float QueryRadiusCm,
			Vec3& OutPushDir,
			float& OutStrength) const = 0;
	};

	enum class ETreeChainRole : uint8_t
	{
		TrunkOrBranch = 0,
		SurfaceRoot = 1,      // Sprawling 3D buttress root limbs gripping the soil
		AerialPropRoot = 2,   // Vertical hanging Banyan aerial prop roots descending from boughs
		WeepingCurtain = 3,   // Long vertical cascading Willow foliage shoots
		PalmFrond = 4,        // Curved arching pinnate palm frond rib chain
		MythicRootArch = 5,   // Walkable vaulted cathedral root arches connecting ground to braided trunk
		MythicSpiritRibbon = 6 // Luminous hanging spirit-light curtains / blossom waterfalls (Slot 2)
	};

	/** Anchor point for procedural 3D luminous spirit orbs, faceted astral/jade crystals, or immortal spirit peaches */
	struct FMythicSpiritAnchor
	{
		Vec3 Position{0.0f, 0.0f, 0.0f};
		Vec3 Axis{0.0f, 0.0f, 1.0f};
		float RadiusCm = 50.0f;
		float Phase01 = 0.0f;
		float WindWeight = 0.25f;
		uint8_t Kind = 0; // 0 = Runic Orb, 1 = Faceted Crystal, 2 = Immortal Spirit Peach, 3 = Luminous Blossom Star
	};

	struct FTreeNode
	{
		int32_t Id = -1;
		int32_t ParentId = -1;
		std::vector<int32_t> Children;

		Vec3 Position{0.0f, 0.0f, 0.0f};
		Vec3 Direction{0.0f, 0.0f, 1.0f};

		float RadiusCm = 1.0f;
		float LengthFromRootCm = 0.0f;
		float BranchArcLenCm = 0.0f;
		float BranchNormalizedT = 0.0f;

		int32_t BranchLevel = 0; // 0 = Trunk, 1 = Primary, 2 = Secondary, 3 = Terminal Twig
		int32_t BranchId = 0;
		ETreeChainRole Role = ETreeChainRole::TrunkOrBranch;

		float LightExposure = 1.0f; // [0..1] 0=deep interior shadow, 1=outer sunlit canopy
		float WindPhase01 = 0.0f;
		float BranchWindWeight = 0.0f; // [0..1] continuous parent-inherited hierarchical sway weight

		bool bIsTerminalTip = false;
		bool bPrunedForLOD1 = false;
	};

	struct FTreeBranchChain
	{
		int32_t BranchId = 0;
		int32_t BranchLevel = 0;
		ETreeChainRole Role = ETreeChainRole::TrunkOrBranch;
		int32_t ParentNodeId = -1;
		int32_t ParentBranchId = -1;
		std::vector<int32_t> NodeIds;

		float TotalLengthCm = 0.0f;
		float MaxRadiusCm = 1.0f;
		float WindPhase01 = 0.0f;
		float AvgLightExposure = 1.0f;
		bool bPrunedForLOD1 = false;
	};

	struct FTreeSkeleton
	{
		uint64_t Seed = 0;
		std::vector<FTreeNode> Nodes;
		std::vector<FTreeBranchChain> Chains;

		Box3 Bounds;
		Vec3 CanopyCenter{0.0f, 0.0f, 500.0f};
		float CanopyRadiusCm = 300.0f;
		float PipeConservationMaxRelativeError = 0.0f;
		/** Deterministic per-seed leaf density multiplier applied identically across LOD0..LOD4 & Impostor */
		float LeafDensityMultiplier = 1.0f;
		/** Shared buttress ridge azimuth phase (radians) aligning 3D surface roots directly with trunk buttress crests */
		float ButtressBaseAzRad = 0.0f;

		int32_t SurfaceRootChainCount = 0;
		int32_t AerialRootChainCount = 0;
		int32_t WeepingCurtainChainCount = 0;
		int32_t PalmFrondChainCount = 0;
		int32_t MythicRootArchChainCount = 0;
		int32_t MythicSpiritRibbonChainCount = 0;
		std::vector<FMythicSpiritAnchor> SpiritAnchors;

		int32_t GetNodeCount() const { return static_cast<int32_t>(Nodes.size()); }
		int32_t GetChainCount() const { return static_cast<int32_t>(Chains.size()); }
	};
} // namespace PFT
