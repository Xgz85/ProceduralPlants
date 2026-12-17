#include "Core/TreeSkeletonGenerator.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace PFT
{
	namespace
	{
		struct FCellCoord
		{
			int32_t X = 0;
			int32_t Y = 0;
			int32_t Z = 0;

			bool operator==(const FCellCoord& O) const
			{
				return X == O.X && Y == O.Y && Z == O.Z;
			}
		};

		struct FCellCoordHash
		{
			size_t operator()(const FCellCoord& C) const
			{
				const uint64_t H1 = static_cast<uint64_t>(static_cast<uint32_t>(C.X)) * 73856093ULL;
				const uint64_t H2 = static_cast<uint64_t>(static_cast<uint32_t>(C.Y)) * 19349663ULL;
				const uint64_t H3 = static_cast<uint64_t>(static_cast<uint32_t>(C.Z)) * 83492791ULL;
				return static_cast<size_t>(H1 ^ H2 ^ H3);
			}
		};

		class FSpatialHashGrid
		{
		public:
			explicit FSpatialHashGrid(float InCellSize)
				: CellSize(std::max(1.0f, InCellSize))
				, InvCellSize(1.0f / std::max(1.0f, InCellSize))
			{
			}

			void Clear() { Cells.clear(); }

			FCellCoord ToCoord(const Vec3& P) const
			{
				return {
					static_cast<int32_t>(std::floor(P.X * InvCellSize)),
					static_cast<int32_t>(std::floor(P.Y * InvCellSize)),
					static_cast<int32_t>(std::floor(P.Z * InvCellSize))
				};
			}

			void Insert(int32_t Index, const Vec3& P)
			{
				Cells[ToCoord(P)].push_back(Index);
			}

			template <typename Func>
			void QueryNeighborhood(const Vec3& P, Func&& Callback) const
			{
				const FCellCoord Base = ToCoord(P);
				for (int32_t dz = -1; dz <= 1; ++dz)
				{
					for (int32_t dy = -1; dy <= 1; ++dy)
					{
						for (int32_t dx = -1; dx <= 1; ++dx)
						{
							const auto It = Cells.find({Base.X + dx, Base.Y + dy, Base.Z + dz});
							if (It != Cells.end())
							{
								for (int32_t Idx : It->second)
								{
									Callback(Idx);
								}
							}
						}
					}
				}
			}

		private:
			float CellSize;
			float InvCellSize;
			std::unordered_map<FCellCoord, std::vector<int32_t>, FCellCoordHash> Cells;
		};

		/** Evaluates normalized radial extent [0..1.3] of a crown envelope at height fraction h in [0..1] */
		float EvaluateCrownRadiusAtHeight(const FTreeCoreParams& Params, float H01)
		{
			const float CurveMul = Clamp(Params.Crown.WidthProfileCurve.Sample(H01), 0.15f, 1.5f);
			float ShapeProfile = 1.0f;
			switch (Params.Crown.Shape)
			{
			case ECrownEnvelopeShape::Spherical:
			{
				const float Dy = (H01 - 0.5f) * 2.0f;
				ShapeProfile = std::sqrt(std::max(0.04f, 1.0f - Dy * Dy));
				break;
			}
			case ECrownEnvelopeShape::Umbrella:
			{
				// Broad dome peaking around h=0.68, flat underside
				const float Lift = SmoothStep(0.0f, 0.35f, H01);
				const float TopCap = std::sqrt(std::max(0.05f, 1.0f - std::pow(Clamp((H01 - 0.62f) / 0.38f, 0.0f, 1.0f), 2.0f)));
				ShapeProfile = Lerp(0.38f, 1.08f, Lift) * TopCap;
				break;
			}
			case ECrownEnvelopeShape::Conical:
			{
				// Classic pine/spruce spire with slight lower flare
				ShapeProfile = std::pow(std::max(0.05f, 1.0f - H01), 0.85f) * (0.85f + 0.25f * std::sin(H01 * Pi * 5.0f) * 0.2f);
				break;
			}
			case ECrownEnvelopeShape::CliffLeaning:
			{
				// Stratified windswept pads (Huangshan pine)
				const float TierWave = 0.72f + 0.28f * std::sin(H01 * Pi * 6.0f);
				const float Taper = std::sqrt(std::max(0.08f, 1.0f - std::pow(H01 * 0.92f, 1.8f)));
				ShapeProfile = Taper * TierWave;
				break;
			}
			case ECrownEnvelopeShape::SpreadingBanyan:
			{
				// Wide flat ancient canopy
				const float Base = SmoothStep(0.0f, 0.22f, H01);
				const float Dome = std::sqrt(std::max(0.08f, 1.0f - std::pow(Clamp((H01 - 0.55f) / 0.45f, 0.0f, 1.0f), 2.2f)));
				ShapeProfile = Lerp(0.55f, 1.15f, Base) * Dome;
				break;
			}
			}
			return ShapeProfile * Lerp(0.70f, 1.15f, Saturate(CurveMul));
		}

		struct FAttractor
		{
			Vec3 Position;
			bool bAlive = true;
		};

		std::vector<FAttractor> BuildAttractorCloud(
			const FTreeCoreParams& Params,
			const Vec3& CrownBasePos,
			Rng& Random,
			const ITreeObstacleQuery* ObstacleQuery)
		{
			const int32_t TargetCount = Params.bFastPreview
				? std::max(140, Params.Crown.AttractorCount / 3)
				: std::max(120, Params.Crown.AttractorCount);

			std::vector<FAttractor> Attractors;
			Attractors.reserve(static_cast<size_t>(TargetCount));

			const float CrownHeight = std::max(100.0f, Params.Crown.CrownHeightCm);
			const float CrownRadius = std::max(60.0f, Params.Crown.CrownRadiusCm);

			int32_t Attempts = 0;
			const int32_t MaxAttempts = TargetCount * 6;
			while (static_cast<int32_t>(Attractors.size()) < TargetCount && Attempts < MaxAttempts)
			{
				++Attempts;
				// Bias slightly toward outer crown shell so space colonization builds crisp volumetric silhouettes
				const float H01 = Random.NextFloat();
				const float MaxR = CrownRadius * EvaluateCrownRadiusAtHeight(Params, H01);
				const float RadialU = Random.NextFloat();
				// Shell-biased distribution: fewer wasted interior attractors, lush outer canopy
				const float R = MaxR * Lerp(std::sqrt(RadialU), std::pow(RadialU, 0.28f), 0.55f);
				const float Angle = Random.NextRange(0.0f, TwoPi);

				// Asymmetry / cliff-lean shift increases with height
				const float LeanScale = std::pow(H01, 0.9f);
				Vec3 Pos(
					CrownBasePos.X + std::cos(Angle) * R + Params.Crown.CrownAsymmetryOffsetCm.X * LeanScale,
					CrownBasePos.Y + std::sin(Angle) * R + Params.Crown.CrownAsymmetryOffsetCm.Y * LeanScale,
					CrownBasePos.Z + H01 * CrownHeight);

				// Organic silhouette perturbation via 3D FBM
				const float N = Fbm3D(Pos * (1.0f / std::max(120.0f, CrownRadius)), 2, 7919u);
				Pos.X += N * CrownRadius * 0.14f;
				Pos.Y -= N * CrownRadius * 0.14f;

				if (ObstacleQuery)
				{
					Vec3 PushDir;
					float PushStrength = 0.0f;
					if (ObstacleQuery->QueryObstacleRepulsion(Pos, Params.Crown.StepLengthCm * 1.5f, PushDir, PushStrength))
					{
						// Reject attractors located inside or touching an obstacle so canopy grows cleanly around cliffs/walls
						if (PushStrength > 0.12f)
						{
							continue;
						}
						Pos += PushDir * (Params.Crown.StepLengthCm * 2.5f * PushStrength);
					}
				}

				Attractors.push_back({Pos, true});
			}

			return Attractors;
		}
	} // namespace

	FTreeSkeleton FTreeSkeletonGenerator::Generate(
		const FTreeCoreParams& Params,
		uint64_t Seed,
		const ITreeObstacleQuery* ObstacleQuery)
	{
		FTreeSkeleton Skel;
		Skel.Seed = Seed;

		Rng Random(Seed);
		const float StepLen = std::max(8.0f, Params.Crown.StepLengthCm * (Params.bFastPreview ? 1.25f : 1.0f));
		const float TreeHeight = std::max(160.0f, Params.Trunk.TreeHeightCm);
		const float CrownBaseZ = TreeHeight * Clamp(Params.Trunk.CrownBaseRatio, 0.12f, 0.72f);

		auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Level, int32_t BranchId, float WindPhase) -> int32_t
		{
			FTreeNode Node;
			Node.Id = static_cast<int32_t>(Skel.Nodes.size());
			Node.ParentId = ParentId;
			Node.Position = Pos;
			Node.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Node.BranchLevel = Clamp(static_cast<float>(Level), 0.0f, 3.0f) > 2.5f ? 3 : std::max(0, std::min(3, Level));
			Node.BranchId = BranchId;
			Node.WindPhase01 = WindPhase;
			if (ParentId >= 0)
			{
				const float SegLen = (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
				Node.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm + SegLen;
				Node.BranchArcLenCm = (Skel.Nodes[static_cast<size_t>(ParentId)].BranchId == BranchId)
					? (Skel.Nodes[static_cast<size_t>(ParentId)].BranchArcLenCm + SegLen)
					: SegLen;
				Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(Node.Id);
			}
			Skel.Nodes.push_back(Node);
			return Node.Id;
		};

		int32_t NextBranchId = 1;
		const float TrunkPhase = Random.NextFloat();

		// -------------------------------------------------------------------------
		// 1. Build Level 0 Trunk up into lower crown with organic wander + lean
		// -------------------------------------------------------------------------
		int32_t PrevId = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, TrunkPhase);
		const float TrunkTopTargetZ = std::min(TreeHeight * 0.72f, CrownBaseZ + Params.Crown.CrownHeightCm * 0.42f);
		const int32_t TrunkSteps = std::max(4, static_cast<int32_t>(std::ceil(TrunkTopTargetZ / StepLen)));

		Vec3 CurDir(0.0f, 0.0f, 1.0f);
		Vec3 CrownBasePos(0.0f, 0.0f, CrownBaseZ);
		bool bRecordedCrownBase = false;

		for (int32_t i = 1; i <= TrunkSteps; ++i)
		{
			const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
			const Vec3 PrevPos = Skel.Nodes[static_cast<size_t>(PrevId)].Position;

			const float NoiseScale = 1.0f / std::max(140.0f, TreeHeight * 0.25f);
			const Vec3 Wander(
				Fbm3D(PrevPos * NoiseScale + Vec3(13.7f, 0.0f, 0.0f), 2, static_cast<uint32_t>(Seed & 0xFFFFFFFFu)),
				Fbm3D(PrevPos * NoiseScale + Vec3(0.0f, 29.3f, 0.0f), 2, static_cast<uint32_t>((Seed >> 16) & 0xFFFFFFFFu)),
				0.0f);

			const Vec3 AsymLean(
				Params.Crown.CrownAsymmetryOffsetCm.X / std::max(200.0f, TreeHeight) * 0.45f,
				Params.Crown.CrownAsymmetryOffsetCm.Y / std::max(200.0f, TreeHeight) * 0.45f,
				0.0f);

			Vec3 TargetDir = CurDir * 0.68f
				+ Vec3(0.0f, 0.0f, 1.0f) * (0.45f + Params.Levels[0].Phototropism * 0.25f)
				+ Wander * (Params.Trunk.TrunkGnarliness * 0.65f)
				+ (Params.EnvironmentalBias * 0.35f + AsymLean) * SmoothStep(0.15f, 1.0f, T);

			if (ObstacleQuery)
			{
				Vec3 PushDir;
				float PushStr = 0.0f;
				if (ObstacleQuery->QueryObstacleRepulsion(PrevPos + TargetDir.Normalized() * StepLen, StepLen * 1.8f, PushDir, PushStr))
				{
					TargetDir += PushDir * (1.25f * PushStr);
				}
			}

			CurDir = TargetDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			if (CurDir.Z < 0.22f)
			{
				CurDir.Z = 0.22f;
				CurDir = CurDir.Normalized();
			}

			const Vec3 NextPos = PrevPos + CurDir * StepLen;
			PrevId = AddNode(PrevId, NextPos, CurDir, 0, 0, TrunkPhase);

			if (!bRecordedCrownBase && NextPos.Z >= CrownBaseZ)
			{
				CrownBasePos = NextPos;
				bRecordedCrownBase = true;
			}
		}

		if (!bRecordedCrownBase)
		{
			CrownBasePos = Skel.Nodes[static_cast<size_t>(PrevId)].Position;
		}

		// -------------------------------------------------------------------------
		// 2. Seed primary Level 1 scaffold limbs around upper trunk to establish natural structure
		// -------------------------------------------------------------------------
		const int32_t NumScaffoldLimbs = std::max(3, std::min(9, static_cast<int32_t>(std::round(4.0f + Params.Levels[1].BranchDensity * 4.5f))));
		const float SplitAngle1Rad = DegToRad(Clamp(Params.Levels[1].SplitAngleDeg, 18.0f, 82.0f));
		const float StartAngleOffset = Random.NextRange(0.0f, TwoPi);

		for (int32_t k = 0; k < NumScaffoldLimbs; ++k)
		{
			const float Frac = (static_cast<float>(k) + 0.5f) / static_cast<float>(NumScaffoldLimbs);
			// Pick trunk parent node between CrownBaseZ and trunk top
			const int32_t FirstCrownIdx = std::max(2, static_cast<int32_t>(std::floor(static_cast<float>(TrunkSteps) * 0.45f)));
			const int32_t ParentIdx = std::min(
				static_cast<int32_t>(Skel.Nodes.size()) - 1,
				FirstCrownIdx + static_cast<int32_t>(std::round(Frac * static_cast<float>(TrunkSteps - FirstCrownIdx))));

			const float Azimuth = StartAngleOffset + static_cast<float>(k) * GoldenAngleRad + Random.NextRange(-0.22f, 0.22f);
			const float PitchSin = std::sin(SplitAngle1Rad);
			const float PitchCos = std::cos(SplitAngle1Rad);

			Vec3 LimbDir(
				std::cos(Azimuth) * PitchSin,
				std::sin(Azimuth) * PitchSin,
				PitchCos);
			LimbDir = (LimbDir + Params.EnvironmentalBias * 0.25f).Normalized();

			const int32_t LimbBranchId = NextBranchId++;
			const float LimbPhase = Random.NextFloat();
			int32_t CurLimbParent = ParentIdx;
			const int32_t SeedSegs = Params.bFastPreview ? 2 : 3;
			for (int32_t s = 0; s < SeedSegs; ++s)
			{
				const Vec3 P = Skel.Nodes[static_cast<size_t>(CurLimbParent)].Position;
				// Apply mild initial droop + upward bias
				LimbDir = (LimbDir + Vec3(0.0f, 0.0f, -Params.Levels[1].GravitropismDroop * 0.18f + Params.Levels[1].Phototropism * 0.12f)).Normalized();
				if (ObstacleQuery)
				{
					Vec3 PushDir;
					float PushStr = 0.0f;
					if (ObstacleQuery->QueryObstacleRepulsion(P + LimbDir * StepLen, StepLen * 1.5f, PushDir, PushStr))
					{
						LimbDir = (LimbDir + PushDir * (1.2f * PushStr)).Normalized();
					}
				}
				CurLimbParent = AddNode(CurLimbParent, P + LimbDir * StepLen, LimbDir, 1, LimbBranchId, LimbPhase);
			}
		}

		// -------------------------------------------------------------------------
		// 3. Space Colonization with Spatial Hashing + Biological Tropisms
		// -------------------------------------------------------------------------
		std::vector<FAttractor> Attractors = BuildAttractorCloud(Params, CrownBasePos, Random, ObstacleQuery);

		const float AttractRadius = std::max(StepLen * 2.0f, Params.Crown.AttractionRadiusCm);
		const float AttractRadiusSq = AttractRadius * AttractRadius;
		const float KillRadius = std::max(StepLen * 0.75f, Params.Crown.KillRadiusCm);
		const float KillRadiusSq = KillRadius * KillRadius;
		const int32_t MaxIters = Params.bFastPreview
			? std::max(24, Params.Crown.MaxIterations / 2)
			: std::max(20, Params.Crown.MaxIterations);
		const int32_t MaxNodes = Params.bFastPreview ? 700 : 2400;

		FSpatialHashGrid NodeGrid(AttractRadius);
		for (const FTreeNode& N : Skel.Nodes)
		{
			NodeGrid.Insert(N.Id, N.Position);
		}

		std::vector<Vec3> PullAccum;
		std::vector<int32_t> PullCount;

		for (int32_t Iter = 0; Iter < MaxIters && static_cast<int32_t>(Skel.Nodes.size()) < MaxNodes; ++Iter)
		{
			const size_t CurNodeCount = Skel.Nodes.size();
			PullAccum.assign(CurNodeCount, Vec3(0.0f, 0.0f, 0.0f));
			PullCount.assign(CurNodeCount, 0);

			int32_t AliveAttractors = 0;
			for (FAttractor& Attr : Attractors)
			{
				if (!Attr.bAlive)
				{
					continue;
				}
				++AliveAttractors;

				int32_t BestNode = -1;
				float BestDistSq = AttractRadiusSq;

				NodeGrid.QueryNeighborhood(Attr.Position, [&](int32_t NodeIdx)
				{
					const FTreeNode& Cand = Skel.Nodes[static_cast<size_t>(NodeIdx)];
					// Only allow upper trunk & branches to attract crown shoots
					if (Cand.BranchLevel == 0 && Cand.Position.Z < CrownBaseZ * 0.78f)
					{
						return;
					}
					const float DSq = (Attr.Position - Cand.Position).LengthSq();
					if (DSq < BestDistSq)
					{
						BestDistSq = DSq;
						BestNode = NodeIdx;
					}
				});

				if (BestNode >= 0)
				{
					if (BestDistSq <= KillRadiusSq)
					{
						Attr.bAlive = false;
						continue;
					}
					const Vec3 Delta = (Attr.Position - Skel.Nodes[static_cast<size_t>(BestNode)].Position).Normalized();
					PullAccum[static_cast<size_t>(BestNode)] += Delta;
					PullCount[static_cast<size_t>(BestNode)] += 1;
				}
			}

			if (AliveAttractors == 0)
			{
				break;
			}

			int32_t AddedThisIter = 0;
			const float Progress01 = static_cast<float>(Iter) / static_cast<float>(MaxIters);

			for (size_t NodeIdx = 0; NodeIdx < CurNodeCount; ++NodeIdx)
			{
				if (PullCount[NodeIdx] <= 0)
				{
					continue;
				}
				if (static_cast<int32_t>(Skel.Nodes.size()) >= MaxNodes)
				{
					break;
				}

				const FTreeNode ParentCopy = Skel.Nodes[NodeIdx];
				// Prevent excessive star-burst branching from a single node
				if (ParentCopy.Children.size() >= 3)
				{
					continue;
				}

				const Vec3 AvgPull = (PullAccum[NodeIdx] / static_cast<float>(PullCount[NodeIdx])).Normalized();
				const int32_t CurLevel = std::min(3, ParentCopy.BranchLevel);
				const FBranchLevelCoreParams& LP = Params.Levels[static_cast<size_t>(CurLevel)];

				// Biological tropism synthesis:
				// Outward phototropism (away from trunk axis + upward)
				Vec3 OutwardRadial(ParentCopy.Position.X - CrownBasePos.X, ParentCopy.Position.Y - CrownBasePos.Y, 0.0f);
				OutwardRadial = OutwardRadial.Normalized(Vec3(0.0f, 0.0f, 0.0f));
				const Vec3 PhotoVec = (Vec3(0.0f, 0.0f, 0.85f) + OutwardRadial * 0.45f).Normalized();

				// Gravitropism droop strongest mid-branch, transitioning to upward shoot tip curl near outer crown
				const float DroopFactor = LP.GravitropismDroop * (1.0f - Progress01 * 0.55f);
				const float TipCurl = LP.TipUpwardBias * SmoothStep(0.35f, 1.0f, Progress01);
				const Vec3 GravityVec(0.0f, 0.0f, TipCurl - DroopFactor);

				// Local spacing avoidance against nearby unrelated branches
				Vec3 Avoidance(0.0f, 0.0f, 0.0f);
				const float AvoidRadius = StepLen * 1.15f;
				const float AvoidRadiusSq = AvoidRadius * AvoidRadius;
				NodeGrid.QueryNeighborhood(ParentCopy.Position + AvgPull * StepLen, [&](int32_t OtherIdx)
				{
					if (OtherIdx == ParentCopy.Id || OtherIdx == ParentCopy.ParentId)
					{
						return;
					}
					const FTreeNode& Other = Skel.Nodes[static_cast<size_t>(OtherIdx)];
					if (Other.BranchId == ParentCopy.BranchId)
					{
						return;
					}
					const Vec3 Diff = (ParentCopy.Position + AvgPull * StepLen) - Other.Position;
					const float DSq = Diff.LengthSq();
					if (DSq > Epsilon && DSq < AvoidRadiusSq)
					{
						Avoidance += Diff.Normalized() * (1.0f - std::sqrt(DSq) / AvoidRadius);
					}
				});

				Vec3 GrowDir = AvgPull * 0.62f
					+ ParentCopy.Direction * 0.24f
					+ PhotoVec * (LP.Phototropism * 0.26f)
					+ GravityVec * 0.28f
					+ Params.EnvironmentalBias * 0.16f
					+ Avoidance * 0.24f
					+ Random.NextUnitSphere() * 0.07f;

				if (ObstacleQuery)
				{
					Vec3 PushDir;
					float PushStr = 0.0f;
					if (ObstacleQuery->QueryObstacleRepulsion(ParentCopy.Position + GrowDir.Normalized() * StepLen, StepLen * 1.5f, PushDir, PushStr))
					{
						GrowDir += PushDir * (1.45f * PushStr);
					}
				}

				GrowDir = GrowDir.Normalized(ParentCopy.Direction);

				// Determine if this continues the same branch or forks a new higher-level branch
				const float DotPrev = Vec3::Dot(ParentCopy.Direction, GrowDir);
				const bool bStartsNewBranch = (!ParentCopy.Children.empty()) || (DotPrev < 0.84f && ParentCopy.BranchLevel < 3);

				int32_t ChildLevel = ParentCopy.BranchLevel;
				int32_t ChildBranchId = ParentCopy.BranchId;
				float ChildWindPhase = ParentCopy.WindPhase01;

				if (bStartsNewBranch)
				{
					ChildLevel = std::min(3, ParentCopy.BranchLevel + 1);
					ChildBranchId = NextBranchId++;
					ChildWindPhase = Random.NextFloat();
				}

				const float LevelStepScale = std::pow(Clamp(Params.Levels[static_cast<size_t>(ChildLevel)].LengthDecay, 0.5f, 1.0f), static_cast<float>(ChildLevel) * 0.35f);
				const Vec3 NewPos = ParentCopy.Position + GrowDir * (StepLen * LevelStepScale);

				// Prevent zero-progress duplicate placement
				bool bTooClose = false;
				for (int32_t ExistingChild : ParentCopy.Children)
				{
					if ((Skel.Nodes[static_cast<size_t>(ExistingChild)].Position - NewPos).LengthSq() < (StepLen * 0.30f) * (StepLen * 0.30f))
					{
						bTooClose = true;
						break;
					}
				}
				if (bTooClose)
				{
					continue;
				}

				const int32_t NewId = AddNode(ParentCopy.Id, NewPos, GrowDir, ChildLevel, ChildBranchId, ChildWindPhase);
				NodeGrid.Insert(NewId, NewPos);
				++AddedThisIter;
			}

			if (AddedThisIter == 0)
			{
				break;
			}
		}

		// -------------------------------------------------------------------------
		// 4. Terminal Twig Enrichment (Level 2 -> Level 3 natural fine shoots)
		// -------------------------------------------------------------------------
		{
			const size_t BaseCount = Skel.Nodes.size();
			const float TwigDensity = Clamp(Params.Levels[3].BranchDensity, 0.0f, 1.5f);
			const float TwigSplitRad = DegToRad(Clamp(Params.Levels[3].SplitAngleDeg, 15.0f, 75.0f));
			const float TwigLen = StepLen * 0.62f;

			for (size_t i = 0; i < BaseCount; ++i)
			{
				if (static_cast<int32_t>(Skel.Nodes.size()) >= MaxNodes + 500)
				{
					break;
				}
				const FTreeNode Host = Skel.Nodes[i];
				if (Host.BranchLevel < 1 || Host.BranchLevel > 2)
				{
					continue;
				}
				// Spawn occasional lateral fine shoots on outer sunlit limbs
				if (Host.Children.size() >= 2 || Random.NextFloat() > TwigDensity * (Params.bFastPreview ? 0.25f : 0.45f))
				{
					continue;
				}

				Vec3 T, B;
				BuildOrthonormalBasis(Host.Direction, T, B);
				const float Az = Random.NextRange(0.0f, TwoPi);
				const Vec3 Side = (T * std::cos(Az) + B * std::sin(Az)).Normalized();
				Vec3 TwigDir = (Host.Direction * std::cos(TwigSplitRad) + Side * std::sin(TwigSplitRad)
					+ Vec3(0.0f, 0.0f, Params.Levels[3].TipUpwardBias * 0.35f - Params.Levels[3].GravitropismDroop * 0.2f)).Normalized();

				const int32_t TwigBranchId = NextBranchId++;
				const float TwigPhase = Random.NextFloat();
				const int32_t N1 = AddNode(Host.Id, Host.Position + TwigDir * TwigLen, TwigDir, 3, TwigBranchId, TwigPhase);
				if (!Params.bFastPreview && Random.NextFloat() < 0.6f)
				{
					TwigDir = (TwigDir + Vec3(0.0f, 0.0f, Params.Levels[3].TipUpwardBias * 0.25f) + Random.NextUnitSphere() * 0.15f).Normalized();
					AddNode(N1, Skel.Nodes[static_cast<size_t>(N1)].Position + TwigDir * (TwigLen * 0.78f), TwigDir, 3, TwigBranchId, TwigPhase);
				}
			}
		}

		// -------------------------------------------------------------------------
		// 5. Compute Canopy Bounds, Light Exposure, Self-Pruning & LOD1 Pruning Tags
		// -------------------------------------------------------------------------
		Box3 CanopyBounds;
		Vec3 CanopyPosSum(0.0f, 0.0f, 0.0f);
		int32_t CanopyNodeCount = 0;
		for (const FTreeNode& N : Skel.Nodes)
		{
			Skel.Bounds.Expand(N.Position);
			if (N.BranchLevel >= 1 || N.Position.Z >= CrownBaseZ)
			{
				CanopyBounds.Expand(N.Position);
				CanopyPosSum += N.Position;
				++CanopyNodeCount;
			}
		}

		if (CanopyNodeCount > 0 && CanopyBounds.IsValid())
		{
			Skel.CanopyCenter = CanopyPosSum / static_cast<float>(CanopyNodeCount);
			float MaxR = 80.0f;
			for (const FTreeNode& N : Skel.Nodes)
			{
				if (N.BranchLevel >= 1 || N.Position.Z >= CrownBaseZ)
				{
					MaxR = std::max(MaxR, (N.Position - Skel.CanopyCenter).Length());
				}
			}
			Skel.CanopyRadiusCm = MaxR;
		}
		else
		{
			Skel.CanopyCenter = Vec3(0.0f, 0.0f, TreeHeight * 0.65f);
			Skel.CanopyRadiusCm = std::max(80.0f, Params.Crown.CrownRadiusCm);
		}

		// Rebuild grid for light occlusion lookup
		FSpatialHashGrid OcclusionGrid(StepLen * 2.5f);
		for (const FTreeNode& N : Skel.Nodes)
		{
			if (N.BranchLevel >= 1)
			{
				OcclusionGrid.Insert(N.Id, N.Position);
			}
		}

		for (FTreeNode& N : Skel.Nodes)
		{
			N.bIsTerminalTip = N.Children.empty();
			const float Radial01 = Saturate((N.Position - Skel.CanopyCenter).Length() / std::max(1.0f, Skel.CanopyRadiusCm));
			const float Height01 = Saturate((N.Position.Z - CrownBaseZ) / std::max(1.0f, TreeHeight - CrownBaseZ));

			// Count overhanging neighbor nodes in upper hemisphere (optical depth proxy)
			int32_t OverhangCount = 0;
			OcclusionGrid.QueryNeighborhood(N.Position + Vec3(0.0f, 0.0f, StepLen * 1.5f), [&](int32_t OtherIdx)
			{
				if (OtherIdx == N.Id)
				{
					return;
				}
				const FTreeNode& Other = Skel.Nodes[static_cast<size_t>(OtherIdx)];
				if (Other.Position.Z > N.Position.Z + StepLen * 0.35f)
				{
					const float HorizSq = (Other.Position.X - N.Position.X) * (Other.Position.X - N.Position.X)
						+ (Other.Position.Y - N.Position.Y) * (Other.Position.Y - N.Position.Y);
					if (HorizSq < (StepLen * 2.2f) * (StepLen * 2.2f))
					{
						++OverhangCount;
					}
				}
			});

			const float ShadowOcclusion = Saturate(static_cast<float>(OverhangCount) / 10.0f);
			N.LightExposure = Saturate(0.35f + 0.45f * Radial01 + 0.30f * Height01 - 0.55f * ShadowOcclusion);
		}

		// Self-pruning pass: remove deeply shaded leaf-less interior terminal L3 twigs if SelfPruningStrength is high
		// (preserve topology integrity by only trimming dead terminal twigs so parent indices remain valid!)
		std::vector<uint8_t> RemovedMask(Skel.Nodes.size(), 0);
		if (Params.SelfPruningStrength > 0.05f)
		{
			const float PruneThresh = Params.SelfPruningStrength * 0.38f;
			for (int32_t i = static_cast<int32_t>(Skel.Nodes.size()) - 1; i >= 0; --i)
			{
				const FTreeNode& N = Skel.Nodes[static_cast<size_t>(i)];
				if (N.BranchLevel >= 3 && N.Children.empty() && N.LightExposure < PruneThresh)
				{
					RemovedMask[static_cast<size_t>(i)] = 1;
				}
			}
			// Detach pruned leaf nodes cleanly from parents
			for (FTreeNode& N : Skel.Nodes)
			{
				if (RemovedMask[static_cast<size_t>(N.Id)])
				{
					continue;
				}
				N.Children.erase(
					std::remove_if(N.Children.begin(), N.Children.end(),
						[&](int32_t C) { return RemovedMask[static_cast<size_t>(C)] != 0; }),
					N.Children.end());
				N.bIsTerminalTip = N.Children.empty();
			}
		}

		// Compact out removed nodes so all indices are dense [0..N-1]
		{
			std::vector<int32_t> OldToNew(Skel.Nodes.size(), -1);
			std::vector<FTreeNode> CompactNodes;
			CompactNodes.reserve(Skel.Nodes.size());
			for (size_t i = 0; i < Skel.Nodes.size(); ++i)
			{
				if (!RemovedMask[i])
				{
					OldToNew[i] = static_cast<int32_t>(CompactNodes.size());
					CompactNodes.push_back(Skel.Nodes[i]);
				}
			}
			for (FTreeNode& N : CompactNodes)
			{
				N.Id = OldToNew[static_cast<size_t>(N.Id)];
				N.ParentId = (N.ParentId >= 0) ? OldToNew[static_cast<size_t>(N.ParentId)] : -1;
				for (int32_t& C : N.Children)
				{
					C = OldToNew[static_cast<size_t>(C)];
				}
				N.bIsTerminalTip = N.Children.empty();
			}
			Skel.Nodes = std::move(CompactNodes);
		}

		// -------------------------------------------------------------------------
		// 6. Solve Exact Da Vinci / Murray Pipe Model Radii (Bottom-Up Post-Order)
		// -------------------------------------------------------------------------
		// Nodes are created parent-before-child, so reverse order is a valid post-order traversal!
		const float PipeExp = Clamp(Params.Trunk.PipeModelExponent, 1.8f, 2.6f);
		const float InvPipeExp = 1.0f / PipeExp;
		const float BaseTipR = std::max(0.35f, Params.Trunk.MinTipRadiusCm);

		for (int32_t i = static_cast<int32_t>(Skel.Nodes.size()) - 1; i >= 0; --i)
		{
			FTreeNode& N = Skel.Nodes[static_cast<size_t>(i)];
			if (N.Children.empty())
			{
				// Terminal tip radius
				N.RadiusCm = BaseTipR * (N.BranchLevel <= 1 ? 1.45f : (N.BranchLevel == 2 ? 1.15f : 1.0f));
			}
			else
			{
				double AreaPowerSum = 0.0;
				for (int32_t CId : N.Children)
				{
					const double ChildR = static_cast<double>(Skel.Nodes[static_cast<size_t>(CId)].RadiusCm);
					AreaPowerSum += std::pow(ChildR, static_cast<double>(PipeExp));
				}
				N.RadiusCm = static_cast<float>(std::pow(AreaPowerSum, static_cast<double>(InvPipeExp)));
			}
		}

		// Uniform scale so trunk base matches Target BaseRadiusCm while preserving exact Da Vinci
		// cross-section conservation r_parent^p == sum(r_child^p) at every branching junction!
		if (!Skel.Nodes.empty() && Skel.Nodes[0].RadiusCm > Epsilon)
		{
			const float UniformScale = std::max(0.25f, Params.Trunk.BaseRadiusCm / Skel.Nodes[0].RadiusCm);
			for (FTreeNode& N : Skel.Nodes)
			{
				N.RadiusCm = std::max(0.25f, N.RadiusCm * UniformScale);
			}
		}

		// Verify Da Vinci conservation across all multi-child junctions (diagnostic metric for tests)
		float MaxRelErr = 0.0f;
		for (const FTreeNode& N : Skel.Nodes)
		{
			if (N.Children.size() >= 2)
			{
				double ChildSum = 0.0;
				for (int32_t CId : N.Children)
				{
					ChildSum += std::pow(static_cast<double>(Skel.Nodes[static_cast<size_t>(CId)].RadiusCm), static_cast<double>(PipeExp));
				}
				const double ParentPow = std::pow(static_cast<double>(N.RadiusCm), static_cast<double>(PipeExp));
				if (ParentPow > 1e-6)
				{
					const float RelErr = static_cast<float>(std::fabs(ParentPow - ChildSum) / ParentPow);
					MaxRelErr = std::max(MaxRelErr, RelErr);
				}
			}
		}
		Skel.PipeConservationMaxRelativeError = MaxRelErr;

		// -------------------------------------------------------------------------
		// 7. Extract Contiguous Branch Chains & Tag Interior Twigs for Semantic LOD1
		// -------------------------------------------------------------------------
		std::unordered_map<int32_t, int32_t> BranchIdToChainIdx;
		for (const FTreeNode& N : Skel.Nodes)
		{
			auto It = BranchIdToChainIdx.find(N.BranchId);
			if (It == BranchIdToChainIdx.end())
			{
				const int32_t ChainIdx = static_cast<int32_t>(Skel.Chains.size());
				BranchIdToChainIdx[N.BranchId] = ChainIdx;
				FTreeBranchChain Chain;
				Chain.BranchId = N.BranchId;
				Chain.BranchLevel = N.BranchLevel;
				Chain.ParentNodeId = N.ParentId;
				Chain.ParentBranchId = (N.ParentId >= 0) ? Skel.Nodes[static_cast<size_t>(N.ParentId)].BranchId : -1;
				Chain.WindPhase01 = N.WindPhase01;
				// Prepend parent anchor node so child tube starts cleanly at parent junction (for collar weld)
				if (N.ParentId >= 0)
				{
					Chain.NodeIds.push_back(N.ParentId);
				}
				Chain.NodeIds.push_back(N.Id);
				Skel.Chains.push_back(std::move(Chain));
			}
			else
			{
				Skel.Chains[static_cast<size_t>(It->second)].NodeIds.push_back(N.Id);
			}
		}

		// Compute per-chain metrics & normalized branch T
		std::vector<int32_t> InteriorTwigCandidates;
		for (int32_t c = 0; c < static_cast<int32_t>(Skel.Chains.size()); ++c)
		{
			FTreeBranchChain& Chain = Skel.Chains[static_cast<size_t>(c)];
			float TotalLen = 0.0f;
			float MaxR = 0.0f;
			float LightSum = 0.0f;
			for (size_t k = 0; k < Chain.NodeIds.size(); ++k)
			{
				const FTreeNode& N = Skel.Nodes[static_cast<size_t>(Chain.NodeIds[k])];
				if (k > 0)
				{
					const FTreeNode& Prev = Skel.Nodes[static_cast<size_t>(Chain.NodeIds[k - 1])];
					TotalLen += (N.Position - Prev.Position).Length();
				}
				MaxR = std::max(MaxR, N.RadiusCm);
				LightSum += N.LightExposure;
			}
			Chain.TotalLengthCm = TotalLen;
			Chain.MaxRadiusCm = MaxR;
			Chain.AvgLightExposure = Chain.NodeIds.empty() ? 1.0f : (LightSum / static_cast<float>(Chain.NodeIds.size()));

			// Update normalized T on owned nodes (skip anchor node index 0 when ParentNodeId >= 0)
			const size_t OwnedStart = (Chain.ParentNodeId >= 0) ? 1 : 0;
			float AccumLen = 0.0f;
			for (size_t k = OwnedStart; k < Chain.NodeIds.size(); ++k)
			{
				if (k > 0)
				{
					AccumLen += (Skel.Nodes[static_cast<size_t>(Chain.NodeIds[k])].Position
						- Skel.Nodes[static_cast<size_t>(Chain.NodeIds[k - 1])].Position).Length();
				}
				Skel.Nodes[static_cast<size_t>(Chain.NodeIds[k])].BranchNormalizedT =
					(TotalLen > Epsilon) ? Saturate(AccumLen / TotalLen) : 1.0f;
			}

			// Level 3 fine twigs (and very thin interior L2 twigs) are candidates for semantic LOD1 occlusion pruning
			if (Chain.BranchLevel >= 3)
			{
				InteriorTwigCandidates.push_back(c);
			}
		}

		// Sort interior twigs by lowest light exposure first (deepest hidden interior twigs pruned first for LOD1!)
		std::sort(InteriorTwigCandidates.begin(), InteriorTwigCandidates.end(),
			[&](int32_t A, int32_t B)
			{
				return Skel.Chains[static_cast<size_t>(A)].AvgLightExposure < Skel.Chains[static_cast<size_t>(B)].AvgLightExposure;
			});

		const int32_t NumToPruneForLOD1 = static_cast<int32_t>(std::round(
			static_cast<float>(InteriorTwigCandidates.size()) * Clamp(Params.LOD.LOD1InteriorPruneRatio, 0.0f, 0.9f)));

		for (int32_t i = 0; i < NumToPruneForLOD1; ++i)
		{
			FTreeBranchChain& Chain = Skel.Chains[static_cast<size_t>(InteriorTwigCandidates[static_cast<size_t>(i)])];
			Chain.bPrunedForLOD1 = true;
			const size_t OwnedStart = (Chain.ParentNodeId >= 0) ? 1 : 0;
			for (size_t k = OwnedStart; k < Chain.NodeIds.size(); ++k)
			{
				Skel.Nodes[static_cast<size_t>(Chain.NodeIds[k])].bPrunedForLOD1 = true;
			}
		}

		return Skel;
	}
} // namespace PFT
