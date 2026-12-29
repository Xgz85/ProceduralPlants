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
			bool operator==(const FCellCoord& O) const { return X == O.X && Y == O.Y && Z == O.Z; }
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
			FCellCoord ToCoord(const Vec3& P) const
			{
				return {
					static_cast<int32_t>(std::floor(P.X * InvCellSize)),
					static_cast<int32_t>(std::floor(P.Y * InvCellSize)),
					static_cast<int32_t>(std::floor(P.Z * InvCellSize))
				};
			}

			float CellSize;
			float InvCellSize;
			std::unordered_map<FCellCoord, std::vector<int32_t>, FCellCoordHash> Cells;
		};

		float EvaluateCrownRadiusAtHeight(const FTreeCoreParams& Params, float H01)
		{
			const float CurveMul = Clamp(Params.Crown.WidthProfileCurve.Sample(H01), 0.15f, 1.5f);
			float ShapeProfile = 1.0f;
			switch (Params.Crown.Shape)
			{
			case ECrownEnvelopeShape::Spherical:
			{
				const float Dy = (H01 - 0.5f) * 2.0f;
				ShapeProfile = std::sqrt(std::max(0.05f, 1.0f - Dy * Dy));
				break;
			}
			case ECrownEnvelopeShape::Umbrella:
			{
				const float Lift = SmoothStep(0.0f, 0.32f, H01);
				const float TopCap = std::sqrt(std::max(0.05f, 1.0f - std::pow(Clamp((H01 - 0.60f) / 0.40f, 0.0f, 1.0f), 2.0f)));
				ShapeProfile = Lerp(0.42f, 1.10f, Lift) * TopCap;
				break;
			}
			case ECrownEnvelopeShape::Conical:
			{
				ShapeProfile = std::pow(std::max(0.04f, 1.0f - H01), 0.88f);
				break;
			}
			case ECrownEnvelopeShape::CliffLeaning:
			{
				const float TierWave = 0.72f + 0.28f * std::sin(H01 * Pi * 5.0f);
				const float Taper = std::sqrt(std::max(0.08f, 1.0f - std::pow(H01 * 0.90f, 1.8f)));
				ShapeProfile = Taper * TierWave;
				break;
			}
			case ECrownEnvelopeShape::SpreadingBanyan:
			{
				const float Base = SmoothStep(0.0f, 0.20f, H01);
				const float Dome = std::sqrt(std::max(0.08f, 1.0f - std::pow(Clamp((H01 - 0.52f) / 0.48f, 0.0f, 1.0f), 2.2f)));
				ShapeProfile = Lerp(0.60f, 1.18f, Base) * Dome;
				break;
			}
			}
			return ShapeProfile * Lerp(0.75f, 1.15f, Saturate(CurveMul));
		}

		struct FAttractor
		{
			Vec3 Position;
			bool bAlive = true;
		};

		/**
		 * Multi-Lobe Sub-Crown Cloud Attractor Generator:
		 * Real broadleaf/ornamental trees do NOT form one uniform solid ball — they grow distinct
		 * clustered foliage lobes with airy negative-space sky gaps between major scaffold boughs!
		 */
		std::vector<FAttractor> BuildMultiLobeAttractorCloud(
			const FTreeCoreParams& Params,
			const Vec3& CrownBasePos,
			Rng& Random,
			const ITreeObstacleQuery* ObstacleQuery)
		{
			const int32_t TargetCount = Params.bFastPreview
				? std::max(140, Params.Crown.AttractorCount / 3)
				: std::max(140, Params.Crown.AttractorCount);

			const float CrownHeight = std::max(100.0f, Params.Crown.CrownHeightCm);
			const float CrownRadius = std::max(60.0f, Params.Crown.CrownRadiusCm);
			const int32_t NumLobes = std::max(3, std::min(12, Params.Crown.SubCrownLobeCount));

			struct FLobe
			{
				Vec3 Center;
				float RadiusXY = 150.0f;
				float RadiusZ = 120.0f;
			};

			std::vector<FLobe> Lobes;
			Lobes.reserve(static_cast<size_t>(NumLobes));

			// Top apical dome lobe + ring of asymmetric outer scaffold sub-crowns
			const float StartAz = Random.NextRange(0.0f, TwoPi);
			for (int32_t l = 0; l < NumLobes; ++l)
			{
				FLobe L;
				if (l == 0)
				{
					// Upper central crown cloud
					L.Center = CrownBasePos + Vec3(
						Params.Crown.CrownAsymmetryOffsetCm.X * 0.7f + Random.NextRange(-CrownRadius * 0.12f, CrownRadius * 0.12f),
						Params.Crown.CrownAsymmetryOffsetCm.Y * 0.7f + Random.NextRange(-CrownRadius * 0.12f, CrownRadius * 0.12f),
						CrownHeight * Random.NextRange(0.74f, 0.86f));
					L.RadiusXY = CrownRadius * Random.NextRange(0.46f, 0.58f);
					L.RadiusZ = CrownHeight * Random.NextRange(0.24f, 0.34f);
				}
				else
				{
					const float Frac = static_cast<float>(l - 1) / static_cast<float>(std::max(1, NumLobes - 1));
					const float Az = StartAz + static_cast<float>(l) * GoldenAngleRad + Random.NextRange(-0.28f, 0.28f);
					const float H01 = Lerp(0.26f, 0.76f, Frac) + Random.NextRange(-0.08f, 0.08f);
					const float EnvR = CrownRadius * EvaluateCrownRadiusAtHeight(Params, Clamp(H01, 0.05f, 0.95f));
					const float Dist = EnvR * Random.NextRange(0.48f, 0.72f);

					L.Center = CrownBasePos + Vec3(
						std::cos(Az) * Dist + Params.Crown.CrownAsymmetryOffsetCm.X * H01,
						std::sin(Az) * Dist + Params.Crown.CrownAsymmetryOffsetCm.Y * H01,
						Clamp(H01, 0.12f, 0.90f) * CrownHeight);

					// Flatten lobes horizontally for Umbrella / Banyan / Sakura silhouettes!
					const float FlatFactor = (Params.Crown.Shape == ECrownEnvelopeShape::SpreadingBanyan
						|| Params.Architecture == ETreeArchitectureModel::ArchingOrnamental) ? 0.56f : 0.76f;
					L.RadiusXY = CrownRadius * Random.NextRange(0.32f, 0.48f);
					L.RadiusZ = L.RadiusXY * FlatFactor;
				}
				Lobes.push_back(L);
			}

			std::vector<FAttractor> Attractors;
			Attractors.reserve(static_cast<size_t>(TargetCount));

			int32_t Attempts = 0;
			const int32_t MaxAttempts = TargetCount * 6;
			while (static_cast<int32_t>(Attractors.size()) < TargetCount && Attempts < MaxAttempts)
			{
				++Attempts;
				const FLobe& Lobe = Lobes[static_cast<size_t>(Random.NextU32() % static_cast<uint32_t>(Lobes.size()))];
				// Shell-biased point inside sub-crown lobe -> lush outer cloud, open airy interior!
				const Vec3 UnitDir = Random.NextUnitSphere();
				const float Radial = Lerp(std::pow(Random.NextFloat(), 0.36f), 1.0f, 0.30f);

				Vec3 Pos(
					Lobe.Center.X + UnitDir.X * Lobe.RadiusXY * Radial,
					Lobe.Center.Y + UnitDir.Y * Lobe.RadiusXY * Radial,
					Lobe.Center.Z + UnitDir.Z * Lobe.RadiusZ * Radial);

				if (Pos.Z < CrownBasePos.Z * 0.85f)
				{
					continue;
				}

				// Organic silhouette FBM ruffle
				const float N = Fbm3D(Pos * (1.0f / std::max(110.0f, CrownRadius * 0.45f)), 2, 7919u);
				Pos.X += N * CrownRadius * 0.08f;
				Pos.Y -= N * CrownRadius * 0.08f;

				if (ObstacleQuery)
				{
					Vec3 PushDir;
					float PushStrength = 0.0f;
					if (ObstacleQuery->QueryObstacleRepulsion(Pos, Params.Crown.StepLengthCm * 1.5f, PushDir, PushStrength))
					{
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

		/** Smooth interior nodes of branch chains using gentle Laplacian/Catmull-Rom relaxation while pinning junctions */
		void SmoothSkeletonChains(FTreeSkeleton& Skel)
		{
			// Build quick lookup of branch-junction nodes (nodes with != 1 child or root) so forks never detach
			std::vector<uint8_t> IsPinned(Skel.Nodes.size(), 0);
			for (const FTreeNode& N : Skel.Nodes)
			{
				const bool bIsSecondaryGroundFoot = (N.BranchLevel == 0 && N.ParentId == 0 && N.Position.Z < 25.0f);
				if (N.ParentId < 0 || N.Children.size() != 1 || N.Role != ETreeChainRole::TrunkOrBranch || bIsSecondaryGroundFoot)
				{
					IsPinned[static_cast<size_t>(N.Id)] = 1;
				}
			}

			std::vector<Vec3> NextPos(Skel.Nodes.size());
			for (int32_t Pass = 0; Pass < 2; ++Pass)
			{
				for (size_t i = 0; i < Skel.Nodes.size(); ++i)
				{
					NextPos[i] = Skel.Nodes[i].Position;
				}

				for (size_t i = 0; i < Skel.Nodes.size(); ++i)
				{
					if (IsPinned[i])
					{
						continue;
					}
					const FTreeNode& N = Skel.Nodes[i];
					const Vec3 PPrev = Skel.Nodes[static_cast<size_t>(N.ParentId)].Position;
					const Vec3 PNext = Skel.Nodes[static_cast<size_t>(N.Children[0])].Position;
					const Vec3 Avg = (PPrev + PNext) * 0.5f;
					NextPos[i] = Vec3::Lerp(N.Position, Avg, 0.36f);
				}

				for (size_t i = 0; i < Skel.Nodes.size(); ++i)
				{
					Skel.Nodes[i].Position = NextPos[i];
				}
			}

			// Recompute tangent directions smoothly after relaxation
			for (FTreeNode& N : Skel.Nodes)
			{
				if (N.ParentId >= 0)
				{
					const Vec3 Prev = Skel.Nodes[static_cast<size_t>(N.ParentId)].Position;
					N.Direction = (N.Position - Prev).Normalized(N.Direction);
				}
			}
		}

		/** Grow 4-8 sinuous 3D sprawling surface roots (Level -1) gripping outward and into the sloped soil */
		void Append3DSurfaceRoots(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			int32_t& NextBranchId)
		{
			if (!Params.Root.bEnableRootFlare || Params.Root.SurfaceRootCount <= 0 || Skel.Nodes.empty())
			{
				return;
			}

			const int32_t MaxRootsAllowed = (Params.Architecture == ETreeArchitectureModel::ColossalDragonPine) ? 18 : 10;
			const int32_t RootCount = Params.bFastPreview
				? std::max(3, Params.Root.SurfaceRootCount / 2)
				: std::max(3, std::min(MaxRootsAllowed, Params.Root.SurfaceRootCount));

			const float BaseR = Skel.Nodes[0].RadiusCm;
			const float TotalReach = std::max(BaseR * 2.3f, BaseR * Params.Root.SurfaceRootReachMultiplier);
			const float SlopeAzRad = DegToRad(Params.Root.TerrainSlopeAzimuthDeg);
			const float SlopeTan = std::tan(DegToRad(Clamp(Params.Root.TerrainSlopeDegrees, 0.0f, 55.0f)));
			// Align every 3D surface root dead-center on a trunk buttress crest (never stabbing out of flat trunk walls!)
			const int32_t ButtressCount = std::max(3, Params.Root.ButtressCount);
			const float BaseAz = Skel.ButtressBaseAzRad;

			auto AddRootNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, float Radius, int32_t BId, float Phase) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(1.0f, 0.0f, 0.0f));
				N.RadiusCm = Radius;
				N.BranchLevel = 1;
				N.BranchId = BId;
				N.Role = ETreeChainRole::SurfaceRoot;
				N.LightExposure = 0.25f;
				N.WindPhase01 = Phase;
				N.bIsTerminalTip = true;
				if (ParentId >= 0)
				{
					Skel.Nodes[static_cast<size_t>(ParentId)].bIsTerminalTip = false;
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			for (int32_t r = 0; r < RootCount; ++r)
			{
				const float ButtressIdx = (RootCount <= ButtressCount)
					? static_cast<float>((r * ButtressCount) / RootCount)
					: static_cast<float>(r % ButtressCount);
				const float Az = (RootCount <= ButtressCount)
					? (BaseAz + (ButtressIdx / static_cast<float>(ButtressCount)) * TwoPi + Random.NextRange(-0.04f, 0.04f))
					: (BaseAz + (static_cast<float>(r) / static_cast<float>(RootCount)) * TwoPi + Random.NextRange(-0.08f, 0.08f));
				// For ColossalDragonPine, keep a dramatic open southern arch (-pi/2 ± 24°) for a root cavern entrance!
				const bool bIsColossalPine = (Params.Architecture == ETreeArchitectureModel::ColossalDragonPine);
				const float SouthDelta = std::atan2(std::sin(Az + HalfPi), std::cos(Az + HalfPi));
				if (bIsColossalPine && std::fabs(SouthDelta) < DegToRad(24.0f))
				{
					continue;
				}
				const bool bFlanksCavernArch = bIsColossalPine && std::fabs(SouthDelta) < DegToRad(48.0f);
				const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
				const Vec3 PerpDir(-std::sin(Az), std::cos(Az), 0.0f);

				const float Reach = TotalReach * Random.NextRange(0.84f, 1.28f);
				const float FlareH = std::max(BaseR * 0.85f, Params.Trunk.TreeHeightCm * Params.Root.FlareHeightRatio);
				// Start lower & deep inside trunk center so surface root flows tangentially DOWN from buttress ridge (zero flat shelf!)
				const float StartZ = bFlanksCavernArch
					? BaseR * Random.NextRange(1.18f, 1.52f)
					: std::min(FlareH * 0.58f, BaseR * Random.NextRange(0.54f, 0.86f));
				const float StartRadius = BaseR * Random.NextRange(0.32f, 0.46f);
				const int32_t BId = NextBranchId++;
				const float Phase = Random.NextFloat();
				const int32_t Segs = Params.bFastPreview ? 6 : (bIsColossalPine ? 14 : 12);

				// Start buried deep inside the matching trunk buttress core sloping steeply downward
				Vec3 PrevPos = OutDir * (BaseR * 0.14f) + Vec3(0.0f, 0.0f, StartZ);
				int32_t PrevNode = AddRootNode(-1, PrevPos, (OutDir * 0.68f + Vec3(0.0f, 0.0f, -0.74f)).Normalized(), StartRadius * 1.05f, BId, Phase);

				const float WiggleFreq = Random.NextRange(1.4f, 2.7f);
				const float WiggleSign = (Random.NextFloat() > 0.5f) ? 1.0f : -1.0f;

				for (int32_t s = 1; s <= Segs; ++s)
				{
					const float T = static_cast<float>(s) / static_cast<float>(Segs);
					const float RadialDist = BaseR * 0.28f + Reach * T;
					// Gentle sinuous snake curve — zero rigid straight ramp wedges!
					const float Sinuous = std::sin(T * Pi * WiggleFreq) * WiggleSign * BaseR * 0.58f * SmoothStep(0.10f, 0.85f, T);

					// Sweeping concave buttress flow out of trunk flare, low soil-hugging knuckle, then smooth plunge below Z=0
					const float GroundAtXY = -std::cos(Az - SlopeAzRad) * RadialDist * SlopeTan;
					float Z = GroundAtXY;
					if (T < 0.36f)
					{
						const float U = SmoothStep(0.0f, 0.36f, T);
						Z += Lerp(StartZ, BaseR * 0.20f, std::pow(U, 0.62f));
					}
					else if (T < 0.76f)
					{
						// Gripping gnarled exposed root knuckle gently hugging soil
						const float Knuckle = std::sin((T - 0.36f) / 0.40f * Pi * 1.8f) * BaseR * 0.08f;
						Z += Lerp(BaseR * 0.20f, -BaseR * 0.14f, SmoothStep(0.36f, 0.76f, T)) + Knuckle;
					}
					else
					{
						Z += Lerp(-BaseR * 0.14f, -std::max(40.0f, Params.Root.TerrainRootExtensionCm * 0.90f), SmoothStep(0.76f, 1.0f, T));
					}

					const Vec3 Pos = OutDir * RadialDist + PerpDir * Sinuous + Vec3(0.0f, 0.0f, Z);
					const Vec3 Dir = (Pos - PrevPos).Normalized(OutDir);
					const float CurR = std::max(1.4f, StartRadius * std::pow(1.0f - T * 0.88f, 1.28f));
					PrevNode = AddRootNode(PrevNode, Pos, Dir, CurR, BId, Phase);
					PrevPos = Pos;

					// Fork one sinuous lateral rootlet halfway out on medium & large trees
					if (!Params.bFastPreview && s == Segs / 2 && BaseR > 24.0f && Random.NextFloat() < 0.72f)
					{
						const int32_t SubBId = NextBranchId++;
						const float SubSign = (Random.NextFloat() > 0.5f) ? 1.0f : -1.0f;
						const Vec3 SubDirBase = (OutDir * 0.68f + PerpDir * (0.72f * SubSign)).Normalized();
						const Vec3 SubPerp(-SubDirBase.Y, SubDirBase.X, 0.0f);
						int32_t SubParent = PrevNode;
						Vec3 SubPos = Pos;
						for (int32_t k = 1; k <= 5; ++k)
						{
							const float KT = static_cast<float>(k) / 5.0f;
							const float SubCurve = std::sin(KT * Pi * 1.4f) * SubSign * BaseR * 0.18f;
							const Vec3 NextSub = SubPos + SubDirBase * (Reach * 0.095f) + SubPerp * SubCurve
								+ Vec3(0.0f, 0.0f, -Lerp(BaseR * 0.04f, BaseR * 0.36f, SmoothStep(0.2f, 1.0f, KT)));
							SubParent = AddRootNode(SubParent, NextSub, (NextSub - SubPos).Normalized(), std::max(1.1f, CurR * Lerp(0.60f, 0.16f, KT)), SubBId, Phase);
							SubPos = NextSub;
						}
					}
				}
			}
		}

		/** Grow vertical hanging Aerial Prop Roots for Ancient Banyan trees */
		void AppendBanyanAerialRoots(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			int32_t& NextBranchId)
		{
			if (Params.Architecture != ETreeArchitectureModel::AncientBanyanAerial || Params.Foliage.AerialRootCount <= 0)
			{
				return;
			}

			// Gather mature Level 1 & inner Level 2 limb nodes that extend radially away from trunk
			std::vector<int32_t> HostNodes;
			const float MinRadial = Params.Trunk.BaseRadiusCm * 1.8f;
			for (const FTreeNode& N : Skel.Nodes)
			{
				if (N.Role != ETreeChainRole::TrunkOrBranch) continue;
				if (N.BranchLevel < 1 || N.BranchLevel > 2) continue;
				const float HorizR = std::sqrt(N.Position.X * N.Position.X + N.Position.Y * N.Position.Y);
				if (HorizR > MinRadial && N.Position.Z > 180.0f && N.Position.Z < Params.Trunk.TreeHeightCm * 0.72f)
				{
					HostNodes.push_back(N.Id);
				}
			}
			if (HostNodes.empty())
			{
				return;
			}

			const int32_t TargetRoots = Params.bFastPreview
				? std::max(6, Params.Foliage.AerialRootCount / 2)
				: std::min<int32_t>(Params.Foliage.AerialRootCount, static_cast<int32_t>(HostNodes.size()));

			for (int32_t i = 0; i < TargetRoots; ++i)
			{
				const int32_t HostId = HostNodes[static_cast<size_t>(Random.NextU32() % static_cast<uint32_t>(HostNodes.size()))];
				const Vec3 TopPos = Skel.Nodes[static_cast<size_t>(HostId)].Position;
				const bool bReachesGround = (Random.NextFloat() < 0.68f);
				const float EndZ = bReachesGround ? -48.0f : TopPos.Z * Random.NextRange(0.22f, 0.55f);
				const float Length = std::max(80.0f, TopPos.Z - EndZ);
				const float BaseRootR = bReachesGround ? Random.NextRange(3.2f, 7.2f) : Random.NextRange(1.0f, 2.2f);

				const int32_t BId = NextBranchId++;
				const float Phase = Random.NextFloat();
				const int32_t Steps = Params.bFastPreview ? 6 : 10;

				int32_t Prev = HostId;
				Vec3 CurPos = TopPos;
				const float SwayAng = Random.NextRange(0.0f, TwoPi);
				const Vec2 SwayDir(std::cos(SwayAng), std::sin(SwayAng));
				const Vec2 PerpSway(-SwayDir.Y, SwayDir.X);
				const float WaveFreq1 = Random.NextRange(1.4f, 2.6f);
				const float WaveAmp1 = Random.NextRange(14.0f, 34.0f);
				const float WaveAmp2 = Random.NextRange(8.0f, 20.0f);
				const float LeanOut = Random.NextRange(16.0f, 44.0f);

				int32_t BraidHost = -1;
				for (int32_t s = 1; s <= Steps; ++s)
				{
					const float T = static_cast<float>(s) / static_cast<float>(Steps);
					const float Bow = std::sin(T * Pi) * WaveAmp1;
					const float Sinuous1 = std::sin(T * Pi * WaveFreq1) * WaveAmp2;
					const float Sinuous2 = std::cos(T * Pi * (WaveFreq1 * 1.45f)) * (WaveAmp2 * 0.55f);
					const Vec3 NextPos(
						TopPos.X + SwayDir.X * (Bow + T * LeanOut + Sinuous1) + PerpSway.X * Sinuous2,
						TopPos.Y + SwayDir.Y * (Bow + T * LeanOut + Sinuous1) + PerpSway.Y * Sinuous2,
						TopPos.Z - Length * T);

					FTreeNode N;
					N.Id = static_cast<int32_t>(Skel.Nodes.size());
					N.ParentId = Prev;
					N.Position = NextPos;
					N.Direction = (NextPos - CurPos).Normalized(Vec3(0.0f, 0.0f, -1.0f));
					// Ground-reaching prop roots thicken organically into a flared soil-anchor foot instead of straight poles!
					const float AnchorFlare = bReachesGround ? (1.0f + 0.95f * std::pow(SmoothStep(0.76f, 1.0f, T), 1.4f)) : 1.0f;
					const float TopCollar = 1.0f + 0.35f * (1.0f - SmoothStep(0.0f, 0.16f, T));
					N.RadiusCm = BaseRootR * Lerp(1.05f, bReachesGround ? 0.95f : 0.48f, T) * TopCollar * AnchorFlare;
					N.BranchLevel = 2;
					N.BranchId = BId;
					N.Role = ETreeChainRole::AerialPropRoot;
					N.LightExposure = 0.45f;
					N.WindPhase01 = Phase;
					N.bIsTerminalTip = (s == Steps);
					Skel.Nodes[static_cast<size_t>(Prev)].Children.push_back(N.Id);
					Skel.Nodes.push_back(N);
					if (s == 3) BraidHost = N.Id;
					Prev = N.Id;
					CurPos = NextPos;
				}

				// Occasional braiding companion rootlet spiraling subtly alongside grounded prop root
				if (!Params.bFastPreview && bReachesGround && BraidHost >= 0 && Random.NextFloat() < 0.38f)
				{
					const int32_t BraidBId = NextBranchId++;
					int32_t BPrev = BraidHost;
					Vec3 BStartPos = Skel.Nodes[static_cast<size_t>(BraidHost)].Position;
					Vec3 BCur = BStartPos;
					const float BraidSign = (Random.NextFloat() < 0.5f) ? 1.0f : -1.0f;
					const float BraidLen = std::max(60.0f, BStartPos.Z + 42.0f);
					for (int32_t k = 1; k <= 6; ++k)
					{
						const float KT = static_cast<float>(k) / 6.0f;
						const float Orbit = KT * Pi * 1.8f * BraidSign;
						const float Sep = Lerp(4.0f, 22.0f, SmoothStep(0.1f, 1.0f, KT));
						const Vec3 BNext(
							BStartPos.X + (SwayDir.X * std::cos(Orbit) + PerpSway.X * std::sin(Orbit)) * Sep,
							BStartPos.Y + (SwayDir.Y * std::cos(Orbit) + PerpSway.Y * std::sin(Orbit)) * Sep,
							BStartPos.Z - BraidLen * KT);
						FTreeNode BN;
						BN.Id = static_cast<int32_t>(Skel.Nodes.size());
						BN.ParentId = BPrev;
						BN.Position = BNext;
						BN.Direction = (BNext - BCur).Normalized(Vec3(0.0f, 0.0f, -1.0f));
						BN.RadiusCm = BaseRootR * 0.42f * (1.0f + 0.65f * SmoothStep(0.75f, 1.0f, KT));
						BN.BranchLevel = 2;
						BN.BranchId = BraidBId;
						BN.Role = ETreeChainRole::AerialPropRoot;
						BN.LightExposure = 0.42f;
						BN.WindPhase01 = Phase;
						BN.bIsTerminalTip = (k == 6);
						Skel.Nodes[static_cast<size_t>(BPrev)].Children.push_back(BN.Id);
						Skel.Nodes.push_back(BN);
						BPrev = BN.Id;
						BCur = BNext;
					}
				}
			}
		}

		/** Grow long vertical cascading Weeping Willow curtains hanging down from arching outer boughs */
		void AppendWeepingWillowCurtains(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			int32_t& NextBranchId)
		{
			if (Params.Architecture != ETreeArchitectureModel::PendulousWeeping)
			{
				return;
			}

			std::vector<int32_t> AnchorNodes;
			for (const FTreeNode& N : Skel.Nodes)
			{
				if (N.Role != ETreeChainRole::TrunkOrBranch) continue;
				if (N.BranchLevel >= 2 && N.Position.Z > 220.0f && N.LightExposure > 0.25f)
				{
					AnchorNodes.push_back(N.Id);
				}
			}

			const int32_t Stride = Params.bFastPreview ? 3 : 1;
			const float DensityMul = Clamp(Skel.LeafDensityMultiplier, 0.25f, 2.0f);
			for (size_t idx = 0; idx < AnchorNodes.size(); idx += static_cast<size_t>(Stride))
			{
				const int32_t HostId = AnchorNodes[idx];
				const FTreeNode Host = Skel.Nodes[static_cast<size_t>(HostId)];
				const float ExactCurtains = (Host.bIsTerminalTip ? 3.2f : 1.35f) * DensityMul;
				int32_t CurtainsHere = static_cast<int32_t>(std::floor(ExactCurtains));
				if (Random.NextFloat() < (ExactCurtains - static_cast<float>(CurtainsHere)))
				{
					++CurtainsHere;
				}
				CurtainsHere = std::max(0, std::min(5, CurtainsHere));

				for (int32_t c = 0; c < CurtainsHere; ++c)
				{
					const float MaxHang = std::max(100.0f, std::min(Params.Foliage.WeepingCurtainLengthCm * Random.NextRange(0.55f, 1.15f), Host.Position.Z - 45.0f));
					if (MaxHang < 90.0f) continue;

					const int32_t BId = NextBranchId++;
					const float Phase = Random.NextFloat();
					const int32_t Steps = Params.bFastPreview ? 4 : 6;
					const float StepZ = MaxHang / static_cast<float>(Steps);
					const Vec3 OutBias = Vec3(Host.Position.X, Host.Position.Y, 0.0f).Normalized(Vec3(1.0f, 0.0f, 0.0f));
					const Vec3 SideJit(Random.NextRange(-18.0f, 18.0f), Random.NextRange(-18.0f, 18.0f), 0.0f);

					int32_t Prev = HostId;
					Vec3 CurPos = Host.Position;
					for (int32_t s = 1; s <= Steps; ++s)
					{
						const float T = static_cast<float>(s) / static_cast<float>(Steps);
						// Arch slightly outward at top then cascade straight down
						const Vec3 ArchOut = OutBias * ((1.0f - T) * 26.0f) + SideJit * T;
						const Vec3 NextPos = Host.Position + ArchOut + Vec3(0.0f, 0.0f, -StepZ * static_cast<float>(s));

						FTreeNode N;
						N.Id = static_cast<int32_t>(Skel.Nodes.size());
						N.ParentId = Prev;
						N.Position = NextPos;
						N.Direction = (NextPos - CurPos).Normalized(Vec3(0.0f, 0.0f, -1.0f));
						N.RadiusCm = Lerp(1.1f, 0.25f, T);
						N.BranchLevel = 3;
						N.BranchId = BId;
						N.Role = ETreeChainRole::WeepingCurtain;
						N.LightExposure = Saturate(Host.LightExposure * Lerp(1.0f, 0.72f, T));
						N.WindPhase01 = Phase;
						N.BranchNormalizedT = T;
						N.bIsTerminalTip = (s == Steps);
						Skel.Nodes[static_cast<size_t>(Prev)].Children.push_back(N.Id);
						Skel.Nodes.push_back(N);
						Prev = N.Id;
						CurPos = NextPos;
					}
				}
			}
		}

		/** Specialized Monopodial Excurrent Whorl Conifer Generator (Alpine Spruce / Fir / Cedar) */
		void BuildExcurrentWhorlConiferSkeleton(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			const ITreeObstacleQuery* ObstacleQuery,
			int32_t& NextBranchId)
		{
			const float TreeH = std::max(300.0f, Params.Trunk.TreeHeightCm);
			const float StepLen = std::max(18.0f, Params.Crown.StepLengthCm);
			const int32_t TrunkSteps = std::max(10, static_cast<int32_t>(std::ceil(TreeH / StepLen)));
			const float TrunkPhase = Random.NextFloat();

			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Lvl, int32_t BId, float Phase) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				N.BranchLevel = Lvl;
				N.BranchId = BId;
				N.Role = ETreeChainRole::TrunkOrBranch;
				N.WindPhase01 = Phase;
				if (ParentId >= 0)
				{
					const float Seg = (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
					N.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm + Seg;
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			// 1. Continuous straight central leader trunk all the way to the spire apex!
			int32_t Prev = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, TrunkPhase);
			std::vector<int32_t> TrunkNodeIds;
			TrunkNodeIds.push_back(Prev);

			Vec3 CurDir(0.0f, 0.0f, 1.0f);
			for (int32_t i = 1; i <= TrunkSteps; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
				const Vec3 PrevPos = Skel.Nodes[static_cast<size_t>(Prev)].Position;
				const Vec3 Sway(
					Fbm3D(Vec3(T * 3.0f, 1.7f, 0.0f), 2, 101u) * Params.Trunk.TrunkGnarliness * 0.25f,
					Fbm3D(Vec3(0.0f, T * 3.0f, 5.3f), 2, 202u) * Params.Trunk.TrunkGnarliness * 0.25f,
					0.0f);
				CurDir = (Vec3(0.0f, 0.0f, 1.0f) + Sway + Params.EnvironmentalBias * 0.15f).Normalized();
				Prev = AddNode(Prev, PrevPos + CurDir * (TreeH / static_cast<float>(TrunkSteps)), CurDir, 0, 0, TrunkPhase);
				TrunkNodeIds.push_back(Prev);
			}

			// 2. Grow 12-18 tiered radial whorls from CrownBaseRatio up to 0.96 height
			const int32_t NumTiers = Params.bFastPreview
				? std::max(7, Params.Crown.WhorlTierCount / 2)
				: std::max(8, Params.Crown.WhorlTierCount);
			const float CrownStart = Clamp(Params.Trunk.CrownBaseRatio, 0.08f, 0.45f);
			const float BaseAz = Random.NextRange(0.0f, TwoPi);

			for (int32_t tier = 0; tier < NumTiers; ++tier)
			{
				const float TierFrac = static_cast<float>(tier) / static_cast<float>(std::max(1, NumTiers - 1));
				const float HeightFrac = Lerp(CrownStart, 0.96f, TierFrac);
				const int32_t TrunkIdx = std::min<int32_t>(
					static_cast<int32_t>(TrunkNodeIds.size()) - 1,
					std::max(1, static_cast<int32_t>(std::round(HeightFrac * static_cast<float>(TrunkNodeIds.size() - 1)))));
				const int32_t AnchorId = TrunkNodeIds[static_cast<size_t>(TrunkIdx)];
				const Vec3 AnchorPos = Skel.Nodes[static_cast<size_t>(AnchorId)].Position;

				// Conical spire profile: widest at lower whorls, crisp pointed spire at apex!
				const float SpireScale = std::pow(std::max(0.06f, 1.0f - TierFrac * 0.94f), 0.92f) * Random.NextRange(0.88f, 1.12f);
				const float LimbLen = std::max(45.0f, Params.Crown.CrownRadiusCm * SpireScale);
				const int32_t LimbsInWhorl = (TierFrac > 0.80f) ? 4 : Random.NextIntRange(5, 6);
				const float TierAzOffset = BaseAz + static_cast<float>(tier) * GoldenAngleRad;

				for (int32_t b = 0; b < LimbsInWhorl; ++b)
				{
					const float Az = TierAzOffset + (static_cast<float>(b) / static_cast<float>(LimbsInWhorl)) * TwoPi + Random.NextRange(-0.20f, 0.20f);
					const Vec3 RadDir(std::cos(Az), std::sin(Az), 0.0f);
					const Vec3 SideDir(-std::sin(Az), std::cos(Az), 0.0f);

					const int32_t LimbBId = NextBranchId++;
					const float LimbPhase = Random.NextFloat();
					const int32_t LimbSegs = std::max(3, static_cast<int32_t>(std::ceil(LimbLen / (StepLen * 1.15f))));
					const float SegDist = LimbLen / static_cast<float>(LimbSegs);

					// Lower spruce limbs droop strongly then curl up at tips; upper whorls angle skyward!
					const float BasePitch = Lerp(-0.34f, 0.38f, TierFrac);
					int32_t CurP = AnchorId;
					Vec3 CurPos = AnchorPos;

					for (int32_t s = 1; s <= LimbSegs; ++s)
					{
						const float ST = static_cast<float>(s) / static_cast<float>(LimbSegs);
						// Classic spruce J-curve: droop in middle, graceful upward sweep at tip!
						const float JCurveZ = BasePitch * (1.0f - ST * 0.5f)
							- Params.Levels[1].GravitropismDroop * 0.55f * std::sin(ST * Pi) * (1.0f - TierFrac * 0.7f)
							+ Params.Levels[1].TipUpwardBias * 0.65f * SmoothStep(0.55f, 1.0f, ST);
						Vec3 StepDir = (RadDir + Vec3(0.0f, 0.0f, JCurveZ) + SideDir * Random.NextRange(-0.08f, 0.08f)).Normalized();

						if (ObstacleQuery)
						{
							Vec3 PushD; float PushS = 0.0f;
							if (ObstacleQuery->QueryObstacleRepulsion(CurPos + StepDir * SegDist, SegDist * 1.4f, PushD, PushS))
							{
								StepDir = (StepDir + PushD * (1.4f * PushS)).Normalized();
							}
						}

						const Vec3 NextPos = CurPos + StepDir * SegDist;
						CurP = AddNode(CurP, NextPos, StepDir, 1, LimbBId, LimbPhase);
						CurPos = NextPos;

						// Lateral horizontal feathery Level 2 plumes + delicate forked Level 3 terminal branchlets (density varies by species!)
						if (s >= 1 && s < LimbSegs && LimbLen > 85.0f)
						{
							const float L2Den = Clamp(Params.Levels[2].BranchDensity, 0.2f, 2.0f);
							const float L3Den = Clamp(Params.Levels[3].BranchDensity, 0.0f, 2.0f);
							const float SubLen = LimbLen * (1.0f - ST * 0.65f) * 0.38f;
							for (int32_t SideSign : {-1, 1})
							{
								if (Params.bFastPreview && SideSign < 0 && (s % 2 == 0)) continue;
								if (Random.NextFloat() > std::min(1.0f, 0.45f + 0.55f * L2Den)) continue;
								const int32_t SubBId = NextBranchId++;
								const Vec3 SubDir = (StepDir * 0.74f + SideDir * (0.64f * static_cast<float>(SideSign)) + Vec3(0.0f, 0.0f, -0.06f)).Normalized();
								const Vec3 S1Pos = CurPos + SubDir * (SubLen * 0.55f);
								const int32_t N1 = AddNode(CurP, S1Pos, SubDir, 2, SubBId, LimbPhase);
								const Vec3 SubTipDir = (SubDir + Vec3(0.0f, 0.0f, 0.14f)).Normalized();
								const Vec3 S2Pos = S1Pos + SubTipDir * (SubLen * 0.45f);
								const int32_t N2 = AddNode(N1, S2Pos, SubTipDir, 2, SubBId, LimbPhase);

								if (!Params.bFastPreview && L3Den > 0.10f)
								{
									const Vec3 SubSide = Vec3::Cross(Vec3(0.0f, 0.0f, 1.0f), SubTipDir).Normalized(SideDir);
									const float TwigLen = std::max(14.0f, SubLen * 0.52f);
									for (int32_t TwigSide : {-1, 1})
									{
										if (Random.NextFloat() > std::min(1.0f, L3Den * 0.72f)) continue;
										const Vec3 TwigDir = (SubTipDir * 0.70f + SubSide * (0.66f * static_cast<float>(TwigSide)) + Vec3(0.0f, 0.0f, 0.12f)).Normalized();
										AddNode(N1, S1Pos + TwigDir * TwigLen, TwigDir, 3, NextBranchId++, LimbPhase);
									}
									if (Random.NextFloat() < std::min(1.0f, L3Den * 0.55f))
									{
										const Vec3 TipTwigDir = (SubTipDir + Vec3(0.0f, 0.0f, 0.22f)).Normalized();
										AddNode(N2, S2Pos + TipTwigDir * (TwigLen * 0.85f), TipTwigDir, 3, NextBranchId++, LimbPhase);
									}
								}
							}
						}
					}
				}
			}
		}

		/** Specialized Huangshan Cliff Pine Generator (S-curved trunk + dramatic asymmetric limbs + flat cloud pads) */
		void BuildTieredCloudPineSkeleton(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			const ITreeObstacleQuery* ObstacleQuery,
			int32_t& NextBranchId)
		{
			const float TreeH = std::max(300.0f, Params.Trunk.TreeHeightCm);
			const float StepLen = std::max(20.0f, Params.Crown.StepLengthCm);
			const int32_t TrunkSteps = std::max(10, static_cast<int32_t>(std::ceil(TreeH * 0.88f / StepLen)));
			const float TrunkPhase = Random.NextFloat();

			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Lvl, int32_t BId, float Phase) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				N.BranchLevel = Lvl;
				N.BranchId = BId;
				N.Role = ETreeChainRole::TrunkOrBranch;
				N.WindPhase01 = Phase;
				if (ParentId >= 0)
				{
					const float Seg = (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
					N.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm + Seg;
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			// 1. Gnarled sculptural S-curved trunk leaning toward EnvironmentalBias / CrownAsymmetry
			const Vec2 LeanDir2 = (Params.Crown.CrownAsymmetryOffsetCm.Length() > 1.0f)
				? (Params.Crown.CrownAsymmetryOffsetCm / Params.Crown.CrownAsymmetryOffsetCm.Length())
				: Vec2(1.0f, 0.2f);
			const Vec3 Lean3(LeanDir2.X, LeanDir2.Y, 0.0f);
			const Vec3 Perp3(-LeanDir2.Y, LeanDir2.X, 0.0f);

			int32_t Prev = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, TrunkPhase);
			std::vector<int32_t> TrunkNodes;
			TrunkNodes.push_back(Prev);

			for (int32_t i = 1; i <= TrunkSteps; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
				const Vec3 PrevPos = Skel.Nodes[static_cast<size_t>(Prev)].Position;
				// Expressive sculptural S-curve!
				const float SWave = std::sin(T * Pi * 1.85f) * 0.42f;
				const float SideWave = std::cos(T * Pi * 1.4f) * 0.16f;
				Vec3 Dir = (Vec3(0.0f, 0.0f, 1.0f) + Lean3 * (0.28f + SWave) + Perp3 * SideWave).Normalized();
				if (ObstacleQuery)
				{
					Vec3 PushD; float PushS = 0.0f;
					if (ObstacleQuery->QueryObstacleRepulsion(PrevPos + Dir * StepLen, StepLen * 1.6f, PushD, PushS))
					{
						Dir = (Dir + PushD * (1.3f * PushS)).Normalized();
					}
				}
				Prev = AddNode(Prev, PrevPos + Dir * StepLen, Dir, 0, 0, TrunkPhase);
				TrunkNodes.push_back(Prev);
			}

			// 2. Sculptural gnarled reaching boughs + rich multi-layered Huangshan cloud-pad needle cushions!
			const int32_t NumBoughs = Params.bFastPreview ? 6 : 11;
			const float StartFrac = Clamp(Params.Trunk.CrownBaseRatio * 0.85f, 0.26f, 0.50f);
			const float BaseAz = std::atan2(LeanDir2.Y, LeanDir2.X);

			for (int32_t b = 0; b < NumBoughs; ++b)
			{
				const float BF = static_cast<float>(b) / static_cast<float>(std::max(1, NumBoughs - 1));
				const float HFrac = Lerp(StartFrac, 0.99f, BF);
				const int32_t AnchorIdx = std::min<int32_t>(
					static_cast<int32_t>(TrunkNodes.size()) - 1,
					std::max(2, static_cast<int32_t>(std::round(HFrac * static_cast<float>(TrunkNodes.size() - 1)))));
				const int32_t AnchorId = TrunkNodes[static_cast<size_t>(AnchorIdx)];
				const Vec3 AnchorPos = Skel.Nodes[static_cast<size_t>(AnchorId)].Position;

				// Lowest welcoming bough stretches gracefully toward cliff lean, upper boughs spiral organically
				const float Az = (b == 0)
					? (BaseAz + Random.NextRange(-0.18f, 0.18f))
					: (BaseAz + static_cast<float>(b) * GoldenAngleRad + Random.NextRange(-0.22f, 0.22f));
				const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
				const Vec3 SideDir(-std::sin(Az), std::cos(Az), 0.0f);

				const float BoughLen = Params.Crown.CrownRadiusCm * ((b == 0) ? 1.18f : Lerp(0.98f, 0.42f, BF)) * Random.NextRange(0.86f, 1.14f);
				const int32_t Segs = std::max(5, static_cast<int32_t>(std::ceil(BoughLen / (StepLen * 0.90f))));
				const float SegD = BoughLen / static_cast<float>(Segs);
				const int32_t BId = NextBranchId++;
				const float Phase = Random.NextFloat();

				int32_t CurP = AnchorId;
				Vec3 CurPos = AnchorPos;
				const float BoughPitchSign = (b % 2 == 0) ? -1.0f : 1.0f;
				for (int32_t s = 1; s <= Segs; ++s)
				{
					const float ST = static_cast<float>(s) / static_cast<float>(Segs);
					// Organic gnarled arch: dips gracefully mid-span then lifts up into broad cloud canopy!
					const float Vert = -0.32f * std::sin(ST * Pi) + 0.34f * SmoothStep(0.50f, 1.0f, ST) + 0.22f * BF;
					const float Wander = std::sin(ST * Pi * 2.4f + static_cast<float>(b)) * 0.28f * BoughPitchSign;
					Vec3 StepDir = (OutDir + SideDir * Wander + Vec3(0.0f, 0.0f, Vert)).Normalized();
					CurPos += StepDir * SegD;
					CurP = AddNode(CurP, CurPos, StepDir, 1, BId, Phase);

					// Fork organic secondary pine arms + fine radiating Level 3 needle shoots (species-scaled density!)
					if (ST >= 0.36f)
					{
						const float L2Den = Clamp(Params.Levels[2].BranchDensity, 0.2f, 2.0f);
						const float L3Den = Clamp(Params.Levels[3].BranchDensity, 0.0f, 2.0f);
						const int32_t PadTwigs = std::max(1, static_cast<int32_t>(std::round(((s == Segs) ? 5.0f : 3.0f) * Lerp(0.65f, 1.25f, Clamp(L2Den * 0.6f, 0.0f, 1.0f)))));
						for (int32_t t = 0; t < PadTwigs; ++t)
						{
							const int32_t TBId = NextBranchId++;
							const float TAz = Az + Random.NextRange(-1.25f, 1.25f);
							const Vec3 TDir = Vec3(std::cos(TAz), std::sin(TAz), Random.NextRange(0.14f, 0.46f)).Normalized();
							const float TLen = StepLen * Random.NextRange(1.05f, 1.75f);
							const Vec3 P1 = CurPos + TDir * TLen;
							const int32_t N1 = AddNode(CurP, P1, TDir, 2, TBId, Phase);
							const Vec3 FlatTip = Vec3(TDir.X + Random.NextRange(-0.2f, 0.2f), TDir.Y + Random.NextRange(-0.2f, 0.2f), 0.16f).Normalized();
							const Vec3 P2 = P1 + FlatTip * (TLen * 0.82f);
							const int32_t N2 = AddNode(N1, P2, FlatTip, 3, TBId, Phase);
							if (!Params.bFastPreview && Random.NextFloat() < std::min(1.0f, L3Den * 0.68f))
							{
								const Vec3 TSide(-FlatTip.Y, FlatTip.X, 0.0f);
								for (int32_t fs : {-1, 1})
								{
									const Vec3 FDir = (FlatTip * 0.72f + TSide * (0.64f * static_cast<float>(fs)) + Vec3(0.0f, 0.0f, 0.18f)).Normalized();
									AddNode(N2, P2 + FDir * (TLen * Random.NextRange(0.45f, 0.68f)), FDir, 3, NextBranchId++, Phase);
								}
							}
						}
					}
				}
			}
		}

		/**
		 * Mythic Colossal Ancient Dragon Pine Generator (太古擎天迎客神松):
		 * Dramatic dragon-coiled twin-leader gnarled trunk + 20 sweeping asymmetric horizontal
		 * Huangshan pine limbs with elbow kinks, drooping-to-upturned sweeps, bare gnarled undersides,
		 * and rich multi-order flat-topped needle cloud platforms!
		 */
		void BuildColossalDragonPineSkeleton(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			const ITreeObstacleQuery* ObstacleQuery,
			int32_t& NextBranchId)
		{
			const float TreeH = std::max(800.0f, Params.Trunk.TreeHeightCm);
			const float StepLen = std::max(40.0f, Params.Crown.StepLengthCm);
			const int32_t PrimarySteps = std::max(18, static_cast<int32_t>(std::ceil(TreeH * 0.94f / StepLen)));
			const float TrunkPhase = Random.NextFloat();

			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Lvl, int32_t BId, float Phase) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				N.BranchLevel = std::max(0, std::min(3, Lvl));
				N.BranchId = BId;
				N.Role = ETreeChainRole::TrunkOrBranch;
				N.WindPhase01 = Phase;
				if (ParentId >= 0)
				{
					const float Seg = (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
					N.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm + Seg;
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			// 1. Expressive Dragon-Coiled S-Curve Primary Trunk (Zero stiff straight pole!)
			const Vec2 LeanDir2 = (Params.Crown.CrownAsymmetryOffsetCm.Length() > 1.0f)
				? (Params.Crown.CrownAsymmetryOffsetCm / Params.Crown.CrownAsymmetryOffsetCm.Length())
				: Vec2(0.88f, -0.47f);
			const Vec3 Lean3(LeanDir2.X, LeanDir2.Y, 0.0f);
			const Vec3 Perp3(-LeanDir2.Y, LeanDir2.X, 0.0f);

			int32_t Prev = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, TrunkPhase);
			std::vector<int32_t> TrunkNodes;
			TrunkNodes.push_back(Prev);

			const float Gnarl = Clamp(Params.Trunk.TrunkGnarliness, 0.12f, 0.85f);
			for (int32_t i = 1; i <= PrimarySteps; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(PrimarySteps);
				const Vec3 PrevPos = Skel.Nodes[static_cast<size_t>(Prev)].Position;
				// Sweeping ancient dragon S-coil: bends dramatically right, coils majestically back left, then crowns skyward!
				const float SCurve = std::sin(T * Pi * 1.85f - 0.12f) * (0.42f * Gnarl / 0.42f);
				const float SideCoil = std::cos(T * Pi * 1.55f) * (0.24f * Gnarl / 0.42f);
				const float MacroNoise = Fbm3D(Vec3(T * 3.8f, 2.1f, 0.7f), 2, static_cast<uint32_t>(Skel.Seed & 0xFFFFu)) * 0.18f;
				Vec3 Dir = (Vec3(0.0f, 0.0f, 1.0f) + Lean3 * (0.06f + SCurve) + Perp3 * (SideCoil + MacroNoise)).Normalized();
				if (ObstacleQuery)
				{
					Vec3 PushD; float PushS = 0.0f;
					if (ObstacleQuery->QueryObstacleRepulsion(PrevPos + Dir * StepLen, StepLen * 1.6f, PushD, PushS))
					{
						Dir = (Dir + PushD * (1.35f * PushS)).Normalized();
					}
				}
				Prev = AddNode(Prev, PrevPos + Dir * StepLen, Dir, 0, 0, TrunkPhase);
				TrunkNodes.push_back(Prev);
			}

			// 2. Co-Dominant Twin-Leader Upper Fork (classic millennial ancient Huangshan dragon pine silhouette!)
			std::vector<int32_t> SecondaryLeaderNodes;
			if (Params.Trunk.MainStemCount >= 2 && TrunkNodes.size() > 10)
			{
				const int32_t ForkIdx = static_cast<int32_t>(std::round(0.46f * static_cast<float>(TrunkNodes.size() - 1)));
				int32_t SecPrev = TrunkNodes[static_cast<size_t>(ForkIdx)];
				const int32_t SecBId = NextBranchId++;
				const float SecPhase = Random.NextFloat();
				const int32_t SecSteps = std::max(8, PrimarySteps / 2 - 1);
				// Fork dramatically toward West-Northwest (-Lean + Perp) to balance the Eastern sweeping limbs!
				const Vec3 ForkSweep = (-Lean3 * 0.65f + Perp3 * 0.76f).Normalized();

				for (int32_t i = 1; i <= SecSteps; ++i)
				{
					const float T = static_cast<float>(i) / static_cast<float>(SecSteps);
					const Vec3 PPos = Skel.Nodes[static_cast<size_t>(SecPrev)].Position;
					const float SweepOut = Lerp(0.72f, 0.14f, SmoothStep(0.0f, 0.85f, T));
					const float Wave = std::sin(T * Pi * 1.6f) * 0.24f;
					Vec3 Dir = (Vec3(0.0f, 0.0f, 0.92f) + ForkSweep * SweepOut + Lean3 * Wave).Normalized();
					SecPrev = AddNode(SecPrev, PPos + Dir * (StepLen * 0.92f), Dir, 1, SecBId, SecPhase);
					SecondaryLeaderNodes.push_back(SecPrev);
				}
			}

			// Helper: grow one dramatic crooked Huangshan dragon-pine bough with L2 gnarled arms & L3 flat needle-pad fans!
			auto GrowDragonBough = [&](
				int32_t AnchorId,
				float AzimuthRad,
				float BoughLength,
				float HeightFrac,
				bool bIsWelcomingArm,
				int32_t BoughIdx)
			{
				const Vec3 AnchorPos = Skel.Nodes[static_cast<size_t>(AnchorId)].Position;
				const Vec3 OutDir(std::cos(AzimuthRad), std::sin(AzimuthRad), 0.0f);
				const Vec3 SideDir(-std::sin(AzimuthRad), std::cos(AzimuthRad), 0.0f);

				const int32_t Segs = std::max(7, static_cast<int32_t>(std::ceil(BoughLength / (StepLen * 0.82f))));
				const float SegD = BoughLength / static_cast<float>(Segs);
				const int32_t BId = NextBranchId++;
				const float Phase = Random.NextFloat();
				const float TwistSign = (BoughIdx % 2 == 0) ? 1.0f : -1.0f;

				int32_t CurP = AnchorId;
				Vec3 CurPos = AnchorPos;

				for (int32_t s = 1; s <= Segs; ++s)
				{
					const float ST = static_cast<float>(s) / static_cast<float>(Segs);
					// Authentic ancient Huangshan dragon pine limb sweep:
					// lower welcoming limbs sweep gracefully horizontal; mid/upper limbs ascend powerfully into an organic billowing umbrella crown (ZERO ladder-rung uniformity!)
					const float BaseSag = bIsWelcomingArm ? -0.02f : Lerp(0.02f, 0.44f, std::pow(HeightFrac, 1.15f));
					const float ElbowDip = -0.22f * std::sin(ST * Pi) * (1.0f - 0.55f * HeightFrac);
					const float TipLift = (bIsWelcomingArm ? 0.34f : Lerp(0.36f, 0.52f, HeightFrac)) * SmoothStep(0.50f, 1.0f, ST);
					const float Vert = BaseSag * (1.0f - ST * 0.40f) + ElbowDip + TipLift + 0.16f * HeightFrac;
					// Crooked dragon lateral wander + dramatic elbow bends!
					const float LateralKink = (std::sin(ST * Pi * 2.55f + static_cast<float>(BoughIdx) * 1.3f) * 0.42f
						+ std::cos(ST * Pi * 4.3f) * 0.15f) * TwistSign;
					Vec3 StepDir = (OutDir + SideDir * LateralKink + Vec3(0.0f, 0.0f, Vert)).Normalized();

					CurPos += StepDir * SegD;
					CurP = AddNode(CurP, CurPos, StepDir, 1, BId, Phase);

					// Spawn gnarled horizontal Level 2 cloud-pad arms from 35% outward to tip (leaving bare sculptural inner limbs!)
					if (ST >= 0.34f)
					{
						const int32_t NumSubArms = (s == Segs) ? 4 : ((s % 2 == 0) ? 3 : 2);
						for (int32_t sub = 0; sub < NumSubArms; ++sub)
						{
							const float SideBias = (NumSubArms == 2)
								? ((sub == 0) ? -1.0f : 1.0f)
								: Lerp(-1.15f, 1.15f, static_cast<float>(sub) / static_cast<float>(std::max(1, NumSubArms - 1)));
							const float SubAz = AzimuthRad + SideBias * Random.NextRange(0.42f, 0.92f) + Random.NextRange(-0.18f, 0.18f);
							const Vec3 SubHoriz(std::cos(SubAz), std::sin(SubAz), 0.0f);
							// Fuller domed pine-cloud cushions with multi-elevation sub-arms (never wafer-thin pancakes!)
							const Vec3 SubDir = (SubHoriz * 0.86f + Vec3(0.0f, 0.0f, Random.NextRange(0.14f, 0.52f))).Normalized();
							const float SubLen = StepLen * Lerp(1.55f, 2.55f, ST) * Random.NextRange(0.78f, 1.28f);

							const int32_t SubBId = NextBranchId++;
							const Vec3 MidPos = CurPos + SubDir * (SubLen * 0.56f);
							const int32_t N2a = AddNode(CurP, MidPos, SubDir, 2, SubBId, Phase);

							const Vec3 FlatDir = (SubHoriz * 0.92f + Vec3(0.0f, 0.0f, Random.NextRange(0.10f, 0.36f))).Normalized();
							const Vec3 TipPos = MidPos + FlatDir * (SubLen * 0.54f);
							const int32_t N2b = AddNode(N2a, TipPos, FlatDir, 2, SubBId, Phase);

							// Level 3 billowing pine cloud fan twigs!
							const int32_t PadFans = Params.bFastPreview ? 2 : 3;
							for (int32_t f = 0; f < PadFans; ++f)
							{
								const int32_t FId = NextBranchId++;
								const float FAz = SubAz + Lerp(-1.05f, 1.05f, static_cast<float>(f) / static_cast<float>(std::max(1, PadFans - 1))) + Random.NextRange(-0.20f, 0.20f);
								const Vec3 FDir = Vec3(std::cos(FAz), std::sin(FAz), Random.NextRange(0.08f, 0.38f)).Normalized();
								const float FLen = SubLen * Random.NextRange(0.48f, 0.78f);
								AddNode(N2b, TipPos + FDir * FLen, FDir, 3, FId, Phase);
							}
						}
					}
				}
			};

			// 3. Grow Colossal Asymmetric Tiered Pine Boughs along the Primary Dragon Trunk!
			const int32_t NumBoughs = Params.bFastPreview ? 10 : std::max(16, Params.Crown.WhorlTierCount);
			const float StartFrac = Clamp(Params.Trunk.CrownBaseRatio, 0.22f, 0.40f);
			const float BaseAz = std::atan2(LeanDir2.Y, LeanDir2.X);

			for (int32_t b = 0; b < NumBoughs; ++b)
			{
				const float BF = static_cast<float>(b) / static_cast<float>(std::max(1, NumBoughs - 1));
				// Irregular organic grouping: bold sparse lower dragon arms -> dense lush billowing upper pine dome!
				const float CurvedBF = std::pow(BF, 0.82f);
				const float TierJitter = std::sin(static_cast<float>(b) * 2.7f) * 0.032f;
				const float HFrac = Clamp(Lerp(StartFrac, 0.99f, CurvedBF) + TierJitter, StartFrac, 1.0f);
				const int32_t AnchorIdx = std::min<int32_t>(
					static_cast<int32_t>(TrunkNodes.size()) - 1,
					std::max(3, static_cast<int32_t>(std::round(HFrac * static_cast<float>(TrunkNodes.size() - 1)))));

				float Az = 0.0f;
				float ReachMul = 1.0f;
				bool bWelcoming = false;
				if (b == 0)
				{
					// Signature giant East-Southeast Welcoming Dragon Arm (迎客巨臂)!
					Az = DegToRad(-12.0f);
					ReachMul = 1.24f;
					bWelcoming = true;
				}
				else if (b == 1)
				{
					// Asymmetric higher West-Northwest Counter-Dragon Arm (NOT mirrored at same height!)
					Az = DegToRad(172.0f);
					ReachMul = 1.12f;
					bWelcoming = true;
				}
				else
				{
					Az = BaseAz + static_cast<float>(b) * GoldenAngleRad + Random.NextRange(-0.34f, 0.34f);
					// Asymmetric Huangshan pine envelope: wide sweeping mid-crown billowing into broad undulating canopy!
					const float BroadEnv = Lerp(0.88f, 1.14f, SmoothStep(0.0f, 0.45f, BF)) * Lerp(1.0f, 0.62f, SmoothStep(0.60f, 1.0f, BF));
					ReachMul = BroadEnv * Random.NextRange(0.76f, 1.24f);
				}

				// Keep the lower-front Qingdi Sovereign Palace sightline & roof 100% unobstructed!
				const float SouthDelta = std::atan2(std::sin(Az + HalfPi), std::cos(Az + HalfPi));
				if (BF < 0.38f && std::fabs(SouthDelta) < DegToRad(40.0f))
				{
					Az += (SouthDelta >= 0.0f ? DegToRad(46.0f) : -DegToRad(46.0f));
				}

				GrowDragonBough(TrunkNodes[static_cast<size_t>(AnchorIdx)], Az, Params.Crown.CrownRadiusCm * ReachMul, BF, bWelcoming, b);
			}

			// 4. Grow 6 Sweeping Pine Cloud Boughs along the Secondary Co-Dominant Dragon Leader!
			if (!SecondaryLeaderNodes.empty())
			{
				const int32_t SecBoughs = Params.bFastPreview ? 3 : 6;
				for (int32_t sb = 0; sb < SecBoughs; ++sb)
				{
					const float SF = static_cast<float>(sb) / static_cast<float>(std::max(1, SecBoughs - 1));
					const int32_t SIdx = std::min<int32_t>(
						static_cast<int32_t>(SecondaryLeaderNodes.size()) - 1,
						static_cast<int32_t>(std::round(Lerp(0.32f, 1.0f, SF) * static_cast<float>(SecondaryLeaderNodes.size() - 1))));
					const float SAz = DegToRad(135.0f) + static_cast<float>(sb) * GoldenAngleRad + Random.NextRange(-0.25f, 0.25f);
					const float SReach = Params.Crown.CrownRadiusCm * Lerp(0.68f, 0.38f, SF) * Random.NextRange(0.85f, 1.15f);
					GrowDragonBough(SecondaryLeaderNodes[static_cast<size_t>(SIdx)], SAz, SReach, Lerp(0.55f, 0.95f, SF), false, 30 + sb);
				}
			}

			// 5. Flat Ancient Summit Cloud Crest (4 broad spreading crown arms crowning the apex!)
			const int32_t ApexId = TrunkNodes.back();
			for (int32_t a = 0; a < 4; ++a)
			{
				const float CAz = BaseAz + static_cast<float>(a) * HalfPi + Random.NextRange(-0.25f, 0.25f);
				GrowDragonBough(ApexId, CAz, Params.Crown.CrownRadiusCm * Random.NextRange(0.42f, 0.58f), 1.0f, false, 50 + a);
			}
		}

		/** Mediterranean / Italian Cypress: narrow flame column with steep upward-hugging limbs */
		void BuildFastigiateColumnarSkeleton(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			int32_t& NextBranchId)
		{
			const float TreeH = std::max(300.0f, Params.Trunk.TreeHeightCm);
			const float StepLen = std::max(18.0f, Params.Crown.StepLengthCm);
			const int32_t TrunkSteps = std::max(14, static_cast<int32_t>(std::ceil(TreeH / StepLen)));
			const float TrunkPhase = Random.NextFloat();

			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Lvl, int32_t BId, float Phase) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				N.BranchLevel = std::max(0, std::min(3, Lvl));
				N.BranchId = BId;
				N.Role = ETreeChainRole::TrunkOrBranch;
				N.WindPhase01 = Phase;
				if (ParentId >= 0)
				{
					N.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm
						+ (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			int32_t Prev = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, TrunkPhase);
			std::vector<int32_t> TrunkNodes = {Prev};
			for (int32_t i = 1; i <= TrunkSteps; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
				const Vec3 Sway(
					Fbm3D(Vec3(T * 2.5f, 1.1f, 0.0f), 2, 311u) * Params.Trunk.TrunkGnarliness * 0.16f,
					Fbm3D(Vec3(0.0f, T * 2.5f, 4.7f), 2, 317u) * Params.Trunk.TrunkGnarliness * 0.16f,
					0.0f);
				const Vec3 Dir = (Vec3(0.0f, 0.0f, 1.0f) + Sway).Normalized();
				Prev = AddNode(Prev, Skel.Nodes[static_cast<size_t>(Prev)].Position + Dir * (TreeH / static_cast<float>(TrunkSteps)), Dir, 0, 0, TrunkPhase);
				TrunkNodes.push_back(Prev);
			}

			const int32_t NumTiers = Params.bFastPreview ? 12 : std::max(14, Params.Crown.WhorlTierCount);
			const float CrownStart = Clamp(Params.Trunk.CrownBaseRatio, 0.06f, 0.30f);
			const float BaseAz = Random.NextRange(0.0f, TwoPi);
			for (int32_t tier = 0; tier < NumTiers; ++tier)
			{
				const float TF = static_cast<float>(tier) / static_cast<float>(std::max(1, NumTiers - 1));
				const float HFrac = Lerp(CrownStart, 0.96f, TF);
				const int32_t TIdx = std::min<int32_t>(
					static_cast<int32_t>(TrunkNodes.size()) - 1,
					std::max(1, static_cast<int32_t>(std::round(HFrac * static_cast<float>(TrunkNodes.size() - 1)))));
				const int32_t AnchorId = TrunkNodes[static_cast<size_t>(TIdx)];
				const Vec3 AnchorPos = Skel.Nodes[static_cast<size_t>(AnchorId)].Position;

				// Classic Mediterranean cypress flame profile: swells gently low, narrows gracefully to crisp spire!
				const float FlameProfile = std::sin(std::pow(Clamp(TF, 0.02f, 0.99f), 0.72f) * Pi * 0.96f);
				const float EnvR = std::max(28.0f, Params.Crown.CrownRadiusCm * Lerp(0.18f, 1.06f, FlameProfile) * Random.NextRange(0.86f, 1.12f));
				const int32_t Count = (TF > 0.82f) ? 3 : 5;
				const float TierAz = BaseAz + static_cast<float>(tier) * GoldenAngleRad;
				for (int32_t b = 0; b < Count; ++b)
				{
					const float Az = TierAz + (static_cast<float>(b) / static_cast<float>(Count)) * TwoPi + Random.NextRange(-0.22f, 0.22f);
					const Vec3 RadDir(std::cos(Az), std::sin(Az), 0.0f);
					const int32_t BId = NextBranchId++;
					const float Phase = Random.NextFloat();
					// Steep upward-hugging shoot curving inward at the tip
					const Vec3 D1 = (RadDir * 0.66f + Vec3(0.0f, 0.0f, 0.75f)).Normalized();
					const Vec3 P1 = AnchorPos + D1 * (EnvR * 0.92f);
					const int32_t N1 = AddNode(AnchorId, P1, D1, 1, BId, Phase);
					const Vec3 D2 = (RadDir * 0.22f + Vec3(0.0f, 0.0f, 0.97f)).Normalized();
					const Vec3 P2 = P1 + D2 * (EnvR * 1.15f + 26.0f);
					const int32_t N2 = AddNode(N1, P2, D2, 2, BId, Phase);
					if (!Params.bFastPreview)
					{
						const float L3Den = Clamp(Params.Levels[3].BranchDensity, 0.0f, 2.0f);
						const Vec3 D3 = (RadDir * 0.08f + Vec3(0.0f, 0.0f, 0.99f)).Normalized();
						const Vec3 P3 = P2 + D3 * (EnvR * 0.65f + 18.0f);
						AddNode(N2, P3, D3, 3, BId, Phase);
						// Fine upward-hugging scale-spray side branchlets
						const Vec3 SideT(-RadDir.Y, RadDir.X, 0.0f);
						for (int32_t ss : {-1, 1})
						{
							if (Random.NextFloat() > std::min(1.0f, L3Den * 0.62f)) continue;
							const Vec3 SD = (RadDir * 0.30f + SideT * (0.48f * static_cast<float>(ss)) + Vec3(0.0f, 0.0f, 0.82f)).Normalized();
							AddNode(N2, P2 + SD * (EnvR * 0.55f + 14.0f), SD, 3, NextBranchId++, Phase);
						}
					}
				}
			}
		}

		/** Savanna Acacia: bare V-forking limbs flaring into wide crisp flat-top umbrella pads */
		void BuildFlatTopUmbrellaSkeleton(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			int32_t& NextBranchId)
		{
			const float TreeH = std::max(300.0f, Params.Trunk.TreeHeightCm);
			const float CrownStartZ = TreeH * Clamp(Params.Trunk.CrownBaseRatio, 0.34f, 0.56f);
			const float StepLen = std::max(24.0f, Params.Crown.StepLengthCm);
			const int32_t TrunkSteps = std::max(6, static_cast<int32_t>(std::ceil(CrownStartZ / StepLen)));
			const float TrunkPhase = Random.NextFloat();

			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Lvl, int32_t BId, float Phase) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				N.BranchLevel = std::max(0, std::min(3, Lvl));
				N.BranchId = BId;
				N.Role = ETreeChainRole::TrunkOrBranch;
				N.WindPhase01 = Phase;
				if (ParentId >= 0)
				{
					N.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm
						+ (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			// 1. Slightly leaning bare savanna trunk
			int32_t Prev = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, TrunkPhase);
			const float LeanAz = Random.NextRange(0.0f, TwoPi);
			const Vec3 LeanDir(std::cos(LeanAz), std::sin(LeanAz), 0.0f);
			for (int32_t i = 1; i <= TrunkSteps; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
				const Vec3 Dir = (Vec3(0.0f, 0.0f, 1.0f) + LeanDir * (0.14f + 0.12f * std::sin(T * Pi * 1.4f))).Normalized();
				Prev = AddNode(Prev, Skel.Nodes[static_cast<size_t>(Prev)].Position + Dir * (CrownStartZ / static_cast<float>(TrunkSteps)), Dir, 0, 0, TrunkPhase);
			}

			const int32_t ForkId = Prev;
			const Vec3 ForkPos = Skel.Nodes[static_cast<size_t>(ForkId)].Position;
			const float UmbrellaTopZ = TreeH;
			const float CrownR = std::max(280.0f, Params.Crown.CrownRadiusCm);

			// 2. 6 bold bare ascending V-limbs sweeping far outward to the flat-top canopy table!
			const int32_t NumPrimary = Params.bFastPreview ? 5 : 7;
			const float StartAz = Random.NextRange(0.0f, TwoPi);
			for (int32_t i = 0; i < NumPrimary; ++i)
			{
				const float Az = StartAz + (static_cast<float>(i) / static_cast<float>(NumPrimary)) * TwoPi + Random.NextRange(-0.22f, 0.22f);
				const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
				const Vec3 SideDir(-std::sin(Az), std::cos(Az), 0.0f);
				const float Reach = CrownR * Random.NextRange(0.76f, 1.08f);
				const float TierZ = UmbrellaTopZ * Random.NextRange(0.86f, 1.02f);
				const int32_t BId = NextBranchId++;
				const float Phase = Random.NextFloat();

				int32_t CurP = ForkId;
				Vec3 CurPos = ForkPos;
				const int32_t Segs = 7;
				const float WiggleFreq = Random.NextRange(1.8f, 3.0f);
				const float CrookSign = (Random.NextFloat() > 0.5f) ? 1.0f : -1.0f;
				for (int32_t s = 1; s <= Segs; ++s)
				{
					const float T = static_cast<float>(s) / static_cast<float>(Segs);
					const float CurR = Reach * T * 0.78f;
					// Organic gnarled Serengeti umbrella crook (no ruler-straight spokes!)
					const float Z = Lerp(ForkPos.Z, TierZ, std::pow(T, 0.66f)) + std::sin(T * Pi * 2.2f + static_cast<float>(i)) * 34.0f * (1.0f - T * 0.4f);
					const float Wiggle = std::sin(T * Pi * WiggleFreq + static_cast<float>(i) * 1.3f) * CrookSign * 68.0f * SmoothStep(0.08f, 0.85f, T);
					const Vec3 Target = Vec3(ForkPos.X, ForkPos.Y, 0.0f) + OutDir * CurR + SideDir * Wiggle + Vec3(0.0f, 0.0f, Z);
					const Vec3 Dir = (Target - CurPos).Normalized(OutDir);
					CurP = AddNode(CurP, Target, Dir, 1, BId, Phase);
					CurPos = Target;

					// Secondary flat radiating umbrella arms ONLY near top 45% (keeps classic bare V-forked legs visible!)
					if (s >= 4)
					{
						const int32_t SubCount = (s == Segs) ? 3 : 2;
						for (int32_t sub = 0; sub < SubCount; ++sub)
						{
							const float SubAz = Az + Lerp(-0.78f, 0.78f, static_cast<float>(sub) / static_cast<float>(std::max(1, SubCount - 1))) + Random.NextRange(-0.18f, 0.18f);
							const Vec3 SOut(std::cos(SubAz), std::sin(SubAz), 0.0f);
							const float SLen = CrownR * Lerp(0.24f, 0.34f, T) * Random.NextRange(0.82f, 1.15f);
							const int32_t SBId = NextBranchId++;
							const Vec3 SPos1 = CurPos + (SOut * 0.94f + Vec3(0.0f, 0.0f, Random.NextRange(0.10f, 0.24f))).Normalized() * (SLen * 0.56f);
							const int32_t SN1 = AddNode(CurP, SPos1, (SPos1 - CurPos).Normalized(), 2, SBId, Phase);
							const Vec3 SPos2 = SPos1 + (SOut * 0.98f + Vec3(0.0f, 0.0f, Random.NextRange(-0.04f, 0.10f))).Normalized() * (SLen * 0.52f);
							const int32_t SN2 = AddNode(SN1, SPos2, (SPos2 - SPos1).Normalized(), 2, SBId, Phase);

							const float L3Den = Clamp(Params.Levels[3].BranchDensity, 0.0f, 2.0f);
							const int32_t Twigs = Params.bFastPreview ? 2 : std::max(2, static_cast<int32_t>(std::round(2.5f + L3Den * 1.4f)));
							for (int32_t tw = 0; tw < Twigs; ++tw)
							{
								const float TAz = SubAz + Lerp(-1.05f, 1.05f, static_cast<float>(tw) / static_cast<float>(std::max(1, Twigs - 1))) + Random.NextRange(-0.18f, 0.18f);
								const Vec3 TOut(std::cos(TAz), std::sin(TAz), Random.NextRange(-0.02f, 0.12f));
								const int32_t TBId = NextBranchId++;
								const Vec3 TPos = SPos2 + TOut.Normalized() * (SLen * Random.NextRange(0.38f, 0.58f));
								const int32_t TN = AddNode(SN2, TPos, TOut.Normalized(), 3, TBId, Phase);
								if (!Params.bFastPreview && Random.NextFloat() < std::min(1.0f, L3Den * 0.55f))
								{
									const Vec3 TSubDir = (TOut.Normalized() + Vec3(Random.NextRange(-0.45f, 0.45f), Random.NextRange(-0.45f, 0.45f), 0.12f)).Normalized();
									AddNode(TN, TPos + TSubDir * (SLen * 0.34f), TSubDir, 3, TBId, Phase);
								}
							}
						}
					}
				}
			}
		}

		/** Tropical Coconut Palm: gracefully curved slender ringed trunk + terminal rosette of arching 3D fronds */
		void BuildPalmRosetteSkeleton(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			int32_t& NextBranchId)
		{
			const float TreeH = std::max(350.0f, Params.Trunk.TreeHeightCm);
			const int32_t TrunkSteps = Params.bFastPreview ? 12 : 20;
			const float TrunkPhase = Random.NextFloat();

			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Lvl, int32_t BId, ETreeChainRole Role, float Phase, float RadiusOverride) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				N.BranchLevel = std::max(0, std::min(3, Lvl));
				N.BranchId = BId;
				N.Role = Role;
				N.WindPhase01 = Phase;
				N.RadiusCm = RadiusOverride;
				N.LightExposure = (Role == ETreeChainRole::PalmFrond) ? 0.92f : 0.75f;
				if (ParentId >= 0)
				{
					N.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm
						+ (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			const Vec2 Lean2 = (Params.Crown.CrownAsymmetryOffsetCm.Length() > 1.0f)
				? (Params.Crown.CrownAsymmetryOffsetCm / Params.Crown.CrownAsymmetryOffsetCm.Length())
				: Vec2(0.85f, 0.35f);
			const float LeanMag = std::max(90.0f, Params.Crown.CrownAsymmetryOffsetCm.Length());
			const Vec3 LeanVec(Lean2.X, Lean2.Y, 0.0f);

			const float BaseR = std::max(10.0f, Params.Trunk.BaseRadiusCm);
			const float TopR = std::max(8.0f, std::min(BaseR * 0.72f, Params.Trunk.MinTipRadiusCm > 4.0f ? Params.Trunk.MinTipRadiusCm : BaseR * 0.58f));

			int32_t Prev = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, ETreeChainRole::TrunkOrBranch, TrunkPhase, BaseR);
			for (int32_t i = 1; i <= TrunkSteps; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
				// Graceful beachfront curve: sweeps out strongly near mid-trunk, curves back upright into the sky!
				const float CurveOut = LeanMag * (std::pow(T, 0.78f) * 1.15f - 0.15f * T * T);
				const Vec3 Pos = LeanVec * CurveOut + Vec3(0.0f, 0.0f, TreeH * T);
				const Vec3 Dir = (Pos - Skel.Nodes[static_cast<size_t>(Prev)].Position).Normalized(Vec3(0.0f, 0.0f, 1.0f));
				const float R = Lerp(BaseR, TopR, std::pow(T, 0.70f));
				Prev = AddNode(Prev, Pos, Dir, 0, 0, ETreeChainRole::TrunkOrBranch, TrunkPhase, R);
			}

			// Emit terminal rosette of curved arching PalmFrond chains (3 tiers: drooping lower, sweeping mid, rising upper)
			const int32_t CrownApexId = Prev;
			const Vec3 ApexPos = Skel.Nodes[static_cast<size_t>(CrownApexId)].Position;
			const int32_t BaseFronds = Params.bFastPreview ? 11 : std::max(12, std::min(18, Params.Crown.WhorlTierCount));
			const int32_t FrondCount = std::max(10, std::min(22, static_cast<int32_t>(std::round(static_cast<float>(BaseFronds) * Skel.LeafDensityMultiplier))));
			const float BaseAz = Random.NextRange(0.0f, TwoPi);

			for (int32_t f = 0; f < FrondCount; ++f)
			{
				const float TierFrac = static_cast<float>(f) / static_cast<float>(std::max(1, FrondCount - 1));
				const float Az = BaseAz + static_cast<float>(f) * GoldenAngleRad + Random.NextRange(-0.14f, 0.14f);
				const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
				const float FrondLen = std::max(180.0f, Params.Foliage.LeafLengthCm * Lerp(0.92f, 1.08f, Random.NextFloat()) * Lerp(1.06f, 0.80f, TierFrac));
				const float InitialPitch = Lerp(0.28f, 1.05f, TierFrac); // lower fronds horizontal-arch, upper shoot skyward!
				const float GravityDroop = Lerp(1.38f, 0.45f, TierFrac);
				const int32_t Segs = Params.bFastPreview ? 6 : 9;
				const int32_t FBId = NextBranchId++;
				const float FPhase = Random.NextFloat();

				int32_t FPrev = CrownApexId;
				Vec3 FPos = ApexPos + Vec3(0.0f, 0.0f, Lerp(-8.0f, 14.0f, TierFrac));
				for (int32_t s = 1; s <= Segs; ++s)
				{
					const float ST = static_cast<float>(s) / static_cast<float>(Segs);
					const float Pitch = InitialPitch - GravityDroop * std::pow(ST, 1.25f);
					const Vec3 FDir = (OutDir * std::cos(Pitch) + Vec3(0.0f, 0.0f, std::sin(Pitch))).Normalized();
					const Vec3 NextP = FPos + FDir * (FrondLen / static_cast<float>(Segs));
					FPrev = AddNode(FPrev, NextP, FDir, 1, FBId, ETreeChainRole::PalmFrond, FPhase, Lerp(3.5f, 0.6f, ST));
					FPos = NextP;
				}
			}
		}

		/** Ancient Baobab: thick bottle trunk splitting abruptly into stubby candelabra arms */
		void BuildSwollenCandelabraSkeleton(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			int32_t& NextBranchId)
		{
			const float TreeH = std::max(300.0f, Params.Trunk.TreeHeightCm);
			const float TrunkTopZ = TreeH * Clamp(Params.Trunk.CrownBaseRatio, 0.50f, 0.72f);
			const int32_t TrunkSteps = 10;
			const float TrunkPhase = Random.NextFloat();

			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Lvl, int32_t BId, float Phase, float RadiusOverride) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				N.BranchLevel = std::max(0, std::min(3, Lvl));
				N.BranchId = BId;
				N.Role = ETreeChainRole::TrunkOrBranch;
				N.WindPhase01 = Phase;
				N.RadiusCm = RadiusOverride;
				N.LightExposure = (Lvl >= 2) ? 0.85f : 0.65f;
				if (ParentId >= 0)
				{
					N.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm
						+ (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			const float BaseR = std::max(40.0f, Params.Trunk.BaseRadiusCm);
			const float ShoulderR = BaseR * 0.56f;
			int32_t Prev = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, TrunkPhase, BaseR);
			for (int32_t i = 1; i <= TrunkSteps; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
				const Vec3 Sway(std::sin(T * Pi) * 18.0f, std::cos(T * Pi * 0.7f) * 12.0f, 0.0f);
				const Vec3 Pos = Vec3(0.0f, 0.0f, TrunkTopZ * T) + Sway;
				const Vec3 Dir = (Pos - Skel.Nodes[static_cast<size_t>(Prev)].Position).Normalized(Vec3(0.0f, 0.0f, 1.0f));
				Prev = AddNode(Prev, Pos, Dir, 0, 0, TrunkPhase, Lerp(BaseR, ShoulderR, std::pow(T, 1.25f)));
			}

			const int32_t CrownId = Prev;
			const Vec3 CrownPos = Skel.Nodes[static_cast<size_t>(CrownId)].Position;
			const int32_t NumArms = Params.bFastPreview ? 5 : std::max(6, std::min(9, Params.Crown.WhorlTierCount));
			const float BaseAz = Random.NextRange(0.0f, TwoPi);
			const float ArmSpan = std::max(210.0f, Params.Crown.CrownRadiusCm * 0.82f);

			for (int32_t a = 0; a < NumArms; ++a)
			{
				const float Az = BaseAz + (static_cast<float>(a) / static_cast<float>(NumArms)) * TwoPi + Random.NextRange(-0.24f, 0.24f);
				const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
				const Vec3 SideDir(-std::sin(Az), std::cos(Az), 0.0f);
				const int32_t BId = NextBranchId++;
				const float Phase = Random.NextFloat();
				const float ArmLen = ArmSpan * Random.NextRange(0.76f, 1.15f);

				int32_t CurP = CrownId;
				Vec3 CurPos = CrownPos;
				// Graceful crooked tapered candelabra arms (never blunt chopped cylinders!)
				for (int32_t s = 1; s <= 5; ++s)
				{
					const float ST = static_cast<float>(s) / 5.0f;
					const float UpFactor = Lerp(0.30f, 1.18f, ST);
					const Vec3 Dir = (OutDir + SideDir * Random.NextRange(-0.22f, 0.22f) + Vec3(0.0f, 0.0f, UpFactor)).Normalized();
					CurPos += Dir * (ArmLen * 0.23f);
					const float ArmR = Lerp(ShoulderR * 0.42f, ShoulderR * 0.10f, std::pow(ST, 0.85f));
					CurP = AddNode(CurP, CurPos, Dir, 1, BId, Phase, ArmR);

					if (s >= 2)
					{
						const int32_t Forks = (s == 5) ? 4 : 2;
						for (int32_t f = 0; f < Forks; ++f)
						{
							const int32_t FBId = NextBranchId++;
							const float FAz = Az + Lerp(-1.05f, 1.05f, static_cast<float>(f) / static_cast<float>(std::max(1, Forks - 1))) + Random.NextRange(-0.25f, 0.25f);
							const Vec3 FDir = Vec3(std::cos(FAz), std::sin(FAz), Random.NextRange(0.35f, 0.95f)).Normalized();
							const float FLen = ArmLen * Random.NextRange(0.24f, 0.36f);
							const Vec3 N2Pos = CurPos + FDir * FLen;
							const float R2 = std::max(2.6f, ArmR * 0.56f);
							const int32_t N2 = AddNode(CurP, N2Pos, FDir, 2, FBId, Phase, R2);
							if (!Params.bFastPreview)
							{
								const float L3Den = Clamp(Params.Levels[3].BranchDensity, 0.0f, 2.0f);
								const int32_t TwigForks = (Random.NextFloat() < L3Den * 0.85f) ? 2 : 1;
								for (int32_t t = 0; t < TwigForks; ++t)
								{
									const Vec3 TDir = (FDir + Vec3(Random.NextRange(-0.55f, 0.55f), Random.NextRange(-0.55f, 0.55f), Random.NextRange(0.25f, 0.65f))).Normalized();
									const Vec3 N3Pos = N2Pos + TDir * (FLen * Random.NextRange(0.55f, 0.82f));
									const int32_t N3 = AddNode(N2, N3Pos, TDir, 3, NextBranchId++, Phase, std::max(0.85f, R2 * 0.42f));
									AddNode(N3, N3Pos + (TDir + Vec3(0.0f, 0.0f, 0.2f)).Normalized() * (FLen * 0.42f), TDir, 3, Skel.Nodes[static_cast<size_t>(N3)].BranchId, Phase, 0.45f);
								}
							}
						}
					}
				}
			}
		}

		/** Airy Fan Deciduous (Ginkgo Biloba): open asymmetric diagonal strata with abundant negative sky space */
		void BuildAiryFanDeciduousSkeleton(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			int32_t& NextBranchId)
		{
			const float TreeH = std::max(300.0f, Params.Trunk.TreeHeightCm);
			const float StepLen = std::max(22.0f, Params.Crown.StepLengthCm);
			const int32_t TrunkSteps = std::max(12, static_cast<int32_t>(std::ceil(TreeH * 0.94f / StepLen)));
			const float TrunkPhase = Random.NextFloat();

			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Lvl, int32_t BId, float Phase) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				N.BranchLevel = std::max(0, std::min(3, Lvl));
				N.BranchId = BId;
				N.Role = ETreeChainRole::TrunkOrBranch;
				N.WindPhase01 = Phase;
				if (ParentId >= 0)
				{
					N.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm
						+ (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			int32_t Prev = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, TrunkPhase);
			std::vector<int32_t> TrunkNodes = {Prev};
			for (int32_t i = 1; i <= TrunkSteps; ++i)
			{
				const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
				const Vec3 Sway(
					Fbm3D(Vec3(T * 3.1f, 2.3f, 0.0f), 2, 419u) * Params.Trunk.TrunkGnarliness * 0.40f,
					Fbm3D(Vec3(0.0f, T * 3.1f, 7.1f), 2, 421u) * Params.Trunk.TrunkGnarliness * 0.40f,
					0.0f);
				const Vec3 Dir = (Vec3(0.0f, 0.0f, 1.0f) + Sway).Normalized();
				Prev = AddNode(Prev, Skel.Nodes[static_cast<size_t>(Prev)].Position + Dir * (TreeH * 0.94f / static_cast<float>(TrunkSteps)), Dir, 0, 0, TrunkPhase);
				TrunkNodes.push_back(Prev);
			}

			const int32_t NumLimbs = Params.bFastPreview ? 8 : 13;
			const float StartFrac = Clamp(Params.Trunk.CrownBaseRatio, 0.22f, 0.42f);
			const float BaseAz = Random.NextRange(0.0f, TwoPi);
			for (int32_t b = 0; b < NumLimbs; ++b)
			{
				const float BF = static_cast<float>(b) / static_cast<float>(std::max(1, NumLimbs - 1));
				const float HFrac = Clamp(Lerp(StartFrac, 0.95f, BF) + Random.NextRange(-0.03f, 0.03f), StartFrac, 0.98f);
				const int32_t TIdx = std::min<int32_t>(
					static_cast<int32_t>(TrunkNodes.size()) - 1,
					std::max(2, static_cast<int32_t>(std::round(HFrac * static_cast<float>(TrunkNodes.size() - 1)))));
				const int32_t AnchorId = TrunkNodes[static_cast<size_t>(TIdx)];
				const Vec3 AnchorPos = Skel.Nodes[static_cast<size_t>(AnchorId)].Position;

				const float Az = BaseAz + static_cast<float>(b) * GoldenAngleRad + Random.NextRange(-0.28f, 0.28f);
				const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
				const Vec3 SideDir(-std::sin(Az), std::cos(Az), 0.0f);
				// Irregular airy pyramidal envelope — some boughs reach boldly farther than neighbors!
				const float EnvR = Params.Crown.CrownRadiusCm * std::pow(std::max(0.18f, 1.0f - BF * 0.78f), 0.72f) * Random.NextRange(0.68f, 1.24f);
				const int32_t Segs = std::max(3, static_cast<int32_t>(std::ceil(EnvR / (StepLen * 1.35f))));
				const int32_t BId = NextBranchId++;
				const float Phase = Random.NextFloat();

				int32_t CurP = AnchorId;
				Vec3 CurPos = AnchorPos;
				for (int32_t s = 1; s <= Segs; ++s)
				{
					const float ST = static_cast<float>(s) / static_cast<float>(Segs);
					const Vec3 Dir = (OutDir + SideDir * (std::sin(ST * Pi * 1.6f + b) * 0.22f) + Vec3(0.0f, 0.0f, Lerp(0.28f, 0.56f, BF) + 0.16f * ST)).Normalized();
					CurPos += Dir * (EnvR / static_cast<float>(Segs));
					CurP = AddNode(CurP, CurPos, Dir, 1, BId, Phase);

					if (s >= 1 && EnvR > 95.0f)
					{
						const float L2Den = Clamp(Params.Levels[2].BranchDensity, 0.2f, 2.0f);
						const float L3Den = Clamp(Params.Levels[3].BranchDensity, 0.0f, 2.0f);
						for (int32_t Side : {-1, 1})
						{
							if (Random.NextFloat() > std::min(1.0f, 0.35f + 0.58f * L2Den)) continue;
							const int32_t SBId = NextBranchId++;
							const Vec3 SDir = (OutDir * 0.65f + SideDir * (0.68f * static_cast<float>(Side)) + Vec3(0.0f, 0.0f, Random.NextRange(0.18f, 0.45f))).Normalized();
							const float SLen = EnvR * (1.0f - ST * 0.52f) * Random.NextRange(0.28f, 0.46f);
							const Vec3 P2 = CurPos + SDir * SLen;
							const int32_t N2 = AddNode(CurP, P2, SDir, 2, SBId, Phase);
							if (!Params.bFastPreview)
							{
								const Vec3 TDir = (SDir + Vec3(0.0f, 0.0f, 0.35f)).Normalized();
								const Vec3 P3 = P2 + TDir * (SLen * 0.68f);
								const int32_t N3 = AddNode(N2, P3, TDir, 3, SBId, Phase);
								if (Random.NextFloat() < std::min(1.0f, L3Den * 0.65f))
								{
									const Vec3 SpurDir = (TDir * 0.65f + SideDir * (0.55f * static_cast<float>(-Side)) + Vec3(0.0f, 0.0f, 0.42f)).Normalized();
									AddNode(N3, P3 + SpurDir * (SLen * 0.48f), SpurDir, 3, NextBranchId++, Phase);
								}
							}
						}
					}
				}
			}
		}

		/**
		 * Mythic / Xianxia / Fantasy Colossal Wonder Tree Generator:
		 * Builds 4 seed-driven monumental world-wonder archetypes:
		 *   - GoldenErdtreeWonder: braided cathedral trunk + walkable root arches + billowing golden dome + light curtains + runic orbs
		 *   - XianxiaJianmuSpire: towering dragon-coiled jade pillar + 4-6 horizontal cloud-pavilion bough tiers + jade crystals
		 *   - ImmortalSpiritPeach: sculptural arching twin/triple trunk + sweeping blossom canopy + blossom waterfalls + spirit peaches
		 *   - AstralCrystalWorldTree: hollow 5-strand lantern-cage trunk + weeping starlight fountain arches + astral crystals
		 */
		void BuildMythicWonderSkeleton(
			FTreeSkeleton& Skel,
			const FTreeCoreParams& Params,
			Rng& Random,
			int32_t& NextBranchId)
		{
			const float TreeH = std::max(2000.0f, Params.Trunk.TreeHeightCm);
			const float BaseR = std::max(120.0f, Params.Trunk.BaseRadiusCm);
			const float CrownR = std::max(1000.0f, Params.Crown.CrownRadiusCm);
			const bool bIsErdtree = (Params.Architecture == ETreeArchitectureModel::GoldenErdtreeWonder);
			const bool bIsJianmu  = (Params.Architecture == ETreeArchitectureModel::XianxiaJianmuSpire);
			const bool bIsPeach   = (Params.Architecture == ETreeArchitectureModel::ImmortalSpiritPeach);
			const bool bIsAstral  = (Params.Architecture == ETreeArchitectureModel::AstralCrystalWorldTree);

			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Lvl, int32_t BId, ETreeChainRole Role, float Phase, float RadiusCm, float LightExp = 0.80f) -> int32_t
			{
				FTreeNode N;
				N.Id = static_cast<int32_t>(Skel.Nodes.size());
				N.ParentId = ParentId;
				N.Position = Pos;
				N.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				N.BranchLevel = std::max(0, std::min(3, Lvl));
				N.BranchId = BId;
				N.Role = Role;
				N.WindPhase01 = Phase;
				N.RadiusCm = std::max(1.5f, RadiusCm);
				N.LightExposure = Clamp(LightExp, 0.05f, 1.0f);
				if (ParentId >= 0)
				{
					N.LengthFromRootCm = Skel.Nodes[static_cast<size_t>(ParentId)].LengthFromRootCm
						+ (Pos - Skel.Nodes[static_cast<size_t>(ParentId)].Position).Length();
					Skel.Nodes[static_cast<size_t>(ParentId)].Children.push_back(N.Id);
				}
				Skel.Nodes.push_back(N);
				return N.Id;
			};

			// -----------------------------------------------------------------
			// 1. Seed-driven macro posture, braid strand count & chirality
			// -----------------------------------------------------------------
			const int32_t MinStrands = bIsAstral ? 4 : (bIsPeach ? 2 : 3);
			const int32_t MaxStrands = bIsAstral ? 6 : (bIsPeach ? 4 : 5);
			const int32_t BaseStrands = Clamp(Params.Mythic.BraidedTrunkStrandCount, MinStrands, MaxStrands);
			const int32_t StrandJitter = (Random.NextFloat() < 0.30f) ? (Random.NextFloat() < 0.5f ? -1 : 1) : 0;
			const int32_t NumStrands = Clamp(BaseStrands + StrandJitter, MinStrands, MaxStrands);

			const float TwistSign = Params.Mythic.bRandomizeTwistChirality
				? ((Random.NextFloat() < 0.5f) ? 1.0f : -1.0f)
				: 1.0f;
			const float TotalHelixRad = DegToRad(Params.Mythic.BraidHelixDegrees * Random.NextRange(0.76f, 1.24f)) * TwistSign;
			const float StrandBaseAz = Random.NextRange(0.0f, TwoPi);
			const float LeanAz = Random.NextRange(0.0f, TwoPi);
			const Vec3 LeanAxis(std::cos(LeanAz), std::sin(LeanAz), 0.0f);
			const Vec3 LeanPerp(-LeanAxis.Y, LeanAxis.X, 0.0f);

			const float LeanFrac = bIsPeach
				? Random.NextRange(0.11f, 0.19f)
				: (bIsJianmu ? Random.NextRange(0.032f, 0.068f) : Random.NextRange(0.014f, 0.042f));
			const float LeanMag = TreeH * LeanFrac;
			const float HollowR = BaseR * Clamp(Params.Mythic.HollowCoreRadiusRatio, 0.0f, 3.0f) * Random.NextRange(0.88f, 1.14f);

			const float TrunkTopFrac = bIsJianmu ? 0.94f : (bIsPeach ? 0.56f : (bIsAstral ? 0.64f : 0.70f));
			const float TrunkTopZ = TreeH * TrunkTopFrac;
			const int32_t TrunkSteps = Params.bFastPreview ? 16 : (bIsJianmu ? 34 : 32);
			const float StrandBaseR = BaseR * (bIsAstral ? 0.94f : (bIsPeach ? 1.06f : 1.14f)) / std::sqrt(static_cast<float>(NumStrands));

			auto EvalSpineCenter = [&](float T) -> Vec3
			{
				const float Z = TrunkTopZ * T;
				if (bIsPeach)
				{
					// Romantic sweeping S-arch leaning boldly out over the sanctuary root arch
					const float ArchOut = LeanMag * (std::pow(T, 0.85f) + 0.24f * std::sin(T * Pi * 1.45f));
					const float SideSway = LeanMag * 0.22f * std::sin(T * Pi * 1.9f);
					return LeanAxis * ArchOut + LeanPerp * SideSway + Vec3(0.0f, 0.0f, Z);
				}
				if (bIsJianmu)
				{
					// Coiling celestial dragon-pillar S-curve climbing into the sky
					const float DragonX = LeanMag * std::sin(T * Pi * 1.75f);
					const float DragonY = LeanMag * 0.65f * (1.0f - std::cos(T * Pi * 1.35f));
					return LeanAxis * DragonX + LeanPerp * DragonY + Vec3(0.0f, 0.0f, Z);
				}
				// Regal cathedral Erdtree & Astral World Tree: subtle organic S-poise
				const float SubtleOut = LeanMag * std::sin(T * Pi * 1.15f);
				const float SubtleSide = LeanMag * 0.55f * std::sin(T * Pi * 2.0f);
				return LeanAxis * SubtleOut + LeanPerp * SubtleSide + Vec3(0.0f, 0.0f, Z);
			};

			auto EvalRingRadius = [&](float T) -> float
			{
				if (bIsAstral)
				{
					// Wide luminous hollow lantern-cage cathedral chamber (T=0..0.48), tight braided neck (T=0.62), flare into starlight canopy
					const float CageBulge = 1.0f + 0.34f * std::sin(Clamp(T / 0.52f, 0.0f, 1.0f) * Pi);
					const float Waist = SmoothStep(0.32f, 0.68f, T);
					const float CrownFlare = SmoothStep(0.68f, 1.0f, T);
					const float LowerR = HollowR * CageBulge;
					const float NeckR = BaseR * 0.44f;
					const float TopR = BaseR * 1.38f;
					return Lerp(Lerp(LowerR, NeckR, Waist), TopR, CrownFlare);
				}
				if (bIsJianmu)
				{
					// Dragon-coiled base shrine opening tapering steadily into a sky-piercing jade spire
					const float BaseOpen = Lerp(HollowR, BaseR * 0.58f, SmoothStep(0.0f, 0.26f, T));
					return BaseOpen * Lerp(1.0f, 0.14f, SmoothStep(0.22f, 1.0f, T));
				}
				if (bIsPeach)
				{
					// Twin/triple intertwined shrine arch opening into a wide graceful chalice
					const float Waist = SmoothStep(0.0f, 0.44f, T);
					const float Chalice = SmoothStep(0.46f, 1.0f, T);
					return Lerp(Lerp(HollowR, BaseR * 0.48f, Waist), BaseR * 1.75f, Chalice);
				}
				// GoldenErdtreeWonder: walkable cathedral hollow -> muscular braided waist -> soaring vaulted crown flare
				const float Waist = SmoothStep(0.0f, 0.46f, T);
				const float Flare = SmoothStep(0.56f, 1.0f, T);
				return Lerp(Lerp(HollowR, BaseR * 0.44f, Waist), BaseR * 1.32f, Flare);
			};

			// Store every strand's node list for root-arch welds & bough launches
			std::vector<std::vector<int32_t>> StrandNodeIds(static_cast<size_t>(NumStrands));
			int32_t RootAnchorId = -1;

			for (int32_t s = 0; s < NumStrands; ++s)
			{
				const float Az0 = StrandBaseAz + (static_cast<float>(s) / static_cast<float>(NumStrands)) * TwoPi + Random.NextRange(-0.14f, 0.14f);
				const float StrandWeight = Random.NextRange(0.86f, 1.14f);
				const int32_t BId = (s == 0) ? 0 : NextBranchId++;
				const float Phase = Random.NextFloat();
				const float WobblePhase = Random.NextRange(0.0f, TwoPi);

				int32_t Prev = (s == 0) ? -1 : RootAnchorId;
				StrandNodeIds[static_cast<size_t>(s)].reserve(static_cast<size_t>(TrunkSteps + 1));

				for (int32_t i = 0; i <= TrunkSteps; ++i)
				{
					const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
					const Vec3 Spine = EvalSpineCenter(T);
					const float RingR = EvalRingRadius(T) * Lerp(1.0f, StrandWeight, 0.25f);
					const float Angle = Az0 + TotalHelixRad * std::pow(T, bIsJianmu ? 1.08f : 0.94f)
						+ std::sin(T * Pi * 2.5f + WobblePhase) * 0.12f;
					const Vec3 Radial(std::cos(Angle), std::sin(Angle), 0.0f);
					const Vec3 Pos = Spine + Radial * RingR;

					float LocalR = StrandBaseR * StrandWeight;
					if (bIsJianmu)
					{
						LocalR *= Lerp(1.0f, 0.14f, std::pow(T, 0.88f));
					}
					else if (bIsAstral)
					{
						LocalR *= Lerp(1.02f, 0.34f, std::pow(T, 0.75f));
					}
					else
					{
						LocalR *= Lerp(1.04f, 0.38f, std::pow(T, 0.72f));
					}
					// Subtle organic muscular trunk thickening near base footing
					LocalR *= (1.0f + 0.16f * (1.0f - SmoothStep(0.0f, 0.16f, T)));

					Vec3 Dir(0.0f, 0.0f, 1.0f);
					if (i > 0)
					{
						Dir = (Pos - Skel.Nodes[static_cast<size_t>(Prev)].Position).Normalized(Vec3(0.0f, 0.0f, 1.0f));
					}

					const int32_t NewId = AddNode(Prev, Pos, Dir, 0, BId, ETreeChainRole::TrunkOrBranch, Phase, LocalR, Lerp(0.42f, 0.85f, T));
					if (s == 0 && i == 0)
					{
						RootAnchorId = NewId;
					}
					StrandNodeIds[static_cast<size_t>(s)].push_back(NewId);
					Prev = NewId;
				}
			}

			// -----------------------------------------------------------------
			// 2. Walkable Vaulted Cathedral Root Arches (MythicRootArch) + Dragon-Claw Surface Roots
			// -----------------------------------------------------------------
			const int32_t ArchCount = Clamp(Params.Mythic.RootArchCount, 0, 8);
			const float ArchBaseAz = StrandBaseAz + Pi / static_cast<float>(std::max(1, NumStrands)) + Random.NextRange(-0.22f, 0.22f);
			const float ArchHeightFrac = Clamp(Params.Mythic.RootArchHeightRatio, 0.08f, 0.38f);
			const float RootBurialDepth = std::max(280.0f, Params.Root.TerrainRootExtensionCm * 0.75f);

			for (int32_t a = 0; a < ArchCount; ++a)
			{
				const float Az = ArchBaseAz + (static_cast<float>(a) / static_cast<float>(std::max(1, ArchCount))) * TwoPi + Random.NextRange(-0.18f, 0.18f);
				const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
				const Vec3 SideDir(-OutDir.Y, OutDir.X, 0.0f);

				const float WeldT = Clamp((ArchHeightFrac / TrunkTopFrac) * Random.NextRange(0.86f, 1.14f), 0.16f, 0.56f);
				const int32_t WeldStep = Clamp(static_cast<int32_t>(std::round(WeldT * static_cast<float>(TrunkSteps))), 2, TrunkSteps - 2);

				// Pick the strand closest to OutDir at WeldStep so the arch welds seamlessly into the trunk wall
				int32_t BestStrand = 0;
				float BestDot = -2.0f;
				const Vec3 SpineAtWeld = EvalSpineCenter(WeldT);
				for (int32_t s = 0; s < NumStrands; ++s)
				{
					const Vec3 SP = Skel.Nodes[static_cast<size_t>(StrandNodeIds[static_cast<size_t>(s)][static_cast<size_t>(WeldStep)])].Position;
					const Vec3 RDir = Vec3(SP.X - SpineAtWeld.X, SP.Y - SpineAtWeld.Y, 0.0f).Normalized(OutDir);
					const float D = Vec3::Dot(RDir, OutDir);
					if (D > BestDot)
					{
						BestDot = D;
						BestStrand = s;
					}
				}

				const int32_t AnchorId = StrandNodeIds[static_cast<size_t>(BestStrand)][static_cast<size_t>(WeldStep)];
				const Vec3 StartPos = Skel.Nodes[static_cast<size_t>(AnchorId)].Position;
				const float StartR = Skel.Nodes[static_cast<size_t>(AnchorId)].RadiusCm;

				const float OuterReach = std::max(HollowR * 1.95f, BaseR * Random.NextRange(3.0f, 4.3f));
				const Vec3 GroundFoot = Vec3(SpineAtWeld.X * 0.25f, SpineAtWeld.Y * 0.25f, 0.0f) + OutDir * OuterReach;
				const Vec3 PeakPos = Vec3::Lerp(StartPos, GroundFoot, 0.44f) + Vec3(0.0f, 0.0f, StartPos.Z * Random.NextRange(0.24f, 0.40f));
				const Vec3 MidDrop = Vec3::Lerp(StartPos, GroundFoot, 0.78f) + Vec3(0.0f, 0.0f, StartPos.Z * 0.26f);

				const int32_t ArchBId = NextBranchId++;
				const float ArchPhase = Random.NextFloat();
				const int32_t ArchSegs = Params.bFastPreview ? 7 : 12;
				const float SideWiggle = Random.NextRange(-1.0f, 1.0f) * BaseR * 0.22f;

				int32_t CurP = AnchorId;
				Vec3 CurPos = StartPos;
				for (int32_t seg = 1; seg <= ArchSegs; ++seg)
				{
					const float U = static_cast<float>(seg) / static_cast<float>(ArchSegs);
					const float OneMinusU = 1.0f - U;
					// Cubic Bezier soaring flying-buttress cathedral arch!
					Vec3 NextPos = StartPos * (OneMinusU * OneMinusU * OneMinusU)
						+ PeakPos * (3.0f * OneMinusU * OneMinusU * U)
						+ MidDrop * (3.0f * OneMinusU * U * U)
						+ GroundFoot * (U * U * U);
					NextPos += SideDir * (std::sin(U * Pi) * SideWiggle);

					const float ArchR = StartR * Lerp(0.76f, 0.56f, std::sin(U * Pi)) * Lerp(1.0f, 0.92f, U);
					const Vec3 StepDir = (NextPos - CurPos).Normalized(OutDir);
					CurP = AddNode(CurP, NextPos, StepDir, 1, ArchBId, ETreeChainRole::MythicRootArch, ArchPhase, ArchR, Lerp(0.65f, 0.35f, U));
					CurPos = NextPos;
				}
				// Plunge arch footing deep into terrain & flare outward like a dragon claw gripping earth
				const Vec3 ClawPos1 = CurPos + OutDir * (BaseR * 0.85f) + Vec3(0.0f, 0.0f, -RootBurialDepth * 0.38f);
				CurP = AddNode(CurP, ClawPos1, (ClawPos1 - CurPos).Normalized(), 1, ArchBId, ETreeChainRole::MythicRootArch, ArchPhase, StartR * 0.52f, 0.22f);
				const Vec3 ClawPos2 = ClawPos1 + OutDir * (BaseR * 0.95f) + Vec3(0.0f, 0.0f, -RootBurialDepth * 0.72f);
				AddNode(CurP, ClawPos2, (ClawPos2 - ClawPos1).Normalized(), 1, ArchBId, ETreeChainRole::MythicRootArch, ArchPhase, StartR * 0.24f, 0.15f);
			}

			// Sprawling serpentine 3D surface roots radiating from strand footings (ancient dragon claws gripping soil)
			const int32_t SurfaceRoots = Params.bFastPreview
				? std::max(4, Params.Root.SurfaceRootCount / 2)
				: Clamp(Params.Root.SurfaceRootCount, 4, 16);
			for (int32_t r = 0; r < SurfaceRoots; ++r)
			{
				const int32_t StrandIdx = r % NumStrands;
				const int32_t AnchorStep = std::min(TrunkSteps - 1, Random.NextIntRange(1, 2));
				const int32_t HostId = StrandNodeIds[static_cast<size_t>(StrandIdx)][static_cast<size_t>(AnchorStep)];
				const Vec3 HostPos = Skel.Nodes[static_cast<size_t>(HostId)].Position;
				const float HostR = Skel.Nodes[static_cast<size_t>(HostId)].RadiusCm;

				const float HostAz = std::atan2(HostPos.Y, HostPos.X) + Random.NextRange(-0.55f, 0.55f);
				const Vec3 OutDir(std::cos(HostAz), std::sin(HostAz), 0.0f);
				const Vec3 SideDir(-OutDir.Y, OutDir.X, 0.0f);
				const float Reach = BaseR * Params.Root.SurfaceRootReachMultiplier * Random.NextRange(0.70f, 1.18f);
				const int32_t RootSegs = Params.bFastPreview ? 5 : 8;
				const int32_t RBId = NextBranchId++;
				const float SnakeSign = (Random.NextFloat() < 0.5f) ? 1.0f : -1.0f;

				int32_t CurP = HostId;
				Vec3 CurPos = HostPos;
				for (int32_t s = 1; s <= RootSegs; ++s)
				{
					const float U = static_cast<float>(s) / static_cast<float>(RootSegs);
					const float SCurve = std::sin(U * Pi * 1.9f) * Reach * 0.12f * SnakeSign;
					const float KnuckleHump = std::sin(U * Pi * 2.2f) * BaseR * 0.16f * (1.0f - U);
					const float TargetZ = Lerp(HostPos.Z * 0.85f, -RootBurialDepth * 0.55f, std::pow(U, 0.68f)) + KnuckleHump;
					const Vec3 NextPos = Vec3(HostPos.X, HostPos.Y, 0.0f) + OutDir * (Reach * U) + SideDir * SCurve + Vec3(0.0f, 0.0f, TargetZ);
					const float RR = HostR * Lerp(0.62f, 0.14f, std::pow(U, 0.82f));
					CurP = AddNode(CurP, NextPos, (NextPos - CurPos).Normalized(OutDir), 1, RBId, ETreeChainRole::SurfaceRoot, 0.0f, RR, 0.30f);
					CurPos = NextPos;
				}
			}

			// -----------------------------------------------------------------
			// 3. Monumental Canopy Architecture (4 distinct silhouettes!)
			//    Collect outer bough anchor nodes for hanging ribbons & orbs.
			// -----------------------------------------------------------------
			std::vector<int32_t> RibbonHostNodes;
			std::vector<int32_t> CanopyOrbHostNodes;

			// Shared helper to grow a lush multi-forked L2 -> L3 canopy cloud spray from a bough point
			auto EmitCanopyFanFork = [&](int32_t ParentId, const Vec3& BaseDir, float BoughR, float SpanCm, float Phase, bool bFlatCloudPad, bool bWeepingTip)
			{
				const Vec3 HostPos = Skel.Nodes[static_cast<size_t>(ParentId)].Position;
				const Vec3 HorizBase = Vec3(BaseDir.X, BaseDir.Y, 0.0f).Normalized(Vec3(1.0f, 0.0f, 0.0f));
				const Vec3 SideBase(-HorizBase.Y, HorizBase.X, 0.0f);

				const int32_t L2Count = Params.bFastPreview ? 2 : (bFlatCloudPad ? 3 : 2);
				for (int32_t k = 0; k < L2Count; ++k)
				{
					const float SideSpread = (L2Count == 1)
						? 0.0f
						: Lerp(-0.92f, 0.92f, static_cast<float>(k) / static_cast<float>(L2Count - 1)) + Random.NextRange(-0.18f, 0.18f);
					const float UpBias = bFlatCloudPad
						? Random.NextRange(0.06f, 0.24f)
						: (bWeepingTip ? Random.NextRange(-0.14f, 0.22f) : Random.NextRange(0.18f, 0.56f));
					Vec3 L2Dir = (HorizBase * 0.84f + SideBase * SideSpread + Vec3(0.0f, 0.0f, UpBias)).Normalized();

					const int32_t L2BId = NextBranchId++;
					const float L2Len = SpanCm * Random.NextRange(0.76f, 1.22f);
					const int32_t L2Segs = Params.bFastPreview ? 2 : 3;

					int32_t CurL2 = ParentId;
					Vec3 P2 = HostPos;
					for (int32_t s2 = 1; s2 <= L2Segs; ++s2)
					{
						const float T2 = static_cast<float>(s2) / static_cast<float>(L2Segs);
						if (bWeepingTip && s2 >= 2)
						{
							L2Dir = (L2Dir + Vec3(0.0f, 0.0f, -0.34f * T2)).Normalized();
						}
						else if (bFlatCloudPad)
						{
							L2Dir = (L2Dir + Vec3(0.0f, 0.0f, 0.10f * T2)).Normalized();
						}
						else
						{
							L2Dir = (L2Dir + Vec3(0.0f, 0.0f, 0.14f)).Normalized();
						}
						P2 = P2 + L2Dir * (L2Len / static_cast<float>(L2Segs));
						const float R2 = std::max(Params.Trunk.MinTipRadiusCm * 1.4f, BoughR * Lerp(0.56f, 0.28f, T2));
						CurL2 = AddNode(CurL2, P2, L2Dir, 2, L2BId, ETreeChainRole::TrunkOrBranch, Phase, R2, Lerp(0.62f, 0.96f, T2));

						if (s2 == L2Segs - 1 || s2 == L2Segs)
						{
							CanopyOrbHostNodes.push_back(CurL2);
							if (s2 == L2Segs)
							{
								RibbonHostNodes.push_back(CurL2);
							}
						}

						// Terminal L3 spray fan (dense foliage carriers!)
						if (s2 >= L2Segs - 1)
						{
							const int32_t L3Count = Params.bFastPreview ? 1 : (s2 == L2Segs ? 3 : 2);
							const Vec3 L2Side = Vec3::Cross(Vec3(0.0f, 0.0f, 1.0f), L2Dir).Normalized(SideBase);
							for (int32_t tw = 0; tw < L3Count; ++tw)
							{
								const float TwSpread = (L3Count == 1)
									? Random.NextRange(-0.35f, 0.35f)
									: Lerp(-0.88f, 0.88f, static_cast<float>(tw) / static_cast<float>(L3Count - 1)) + Random.NextRange(-0.18f, 0.18f);
								const float TwZ = bFlatCloudPad
									? Random.NextRange(0.05f, 0.28f)
									: (bWeepingTip ? Random.NextRange(-0.42f, 0.08f) : Random.NextRange(0.10f, 0.48f));
								const Vec3 L3Dir = (L2Dir * 0.78f + L2Side * TwSpread + Vec3(0.0f, 0.0f, TwZ)).Normalized();
								const float L3Len = L2Len * Random.NextRange(0.36f, 0.58f);
								const int32_t L3BId = NextBranchId++;
								const Vec3 P3A = P2 + L3Dir * (L3Len * 0.55f);
								const float R3A = std::max(Params.Trunk.MinTipRadiusCm, R2 * 0.52f);
								const int32_t N3A = AddNode(CurL2, P3A, L3Dir, 3, L3BId, ETreeChainRole::TrunkOrBranch, Phase, R3A, 0.90f);
								const Vec3 L3TipDir = (L3Dir + Vec3(0.0f, 0.0f, bWeepingTip ? -0.25f : 0.16f)).Normalized();
								const Vec3 P3B = P3A + L3TipDir * (L3Len * 0.45f);
								AddNode(N3A, P3B, L3TipDir, 3, L3BId, ETreeChainRole::TrunkOrBranch, Phase, std::max(4.0f, Params.Trunk.MinTipRadiusCm * 0.75f), 0.98f);
							}
						}
					}
				}
			};

			if (bIsJianmu)
			{
				// -------------------------------------------------------------
				// XIANXIA CELESTIAL JIANMU: Layered horizontal Immortal Cloud-Pavilion Tiers (凌云仙枝)
				// -------------------------------------------------------------
				const int32_t NumTiers = Clamp(Params.Mythic.CloudTierCount + (Random.NextFloat() < 0.30f ? 1 : 0), 4, 7);
				const float StartTierZFrac = Clamp(Params.Trunk.CrownBaseRatio, 0.28f, 0.44f);
				const float HeroTierAz = Random.NextRange(0.0f, TwoPi);

				for (int32_t tier = 0; tier < NumTiers; ++tier)
				{
					const float TierFrac = static_cast<float>(tier) / static_cast<float>(std::max(1, NumTiers - 1));
					const float HeightFrac = Clamp(Lerp(StartTierZFrac, 0.93f, TierFrac) + Random.NextRange(-0.02f, 0.02f), StartTierZFrac, 0.94f);
					const float TrunkT = Clamp(HeightFrac / TrunkTopFrac, 0.25f, 0.99f);
					const int32_t StepIdx = Clamp(static_cast<int32_t>(std::round(TrunkT * static_cast<float>(TrunkSteps))), 3, TrunkSteps);

					// Classic soaring pagoda profile: dramatic wide sweeping lower/mid tiers tapering to regal summit!
					const float PagodaEnvelope = std::pow(std::max(0.24f, 1.0f - TierFrac * 0.66f), 0.82f);
					const int32_t LimbsInTier = (tier == NumTiers - 1) ? 5 : Random.NextIntRange(5, 7);
					const float TierAzOffset = HeroTierAz + static_cast<float>(tier) * GoldenAngleRad;

					for (int32_t b = 0; b < LimbsInTier; ++b)
					{
						const int32_t SIdx = (b + tier) % NumStrands;
						const int32_t AnchorId = StrandNodeIds[static_cast<size_t>(SIdx)][static_cast<size_t>(StepIdx)];
						const Vec3 AnchorPos = Skel.Nodes[static_cast<size_t>(AnchorId)].Position;
						const float AnchorR = Skel.Nodes[static_cast<size_t>(AnchorId)].RadiusCm;

						const float Az = TierAzOffset + (static_cast<float>(b) / static_cast<float>(LimbsInTier)) * TwoPi + Random.NextRange(-0.18f, 0.18f);
						const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
						const Vec3 SideDir(-OutDir.Y, OutDir.X, 0.0f);

						// Heroic asymmetric welcoming immortal limbs (迎客仙枝) on lower & mid tiers!
						const bool bHeroLimb = (b == 0 && tier <= 2);
						const float LimbReach = CrownR * PagodaEnvelope * (bHeroLimb ? Random.NextRange(1.12f, 1.32f) : Random.NextRange(0.72f, 1.06f));
						const int32_t Segs = Params.bFastPreview ? 4 : 6;
						const int32_t BId = NextBranchId++;
						const float Phase = Random.NextFloat();
						const float SnakeSign = (Random.NextFloat() < 0.5f) ? 1.0f : -1.0f;

						int32_t CurP = AnchorId;
						Vec3 CurPos = AnchorPos;
						for (int32_t s = 1; s <= Segs; ++s)
						{
							const float ST = static_cast<float>(s) / static_cast<float>(Segs);
							// Graceful swooping downward-then-skyward Jianmu pavilion curve!
							const float SwoopZ = std::sin(ST * Pi) * (-0.18f) + SmoothStep(0.55f, 1.0f, ST) * 0.36f + Lerp(0.04f, 0.24f, TierFrac);
							const float Serpentine = std::sin(ST * Pi * 1.8f) * 0.22f * SnakeSign;
							const Vec3 StepDir = (OutDir + SideDir * Serpentine + Vec3(0.0f, 0.0f, SwoopZ)).Normalized();
							CurPos = CurPos + StepDir * (LimbReach / static_cast<float>(Segs));
							const float LimbR = std::max(Params.Trunk.MinTipRadiusCm * 1.8f, AnchorR * Lerp(0.54f, 0.16f, std::pow(ST, 0.85f)));
							CurP = AddNode(CurP, CurPos, StepDir, 1, BId, ETreeChainRole::TrunkOrBranch, Phase, LimbR, Lerp(0.55f, 0.96f, ST));

							if (s >= 3)
							{
								RibbonHostNodes.push_back(CurP);
								EmitCanopyFanFork(CurP, StepDir, LimbR, LimbReach * Lerp(0.32f, 0.44f, ST), Phase, /*bFlatCloudPad=*/true, /*bWeepingTip=*/false);
							}
						}
					}
				}

				// Celestial crown pagoda apex cap rising from the summit of the braided dragon spire
				{
					const int32_t ApexStrand = 0;
					const int32_t TopId = StrandNodeIds[static_cast<size_t>(ApexStrand)].back();
					const Vec3 TopPos = Skel.Nodes[static_cast<size_t>(TopId)].Position;
					const float TopR = Skel.Nodes[static_cast<size_t>(TopId)].RadiusCm;
					for (int32_t k = 0; k < 5; ++k)
					{
						const float Az = HeroTierAz + static_cast<float>(k) * (TwoPi / 5.0f);
						const Vec3 Dir = (Vec3(std::cos(Az), std::sin(Az), 0.72f)).Normalized();
						const int32_t BId = NextBranchId++;
						const float Phase = Random.NextFloat();
						const Vec3 P1 = TopPos + Dir * (TreeH * 0.065f);
						const int32_t N1 = AddNode(TopId, P1, Dir, 1, BId, ETreeChainRole::TrunkOrBranch, Phase, TopR * 0.55f, 0.96f);
						EmitCanopyFanFork(N1, Dir, TopR * 0.50f, CrownR * 0.24f, Phase, /*bFlatCloudPad=*/true, /*bWeepingTip=*/false);
					}
				}
			}
			else
			{
				// -------------------------------------------------------------
				// GOLDEN ERDTREE / IMMORTAL SPIRIT PEACH / ASTRAL SPIRIT WORLD TREE
				// Grand vaulted primary scaffold boughs + lofty central crown dome!
				// -------------------------------------------------------------
				const int32_t OuterBoughCount = Params.bFastPreview
					? 9
					: (bIsErdtree ? Random.NextIntRange(14, 17) : (bIsPeach ? Random.NextIntRange(13, 16) : Random.NextIntRange(14, 18)));
				const float BoughBaseAz = StrandBaseAz + Random.NextRange(0.0f, TwoPi);
				const bool bWeepingOuter = (bIsPeach || bIsAstral);

				// 3A. Lower-to-upper sweeping perimeter vault boughs
				for (int32_t b = 0; b < OuterBoughCount; ++b)
				{
					const float BF = static_cast<float>(b) / static_cast<float>(std::max(1, OuterBoughCount - 1));
					const int32_t SIdx = b % NumStrands;
					const float AttachT = Clamp(Lerp(bIsPeach ? 0.62f : 0.68f, 1.0f, BF) + Random.NextRange(-0.04f, 0.04f), 0.58f, 1.0f);
					const int32_t StepIdx = Clamp(static_cast<int32_t>(std::round(AttachT * static_cast<float>(TrunkSteps))), 4, TrunkSteps);
					const int32_t AnchorId = StrandNodeIds[static_cast<size_t>(SIdx)][static_cast<size_t>(StepIdx)];
					const Vec3 AnchorPos = Skel.Nodes[static_cast<size_t>(AnchorId)].Position;
					const float AnchorR = Skel.Nodes[static_cast<size_t>(AnchorId)].RadiusCm;

					const float Az = BoughBaseAz + static_cast<float>(b) * GoldenAngleRad + Random.NextRange(-0.16f, 0.16f);
					const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
					const Vec3 SideDir(-OutDir.Y, OutDir.X, 0.0f);

					const float ReachScale = Lerp(1.06f, 0.72f, BF) * Random.NextRange(0.84f, 1.16f);
					const float LimbLen = CrownR * ReachScale;
					const int32_t Segs = Params.bFastPreview ? 4 : 6;
					const int32_t BId = NextBranchId++;
					const float Phase = Random.NextFloat();
					const float CurveSign = (Random.NextFloat() < 0.5f) ? 1.0f : -1.0f;

					int32_t CurP = AnchorId;
					Vec3 CurPos = AnchorPos;
					for (int32_t s = 1; s <= Segs; ++s)
					{
						const float ST = static_cast<float>(s) / static_cast<float>(Segs);
						float PitchZ = 0.0f;
						if (bIsErdtree)
						{
							// Soaring Gothic cathedral vaulting boughs lifting into a majestic golden dome!
							PitchZ = Lerp(0.68f, 0.20f, ST) + Lerp(0.0f, 0.28f, BF);
						}
						else if (bIsPeach)
						{
							// Wide romantic umbrella-arch sweeping outward then gently weeping at outer blossom tips
							PitchZ = Lerp(0.56f, -0.22f, std::pow(ST, 1.15f)) + Lerp(0.0f, 0.22f, BF);
						}
						else
						{
							// Astral Crystal World Tree: soaring fountain arches cascading downward into starlight veil!
							PitchZ = Lerp(0.76f, -0.34f, std::pow(ST, 1.10f)) + Lerp(0.0f, 0.24f, BF);
						}

						const float SideWiggle = std::sin(ST * Pi * 1.6f) * 0.18f * CurveSign;
						const Vec3 StepDir = (OutDir + SideDir * SideWiggle + Vec3(0.0f, 0.0f, PitchZ)).Normalized();
						CurPos = CurPos + StepDir * (LimbLen / static_cast<float>(Segs));
						const float LimbR = std::max(Params.Trunk.MinTipRadiusCm * 1.8f, AnchorR * Lerp(0.76f, 0.20f, std::pow(ST, 0.85f)));
						CurP = AddNode(CurP, CurPos, StepDir, 1, BId, ETreeChainRole::TrunkOrBranch, Phase, LimbR, Lerp(0.55f, 0.96f, ST));

						if (s >= 3)
						{
							RibbonHostNodes.push_back(CurP);
							const bool bWeepHere = bWeepingOuter && (s >= Segs - 1);
							EmitCanopyFanFork(CurP, StepDir, LimbR, LimbLen * Lerp(0.28f, 0.42f, ST), Phase, /*bFlatCloudPad=*/false, bWeepHere);
						}
					}
				}

				// 3B. Central soaring summit crown limbs (guarantees lush domed golden/peach/astral crown with zero bald center!)
				const int32_t SummitCount = Params.bFastPreview ? 4 : 7;
				for (int32_t c = 0; c < SummitCount; ++c)
				{
					const int32_t SIdx = c % NumStrands;
					const int32_t TopId = StrandNodeIds[static_cast<size_t>(SIdx)].back();
					const Vec3 TopPos = Skel.Nodes[static_cast<size_t>(TopId)].Position;
					const float TopR = Skel.Nodes[static_cast<size_t>(TopId)].RadiusCm;

					const float Az = BoughBaseAz + 0.5f + static_cast<float>(c) * (TwoPi / static_cast<float>(SummitCount)) + Random.NextRange(-0.20f, 0.20f);
					const Vec3 OutDir(std::cos(Az), std::sin(Az), 0.0f);
					const float SummitLen = std::max(TreeH * 0.30f, (TreeH - TopPos.Z) * Random.NextRange(0.95f, 1.18f));
					const int32_t BId = NextBranchId++;
					const float Phase = Random.NextFloat();
					const int32_t Segs = Params.bFastPreview ? 3 : 4;

					int32_t CurP = TopId;
					Vec3 CurPos = TopPos;
					for (int32_t s = 1; s <= Segs; ++s)
					{
						const float ST = static_cast<float>(s) / static_cast<float>(Segs);
						const float OutSpread = Lerp(0.32f, 0.72f, ST);
						const Vec3 StepDir = (OutDir * OutSpread + Vec3(0.0f, 0.0f, Lerp(1.15f, 0.55f, ST))).Normalized();
						CurPos = CurPos + StepDir * (SummitLen / static_cast<float>(Segs));
						const float LimbR = std::max(Params.Trunk.MinTipRadiusCm * 1.6f, TopR * Lerp(0.72f, 0.22f, ST));
						CurP = AddNode(CurP, CurPos, StepDir, 1, BId, ETreeChainRole::TrunkOrBranch, Phase, LimbR, Lerp(0.78f, 1.0f, ST));

						if (s >= 2)
						{
							EmitCanopyFanFork(CurP, StepDir, LimbR, CrownR * Lerp(0.24f, 0.34f, ST), Phase, /*bFlatCloudPad=*/false, /*bWeepingTip=*/false);
						}
					}
				}
			}

			// -----------------------------------------------------------------
			// 4. Hanging Luminous Spirit Ribbons / Blossom Waterfalls (ETreeChainRole::MythicSpiritRibbon)
			// -----------------------------------------------------------------
			const int32_t DesiredRibbons = Params.bFastPreview
				? std::max(8, Params.Mythic.HangingSpiritRibbonCount / 3)
				: Clamp(Params.Mythic.HangingSpiritRibbonCount, 0, 120);
			if (DesiredRibbons > 0 && !RibbonHostNodes.empty())
			{
				const float BaseHangLen = std::max(300.0f, Params.Mythic.HangingSpiritRibbonLengthCm);
				const float MinClearanceZ = std::max(260.0f, TreeH * 0.14f);

				for (int32_t r = 0; r < DesiredRibbons; ++r)
				{
					const int32_t HostId = RibbonHostNodes[static_cast<size_t>(Random.NextU32() % static_cast<uint32_t>(RibbonHostNodes.size()))];
					const FTreeNode Host = Skel.Nodes[static_cast<size_t>(HostId)];
					const float MaxHang = std::min(BaseHangLen * Random.NextRange(0.58f, 1.32f), Host.Position.Z - MinClearanceZ);
					if (MaxHang < 240.0f)
					{
						continue;
					}

					const int32_t RibBId = NextBranchId++;
					const float RibPhase = Host.WindPhase01;
					const int32_t Steps = Params.bFastPreview ? 4 : 7;
					const float DriftAz = Random.NextRange(0.0f, TwoPi);
					const Vec3 DriftAxis(std::cos(DriftAz), std::sin(DriftAz), 0.0f);
					const Vec3 DriftPerp(-DriftAxis.Y, DriftAxis.X, 0.0f);
					const float DriftMag = MaxHang * Random.NextRange(0.04f, 0.11f);
					const Vec3 JitterOffset(Random.NextRange(-120.0f, 120.0f), Random.NextRange(-120.0f, 120.0f), -Random.NextRange(10.0f, 65.0f));
					const float BaseRibR = Clamp(TreeH * 0.0022f, 12.0f, 38.0f) * Random.NextRange(0.75f, 1.25f);

					int32_t Prev = HostId;
					Vec3 CurPos = Host.Position;
					for (int32_t st = 1; st <= Steps; ++st)
					{
						const float U = static_cast<float>(st) / static_cast<float>(Steps);
						const Vec3 Sway = DriftAxis * (std::sin(U * Pi * 1.4f) * DriftMag)
							+ DriftPerp * (std::sin(U * Pi * 2.2f) * DriftMag * 0.45f);
						const Vec3 NextPos = Host.Position + JitterOffset * SmoothStep(0.0f, 0.25f, U) + Sway + Vec3(0.0f, 0.0f, -MaxHang * U);
						const float RibR = Lerp(BaseRibR, BaseRibR * 0.22f, std::pow(U, 0.85f));
						Prev = AddNode(Prev, NextPos, (NextPos - CurPos).Normalized(Vec3(0.0f, 0.0f, -1.0f)), 3, RibBId, ETreeChainRole::MythicSpiritRibbon, RibPhase, RibR, Lerp(0.95f, 0.72f, U));
						CurPos = NextPos;
					}
				}
			}

			// -----------------------------------------------------------------
			// 5. Floating & Hanging 3D Spirit Orbs / Jade & Astral Crystals / Immortal Spirit Peaches
			// -----------------------------------------------------------------
			const int32_t DesiredOrbs = Params.bFastPreview
				? std::max(12, Params.Mythic.SpiritOrbCount / 3)
				: Clamp(Params.Mythic.SpiritOrbCount, 0, 260);
			if (DesiredOrbs > 0)
			{
				Skel.SpiritAnchors.reserve(static_cast<size_t>(DesiredOrbs));
				const uint8_t OrbKind = static_cast<uint8_t>(Clamp(Params.Mythic.SpiritOrbStyle, 0, 3));
				const float BaseOrbR = std::max(12.0f, Params.Mythic.SpiritOrbRadiusCm);

				const int32_t SanctuaryCount = std::max(4, DesiredOrbs * 18 / 100);
				const int32_t VortexCount    = std::max(6, DesiredOrbs * 30 / 100);
				const int32_t CanopyCount    = std::max(0, DesiredOrbs - SanctuaryCount - VortexCount);

				// Zone A: Glowing sanctuary orbs / crystals hovering inside the walkable base cathedral arch & hollow cage
				for (int32_t i = 0; i < SanctuaryCount; ++i)
				{
					const float Frac = static_cast<float>(i) / static_cast<float>(std::max(1, SanctuaryCount));
					const float Z = TreeH * Lerp(0.045f, bIsAstral ? 0.34f : 0.22f, Random.NextFloat());
					const float SpineT = Clamp(Z / TrunkTopZ, 0.0f, 1.0f);
					const Vec3 Spine = EvalSpineCenter(SpineT);
					const float Az = StrandBaseAz + Frac * TwoPi * 2.0f + Random.NextRange(-0.45f, 0.45f);
					const float Dist = HollowR * Random.NextRange(0.15f, 1.45f);

					FMythicSpiritAnchor A;
					A.Position = Vec3(Spine.X + std::cos(Az) * Dist, Spine.Y + std::sin(Az) * Dist, Z);
					A.Axis = Vec3(Random.NextRange(-0.18f, 0.18f), Random.NextRange(-0.18f, 0.18f), 1.0f).Normalized();
					A.RadiusCm = BaseOrbR * Random.NextRange(0.85f, 1.65f);
					A.Phase01 = Random.NextFloat();
					A.WindWeight = 0.25f;
					A.Kind = (bIsPeach && i < SanctuaryCount / 2) ? 3u : OrbKind;
					Skel.SpiritAnchors.push_back(A);
				}

				// Zone B: Rising helical spirit-mote / crystal vortex coiling gently around the braided trunk
				for (int32_t i = 0; i < VortexCount; ++i)
				{
					const float Frac = static_cast<float>(i) / static_cast<float>(std::max(1, VortexCount));
					const float Z = TreeH * Lerp(0.14f, 0.78f, Frac);
					const float SpineT = Clamp(Z / TrunkTopZ, 0.0f, 1.0f);
					const Vec3 Spine = EvalSpineCenter(SpineT);
					const float VortexAz = StrandBaseAz + Frac * TwoPi * 3.5f * TwistSign + Random.NextRange(-0.35f, 0.35f);
					const float OrbitR = std::max(EvalRingRadius(SpineT) + BaseR * 0.75f, BaseR * Random.NextRange(1.55f, 2.85f));

					FMythicSpiritAnchor A;
					A.Position = Vec3(Spine.X + std::cos(VortexAz) * OrbitR, Spine.Y + std::sin(VortexAz) * OrbitR, Z);
					A.Axis = Vec3(Random.NextRange(-0.22f, 0.22f), Random.NextRange(-0.22f, 0.22f), 1.0f).Normalized();
					A.RadiusCm = BaseOrbR * Random.NextRange(0.72f, 1.38f);
					A.Phase01 = Random.NextFloat();
					A.WindWeight = 0.42f;
					A.Kind = OrbKind;
					Skel.SpiritAnchors.push_back(A);
				}

				// Zone C: Glowing canopy spirit lanterns / immortal spirit peaches / starlight crystals under boughs
				for (int32_t i = 0; i < CanopyCount; ++i)
				{
					Vec3 AnchorPos;
					float WindW = 0.55f;
					if (!CanopyOrbHostNodes.empty())
					{
						const int32_t HostId = CanopyOrbHostNodes[static_cast<size_t>(Random.NextU32() % static_cast<uint32_t>(CanopyOrbHostNodes.size()))];
						const FTreeNode& H = Skel.Nodes[static_cast<size_t>(HostId)];
						const float DropZ = bIsPeach ? Random.NextRange(90.0f, 340.0f) : Random.NextRange(120.0f, 520.0f);
						AnchorPos = H.Position + Vec3(Random.NextRange(-320.0f, 320.0f), Random.NextRange(-320.0f, 320.0f), -DropZ);
						AnchorPos.Z = std::max(TreeH * 0.18f, AnchorPos.Z);
					}
					else
					{
						const float Az = Random.NextRange(0.0f, TwoPi);
						const float Dist = CrownR * Random.NextRange(0.35f, 0.95f);
						AnchorPos = Vec3(std::cos(Az) * Dist, std::sin(Az) * Dist, TreeH * Random.NextRange(0.45f, 0.85f));
					}

					FMythicSpiritAnchor A;
					A.Position = AnchorPos;
					A.Axis = bIsPeach
						? Vec3(Random.NextRange(-0.12f, 0.12f), Random.NextRange(-0.12f, 0.12f), -1.0f).Normalized()
						: Vec3(Random.NextRange(-0.25f, 0.25f), Random.NextRange(-0.25f, 0.25f), 1.0f).Normalized();
					A.RadiusCm = BaseOrbR * Random.NextRange(0.80f, 1.45f);
					A.Phase01 = Random.NextFloat();
					A.WindWeight = WindW;
					A.Kind = OrbKind;
					Skel.SpiritAnchors.push_back(A);
				}
			}
		}
	} // namespace

	FTreeSkeleton FTreeSkeletonGenerator::Generate(
		const FTreeCoreParams& Params,
		uint64_t Seed,
		const ITreeObstacleQuery* ObstacleQuery)
	{
		FTreeSkeleton Skel;
		Skel.Seed = Seed;
		Skel.ButtressBaseAzRad = static_cast<float>(Seed % 23u) * 0.27318f;

		Rng Random(Seed);
		// Deterministically sample per-seed leaf density multiplier (triangular distribution centered naturally around mean!)
		if (Params.Foliage.FoliageDensityOverrideMultiplier >= 0.0f)
		{
			Skel.LeafDensityMultiplier = Clamp(Params.Foliage.FoliageDensityOverrideMultiplier, 0.0f, 2.5f);
		}
		else if (!Params.Foliage.bGenerateFoliage || Params.Foliage.FoliageDensity <= 0.005f)
		{
			Skel.LeafDensityMultiplier = 0.0f;
		}
		else
		{
			Rng LeafRng(Seed ^ 0x7F4A7C159E3779B9ULL);
			const float MinM = Clamp(std::min(Params.Foliage.FoliageDensityMinMultiplier, Params.Foliage.FoliageDensityMaxMultiplier), 0.25f, 2.0f);
			const float MaxM = Clamp(std::max(Params.Foliage.FoliageDensityMinMultiplier, Params.Foliage.FoliageDensityMaxMultiplier), 0.25f, 2.0f);
			const float TriU = 0.5f * (LeafRng.NextFloat() + LeafRng.NextFloat());
			Skel.LeafDensityMultiplier = Lerp(MinM, MaxM, TriU);
		}

		const float StepLen = std::max(8.0f, Params.Crown.StepLengthCm * (Params.bFastPreview ? 1.25f : 1.0f));
		const float TreeHeight = std::max(160.0f, Params.Trunk.TreeHeightCm);
		const float CrownBaseZ = TreeHeight * Clamp(Params.Trunk.CrownBaseRatio, 0.10f, 0.72f);

		int32_t NextBranchId = 1;

		// =========================================================================
		// DISPATCH SPECIALIZED BOTANICAL ARCHITECTURAL MODELS
		// =========================================================================
		if (Params.Architecture == ETreeArchitectureModel::ExcurrentWhorlConifer
			|| Params.Architecture == ETreeArchitectureModel::TieredGiantConifer)
		{
			BuildExcurrentWhorlConiferSkeleton(Skel, Params, Random, ObstacleQuery, NextBranchId);
		}
		else if (Params.Architecture == ETreeArchitectureModel::TieredCloudPine)
		{
			BuildTieredCloudPineSkeleton(Skel, Params, Random, ObstacleQuery, NextBranchId);
		}
		else if (Params.Architecture == ETreeArchitectureModel::ColossalDragonPine)
		{
			BuildColossalDragonPineSkeleton(Skel, Params, Random, ObstacleQuery, NextBranchId);
		}
		else if (Params.Architecture == ETreeArchitectureModel::FastigiateColumnar)
		{
			BuildFastigiateColumnarSkeleton(Skel, Params, Random, NextBranchId);
		}
		else if (Params.Architecture == ETreeArchitectureModel::FlatTopUmbrella)
		{
			BuildFlatTopUmbrellaSkeleton(Skel, Params, Random, NextBranchId);
		}
		else if (Params.Architecture == ETreeArchitectureModel::PalmRosette)
		{
			BuildPalmRosetteSkeleton(Skel, Params, Random, NextBranchId);
		}
		else if (Params.Architecture == ETreeArchitectureModel::SwollenCandelabra)
		{
			BuildSwollenCandelabraSkeleton(Skel, Params, Random, NextBranchId);
		}
		else if (Params.Architecture == ETreeArchitectureModel::AiryFanDeciduous)
		{
			BuildAiryFanDeciduousSkeleton(Skel, Params, Random, NextBranchId);
		}
		else if (IsMythicWonderArchitecture(Params.Architecture))
		{
			BuildMythicWonderSkeleton(Skel, Params, Random, NextBranchId);
		}
		else
		{
			// Hybrid Multi-Stem / Multi-Lobe Space Colonization + Tropisms
			// (Oak, Japanese Maple, Ancient Banyan, Weeping Willow, Silver Birch, Sakura, Deadwood)
			auto AddNode = [&](int32_t ParentId, const Vec3& Pos, const Vec3& Dir, int32_t Level, int32_t BranchId, float WindPhase) -> int32_t
			{
				FTreeNode Node;
				Node.Id = static_cast<int32_t>(Skel.Nodes.size());
				Node.ParentId = ParentId;
				Node.Position = Pos;
				Node.Direction = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				Node.BranchLevel = std::max(0, std::min(3, Level));
				Node.BranchId = BranchId;
				Node.Role = ETreeChainRole::TrunkOrBranch;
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

			const float TrunkPhase = Random.NextFloat();
			const int32_t RootId = AddNode(-1, Vec3(0.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 0, 0, TrunkPhase);

			// Support 1-3 gracefully diverging stems (e.g. Silver Birch clump, multi-stem Japanese Maple / Banyan)
			const int32_t NumStems = std::max(1, std::min(3, Params.Trunk.MainStemCount));
			Vec3 CrownBasePos(0.0f, 0.0f, CrownBaseZ);
			std::vector<int32_t> UpperStemNodes;

			const float StemAzStart = Random.NextRange(0.0f, TwoPi);
			for (int32_t stem = 0; stem < NumStems; ++stem)
			{
				const int32_t StemBranchId = (stem == 0) ? 0 : NextBranchId++;
				const float StemPhase = (stem == 0) ? TrunkPhase : Random.NextFloat();
				const float StemScaleH = (stem == 0) ? 1.0f : Random.NextRange(0.76f, 0.92f);
				const float TrunkTopTargetZ = std::min(TreeHeight * 0.62f, CrownBaseZ + Params.Crown.CrownHeightCm * 0.28f) * StemScaleH;
				const int32_t TrunkSteps = std::max(4, static_cast<int32_t>(std::ceil(TrunkTopTargetZ / StepLen)));

				const float StemAz = StemAzStart + static_cast<float>(stem) * (TwoPi / static_cast<float>(NumStems)) + Random.NextRange(-0.25f, 0.25f);
				const float StemSpread = (NumStems == 1) ? 0.0f : Random.NextRange(0.14f, 0.26f);
				const Vec3 StemLean(std::cos(StemAz) * StemSpread, std::sin(StemAz) * StemSpread, 0.0f);

				int32_t PrevId = RootId;
				Vec3 CurDir = (Vec3(0.0f, 0.0f, 1.0f) + StemLean).Normalized();
				bool bRecordedCrown = false;

				for (int32_t i = 1; i <= TrunkSteps; ++i)
				{
					const float T = static_cast<float>(i) / static_cast<float>(TrunkSteps);
					const Vec3 PrevPos = Skel.Nodes[static_cast<size_t>(PrevId)].Position;
					const float NoiseScale = 1.0f / std::max(140.0f, TreeHeight * 0.25f);
					const Vec3 Wander(
						Fbm3D(PrevPos * NoiseScale + Vec3(13.7f + stem * 7.1f, 0.0f, 0.0f), 2, static_cast<uint32_t>(Seed & 0xFFFFFFFFu)),
						Fbm3D(PrevPos * NoiseScale + Vec3(0.0f, 29.3f + stem * 5.3f, 0.0f), 2, static_cast<uint32_t>((Seed >> 16) & 0xFFFFFFFFu)),
						0.0f);

					Vec3 TargetDir = CurDir * 0.68f
						+ Vec3(0.0f, 0.0f, 1.0f) * (0.45f + Params.Levels[0].Phototropism * 0.22f)
						+ StemLean * (1.0f - T * 0.55f)
						+ Wander * (Params.Trunk.TrunkGnarliness * 0.62f)
						+ Params.EnvironmentalBias * 0.30f * SmoothStep(0.15f, 1.0f, T);

					if (ObstacleQuery)
					{
						Vec3 PushDir; float PushStr = 0.0f;
						if (ObstacleQuery->QueryObstacleRepulsion(PrevPos + TargetDir.Normalized() * StepLen, StepLen * 1.8f, PushDir, PushStr))
						{
							TargetDir += PushDir * (1.25f * PushStr);
						}
					}

					CurDir = TargetDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
					if (CurDir.Z < 0.28f)
					{
						CurDir.Z = 0.28f;
						CurDir = CurDir.Normalized();
					}

					const Vec3 NextPos = PrevPos + CurDir * StepLen;
					PrevId = AddNode(PrevId, NextPos, CurDir, 0, StemBranchId, StemPhase);

					if (T >= 0.45f)
					{
						UpperStemNodes.push_back(PrevId);
					}
					if (stem == 0 && !bRecordedCrown && NextPos.Z >= CrownBaseZ)
					{
						CrownBasePos = NextPos;
						bRecordedCrown = true;
					}
				}
			}

			// Seed primary Level 1 scaffold boughs radiating outward from upper trunk nodes
			const int32_t NumScaffoldLimbs = std::max(4, std::min(9, static_cast<int32_t>(std::round(4.5f + Params.Levels[1].BranchDensity * 4.0f))));
			float BaseSplitDeg = Clamp(Params.Levels[1].SplitAngleDeg, 16.0f, 82.0f);
			if (Params.Trunk.BranchForm == EBranchFormStyle::FastigiateUpward) BaseSplitDeg = std::min(BaseSplitDeg, 26.0f);
			else if (Params.Trunk.BranchForm == EBranchFormStyle::SweepingHorizontal) BaseSplitDeg = std::max(BaseSplitDeg, 68.0f);
			else if (Params.Trunk.BranchForm == EBranchFormStyle::UmbrellaFlatTop) BaseSplitDeg = Clamp(BaseSplitDeg, 52.0f, 68.0f);
			const float SplitAngle1Rad = DegToRad(BaseSplitDeg);
			const float StartAngleOffset = Random.NextRange(0.0f, TwoPi);

			for (int32_t k = 0; k < NumScaffoldLimbs; ++k)
			{
				const int32_t ParentIdx = UpperStemNodes.empty()
					? (static_cast<int32_t>(Skel.Nodes.size()) - 1)
					: UpperStemNodes[static_cast<size_t>((k * static_cast<int32_t>(UpperStemNodes.size())) / NumScaffoldLimbs)];

				const float Azimuth = StartAngleOffset + static_cast<float>(k) * GoldenAngleRad + Random.NextRange(-0.22f, 0.22f);
				Vec3 LimbDir(
					std::cos(Azimuth) * std::sin(SplitAngle1Rad),
					std::sin(Azimuth) * std::sin(SplitAngle1Rad),
					std::cos(SplitAngle1Rad));
				LimbDir = (LimbDir + Params.EnvironmentalBias * 0.22f).Normalized();

				const int32_t LimbBranchId = NextBranchId++;
				const float LimbPhase = Random.NextFloat();
				int32_t CurLimbParent = ParentIdx;
				const int32_t SeedSegs = Params.bFastPreview ? 2 : 3;
				for (int32_t s = 0; s < SeedSegs; ++s)
				{
					const Vec3 P = Skel.Nodes[static_cast<size_t>(CurLimbParent)].Position;
					LimbDir = (LimbDir + Vec3(0.0f, 0.0f, -Params.Levels[1].GravitropismDroop * 0.16f + Params.Levels[1].Phototropism * 0.12f)).Normalized();
					if (ObstacleQuery)
					{
						Vec3 PushDir; float PushStr = 0.0f;
						if (ObstacleQuery->QueryObstacleRepulsion(P + LimbDir * StepLen, StepLen * 1.5f, PushDir, PushStr))
						{
							LimbDir = (LimbDir + PushDir * (1.25f * PushStr)).Normalized();
						}
					}
					CurLimbParent = AddNode(CurLimbParent, P + LimbDir * StepLen, LimbDir, 1, LimbBranchId, LimbPhase);
				}
			}

			// Multi-Lobe Sub-Crown Space Colonization (natural gaps & volumetric clusters!)
			std::vector<FAttractor> Attractors = BuildMultiLobeAttractorCloud(Params, CrownBasePos, Random, ObstacleQuery);

			const float AttractRadius = std::max(StepLen * 2.0f, Params.Crown.AttractionRadiusCm);
			const float AttractRadiusSq = AttractRadius * AttractRadius;
			const float KillRadius = std::max(StepLen * 0.75f, Params.Crown.KillRadiusCm);
			const float KillRadiusSq = KillRadius * KillRadius;
			const int32_t MaxIters = Params.bFastPreview ? std::max(24, Params.Crown.MaxIterations / 2) : std::max(20, Params.Crown.MaxIterations);
			const int32_t MaxNodes = Params.bFastPreview ? 700 : 2200;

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
					if (!Attr.bAlive) continue;
					++AliveAttractors;

					int32_t BestNode = -1;
					float BestDistSq = AttractRadiusSq;

					NodeGrid.QueryNeighborhood(Attr.Position, [&](int32_t NodeIdx)
					{
						const FTreeNode& Cand = Skel.Nodes[static_cast<size_t>(NodeIdx)];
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

				if (AliveAttractors == 0) break;

				int32_t AddedThisIter = 0;
				const float Progress01 = static_cast<float>(Iter) / static_cast<float>(MaxIters);

				for (size_t NodeIdx = 0; NodeIdx < CurNodeCount; ++NodeIdx)
				{
					if (PullCount[NodeIdx] <= 0 || static_cast<int32_t>(Skel.Nodes.size()) >= MaxNodes) continue;
					const FTreeNode ParentCopy = Skel.Nodes[NodeIdx];
					if (ParentCopy.Children.size() >= 3) continue;

					const Vec3 AvgPull = (PullAccum[NodeIdx] / static_cast<float>(PullCount[NodeIdx])).Normalized();
					const int32_t CurLevel = std::min(3, ParentCopy.BranchLevel);
					const FBranchLevelCoreParams& LP = Params.Levels[static_cast<size_t>(CurLevel)];

					Vec3 OutwardRadial(ParentCopy.Position.X - CrownBasePos.X, ParentCopy.Position.Y - CrownBasePos.Y, 0.0f);
					OutwardRadial = OutwardRadial.Normalized(Vec3(0.0f, 0.0f, 0.0f));
					const Vec3 PhotoVec = (Vec3(0.0f, 0.0f, 0.85f) + OutwardRadial * 0.45f).Normalized();

					const float DroopFactor = LP.GravitropismDroop * (1.0f - Progress01 * 0.45f);
					float TipCurl = (Params.Architecture == ETreeArchitectureModel::PendulousWeeping || Params.Trunk.BranchForm == EBranchFormStyle::DroopingArch)
						? -0.25f
						: (LP.TipUpwardBias * SmoothStep(0.35f, 1.0f, Progress01));
					if (Params.Trunk.BranchForm == EBranchFormStyle::FastigiateUpward) TipCurl = 0.55f;
					else if (Params.Trunk.BranchForm == EBranchFormStyle::CandelabraStubby) TipCurl = 0.42f;
					const Vec3 GravityVec(0.0f, 0.0f, TipCurl - DroopFactor);

					Vec3 Avoidance(0.0f, 0.0f, 0.0f);
					const float AvoidRadius = StepLen * 1.15f;
					const float AvoidRadiusSq = AvoidRadius * AvoidRadius;
					NodeGrid.QueryNeighborhood(ParentCopy.Position + AvgPull * StepLen, [&](int32_t OtherIdx)
					{
						if (OtherIdx == ParentCopy.Id || OtherIdx == ParentCopy.ParentId) return;
						const FTreeNode& Other = Skel.Nodes[static_cast<size_t>(OtherIdx)];
						if (Other.BranchId == ParentCopy.BranchId) return;
						const Vec3 Diff = (ParentCopy.Position + AvgPull * StepLen) - Other.Position;
						const float DSq = Diff.LengthSq();
						if (DSq > Epsilon && DSq < AvoidRadiusSq)
						{
							Avoidance += Diff.Normalized() * (1.0f - std::sqrt(DSq) / AvoidRadius);
						}
					});

					Vec3 GrowDir = AvgPull * 0.62f
						+ ParentCopy.Direction * 0.25f
						+ PhotoVec * (LP.Phototropism * 0.25f)
						+ GravityVec * 0.28f
						+ Params.EnvironmentalBias * 0.16f
						+ Avoidance * 0.24f
						+ Random.NextUnitSphere() * 0.07f;

					if (ObstacleQuery)
					{
						Vec3 PushDir; float PushStr = 0.0f;
						if (ObstacleQuery->QueryObstacleRepulsion(ParentCopy.Position + GrowDir.Normalized() * StepLen, StepLen * 1.5f, PushDir, PushStr))
						{
							GrowDir += PushDir * (1.45f * PushStr);
						}
					}

					GrowDir = GrowDir.Normalized(ParentCopy.Direction);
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

					bool bTooClose = false;
					for (int32_t ExistingChild : ParentCopy.Children)
					{
						if ((Skel.Nodes[static_cast<size_t>(ExistingChild)].Position - NewPos).LengthSq() < (StepLen * 0.30f) * (StepLen * 0.30f))
						{
							bTooClose = true;
							break;
						}
					}
					if (bTooClose) continue;

					const int32_t NewId = AddNode(ParentCopy.Id, NewPos, GrowDir, ChildLevel, ChildBranchId, ChildWindPhase);
					NodeGrid.Insert(NewId, NewPos);
					++AddedThisIter;
				}
				if (AddedThisIter == 0) break;
			}

			// Fine outer twig enrichment — species-differentiated L2/L3 filigree (skip bare weathered deadwood snags)
			if (Params.Architecture != ETreeArchitectureModel::WeatheredDeadwood)
			{
				const size_t BaseCount = Skel.Nodes.size();
				const float SecondaryDensity = Clamp(Params.Levels[2].BranchDensity, 0.0f, 2.0f);
				const float TwigDensity = Clamp(Params.Levels[3].BranchDensity, 0.0f, 2.0f);
				const float TwigSplitRad = DegToRad(Clamp(Params.Levels[3].SplitAngleDeg, 15.0f, 75.0f));
				const float BaseTwigLen = StepLen * 0.64f;
				const int32_t TwigBudget = Params.bFastPreview ? 360 : 1250;
				const bool bWeepingTwigs = (Params.Architecture == ETreeArchitectureModel::MultiStemSlender
					|| Params.Architecture == ETreeArchitectureModel::PendulousWeeping);

				for (size_t i = 0; i < BaseCount; ++i)
				{
					if (static_cast<int32_t>(Skel.Nodes.size()) >= MaxNodes + TwigBudget) break;
					const FTreeNode Host = Skel.Nodes[i];
					if (Host.BranchLevel < 1 || Host.BranchLevel > 3) continue;
					if (Host.BranchLevel == 3 && (TwigDensity < 0.90f || !Host.Children.empty())) continue;

					const float HostProbScale = (Host.BranchLevel == 1)
						? (SecondaryDensity * 0.32f)
						: ((Host.BranchLevel == 2) ? (TwigDensity * 0.52f) : ((TwigDensity - 0.72f) * 0.52f));
					if (Host.Children.size() >= 3 || Random.NextFloat() > HostProbScale * (Params.bFastPreview ? 0.45f : 1.0f)) continue;

					// Species-tailored twig fork multiplicity (Birch / Willow / Maple / Sakura produce rich fine sprays!)
					const int32_t MaxForks = (!Params.bFastPreview && TwigDensity >= 1.25f && Host.BranchLevel == 2)
						? 3
						: ((!Params.bFastPreview && TwigDensity >= 0.85f && Host.BranchLevel == 2) ? 2 : 1);
					const int32_t ForkCount = Random.NextIntRange(1, MaxForks);

					Vec3 T, B;
					BuildOrthonormalBasis(Host.Direction, T, B);
					const float BaseAz = Random.NextRange(0.0f, TwoPi);

					for (int32_t fk = 0; fk < ForkCount; ++fk)
					{
						if (static_cast<int32_t>(Skel.Nodes.size()) >= MaxNodes + TwigBudget) break;
						const float Az = BaseAz + static_cast<float>(fk) * GoldenAngleRad + Random.NextRange(-0.28f, 0.28f);
						const Vec3 Side = (T * std::cos(Az) + B * std::sin(Az)).Normalized();
						const float VerticalMod = bWeepingTwigs
							? Random.NextRange(-0.52f, -0.14f) // delicate gracefully drooping Birch & Willow whips!
							: (Params.Levels[3].TipUpwardBias * 0.34f - Params.Levels[3].GravitropismDroop * 0.18f);
						// Slightly gentler fork angles so twigs flow organically forward instead of stiff 90° Tinkertoy pegs
						const float SplitMod = TwigSplitRad * Random.NextRange(0.58f, 0.96f);
						Vec3 TwigDir = (Host.Direction * std::cos(SplitMod) + Side * std::sin(SplitMod) + Vec3(0.0f, 0.0f, VerticalMod * 0.65f)).Normalized();
						const float SegLenBase = BaseTwigLen * Random.NextRange(0.52f, 0.86f) * (Host.BranchLevel == 3 ? 0.72f : 1.0f);

						const int32_t TwigBranchId = NextBranchId++;
						// Inherit parent branch wind phase so twig root stays 100% bolted in wind!
						const float TwigPhase = Host.WindPhase01;
						const int32_t TwigSegs = Params.bFastPreview ? 1 : (Random.NextFloat() < std::min(0.92f, 0.48f + TwigDensity * 0.32f) ? 3 : 2);
						int32_t CurTwigParent = Host.Id;
						Vec3 CurTwigPos = Host.Position;
						const Vec3 CurveDrift = Random.NextUnitSphere() * 0.12f;

						for (int32_t ts = 0; ts < TwigSegs; ++ts)
						{
							const float SegT = static_cast<float>(ts) / static_cast<float>(std::max(1, TwigSegs - 1));
							const float CurLen = SegLenBase * Lerp(1.0f, 0.62f, SegT);
							if (ts > 0)
							{
								const float ArcBias = bWeepingTwigs
									? Lerp(-0.22f, -0.58f, SegT)
									: (VerticalMod * Lerp(0.65f, 1.15f, SegT));
								TwigDir = (TwigDir + Vec3(0.0f, 0.0f, ArcBias * 0.45f) + CurveDrift + Random.NextUnitSphere() * 0.14f).Normalized();
							}
							const Vec3 NextP = CurTwigPos + TwigDir * CurLen;
							CurTwigParent = AddNode(CurTwigParent, NextP, TwigDir, 3, TwigBranchId, TwigPhase);
							CurTwigPos = NextP;

							// Fine tertiary sub-fork on high-twig species (Birch, Willow, Maple, Sakura, Oak)
							if (!Params.bFastPreview && ts == 1 && TwigDensity >= 1.05f && Random.NextFloat() < (TwigDensity - 0.78f) * 0.68f)
							{
								const Vec3 ForkSide = Vec3::Cross(TwigDir, Side).Normalized(Side);
								const float SubForkSign = (Random.NextFloat() < 0.5f ? 0.46f : -0.46f);
								Vec3 SubDir = (TwigDir * 0.80f + ForkSide * SubForkSign + Vec3(0.0f, 0.0f, VerticalMod * 0.60f)).Normalized();
								const Vec3 SP1 = CurTwigPos + SubDir * (SegLenBase * 0.62f);
								const int32_t SN1 = AddNode(CurTwigParent, SP1, SubDir, 3, NextBranchId++, TwigPhase);
								if (Random.NextFloat() < 0.65f)
								{
									SubDir = (SubDir + Vec3(0.0f, 0.0f, VerticalMod * 0.55f) + Random.NextUnitSphere() * 0.12f).Normalized();
									AddNode(SN1, SP1 + SubDir * (SegLenBase * 0.48f), SubDir, 3, NextBranchId - 1, TwigPhase);
								}
							}
						}
					}
				}
			}
		}

		// =========================================================================
		// ORGANIC SPLINE SMOOTHING (eliminates angular polyline bends!)
		// (Skip shrinking analytically curved Mythic Wonder braided helices & arches)
		// =========================================================================
		if (!IsMythicWonderArchitecture(Params.Architecture))
		{
			SmoothSkeletonChains(Skel);
		}

		// =========================================================================
		// COMPUTE CANOPY BOUNDS, LIGHT EXPOSURE & SELF-PRUNING
		// =========================================================================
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

		FSpatialHashGrid OcclusionGrid(StepLen * 2.5f);
		for (const FTreeNode& N : Skel.Nodes)
		{
			if (N.BranchLevel >= 1) OcclusionGrid.Insert(N.Id, N.Position);
		}

		for (FTreeNode& N : Skel.Nodes)
		{
			N.bIsTerminalTip = N.Children.empty();
			const float Radial01 = Saturate((N.Position - Skel.CanopyCenter).Length() / std::max(1.0f, Skel.CanopyRadiusCm));
			const float Height01 = Saturate((N.Position.Z - CrownBaseZ) / std::max(1.0f, TreeHeight - CrownBaseZ));

			int32_t OverhangCount = 0;
			OcclusionGrid.QueryNeighborhood(N.Position + Vec3(0.0f, 0.0f, StepLen * 1.5f), [&](int32_t OtherIdx)
			{
				if (OtherIdx == N.Id) return;
				const FTreeNode& Other = Skel.Nodes[static_cast<size_t>(OtherIdx)];
				if (Other.Position.Z > N.Position.Z + StepLen * 0.35f)
				{
					const float Dx = Other.Position.X - N.Position.X;
					const float Dy = Other.Position.Y - N.Position.Y;
					if (Dx * Dx + Dy * Dy < (StepLen * 2.2f) * (StepLen * 2.2f)) ++OverhangCount;
				}
			});

			const float ShadowOcclusion = Saturate(static_cast<float>(OverhangCount) / 9.0f);
			// Deeper interior shadow contrast -> rich 3D volumetric crown depth!
			N.LightExposure = Saturate(0.18f + 0.52f * Radial01 + 0.34f * Height01 - 0.60f * ShadowOcclusion);
		}

		// Self-pruning pass on dead interior shaded L3 twigs
		std::vector<uint8_t> RemovedMask(Skel.Nodes.size(), 0);
		if (Params.SelfPruningStrength > 0.05f)
		{
			const float PruneThresh = Params.SelfPruningStrength * 0.34f;
			for (int32_t i = static_cast<int32_t>(Skel.Nodes.size()) - 1; i >= 0; --i)
			{
				const FTreeNode& N = Skel.Nodes[static_cast<size_t>(i)];
				if (N.BranchLevel >= 3 && N.Children.empty() && N.LightExposure < PruneThresh)
				{
					RemovedMask[static_cast<size_t>(i)] = 1;
				}
			}
			for (FTreeNode& N : Skel.Nodes)
			{
				if (RemovedMask[static_cast<size_t>(N.Id)]) continue;
				N.Children.erase(
					std::remove_if(N.Children.begin(), N.Children.end(),
						[&](int32_t C) { return RemovedMask[static_cast<size_t>(C)] != 0; }),
					N.Children.end());
				N.bIsTerminalTip = N.Children.empty();
			}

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
				for (int32_t& C : N.Children) C = OldToNew[static_cast<size_t>(C)];
				N.bIsTerminalTip = N.Children.empty();
			}
			Skel.Nodes = std::move(CompactNodes);
		}

		// =========================================================================
		// EXACT DA VINCI / MURRAY PIPE MODEL RADIUS SOLVER (Primary Tree Skeleton)
		// (Skip overwriting smooth ringed Palm trunk, sculpted Baobab bottle-candelabra, & colossal Mythic Wonder radii!)
		// =========================================================================
		if (Params.Architecture != ETreeArchitectureModel::PalmRosette
			&& Params.Architecture != ETreeArchitectureModel::SwollenCandelabra
			&& !IsMythicWonderArchitecture(Params.Architecture))
		{
			const float PipeExp = Clamp(Params.Trunk.PipeModelExponent, 1.8f, 2.6f);
			const float InvPipeExp = 1.0f / PipeExp;
			const float BaseTipR = std::max(0.28f, Params.Trunk.MinTipRadiusCm);

			for (int32_t i = static_cast<int32_t>(Skel.Nodes.size()) - 1; i >= 0; --i)
			{
				FTreeNode& N = Skel.Nodes[static_cast<size_t>(i)];
				if (N.Children.empty())
				{
					N.RadiusCm = BaseTipR * (N.BranchLevel <= 1 ? 1.40f : (N.BranchLevel == 2 ? 1.10f : 1.0f));
				}
				else
				{
					double AreaPowerSum = 0.0;
					for (int32_t CId : N.Children)
					{
						AreaPowerSum += std::pow(static_cast<double>(Skel.Nodes[static_cast<size_t>(CId)].RadiusCm), static_cast<double>(PipeExp));
					}
					N.RadiusCm = static_cast<float>(std::pow(AreaPowerSum, static_cast<double>(InvPipeExp)));
				}
			}

			if (!Skel.Nodes.empty() && Skel.Nodes[0].RadiusCm > Epsilon)
			{
				const float UniformScale = std::max(0.20f, Params.Trunk.BaseRadiusCm / Skel.Nodes[0].RadiusCm);
				for (FTreeNode& N : Skel.Nodes)
				{
					N.RadiusCm = std::max(0.22f, N.RadiusCm * UniformScale);
				}
			}

			// Verify Da Vinci conservation across all primary multi-child forks
			float MaxRelErr = 0.0f;
			for (const FTreeNode& N : Skel.Nodes)
			{
				if (N.Role == ETreeChainRole::TrunkOrBranch && N.Children.size() >= 2)
				{
					double ChildSum = 0.0;
					for (int32_t CId : N.Children)
					{
						ChildSum += std::pow(static_cast<double>(Skel.Nodes[static_cast<size_t>(CId)].RadiusCm), static_cast<double>(PipeExp));
					}
					const double ParentPow = std::pow(static_cast<double>(N.RadiusCm), static_cast<double>(PipeExp));
					if (ParentPow > 1e-6)
					{
						MaxRelErr = std::max(MaxRelErr, static_cast<float>(std::fabs(ParentPow - ChildSum) / ParentPow));
					}
				}
			}
			Skel.PipeConservationMaxRelativeError = MaxRelErr;
		}
		else
		{
			Skel.PipeConservationMaxRelativeError = 0.0f;
		}

		// =========================================================================
		// APPEND SPECIALIZED ARCHITECTURAL FEATURES (3D Surface Roots, Banyan Aerial Roots, Willow Curtains)
		// (Mythic Wonders build their own vaulted root cathedral arches & dragon-claw roots directly)
		// =========================================================================
		if (!IsMythicWonderArchitecture(Params.Architecture))
		{
			Append3DSurfaceRoots(Skel, Params, Random, NextBranchId);
			AppendBanyanAerialRoots(Skel, Params, Random, NextBranchId);
			AppendWeepingWillowCurtains(Skel, Params, Random, NextBranchId);
		}

		// Re-expand total skeleton bounds to cover sprawling surface roots, arches & ribbons
		for (const FTreeNode& N : Skel.Nodes)
		{
			Skel.Bounds.Expand(N.Position);
		}
		for (const FMythicSpiritAnchor& Anchor : Skel.SpiritAnchors)
		{
			Skel.Bounds.Expand(Anchor.Position);
		}

		// =========================================================================
		// EXTRACT CONTIGUOUS BRANCH CHAINS & TAG INTERIOR TWIGS FOR SEMANTIC LOD1
		// =========================================================================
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
				Chain.Role = N.Role;
				Chain.ParentNodeId = N.ParentId;
				Chain.ParentBranchId = (N.ParentId >= 0) ? Skel.Nodes[static_cast<size_t>(N.ParentId)].BranchId : -1;
				Chain.WindPhase01 = N.WindPhase01;
				if (N.ParentId >= 0)
				{
					Chain.NodeIds.push_back(N.ParentId);
				}
				Chain.NodeIds.push_back(N.Id);
				Skel.Chains.push_back(std::move(Chain));

				if (N.Role == ETreeChainRole::SurfaceRoot) ++Skel.SurfaceRootChainCount;
				else if (N.Role == ETreeChainRole::AerialPropRoot) ++Skel.AerialRootChainCount;
				else if (N.Role == ETreeChainRole::WeepingCurtain) ++Skel.WeepingCurtainChainCount;
				else if (N.Role == ETreeChainRole::PalmFrond) ++Skel.PalmFrondChainCount;
				else if (N.Role == ETreeChainRole::MythicRootArch) ++Skel.MythicRootArchChainCount;
				else if (N.Role == ETreeChainRole::MythicSpiritRibbon) ++Skel.MythicSpiritRibbonChainCount;
			}
			else
			{
				Skel.Chains[static_cast<size_t>(It->second)].NodeIds.push_back(N.Id);
			}
		}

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
					TotalLen += (N.Position - Skel.Nodes[static_cast<size_t>(Chain.NodeIds[k - 1])].Position).Length();
				}
				MaxR = std::max(MaxR, N.RadiusCm);
				LightSum += N.LightExposure;
			}
			Chain.TotalLengthCm = TotalLen;
			Chain.MaxRadiusCm = MaxR;
			Chain.AvgLightExposure = Chain.NodeIds.empty() ? 1.0f : (LightSum / static_cast<float>(Chain.NodeIds.size()));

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

			if (Chain.Role == ETreeChainRole::TrunkOrBranch && Chain.BranchLevel >= 3)
			{
				InteriorTwigCandidates.push_back(c);
			}
		}

		// =========================================================================
		// COHERENT HIERARCHICAL WIND PROPAGATION (Top-Down BFS/Parent Order)
		// Guarantees zero detachment between trunk -> limb -> secondary -> twig -> leaf!
		// =========================================================================
		for (FTreeNode& N : Skel.Nodes)
		{
			if (N.Role == ETreeChainRole::SurfaceRoot || N.Role == ETreeChainRole::MythicRootArch)
			{
				N.BranchWindWeight = 0.0f;
				continue;
			}
			if (N.ParentId < 0)
			{
				N.BranchWindWeight = 0.0f;
				continue;
			}
			const FTreeNode& Parent = Skel.Nodes[static_cast<size_t>(N.ParentId)];
			if (N.Role == ETreeChainRole::AerialPropRoot)
			{
				N.WindPhase01 = Parent.WindPhase01;
				N.BranchWindWeight = Parent.BranchWindWeight + std::sin(N.BranchNormalizedT * Pi) * 0.28f;
				continue;
			}
			if (N.Role == ETreeChainRole::WeepingCurtain || N.Role == ETreeChainRole::MythicSpiritRibbon)
			{
				// Root of curtain/ribbon stays glued to host bough; tip sways gracefully as a pendulum!
				N.WindPhase01 = Parent.WindPhase01;
				N.BranchWindWeight = Saturate(Parent.BranchWindWeight + std::pow(N.BranchNormalizedT, 1.25f) * 0.45f);
				continue;
			}
			if (N.Role == ETreeChainRole::PalmFrond)
			{
				N.BranchWindWeight = Saturate(std::pow(N.BranchNormalizedT, 1.25f) * 0.92f);
				continue;
			}
			if (N.BranchLevel == 0)
			{
				N.BranchWindWeight = 0.0f;
			}
			else if (N.BranchLevel == 1)
			{
				N.BranchWindWeight = Saturate(std::pow(N.BranchNormalizedT, 1.35f) * 0.50f);
			}
			else if (N.BranchLevel == 2)
			{
				N.WindPhase01 = Parent.WindPhase01;
				N.BranchWindWeight = Saturate(Parent.BranchWindWeight + std::pow(N.BranchNormalizedT, 1.30f) * 0.28f);
			}
			else
			{
				N.WindPhase01 = Parent.WindPhase01;
				N.BranchWindWeight = Saturate(Parent.BranchWindWeight + std::pow(N.BranchNormalizedT, 1.25f) * 0.22f);
			}
		}

		// Sync each chain's WindPhase01 to its first owned node so Bark & attached Leaves match exactly
		for (FTreeBranchChain& Chain : Skel.Chains)
		{
			if (!Chain.NodeIds.empty())
			{
				const size_t FirstOwned = (Chain.ParentNodeId >= 0 && Chain.NodeIds.size() > 1) ? 1u : 0u;
				Chain.WindPhase01 = Skel.Nodes[static_cast<size_t>(Chain.NodeIds[FirstOwned])].WindPhase01;
			}
		}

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
