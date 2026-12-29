#include "Core/TreeMeshBuilder.h"

#include <algorithm>
#include <cmath>

namespace PFT
{
	namespace
	{
		struct FRingSample
		{
			Vec3 Center;
			Vec3 Tangent;
			Vec3 FrameRight;
			Vec3 FrameForward;
			float RadiusCm = 1.0f;
			float ArcLengthCm = 0.0f;
			float BranchT = 0.0f;
			float TreeHeight01 = 0.0f;
			float CanopyRadial01 = 0.0f;
			float LightExposure = 1.0f;
			float BranchWindWeight = 0.0f;
			float CollarFlare = 1.0f;
			float CollarNormalBlend = 0.0f;
			Vec3 ParentNormalHint{0.0f, 0.0f, 1.0f};
			bool bIsRootZone = false;
			bool bIsRootSkirt = false;
		};

		float ComputeTriangleArea(const Vec3& A, const Vec3& B, const Vec3& C)
		{
			return 0.5f * Vec3::Cross(B - A, C - A).Length();
		}

		/** Append one tubular branch, 3D surface root, or Banyan aerial prop root chain with smooth parallel-transport frames */
		void AppendBranchChainMesh(
			FTreeMeshSection& BarkSection,
			const FTreeSkeleton& Skeleton,
			const FTreeBranchChain& Chain,
			const FTreeCoreParams& Params,
			int32_t RadialSegments,
			int32_t AxialStride,
			uint32_t NoiseSeed)
		{
			if (Chain.NodeIds.size() < 2)
			{
				return;
			}

			const int32_t Segs = std::max(3, RadialSegments);
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const float FlareHeightCm = TreeHeight * Clamp(Params.Root.FlareHeightRatio, 0.05f, 0.50f);
			const float MossHeightCm = TreeHeight * Clamp(Params.Trunk.BarkMossHeightRatio, 0.05f, 0.85f);
			const float TwistTotalRad = DegToRad(Params.Trunk.TrunkTwistDeg);
			const float UVVScale = Params.Trunk.BarkUVTilingPerMeter * 0.01f;

			const bool bIsSurfaceRoot = (Chain.Role == ETreeChainRole::SurfaceRoot);
			const bool bIsMythicRootArch = (Chain.Role == ETreeChainRole::MythicRootArch);
			const bool bIsAerialRoot = (Chain.Role == ETreeChainRole::AerialPropRoot);
			const bool bIsPrimaryTrunk = (Chain.Role == ETreeChainRole::TrunkOrBranch && Chain.BranchLevel == 0 && Chain.ParentNodeId < 0);
			const bool bIsSecondaryGroundStem = (Chain.Role == ETreeChainRole::TrunkOrBranch && Chain.BranchLevel == 0 && Chain.ParentNodeId >= 0
				&& Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[0])].Position.Z < 25.0f);
			const bool bIsTrunk = bIsPrimaryTrunk || bIsSecondaryGroundStem;

			// 1. Collect axial ring samples
			std::vector<FRingSample> Rings;
			Rings.reserve(Chain.NodeIds.size() + 6);

			if (bIsTrunk && Params.Root.bEnableRootFlare && Params.Root.TerrainRootExtensionCm > 1.0f)
			{
				const size_t RootIdx = bIsSecondaryGroundStem ? 1u : 0u;
				const FTreeNode& RootNode = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[std::min(RootIdx, Chain.NodeIds.size() - 1)])];
				const float SlopeRad = DegToRad(Clamp(Params.Root.TerrainSlopeDegrees, 0.0f, 55.0f));
				const float ExtraSlopeDrop = std::tan(SlopeRad) * RootNode.RadiusCm * Params.Root.FlareRadiusMultiplier;
				const float SkirtDepth = Params.Root.TerrainRootExtensionCm + ExtraSlopeDrop;
				const int32_t SkirtRings = Params.bFastPreview ? 2 : 3;

				for (int32_t r = SkirtRings; r >= 1; --r)
				{
					const float Frac = static_cast<float>(r) / static_cast<float>(SkirtRings);
					FRingSample S;
					S.Center = Vec3(RootNode.Position.X, RootNode.Position.Y, std::min(0.0f, RootNode.Position.Z)) - Vec3(0.0f, 0.0f, SkirtDepth * Frac);
					S.Tangent = Vec3(0.0f, 0.0f, 1.0f);
					S.RadiusCm = RootNode.RadiusCm * Lerp(1.0f, 1.15f, Frac);
					S.ArcLengthCm = -SkirtDepth * Frac;
					S.BranchT = 0.0f;
					S.TreeHeight01 = 0.0f;
					S.CanopyRadial01 = Saturate((S.Center - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm));
					S.LightExposure = 0.25f;
					S.bIsRootZone = true;
					S.bIsRootSkirt = true;
					Rings.push_back(S);
				}
			}

			// Branch Collar Weld rings for child branches & surface roots (keep surface roots sleek so no boxy ledge erupts!)
			const bool bHasCollar = (!bIsTrunk && !bIsAerialRoot && Chain.ParentNodeId >= 0 && Chain.NodeIds.size() >= 2);
			const float CollarFlareMax = bIsSurfaceRoot
				? 1.16f
				: (bIsMythicRootArch ? 1.24f : Clamp(Params.Levels[static_cast<size_t>(std::min(3, Chain.BranchLevel))].BranchCollarFlare, 1.0f, 2.0f));

			float AccumArc = 0.0f;
			const size_t StartK = (bIsSecondaryGroundStem && Chain.NodeIds.size() > 2) ? 1u : 0u;
			for (size_t k = StartK; k < Chain.NodeIds.size(); ++k)
			{
				const bool bIsFirst = (k == StartK);
				const bool bIsLast = (k + 1 == Chain.NodeIds.size());
				if (!bIsFirst && !bIsLast && AxialStride > 1 && (static_cast<int32_t>(k) % AxialStride != 0))
				{
					continue;
				}

				const FTreeNode& N = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k])];
				if (k > StartK)
				{
					const FTreeNode& PrevN = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k - 1])];
					AccumArc += (N.Position - PrevN.Position).Length();
				}

				Vec3 Tan = N.Direction;
				if (!bIsFirst && !bIsLast)
				{
					const Vec3 PPrev = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k - 1])].Position;
					const Vec3 PNext = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k + 1])].Position;
					Tan = (PNext - PPrev).Normalized(N.Direction);
				}
				else if (bIsFirst && k + 1 < Chain.NodeIds.size())
				{
					const Vec3 PNext = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k + 1])].Position;
					Tan = (PNext - N.Position).Normalized(N.Direction);
				}

				if (bIsAerialRoot && bIsFirst && k + 1 < Chain.NodeIds.size())
				{
					// Start aerial root cleanly at parent bough with rope radius (not bough radius!)
					const FTreeNode& RopeFirst = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k + 1])];
					FRingSample TopRing;
					TopRing.Center = N.Position;
					TopRing.Tangent = Tan;
					TopRing.RadiusCm = RopeFirst.RadiusCm * 1.18f;
					TopRing.ArcLengthCm = 0.0f;
					TopRing.BranchT = 0.0f;
					TopRing.TreeHeight01 = Saturate(N.Position.Z / TreeHeight);
					TopRing.CanopyRadial01 = Saturate((N.Position - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm));
					TopRing.LightExposure = N.LightExposure * 0.72f;
					TopRing.BranchWindWeight = N.BranchWindWeight;
					Rings.push_back(TopRing);
					continue;
				}

				if (bHasCollar && bIsFirst && k + 1 < Chain.NodeIds.size())
				{
					const FTreeNode& ChildNode = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k + 1])];
					const float ChildBaseR = ChildNode.RadiusCm;
					const float EmbedOffset = bIsSurfaceRoot
						? std::min(N.RadiusCm * 0.65f, ChildBaseR * 1.25f)
						: std::min(N.RadiusCm * 0.50f, ChildBaseR * 0.95f);

					FRingSample CollarRoot;
					CollarRoot.Center = N.Position - Tan * EmbedOffset;
					CollarRoot.Tangent = Tan;
					CollarRoot.RadiusCm = bIsSurfaceRoot
						? std::min(N.RadiusCm * 1.02f, ChildBaseR * CollarFlareMax)
						: std::min(N.RadiusCm * 0.96f, ChildBaseR * CollarFlareMax);
					CollarRoot.ArcLengthCm = -EmbedOffset;
					CollarRoot.BranchT = 0.0f;
					CollarRoot.TreeHeight01 = Saturate(CollarRoot.Center.Z / TreeHeight);
					CollarRoot.CanopyRadial01 = Saturate((CollarRoot.Center - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm));
					CollarRoot.LightExposure = N.LightExposure * 0.64f;
					CollarRoot.BranchWindWeight = N.BranchWindWeight;
					CollarRoot.CollarFlare = CollarFlareMax;
					CollarRoot.CollarNormalBlend = bIsSurfaceRoot ? 0.64f : 0.60f;
					CollarRoot.ParentNormalHint = Vec3::Cross(N.Direction, Vec3::Cross(Tan, N.Direction)).Normalized(Tan);
					Rings.push_back(CollarRoot);

					const float SegLen0 = (ChildNode.Position - N.Position).Length();
					const float Shoulder1Dist = std::min(SegLen0 * 0.24f, ChildBaseR * 1.05f);
					if (Shoulder1Dist > 0.8f)
					{
						FRingSample Shoulder1;
						Shoulder1.Center = N.Position + Tan * Shoulder1Dist;
						Shoulder1.Tangent = Tan;
						Shoulder1.RadiusCm = ChildBaseR * Lerp(1.0f, CollarFlareMax, 0.54f);
						Shoulder1.ArcLengthCm = Shoulder1Dist;
						Shoulder1.BranchT = Saturate(Shoulder1Dist / std::max(1.0f, Chain.TotalLengthCm));
						Shoulder1.TreeHeight01 = Saturate(Shoulder1.Center.Z / TreeHeight);
						Shoulder1.CanopyRadial01 = Saturate((Shoulder1.Center - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm));
						Shoulder1.LightExposure = Lerp(N.LightExposure * 0.72f, ChildNode.LightExposure, 0.35f);
						Shoulder1.BranchWindWeight = Lerp(N.BranchWindWeight, ChildNode.BranchWindWeight, 0.22f);
						Shoulder1.CollarNormalBlend = 0.32f;
						Shoulder1.ParentNormalHint = CollarRoot.ParentNormalHint;
						Rings.push_back(Shoulder1);
					}

					const float Shoulder2Dist = std::min(SegLen0 * 0.58f, ChildBaseR * 2.25f);
					if (Shoulder2Dist > Shoulder1Dist + 1.0f)
					{
						FRingSample Shoulder2;
						Shoulder2.Center = N.Position + Tan * Shoulder2Dist;
						Shoulder2.Tangent = Tan;
						Shoulder2.RadiusCm = ChildBaseR * Lerp(1.0f, CollarFlareMax, 0.16f);
						Shoulder2.ArcLengthCm = Shoulder2Dist;
						Shoulder2.BranchT = Saturate(Shoulder2Dist / std::max(1.0f, Chain.TotalLengthCm));
						Shoulder2.TreeHeight01 = Saturate(Shoulder2.Center.Z / TreeHeight);
						Shoulder2.CanopyRadial01 = Saturate((Shoulder2.Center - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm));
						Shoulder2.LightExposure = Lerp(N.LightExposure * 0.78f, ChildNode.LightExposure, 0.65f);
						Shoulder2.BranchWindWeight = Lerp(N.BranchWindWeight, ChildNode.BranchWindWeight, 0.55f);
						Shoulder2.CollarNormalBlend = 0.10f;
						Shoulder2.ParentNormalHint = CollarRoot.ParentNormalHint;
						Rings.push_back(Shoulder2);
					}
					continue;
				}

				FRingSample S;
				S.Center = N.Position;
				S.Tangent = Tan;
				S.RadiusCm = N.RadiusCm;
				if (bIsTrunk && N.Position.Z < TreeHeight * Params.Trunk.CrownBaseRatio)
				{
					const float LowerT = Saturate(N.Position.Z / std::max(1.0f, TreeHeight * Params.Trunk.CrownBaseRatio));
					const float CurveMul = Clamp(Params.Trunk.TaperCurve.Sample(LowerT * 0.35f), 0.55f, 1.35f);
					S.RadiusCm *= Lerp(1.0f, CurveMul, 0.22f);
				}
				S.ArcLengthCm = AccumArc;
				S.BranchT = (Chain.TotalLengthCm > Epsilon) ? Saturate(AccumArc / Chain.TotalLengthCm) : (bIsLast ? 1.0f : 0.0f);
				S.TreeHeight01 = Saturate(N.Position.Z / TreeHeight);
				S.CanopyRadial01 = Saturate((N.Position - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm));
				S.LightExposure = N.LightExposure;
				S.BranchWindWeight = N.BranchWindWeight;
				S.bIsRootZone = (bIsTrunk && Params.Root.bEnableRootFlare && N.Position.Z <= FlareHeightCm);
				Rings.push_back(S);
			}

			if (Rings.size() < 2)
			{
				return;
			}

			// 1b. Smooth Catmull-Rom axial midpoint subdivision at LOD0 (eliminates angular polygonal bends on branches & roots!)
			if (!Params.bFastPreview && AxialStride == 1 && Rings.size() >= 3 && Chain.Role != ETreeChainRole::WeepingCurtain)
			{
				std::vector<FRingSample> SmoothRings;
				SmoothRings.reserve(Rings.size() * 2);
				const auto CatmullRom = [](const Vec3& P0, const Vec3& P1, const Vec3& P2, const Vec3& P3, float T) -> Vec3
				{
					const float T2 = T * T;
					const float T3 = T2 * T;
					return (P1 * 2.0f + (P2 - P0) * T
						+ (P0 * 2.0f - P1 * 5.0f + P2 * 4.0f - P3) * T2
						+ (-P0 + P1 * 3.0f - P2 * 3.0f + P3) * T3) * 0.5f;
				};
				for (size_t i = 0; i < Rings.size(); ++i)
				{
					SmoothRings.push_back(Rings[i]);
					if (i + 1 >= Rings.size()) break;
					// Keep buried skirt & branch-collar root welds crisp (do not bow embedded vertices!)
					if (Rings[i].bIsRootSkirt || Rings[i + 1].bIsRootSkirt || (bHasCollar && i < 1)) continue;
					const Vec3 P0 = (i > 0) ? Rings[i - 1].Center : Rings[i].Center;
					const Vec3 P1 = Rings[i].Center;
					const Vec3 P2 = Rings[i + 1].Center;
					const Vec3 P3 = (i + 2 < Rings.size()) ? Rings[i + 2].Center : Rings[i + 1].Center;
					FRingSample Mid;
					Mid.Center = CatmullRom(P0, P1, P2, P3, 0.5f);
					Mid.Tangent = (P2 - P1).Normalized(Rings[i].Tangent);
					Mid.RadiusCm = Lerp(Rings[i].RadiusCm, Rings[i + 1].RadiusCm, 0.5f);
					Mid.ArcLengthCm = Lerp(Rings[i].ArcLengthCm, Rings[i + 1].ArcLengthCm, 0.5f);
					Mid.BranchT = Lerp(Rings[i].BranchT, Rings[i + 1].BranchT, 0.5f);
					Mid.TreeHeight01 = Lerp(Rings[i].TreeHeight01, Rings[i + 1].TreeHeight01, 0.5f);
					Mid.CanopyRadial01 = Lerp(Rings[i].CanopyRadial01, Rings[i + 1].CanopyRadial01, 0.5f);
					Mid.LightExposure = Lerp(Rings[i].LightExposure, Rings[i + 1].LightExposure, 0.5f);
					Mid.BranchWindWeight = Lerp(Rings[i].BranchWindWeight, Rings[i + 1].BranchWindWeight, 0.5f);
					Mid.CollarFlare = Lerp(Rings[i].CollarFlare, Rings[i + 1].CollarFlare, 0.5f);
					Mid.CollarNormalBlend = Lerp(Rings[i].CollarNormalBlend, Rings[i + 1].CollarNormalBlend, 0.5f);
					Mid.ParentNormalHint = Rings[i].ParentNormalHint;
					Mid.bIsRootZone = Rings[i].bIsRootZone || Rings[i + 1].bIsRootZone;
					Mid.bIsRootSkirt = false;
					SmoothRings.push_back(Mid);
				}
				Rings = std::move(SmoothRings);
			}

			// Organic terminal twig tapering (runs purely at mesh-build time so Da Vinci fork metrics stay exact!)
			const bool bIsTerminalTwigChain = (Chain.Role == ETreeChainRole::TrunkOrBranch
				&& Chain.BranchLevel >= 1
				&& !Chain.NodeIds.empty()
				&& Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds.back())].bIsTerminalTip);

			// 2. Twist-free Parallel Transport Frame propagation
			BuildOrthonormalBasis(Rings[0].Tangent, Rings[0].FrameRight, Rings[0].FrameForward);
			for (size_t i = 1; i < Rings.size(); ++i)
			{
				const Vec3 PrevT = Rings[i - 1].Tangent;
				const Vec3 CurT = Rings[i].Tangent;
				const Vec3 RotAxis = Vec3::Cross(PrevT, CurT);
				const float AxisLen = RotAxis.Length();
				Vec3 NextR = Rings[i - 1].FrameRight;
				if (AxisLen > 1e-4f)
				{
					const float CosA = Clamp(Vec3::Dot(PrevT, CurT), -1.0f, 1.0f);
					const float Angle = std::acos(CosA);
					NextR = RotateAroundAxis(NextR, RotAxis / AxisLen, Angle);
				}
				NextR = (NextR - CurT * Vec3::Dot(NextR, CurT)).Normalized();
				if (NextR.LengthSq() < 0.25f)
				{
					BuildOrthonormalBasis(CurT, NextR, Rings[i].FrameForward);
				}
				else
				{
					Rings[i].FrameForward = Vec3::Cross(CurT, NextR).Normalized();
				}
				Rings[i].FrameRight = NextR;
			}

			// 3. Emit ring vertices (Segs + 1 per ring for clean cylindrical UV0.X = 0..1)
			const uint32_t BaseVertexIdx = static_cast<uint32_t>(BarkSection.Vertices.size());
			const int32_t VertsPerRing = Segs + 1;
			const float SlopeAzRad = DegToRad(Params.Root.TerrainSlopeAzimuthDeg);
			const float SlopeRad = DegToRad(Clamp(Params.Root.TerrainSlopeDegrees, 0.0f, 55.0f));
			const float SlopeTan = std::tan(SlopeRad);
			const float ButtressCountF = static_cast<float>(std::max(3, Params.Root.ButtressCount));
			const float ButtressExp = Lerp(1.0f, 2.15f, Saturate(Params.Root.ButtressRidgeSharpness));
			const float LevelNorm = static_cast<float>(Chain.BranchLevel) / 3.0f;

			// Compute ONE continuous UTile per branch chain from its representative base radius
			// (prevents discontinuous per-ring UV shearing/jumping as tapered trunks & branches narrow!).
			float ChainRefRadiusCm = 1.0f;
			for (const FRingSample& RS : Rings)
			{
				if (!RS.bIsRootSkirt)
				{
					ChainRefRadiusCm = std::max(ChainRefRadiusCm, RS.RadiusCm);
					break;
				}
			}
			const float RefCircumferenceCm = TwoPi * ChainRefRadiusCm;
			const float TargetTileCircumferenceCm = std::max(120.0f, 100.0f / std::max(0.05f, Params.Trunk.BarkUVTilingPerMeter));
			const float ChainUTile = bIsTrunk
				? std::max(1.0f, std::round(RefCircumferenceCm / TargetTileCircumferenceCm))
				: std::max(1.0f, std::round(RefCircumferenceCm / std::max(80.0f, TargetTileCircumferenceCm * 0.85f)));

			BarkSection.Vertices.reserve(BarkSection.Vertices.size() + Rings.size() * static_cast<size_t>(VertsPerRing));

			for (size_t r = 0; r < Rings.size(); ++r)
			{
				const FRingSample& Ring = Rings[r];
				const float TwistAngle = bIsTrunk ? (TwistTotalRad * Ring.TreeHeight01) : (TwistTotalRad * 0.35f * Ring.BranchT);

				// Wind weights: surface roots & cathedral root arches stay bolted to ground, aerial roots sway gently in middle
				float TrunkWindW = 0.0f;
				float BranchWindW = 0.0f;
				if (bIsSurfaceRoot || bIsMythicRootArch)
				{
					TrunkWindW = 0.0f;
					BranchWindW = 0.0f;
				}
				else if (bIsAerialRoot)
				{
					TrunkWindW = 0.0f;
					BranchWindW = Saturate(Ring.BranchWindWeight * Params.Wind.BranchBendAmplitude);
				}
				else
				{
					TrunkWindW = Saturate(std::pow(Ring.TreeHeight01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
					BranchWindW = (Chain.BranchLevel == 0)
						? 0.0f
						: Saturate(Ring.BranchWindWeight * Params.Wind.BranchBendAmplitude);
				}

				const float InvStiffness = Saturate(1.0f / std::max(0.5f, Ring.RadiusCm * 0.12f));

				float RootMossMask = 0.0f;
				if (bIsTrunk)
				{
					RootMossMask = 1.0f - SmoothStep(0.0f, std::max(10.0f, MossHeightCm), std::max(0.0f, Ring.Center.Z));
				}
				else if (bIsSurfaceRoot)
				{
					RootMossMask = (1.0f - SmoothStep(0.0f, 0.85f, Ring.BranchT)) * 0.90f;
				}
				else if (bIsMythicRootArch)
				{
					RootMossMask = SmoothStep(0.55f, 1.0f, Ring.BranchT) * 0.72f;
				}
				else if (Chain.BranchLevel == 1 && Ring.BranchT < 0.45f)
				{
					// Subtle damp moss opportunity on tops of heavy older primary boughs
					RootMossMask = (1.0f - SmoothStep(0.0f, 0.45f, Ring.BranchT)) * 0.35f;
				}

				const float CreviceAO = Saturate(Lerp(0.30f, 1.0f, Ring.LightExposure));

				for (int32_t s = 0; s <= Segs; ++s)
				{
					const float U = static_cast<float>(s) / static_cast<float>(Segs);
					const float Angle = U * TwoPi;
					const float TwistedAngle = Angle + TwistAngle;

					const Vec3 RadialDir = (Ring.FrameRight * std::cos(Angle) + Ring.FrameForward * std::sin(Angle)).Normalized();
					float LocalRadius = Ring.RadiusCm;
					if (bIsTerminalTwigChain)
					{
						// Gentle organic rounding taper (0.36x floor — zero sharp medieval rose-thorn spikes!)
						const float TipTaper = Lerp(1.0f, 0.36f, SmoothStep(0.35f, 1.0f, Ring.BranchT));
						LocalRadius = std::max(0.24f, LocalRadius * TipTaper);
					}

					// Organic buttress-fin cross-section on 3D surface roots (gentler height ratio prevents boxy flat shelves!)
					if (bIsSurfaceRoot)
					{
						const float UpAlign = std::fabs(RadialDir.Z);
						LocalRadius *= Lerp(0.90f, 1.24f, UpAlign * (1.0f - Ring.BranchT * 0.72f));
					}

					// Root Flare & Multi-Lobe Buttresses on Level 0 lower trunk (locked dead-center to Skeleton.ButtressBaseAzRad!)
					float SlopeDropZ = 0.0f;
					if (Ring.bIsRootZone)
					{
						const float HeightAboveGround = std::max(0.0f, Ring.Center.Z);
						const float FlareT = 1.0f - SmoothStep(0.0f, std::max(1.0f, FlareHeightCm), HeightAboveGround);
						const float WorldAz = std::atan2(RadialDir.Y, RadialDir.X) + TwistAngle;
						const float ButtressWave = 0.5f + 0.5f * std::cos((WorldAz - Skeleton.ButtressBaseAzRad) * ButtressCountF);
						const float Ridge = std::pow(ButtressWave, ButtressExp);
						const float RootNoise = Fbm3D(Vec3(std::cos(Angle) * 2.1f, std::sin(Angle) * 2.1f, HeightAboveGround * 0.015f), 2, NoiseSeed + 51u);

						const float FlareMul = 1.0f + (Params.Root.FlareRadiusMultiplier - 1.0f) * std::pow(FlareT, 1.55f)
							* (0.48f + 0.88f * Ridge + RootNoise * Params.Root.RootNoiseAmplitude);
						LocalRadius *= std::max(1.0f, FlareMul);

						if (SlopeTan > 1e-4f)
						{
							const float DownhillAlignment = std::cos(Angle - SlopeAzRad);
							SlopeDropZ = -std::max(0.0f, DownhillAlignment) * LocalRadius * SlopeTan * FlareT;
						}
					}

					// Trunk Profile Geometry Shaping (independent of Bark Texture!)
					if (bIsTrunk && !Ring.bIsRootSkirt)
					{
						switch (Params.Trunk.TrunkProfile)
						{
						case ETrunkProfileStyle::SwollenBottle:
						{
							// Iconic Baobab / bottle-tree barrel swell peaking mid-lower trunk & tapering below crown shoulder!
							const float CrownT = Saturate(Ring.TreeHeight01 / std::max(0.25f, Params.Trunk.CrownBaseRatio));
							const float Belly = 1.0f + 0.42f * std::sin(std::pow(CrownT, 0.78f) * Pi);
							const float ShoulderTaper = Lerp(1.0f, 0.78f, SmoothStep(0.68f, 1.0f, CrownT));
							LocalRadius *= Belly * ShoulderTaper;
							break;
						}
						case ETrunkProfileStyle::RingedPalmStem:
						{
							// Rhythmic horizontal leaf-scar rings along the slender curved palm trunk
							const float RingWave = std::sin(Ring.ArcLengthCm * 0.28f);
							LocalRadius *= (1.0f + 0.085f * RingWave);
							break;
						}
						case ETrunkProfileStyle::FlutedColumnar:
						{
							// Deep cathedral flutes running cleanly up the lower 70% of giant Redwood / ancient Banyan boles
							const float FluteEnv = 1.0f - SmoothStep(0.08f, 0.72f, Ring.TreeHeight01);
							const float Flute = std::sin(TwistedAngle * 8.0f + static_cast<float>(NoiseSeed % 13u)) * 0.68f
								+ std::cos(TwistedAngle * 14.0f - Ring.ArcLengthCm * 0.002f) * 0.32f;
							LocalRadius *= (1.0f + 0.145f * FluteEnv * Flute);
							break;
						}
						case ETrunkProfileStyle::TwistedGnarled:
						{
							// Pronounced helical rope-like trunk torsion ribs
							const float Cord = std::sin(TwistedAngle * 5.0f + Ring.TreeHeight01 * 5.2f) * 0.70f
								+ std::cos(TwistedAngle * 9.0f - Ring.TreeHeight01 * 3.1f) * 0.30f;
							LocalRadius *= (1.0f + 0.092f * Cord * (1.0f - 0.25f * Ring.TreeHeight01));
							break;
						}
						default:
							break;
						}
					}
					else if (!bIsTrunk && Params.Trunk.TrunkProfile == ETrunkProfileStyle::TwistedGnarled && Chain.BranchLevel == 1)
					{
						const float Cord = std::sin(TwistedAngle * 4.0f + Ring.BranchT * 4.0f);
						LocalRadius *= (1.0f + 0.055f * Cord);
					}

					// Organic bark knot/burl bumps + deep spiraling bark fluting on colossal trunks & heavy limbs!
					if (Params.Trunk.KnotBumpStrength > 0.005f && (Chain.BranchLevel <= 1 || bIsSurfaceRoot) && !Ring.bIsRootSkirt)
					{
						const float KnotFreq = 1.0f / std::max(45.0f, Params.Trunk.BaseRadiusCm * 0.92f);
						const Vec3 NoiseSamplePos = (Ring.Center + RadialDir * LocalRadius) * KnotFreq;
						const float BarkNoise = Fbm3D(NoiseSamplePos, 2, NoiseSeed + 193u);
						const float KnotRidge = std::max(0.0f, BarkNoise - 0.10f);
						LocalRadius *= (1.0f + KnotRidge * Params.Trunk.KnotBumpStrength * 0.92f);
						if (Params.Architecture == ETreeArchitectureModel::ColossalDragonPine
							|| IsMythicWonderArchitecture(Params.Architecture))
						{
							// Sculptural ancient dragon/cathedral spiraling bark flutes along braided trunks, arches & primary limbs!
							const float FluteAmp = ((bIsTrunk || bIsMythicRootArch) ? 0.105f : 0.060f) * (1.0f - 0.30f * Ring.TreeHeight01);
							const float Flute = std::sin(TwistedAngle * 10.0f + Ring.ArcLengthCm * 0.00055f) * 0.65f
								+ std::cos(TwistedAngle * 16.0f - Ring.ArcLengthCm * 0.00095f) * 0.35f;
							LocalRadius *= (1.0f + FluteAmp * Flute);
						}
					}

					Vec3 Pos = Ring.Center + RadialDir * LocalRadius + Vec3(0.0f, 0.0f, SlopeDropZ);
					Vec3 Norm = RadialDir;
					if (Ring.CollarNormalBlend > 0.001f)
					{
						Norm = Vec3::Lerp(RadialDir, Ring.ParentNormalHint, Ring.CollarNormalBlend).Normalized(RadialDir);
					}
					const Vec3 Bitangent = Vec3::Cross(Norm, Ring.Tangent).Normalized();

					FTreeVertex V;
					V.Position = Pos;
					V.Normal = Norm;
					V.Tangent = Bitangent;
					V.UV0 = Vec2(U * ChainUTile, Ring.ArcLengthCm * UVVScale);
					V.UV1 = Vec2(Ring.CanopyRadial01, Ring.TreeHeight01);
					V.UV2 = Vec2(LevelNorm, Chain.WindPhase01);
					V.UV3 = Vec2(Ring.BranchT, InvStiffness);
					V.Color = Vec4(TrunkWindW, BranchWindW, RootMossMask, CreviceAO);
					BarkSection.Vertices.push_back(V);
				}
			}

			// 4. Triangulate quad strips
			const size_t RingCount = Rings.size();
			BarkSection.Indices.reserve(BarkSection.Indices.size() + (RingCount - 1) * static_cast<size_t>(Segs) * 6);
			for (size_t r = 0; r + 1 < RingCount; ++r)
			{
				const uint32_t Row0 = BaseVertexIdx + static_cast<uint32_t>(r) * static_cast<uint32_t>(VertsPerRing);
				const uint32_t Row1 = BaseVertexIdx + static_cast<uint32_t>(r + 1) * static_cast<uint32_t>(VertsPerRing);
				for (int32_t s = 0; s < Segs; ++s)
				{
					const uint32_t I00 = Row0 + static_cast<uint32_t>(s);
					const uint32_t I10 = Row0 + static_cast<uint32_t>(s + 1);
					const uint32_t I01 = Row1 + static_cast<uint32_t>(s);
					const uint32_t I11 = Row1 + static_cast<uint32_t>(s + 1);

					BarkSection.Indices.push_back(I00);
					BarkSection.Indices.push_back(I01);
					BarkSection.Indices.push_back(I10);

					BarkSection.Indices.push_back(I10);
					BarkSection.Indices.push_back(I01);
					BarkSection.Indices.push_back(I11);
				}
			}

			// 5. Smooth vertex normals across rings (seam welded across s=0 and s=Segs)
			for (size_t r = 0; r < RingCount; ++r)
			{
				const uint32_t Row = BaseVertexIdx + static_cast<uint32_t>(r) * static_cast<uint32_t>(VertsPerRing);
				const uint32_t RowPrev = (r > 0) ? (BaseVertexIdx + static_cast<uint32_t>(r - 1) * static_cast<uint32_t>(VertsPerRing)) : Row;
				const uint32_t RowNext = (r + 1 < RingCount) ? (BaseVertexIdx + static_cast<uint32_t>(r + 1) * static_cast<uint32_t>(VertsPerRing)) : Row;

				for (int32_t s = 0; s <= Segs; ++s)
				{
					const int32_t SPrev = (s == 0) ? (Segs - 1) : (s - 1);
					const int32_t SNext = (s == Segs) ? 1 : (s + 1);

					const Vec3 dU = BarkSection.Vertices[Row + static_cast<uint32_t>(SNext)].Position
						- BarkSection.Vertices[Row + static_cast<uint32_t>(SPrev)].Position;
					const Vec3 dV = BarkSection.Vertices[RowNext + static_cast<uint32_t>(s)].Position
						- BarkSection.Vertices[RowPrev + static_cast<uint32_t>(s)].Position;

					Vec3 SmoothN = Vec3::Cross(dU, dV);
					const Vec3 RadialFallback = BarkSection.Vertices[Row + static_cast<uint32_t>(s)].Normal;
					if (SmoothN.LengthSq() > Epsilon)
					{
						SmoothN = SmoothN.Normalized();
						if (Vec3::Dot(SmoothN, RadialFallback) < 0.0f)
						{
							SmoothN = -SmoothN;
						}
						if (Rings[r].CollarNormalBlend > 0.001f)
						{
							SmoothN = Vec3::Lerp(SmoothN, Rings[r].ParentNormalHint, Rings[r].CollarNormalBlend).Normalized(RadialFallback);
						}
						BarkSection.Vertices[Row + static_cast<uint32_t>(s)].Normal = SmoothN;
					}
				}
				BarkSection.Vertices[Row + static_cast<uint32_t>(Segs)].Normal = BarkSection.Vertices[Row].Normal;
			}

			// 6. Cap terminal tip cleanly (tapered fine shoot tip for twigs instead of flat stump!)
			if (Chain.NodeIds.size() >= 2)
			{
				const FRingSample& TipRing = Rings.back();
				if (TipRing.RadiusCm > 0.04f)
				{
					const uint32_t TipCenterIdx = static_cast<uint32_t>(BarkSection.Vertices.size());
					FTreeVertex TipV = BarkSection.Vertices[BaseVertexIdx + static_cast<uint32_t>(RingCount - 1) * static_cast<uint32_t>(VertsPerRing)];
					const float TipExtend = bIsTerminalTwigChain ? (TipRing.RadiusCm * 0.72f) : (TipRing.RadiusCm * 0.50f);
					TipV.Position = TipRing.Center + TipRing.Tangent * TipExtend;
					TipV.Normal = TipRing.Tangent;
					TipV.UV0 = Vec2(0.5f, TipRing.ArcLengthCm * UVVScale + 0.02f);
					BarkSection.Vertices.push_back(TipV);

					const uint32_t LastRow = BaseVertexIdx + static_cast<uint32_t>(RingCount - 1) * static_cast<uint32_t>(VertsPerRing);
					for (int32_t s = 0; s < Segs; ++s)
					{
						BarkSection.Indices.push_back(LastRow + static_cast<uint32_t>(s));
						BarkSection.Indices.push_back(TipCenterIdx);
						BarkSection.Indices.push_back(LastRow + static_cast<uint32_t>(s + 1));
					}
				}
			}
		}

		/**
		 * Emit 3D crossed cascading willow foliage curtains along a WeepingCurtain chain.
		 * Maps directly to WillowHangingFrond atlas (V = 0.98 at top attachment -> V = 0.02 at hanging tip).
		 */
		float AppendWeepingCurtainRibbons(
			FTreeMeshSection& FoliageSec,
			const FTreeSkeleton& Skeleton,
			const FTreeBranchChain& Chain,
			const FTreeCoreParams& Params,
			bool bCrossedTwoPlanes,
			float WidthScale,
			uint64_t Seed)
		{
			if (Chain.NodeIds.size() < 2)
			{
				return 0.0f;
			}
			Rng Random(Seed ^ static_cast<uint64_t>(Chain.BranchId) * 2654435761ULL);
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const float TransferW = Clamp(Params.Foliage.CanopyNormalTransferWeight, 0.0f, 1.0f);
			const float FlutterAmp = Clamp(Params.Wind.LeafFlutterAmplitude, 0.0f, 2.5f);
			const float CurtainWidth = Clamp(Params.Foliage.LeafWidthCm * 0.78f * WidthScale, 26.0f, 48.0f) * Random.NextRange(0.82f, 1.20f);
			const float BaseAz = Random.NextRange(0.0f, TwoPi);
			const float PhenologyHash = Saturate(Lerp(Chain.WindPhase01, Random.NextFloat(), 0.50f));

			float TotalArea = 0.0f;
			const int32_t NumPlanes = bCrossedTwoPlanes ? 2 : 1;

			for (int32_t p = 0; p < NumPlanes; ++p)
			{
				const float PlaneAz = BaseAz + static_cast<float>(p) * HalfPi;
				const Vec3 SideDir(std::cos(PlaneAz), std::sin(PlaneAz), 0.0f);
				const Vec3 PlaneNorm(-std::sin(PlaneAz), std::cos(PlaneAz), 0.0f);

				const uint32_t BaseIdx = static_cast<uint32_t>(FoliageSec.Vertices.size());
				const size_t Count = Chain.NodeIds.size();

				for (size_t k = 0; k < Count; ++k)
				{
					const FTreeNode& N = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k])];
					const float Frac = static_cast<float>(k) / static_cast<float>(Count - 1);
					// Taper curtain gracefully at very top & trailing tip
					const float WidthEnv = Lerp(0.62f, 1.0f, SmoothStep(0.0f, 0.22f, Frac)) * Lerp(1.0f, 0.54f, SmoothStep(0.75f, 1.0f, Frac));
					const float HalfW = CurtainWidth * 0.5f * WidthEnv;

					const float Height01 = Saturate(N.Position.Z / TreeHeight);
					const float TrunkWindW = Saturate(std::pow(Height01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
					const float BranchWindW = Saturate(N.BranchWindWeight * Params.Wind.BranchBendAmplitude);
					const float FlutterW = Saturate(Lerp(0.18f, 1.0f, Frac) * FlutterAmp);
					// Strictly monotonic UV0.Y = 0.98 at top attachment -> 0.02 at trailing bottom tip (no mid-ribbon UV wrap!)
					const float SafeV = Lerp(0.98f, 0.02f, Frac);

					for (int32_t SideIdx = 0; SideIdx < 2; ++SideIdx)
					{
						const float Sign = (SideIdx == 0) ? -1.0f : 1.0f;
						const Vec3 Pos = N.Position + SideDir * (Sign * HalfW) + PlaneNorm * (std::sin(Frac * Pi) * HalfW * 0.14f);
						Vec3 CanopyDir = Pos - Skeleton.CanopyCenter;
						CanopyDir.Z = std::max(CanopyDir.Z, -Skeleton.CanopyRadiusCm * 0.15f);
						const Vec3 CanopyN = CanopyDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
						const Vec3 BlendedN = Vec3::Lerp(PlaneNorm, CanopyN, TransferW * 0.80f).Normalized(CanopyN);

						FTreeVertex V;
						V.Position = Pos;
						V.Normal = BlendedN;
						V.Tangent = SideDir;
						V.UV0 = Vec2((SideIdx == 0) ? 0.04f : 0.96f, SafeV);
						V.UV1 = Vec2(Saturate((Pos - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm)), Height01);
						V.UV2 = Vec2(1.0f, Chain.WindPhase01);
						V.UV3 = Vec2(Frac, Saturate(N.LightExposure));
						V.Color = Vec4(TrunkWindW, BranchWindW, FlutterW, PhenologyHash);
						FoliageSec.Vertices.push_back(V);
					}
				}

				for (size_t k = 0; k + 1 < Count; ++k)
				{
					const uint32_t R0 = BaseIdx + static_cast<uint32_t>(k) * 2u;
					const uint32_t R1 = BaseIdx + static_cast<uint32_t>(k + 1) * 2u;
					FoliageSec.Indices.push_back(R0);
					FoliageSec.Indices.push_back(R1);
					FoliageSec.Indices.push_back(R0 + 1u);
					FoliageSec.Indices.push_back(R0 + 1u);
					FoliageSec.Indices.push_back(R1);
					FoliageSec.Indices.push_back(R1 + 1u);

					TotalArea += ComputeTriangleArea(FoliageSec.Vertices[R0].Position, FoliageSec.Vertices[R1].Position, FoliageSec.Vertices[R0 + 1u].Position);
					TotalArea += ComputeTriangleArea(FoliageSec.Vertices[R0 + 1u].Position, FoliageSec.Vertices[R1].Position, FoliageSec.Vertices[R1 + 1u].Position);
				}
			}

			return TotalArea;
		}

		/** Emit an arched 3D V-trough feathered palm frond ribbon mapped directly to the PalmFrond atlas (V=0.98 base -> V=0.02 tip). */
		float AppendPalmFrondRibbon(
			FTreeMeshSection& FoliageSec,
			const FTreeSkeleton& Skeleton,
			const FTreeBranchChain& Chain,
			const FTreeCoreParams& Params,
			float WidthScale,
			int32_t AxialStride,
			bool bHighDetailNanite = false)
		{
			if (Chain.NodeIds.size() < 2)
			{
				return 0.0f;
			}
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const float TransferW = bHighDetailNanite
				? std::min(0.16f, Clamp(Params.Foliage.CanopyNormalTransferWeight, 0.0f, 1.0f))
				: Clamp(Params.Foliage.CanopyNormalTransferWeight, 0.0f, 1.0f);
			const float FlutterAmp = Clamp(Params.Wind.LeafFlutterAmplitude, 0.0f, 2.5f);
			const float FrondWidth = std::max(85.0f, Params.Foliage.LeafWidthCm * WidthScale);
			const uint32_t BaseIdx = static_cast<uint32_t>(FoliageSec.Vertices.size());
			const int32_t EffStride = bHighDetailNanite ? 1 : AxialStride;

			std::vector<int32_t> SampledNodes;
			for (size_t k = 0; k < Chain.NodeIds.size(); ++k)
			{
				if (k == 0 || k + 1 == Chain.NodeIds.size() || EffStride <= 1 || (static_cast<int32_t>(k) % EffStride == 0))
				{
					SampledNodes.push_back(Chain.NodeIds[k]);
				}
			}
			const size_t Count = SampledNodes.size();
			if (Count < 2) return 0.0f;

			const uint32_t ColCount = bHighDetailNanite ? 5u : 3u;
			for (size_t k = 0; k < Count; ++k)
			{
				const FTreeNode& N = Skeleton.Nodes[static_cast<size_t>(SampledNodes[k])];
				const float Frac = static_cast<float>(k) / static_cast<float>(Count - 1);
				const Vec3 Fwd = N.Direction.Normalized(Vec3(1.0f, 0.0f, 0.0f));
				Vec3 Side = Vec3::Cross(Vec3(0.0f, 0.0f, 1.0f), Fwd);
				if (Side.LengthSq() < 0.01f) Side = Vec3(0.0f, 1.0f, 0.0f);
				else Side = Side.Normalized();
				const Vec3 Up = Vec3::Cross(Fwd, Side).Normalized();

				// Taper base & tip slightly to hug palm frond blade outline
				const float WidthEnv = Lerp(0.45f, 1.0f, SmoothStep(0.0f, 0.24f, Frac)) * Lerp(1.0f, 0.30f, SmoothStep(0.76f, 1.0f, Frac));
				const float HalfW = FrondWidth * 0.5f * WidthEnv;
				const float ArchDrop = HalfW * (bHighDetailNanite ? 0.34f : 0.26f) * std::sin(Frac * Pi * 0.90f + 0.12f);

				const float Height01 = Saturate(N.Position.Z / TreeHeight);
				const float TrunkWindW = Saturate(std::pow(Height01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
				const float BranchWindW = Saturate(N.BranchWindWeight * Params.Wind.BranchBendAmplitude);
				const float FlutterW = Saturate(Lerp(0.10f, 1.0f, Frac) * FlutterAmp);
				const float SafeV = Lerp(0.98f, 0.02f, Frac);

				if (bHighDetailNanite)
				{
					// Smooth 5-column parabolic feather arch for Nanite Voxel palm fronds
					const float XFracs[5]  = {-1.0f, -0.50f, 0.0f, 0.50f, 1.0f};
					const float UCoords[5] = {0.03f, 0.265f, 0.50f, 0.735f, 0.97f};
					for (int32_t j = 0; j < 5; ++j)
					{
						const float xf = XFracs[j];
						const float drop = -ArchDrop * std::pow(std::fabs(xf), 1.55f);
						const float slope = (xf == 0.0f) ? 0.0f : ((xf > 0.0f ? 1.0f : -1.0f) * 0.58f * std::pow(std::fabs(xf), 0.55f));
						const Vec3 GeoN = (Up + Side * slope).Normalized(Up);
						const Vec3 Pos = N.Position + Side * (xf * HalfW) + Up * drop;
						const Vec3 CanopyN = (Pos - Skeleton.CanopyCenter).Normalized(Vec3(0.0f, 0.0f, 1.0f));
						FTreeVertex V;
						V.Position = Pos;
						V.Normal = Vec3::Lerp(GeoN, CanopyN, TransferW).Normalized(GeoN);
						V.Tangent = Side;
						V.UV0 = Vec2(UCoords[j], SafeV);
						V.UV1 = Vec2(Saturate((Pos - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm)), Height01);
						V.UV2 = Vec2(1.0f, Chain.WindPhase01);
						V.UV3 = Vec2(Frac, Saturate(N.LightExposure));
						V.Color = Vec4(TrunkWindW, BranchWindW, FlutterW, Chain.WindPhase01);
						FoliageSec.Vertices.push_back(V);
					}
				}
				else
				{
					// 3 vertices per cross-section: Left edge, Central Rachis, Right edge
					const float SideOffsets[3] = {-HalfW, 0.0f, HalfW};
					const float UpOffsets[3] = {-ArchDrop, 0.0f, -ArchDrop};
					const float UCoords[3] = {0.03f, 0.50f, 0.97f};
					const Vec3 NormHints[3] = {
						(Up - Side * 0.42f).Normalized(),
						Up,
						(Up + Side * 0.42f).Normalized()
					};

					for (int32_t j = 0; j < 3; ++j)
					{
						const Vec3 Pos = N.Position + Side * SideOffsets[j] + Up * UpOffsets[j];
						const Vec3 CanopyN = (Pos - Skeleton.CanopyCenter).Normalized(Vec3(0.0f, 0.0f, 1.0f));
						FTreeVertex V;
						V.Position = Pos;
						V.Normal = Vec3::Lerp(NormHints[j], CanopyN, TransferW * 0.45f).Normalized(Up);
						V.Tangent = Side;
						V.UV0 = Vec2(UCoords[j], SafeV);
						V.UV1 = Vec2(Saturate((Pos - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm)), Height01);
						V.UV2 = Vec2(1.0f, Chain.WindPhase01);
						V.UV3 = Vec2(Frac, Saturate(N.LightExposure));
						V.Color = Vec4(TrunkWindW, BranchWindW, FlutterW, Chain.WindPhase01);
						FoliageSec.Vertices.push_back(V);
					}
				}
			}

			float TotalArea = 0.0f;
			for (size_t k = 0; k + 1 < Count; ++k)
			{
				const uint32_t R0 = BaseIdx + static_cast<uint32_t>(k) * ColCount;
				const uint32_t R1 = BaseIdx + static_cast<uint32_t>(k + 1) * ColCount;
				for (uint32_t side = 0; side + 1u < ColCount; ++side)
				{
					const uint32_t A = R0 + side;
					const uint32_t B = R1 + side;
					const uint32_t C = R0 + side + 1u;
					const uint32_t D = R1 + side + 1u;
					FoliageSec.Indices.push_back(A);
					FoliageSec.Indices.push_back(B);
					FoliageSec.Indices.push_back(C);
					FoliageSec.Indices.push_back(C);
					FoliageSec.Indices.push_back(B);
					FoliageSec.Indices.push_back(D);
					TotalArea += ComputeTriangleArea(FoliageSec.Vertices[A].Position, FoliageSec.Vertices[B].Position, FoliageSec.Vertices[C].Position);
					TotalArea += ComputeTriangleArea(FoliageSec.Vertices[C].Position, FoliageSec.Vertices[B].Position, FoliageSec.Vertices[D].Position);
				}
			}
			return TotalArea;
		}

		/** Small clustered coconuts tucked directly beneath the palm rosette apex */
		void AppendPalmCoconutCluster(FTreeMeshSection& BarkSec, const FTreeSkeleton& Skeleton)
		{
			Vec3 Apex(0.0f, 0.0f, 0.0f);
			float ApexR = 14.0f;
			for (const FTreeBranchChain& Chain : Skeleton.Chains)
			{
				if (Chain.Role == ETreeChainRole::TrunkOrBranch && Chain.BranchLevel == 0 && !Chain.NodeIds.empty())
				{
					const FTreeNode& Last = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds.back())];
					Apex = Last.Position;
					ApexR = std::max(8.0f, Last.RadiusCm);
					break;
				}
			}
			const int32_t CoconutCount = 7;
			for (int32_t i = 0; i < CoconutCount; ++i)
			{
				const float Az = static_cast<float>(i) * (TwoPi / static_cast<float>(CoconutCount));
				const Vec3 Center = Apex + Vec3(std::cos(Az) * (ApexR * 1.15f), std::sin(Az) * (ApexR * 1.15f), -22.0f - static_cast<float>(i % 2) * 10.0f);
				const float Rx = 11.5f;
				const float Rz = 13.5f;
				const uint32_t BaseIdx = static_cast<uint32_t>(BarkSec.Vertices.size());
				constexpr int32_t Segs = 6;
				constexpr int32_t Rings = 4;
				for (int32_t r = 0; r <= Rings; ++r)
				{
					const float Lat = -HalfPi + Pi * (static_cast<float>(r) / static_cast<float>(Rings));
					const float CR = std::cos(Lat);
					const float SR = std::sin(Lat);
					for (int32_t s = 0; s <= Segs; ++s)
					{
						const float Lon = TwoPi * (static_cast<float>(s) / static_cast<float>(Segs));
						const Vec3 Dir(CR * std::cos(Lon), CR * std::sin(Lon), SR);
						FTreeVertex V;
						V.Position = Center + Vec3(Dir.X * Rx, Dir.Y * Rx, Dir.Z * Rz);
						V.Normal = Dir.Normalized();
						V.Tangent = Vec3(-std::sin(Lon), std::cos(Lon), 0.0f);
						V.UV0 = Vec2(static_cast<float>(s) / static_cast<float>(Segs), static_cast<float>(r) / static_cast<float>(Rings));
						V.UV1 = Vec2(0.15f, 0.96f);
						V.UV2 = Vec2(0.2f, 0.0f);
						V.UV3 = Vec2(0.5f, 0.45f);
						V.Color = Vec4(0.8f, 0.2f, 0.0f, 0.36f);
						BarkSec.Vertices.push_back(V);
					}
				}
				const int32_t Stride = Segs + 1;
				for (int32_t r = 0; r < Rings; ++r)
				{
					for (int32_t s = 0; s < Segs; ++s)
					{
						const uint32_t I00 = BaseIdx + static_cast<uint32_t>(r * Stride + s);
						const uint32_t I10 = I00 + 1u;
						const uint32_t I01 = I00 + static_cast<uint32_t>(Stride);
						const uint32_t I11 = I01 + 1u;
						BarkSec.Indices.push_back(I00); BarkSec.Indices.push_back(I01); BarkSec.Indices.push_back(I10);
						BarkSec.Indices.push_back(I10); BarkSec.Indices.push_back(I01); BarkSec.Indices.push_back(I11);
					}
				}
			}
		}

		/**
		 * Emit one curved botanical foliage element:
		 *  - BotanicalSprigCluster (Photorealistic default): 2 crossed cupped/arched 6-vert, 4-tri tapered fans (8 tris)
		 *    mapped cleanly to 1024x1024 botanical sprig atlas (V=0.98 stem base -> V=0.02 outer shoot tip).
		 *  - OpaqueSolidLeaf: 8-vert, 8-tri solid curved leaf blade (zero alpha overdraw for strict Opaque Nanite).
		 *  - TightCutoutCard: 6-vert, 4-tri single cupped sprig fan.
		 */
		float AppendLeafBlade(
			FTreeMeshSection& FoliageSec,
			const Vec3& Origin,
			const Vec3& ForwardDir,
			const Vec3& UpDir,
			float LengthCm,
			float WidthCm,
			const FTreeCoreParams& Params,
			const Vec3& CanopyCenter,
			float CanopyRadiusCm,
			float TreeHeightCm,
			float TrunkWindW,
			float BranchWindW,
			float BranchLevelNorm,
			float WindPhase01,
			float PhenologyOrderHash,
			float NodeLightExposure,
			bool bEmitSecondaryCrossFan = true)
		{
			const Vec3 Fwd = ForwardDir.Normalized(Vec3(1.0f, 0.0f, 0.0f));
			const Vec3 Side = Vec3::Cross(UpDir, Fwd).Normalized(Vec3(0.0f, 1.0f, 0.0f));
			const Vec3 Up = Vec3::Cross(Fwd, Side).Normalized();

			const float Curl = Clamp(Params.Foliage.LeafCurlAmount, 0.0f, 1.0f) * LengthCm * 0.24f;
			const float Midrib = Clamp(Params.Foliage.LeafMidribFold, 0.0f, 1.0f) * WidthCm * 0.18f;
			const float TransferW = Clamp(Params.Foliage.CanopyNormalTransferWeight, 0.0f, 1.0f);
			const float FlutterAmp = Clamp(Params.Wind.LeafFlutterAmplitude, 0.0f, 2.5f);
			const float LightAO = Saturate(NodeLightExposure);

			auto EmitLeafVert = [&](
				const Vec3& LocalFwd,
				const Vec3& LocalSide,
				const Vec3& LocalUp,
				float Len,
				float Wid,
				float U,
				float V,
				float XFrac,
				float YFrac,
				float ZOffset) -> FTreeVertex
			{
				const Vec3 LocalPos = Origin
					+ LocalFwd * (YFrac * Len)
					+ LocalSide * (XFrac * Wid * 0.5f)
					+ LocalUp * ZOffset;

				const Vec3 GeoN = (LocalUp - LocalSide * (XFrac * Params.Foliage.LeafMidribFold * 0.7f) + LocalFwd * (YFrac * Params.Foliage.LeafCurlAmount * 0.5f)).Normalized(LocalUp);

				Vec3 CanopyDir = (LocalPos - CanopyCenter);
				CanopyDir.Z = std::max(CanopyDir.Z, -CanopyRadiusCm * 0.25f);
				const Vec3 CanopyN = CanopyDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				const Vec3 BlendedN = Vec3::Lerp(GeoN, CanopyN, TransferW).Normalized(CanopyN);

				FTreeVertex Vert;
				Vert.Position = LocalPos;
				Vert.Normal = BlendedN;
				// Tangent aligned to +U (LocalSide) so 2D sprig Normal Map X/Y aligns accurately with surface!
				Vert.Tangent = LocalSide;
				Vert.UV0 = Vec2(U, V);
				Vert.UV1 = Vec2(
					Saturate((LocalPos - CanopyCenter).Length() / std::max(1.0f, CanopyRadiusCm)),
					Saturate(LocalPos.Z / std::max(1.0f, TreeHeightCm)));
				Vert.UV2 = Vec2(BranchLevelNorm, WindPhase01);
				// UV3.X = longitudinal leaf fraction [0..1], UV3.Y = per-node interior canopy light exposure AO [0..1]!
				Vert.UV3 = Vec2(Saturate(YFrac), LightAO);
				Vert.Color = Vec4(
					TrunkWindW,
					BranchWindW,
					Saturate(YFrac * FlutterAmp),
					PhenologyOrderHash);
				return Vert;
			};

			float AreaCm2 = 0.0f;

			if (Params.Foliage.GeometryMode == ELeafGeometryMode::BotanicalSprigCluster)
			{
				// Photorealistic 3D Cupped & Arched Botanical Sprig Spray (2 staggered 9-vert 3x3 curved fronds = 16 tris!)
				// Eliminates flat X-spine card slicing at macro close-up while preserving 100% of sprig UV contours.
				auto EmitSprigFan = [&](const Vec3& FanOrigin, const Vec3& FanFwd, const Vec3& FanSide, const Vec3& FanUp, float Len, float Wid, float RollAsym) -> float
				{
					const uint32_t BaseIdx = static_cast<uint32_t>(FoliageSec.Vertices.size());
					const float FCurl = Clamp(Params.Foliage.LeafCurlAmount, 0.0f, 1.0f) * Len * 0.30f;
					const float FCup = Clamp(Params.Foliage.LeafMidribFold, 0.0f, 1.0f) * Wid * 0.24f;
					const float YFracs[3] = {0.00f, 0.50f, 1.00f};
					const float VCoords[3] = {0.98f, 0.50f, 0.02f};
					const float HalfWEnv[3] = {0.88f, 1.02f, 0.90f};
					const float XFracs[3] = {-1.0f, 0.0f, 1.0f};
					const float UCoords[3] = {0.02f, 0.50f, 0.98f};

					for (int32_t ry = 0; ry < 3; ++ry)
					{
						const float yf = YFracs[ry];
						const float archZ = std::sin(yf * Pi * 0.72f) * (FCurl * 0.35f) - std::pow(yf, 1.65f) * FCurl;
						for (int32_t rx = 0; rx < 3; ++rx)
						{
							const float xf = XFracs[rx] * HalfWEnv[ry];
							// Soft V-cup camber + slight organic asymmetric twist so sprays never look stamped flat
							const float cupZ = (std::fabs(XFracs[rx]) * FCup) * (0.45f + 0.55f * (1.0f - yf * 0.35f))
								+ XFracs[rx] * yf * RollAsym * Wid * 0.09f;
							FTreeVertex V = EmitLeafVert(FanFwd, FanSide, FanUp, Len, Wid, UCoords[rx], VCoords[ry], xf, yf, archZ + cupZ);
							V.Position += (FanOrigin - Origin);
							FoliageSec.Vertices.push_back(V);
						}
					}

					float FanArea = 0.0f;
					for (uint32_t ry = 0; ry < 2; ++ry)
					{
						for (uint32_t rx = 0; rx < 2; ++rx)
						{
							const uint32_t I00 = BaseIdx + ry * 3u + rx;
							const uint32_t I10 = I00 + 1u;
							const uint32_t I01 = I00 + 3u;
							const uint32_t I11 = I01 + 1u;
							FoliageSec.Indices.push_back(I00); FoliageSec.Indices.push_back(I01); FoliageSec.Indices.push_back(I10);
							FoliageSec.Indices.push_back(I10); FoliageSec.Indices.push_back(I01); FoliageSec.Indices.push_back(I11);
							FanArea += ComputeTriangleArea(FoliageSec.Vertices[I00].Position, FoliageSec.Vertices[I01].Position, FoliageSec.Vertices[I10].Position);
							FanArea += ComputeTriangleArea(FoliageSec.Vertices[I10].Position, FoliageSec.Vertices[I01].Position, FoliageSec.Vertices[I11].Position);
						}
					}
					return FanArea;
				};

				const float Asym = (PhenologyOrderHash - 0.5f) * 2.0f;
				// Primary gracefully arched curved foliage spray
				AreaCm2 += EmitSprigFan(Origin, Fwd, Side, Up, LengthCm, WidthCm, Asym);

				// Secondary staggered daughter spray (forks naturally ahead & slightly off-axis — NO rigid X-plane center slice!)
				if (bEmitSecondaryCrossFan)
				{
					const bool bIsPinePad = (Params.Architecture == ETreeArchitectureModel::TieredCloudPine
						|| Params.Architecture == ETreeArchitectureModel::ColossalDragonPine);
					const float CrossRollRad = bIsPinePad
						? DegToRad(20.0f + 8.0f * Asym)
						: DegToRad(26.0f + 12.0f * Asym);
					const float YawFork = DegToRad(bIsPinePad ? 10.0f : 18.0f) * (Asym >= 0.0f ? 1.0f : -1.0f);
					const Vec3 Fwd2 = RotateAroundAxis((Fwd + Up * (0.14f + 0.08f * Asym)).Normalized(), Up, YawFork).Normalized();
					const Vec3 Side2 = RotateAroundAxis(Vec3::Cross(Up, Fwd2).Normalized(Side), Fwd2, CrossRollRad).Normalized();
					const Vec3 Up2 = Vec3::Cross(Fwd2, Side2).Normalized();
					const Vec3 ForkOrigin = Origin + Fwd * (LengthCm * 0.14f) + Side * (WidthCm * 0.06f * Asym) + Up * (LengthCm * 0.05f);
					AreaCm2 += EmitSprigFan(ForkOrigin, Fwd2, Side2, Up2, LengthCm * 0.84f, WidthCm * 0.84f, -Asym);
				}
			}
			else if (Params.Foliage.GeometryMode == ELeafGeometryMode::OpaqueSolidLeaf)
			{
				const uint32_t BaseIdx = static_cast<uint32_t>(FoliageSec.Vertices.size());
				const FTreeVertex Verts[8] = {
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.50f, 0.98f,  0.00f, 0.00f,  0.0f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.11f, 0.72f, -0.78f, 0.28f,  Midrib - Curl * 0.08f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.50f, 0.70f,  0.00f, 0.30f, -Midrib * 0.25f - Curl * 0.06f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.89f, 0.72f,  0.78f, 0.28f,  Midrib - Curl * 0.08f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.06f, 0.34f, -0.88f, 0.66f,  Midrib * 0.90f - Curl * 0.45f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.50f, 0.32f,  0.00f, 0.68f, -Midrib * 0.20f - Curl * 0.42f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.94f, 0.34f,  0.88f, 0.66f,  Midrib * 0.90f - Curl * 0.45f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.50f, 0.02f,  0.00f, 1.00f, -Curl)
				};
				FoliageSec.Vertices.insert(FoliageSec.Vertices.end(), Verts, Verts + 8);

				const uint32_t LocalTris[24] = {
					0, 1, 2,  0, 2, 3,
					1, 4, 5,  1, 5, 2,
					2, 5, 6,  2, 6, 3,
					4, 7, 5,  5, 7, 6
				};
				for (int i = 0; i < 24; i += 3)
				{
					const uint32_t A = BaseIdx + LocalTris[i];
					const uint32_t B = BaseIdx + LocalTris[i + 1];
					const uint32_t C = BaseIdx + LocalTris[i + 2];
					FoliageSec.Indices.push_back(A);
					FoliageSec.Indices.push_back(B);
					FoliageSec.Indices.push_back(C);
					AreaCm2 += ComputeTriangleArea(FoliageSec.Vertices[A].Position, FoliageSec.Vertices[B].Position, FoliageSec.Vertices[C].Position);
				}
			}
			else
			{
				// TightCutoutCard: single 6-vertex, 4-triangle tapered cupped fan
				const uint32_t BaseIdx = static_cast<uint32_t>(FoliageSec.Vertices.size());
				const FTreeVertex Verts[6] = {
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.50f, 0.98f,  0.00f, 0.00f,  0.0f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.05f, 0.65f, -0.95f, 0.35f,  Midrib * 0.75f - Curl * 0.15f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.95f, 0.65f,  0.95f, 0.35f,  Midrib * 0.75f - Curl * 0.15f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.12f, 0.28f, -0.82f, 0.72f,  Midrib * 0.55f - Curl * 0.52f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.88f, 0.28f,  0.82f, 0.72f,  Midrib * 0.55f - Curl * 0.52f),
					EmitLeafVert(Fwd, Side, Up, LengthCm, WidthCm, 0.50f, 0.02f,  0.00f, 1.00f, -Curl)
				};
				FoliageSec.Vertices.insert(FoliageSec.Vertices.end(), Verts, Verts + 6);

				const uint32_t Tris[12] = {
					0, 1, 2,
					1, 3, 2,
					2, 3, 4,
					3, 5, 4
				};
				for (int i = 0; i < 12; i += 3)
				{
					const uint32_t A = BaseIdx + Tris[i];
					const uint32_t B = BaseIdx + Tris[i + 1];
					const uint32_t C = BaseIdx + Tris[i + 2];
					FoliageSec.Indices.push_back(A);
					FoliageSec.Indices.push_back(B);
					FoliageSec.Indices.push_back(C);
					AreaCm2 += ComputeTriangleArea(FoliageSec.Vertices[A].Position, FoliageSec.Vertices[B].Position, FoliageSec.Vertices[C].Position);
				}
			}

			return AreaCm2;
		}

		/** Emit a small cupped 3D blossom or fruit cluster on a terminal node (Material Slot 2) */
		void AppendBlossomCluster(
			FTreeMeshSection& BlossomSec,
			const Vec3& Origin,
			const Vec3& OutwardDir,
			float SizeCm,
			const Vec3& CanopyCenter,
			float CanopyRadiusCm,
			float TreeHeightCm,
			float TrunkWindW,
			float BranchWindW,
			float WindPhase01,
			float PhenologyOrderHash,
			float NodeLightExposure)
		{
			Vec3 T, B;
			const Vec3 Up = OutwardDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			BuildOrthonormalBasis(Up, T, B);

			const uint32_t BaseIdx = static_cast<uint32_t>(BlossomSec.Vertices.size());
			const Vec3 CanopyN = (Origin - CanopyCenter).Normalized(Vec3(0.0f, 0.0f, 1.0f));

			FTreeVertex CenterV;
			CenterV.Position = Origin;
			CenterV.Normal = CanopyN;
			CenterV.Tangent = T;
			CenterV.UV0 = Vec2(0.5f, 0.5f);
			CenterV.UV1 = Vec2(Saturate((Origin - CanopyCenter).Length() / std::max(1.0f, CanopyRadiusCm)), Saturate(Origin.Z / std::max(1.0f, TreeHeightCm)));
			CenterV.UV2 = Vec2(1.0f, WindPhase01);
			CenterV.UV3 = Vec2(0.5f, Saturate(NodeLightExposure));
			CenterV.Color = Vec4(TrunkWindW, BranchWindW, 0.65f, PhenologyOrderHash);
			BlossomSec.Vertices.push_back(CenterV);

			for (int32_t p = 0; p < 5; ++p)
			{
				const float Ang = static_cast<float>(p) * (TwoPi / 5.0f);
				const Vec3 Dir = (T * std::cos(Ang) + B * std::sin(Ang)) * SizeCm + Up * (SizeCm * 0.42f);
				FTreeVertex PV = CenterV;
				PV.Position = Origin + Dir;
				PV.UV0 = Vec2(0.5f + 0.45f * std::cos(Ang), 0.5f + 0.45f * std::sin(Ang));
				PV.Color.Z = 0.95f;
				BlossomSec.Vertices.push_back(PV);
			}

			for (int32_t p = 0; p < 5; ++p)
			{
				const uint32_t P0 = BaseIdx + 1u + static_cast<uint32_t>(p);
				const uint32_t P1 = BaseIdx + 1u + static_cast<uint32_t>((p + 1) % 5);
				BlossomSec.Indices.push_back(BaseIdx);
				BlossomSec.Indices.push_back(P0);
				BlossomSec.Indices.push_back(P1);
			}
		}

		/** True for dual-variant side-by-side single-leaf atlases (Left U=[0..0.5] mature, Right U=[0.5..1] young) */
		bool IsDualVariantSingleLeafAtlas(EFoliageSprigStyle Style)
		{
			return Style == EFoliageSprigStyle::OakLobedSprig
				|| Style == EFoliageSprigStyle::MaplePalmateSprig
				|| Style == EFoliageSprigStyle::BirchSerratedSprig
				|| Style == EFoliageSprigStyle::WillowHangingFrond;
		}

		/** True for wide palmate, fan, digitate-compound, or irregular conifer spray silhouettes that need a wide 3D contour */
		bool IsWideSingleLeafContour(EFoliageSprigStyle Style)
		{
			return Style == EFoliageSprigStyle::MaplePalmateSprig
				|| Style == EFoliageSprigStyle::GinkgoFanSprig
				|| Style == EFoliageSprigStyle::BaobabCompoundSprig
				|| Style == EFoliageSprigStyle::PineNeedleFan
				|| Style == EFoliageSprigStyle::SpruceNeedleSpray
				|| Style == EFoliageSprigStyle::CypressScaleSpray
				|| Style == EFoliageSprigStyle::AcaciaBipinnateSpray
				|| Style == EFoliageSprigStyle::RedwoodFlatSpray;
		}

		/**
		 * Emit a single real 3D contoured leaf blade or needle spray (4x3 = 12 verts, 12 tris) tightly wrapping a single-leaf/spray scan.
		 * Compact 12-tri budget supports 35k-60k individual 3D leaves per hero tree for billowing crown fullness under UE 5.9 Nanite Voxels.
		 */
		float AppendSingle3DContouredLeaf(
			FTreeMeshSection& FoliageSec,
			const Vec3& Origin,
			const Vec3& ForwardDir,
			const Vec3& UpDir,
			float LengthCm,
			float WidthCm,
			float UMin,
			float UMax,
			float WavePhase,
			float ArchSign,
			const FTreeCoreParams& Params,
			const Vec3& CanopyCenter,
			float CanopyRadiusCm,
			float TreeHeightCm,
			float TrunkWindW,
			float BranchWindW,
			float BranchLevelNorm,
			float WindPhase01,
			float PhenologyOrderHash,
			float NodeLightExposure,
			bool bWideContour = false)
		{
			const Vec3 Fwd = ForwardDir.Normalized(Vec3(1.0f, 0.0f, 0.0f));
			const Vec3 Side = Vec3::Cross(UpDir, Fwd).Normalized(Vec3(0.0f, 1.0f, 0.0f));
			const Vec3 Up = Vec3::Cross(Fwd, Side).Normalized();

			// Keep per-leaf geometric normals largely independent (0.06..0.20 canopy blend max) so real 3D sunlight & specular pop!
			const float TransferW = std::min(0.20f, Clamp(Params.Foliage.CanopyNormalTransferWeight, 0.0f, 1.0f));
			const float FlutterAmp = Clamp(Params.Wind.LeafFlutterAmplitude, 0.0f, 2.5f);
			const float LightAO = Saturate(NodeLightExposure);
			const float CurlScale = 0.55f + 0.90f * Clamp(Params.Foliage.LeafCurlAmount, 0.0f, 1.0f);
			const float FoldScale = 0.55f + 0.95f * Clamp(Params.Foliage.LeafMidribFold, 0.0f, 1.0f);

			const uint32_t BaseIdx = static_cast<uint32_t>(FoliageSec.Vertices.size());
			const float YFracs[4]   = {0.00f, 0.30f, 0.68f, 1.00f};
			const float VCoords[4]  = {0.98f, 0.69f, 0.31f, 0.02f};
			const float NarrowEnv[4]= {0.16f, 0.88f, 1.02f, 0.48f};
			const float WideEnv[4]  = {0.82f, 1.02f, 1.04f, 0.96f};
			const float* HalfWEnv   = bWideContour ? WideEnv : NarrowEnv;
			const float XCols[3]    = {-1.0f, 0.0f, 1.0f};
			const float UCols[3]    = {UMin, 0.5f * (UMin + UMax), UMax};

			for (int32_t ry = 0; ry < 4; ++ry)
			{
				const float yf = YFracs[ry];
				const float archZ = std::sin(yf * Pi * 0.80f) * (LengthCm * 0.10f * ArchSign)
					- std::pow(yf, 1.75f) * (LengthCm * 0.20f * CurlScale);
				for (int32_t rx = 0; rx < 3; ++rx)
				{
					const float xCol = XCols[rx];
					const float xf = xCol * HalfWEnv[ry];
					const float cupZ = std::fabs(xCol) * (WidthCm * (bWideContour ? 0.10f : 0.13f) * FoldScale) * (0.28f + 0.72f * std::sin(yf * Pi * 0.92f))
						+ xCol * std::sin(yf * Pi * 2.1f + WavePhase) * (WidthCm * (bWideContour ? 0.042f : 0.052f));
					const Vec3 LocalPos = Origin + Fwd * (yf * LengthCm) + Side * (xf * WidthCm * 0.5f) + Up * (archZ + cupZ);

					const float dArchDy = std::cos(yf * Pi * 0.80f) * (0.24f * ArchSign) - 1.75f * std::pow(std::max(0.02f, yf), 0.75f) * (0.20f * CurlScale);
					const Vec3 GeoN = (Up - Side * (xCol * (bWideContour ? 0.24f : 0.30f) * FoldScale) - Fwd * dArchDy).Normalized(Up);
					Vec3 CanopyDir = LocalPos - CanopyCenter;
					CanopyDir.Z = std::max(CanopyDir.Z, -CanopyRadiusCm * 0.20f);
					const Vec3 CanopyN = CanopyDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));

					FTreeVertex Vert;
					Vert.Position = LocalPos;
					Vert.Normal = Vec3::Lerp(GeoN, CanopyN, TransferW).Normalized(GeoN);
					Vert.Tangent = Side;
					Vert.UV0 = Vec2(UCols[rx], VCoords[ry]);
					Vert.UV1 = Vec2(
						Saturate((LocalPos - CanopyCenter).Length() / std::max(1.0f, CanopyRadiusCm)),
						Saturate(LocalPos.Z / std::max(1.0f, TreeHeightCm)));
					Vert.UV2 = Vec2(BranchLevelNorm, WindPhase01);
					Vert.UV3 = Vec2(Saturate(yf), LightAO);
					Vert.Color = Vec4(
						TrunkWindW,
						BranchWindW,
						Saturate(yf * FlutterAmp),
						PhenologyOrderHash);
					FoliageSec.Vertices.push_back(Vert);
				}
			}

			float AreaCm2 = 0.0f;
			for (uint32_t ry = 0; ry < 3; ++ry)
			{
				for (uint32_t rx = 0; rx < 2; ++rx)
				{
					const uint32_t I00 = BaseIdx + ry * 3u + rx;
					const uint32_t I10 = I00 + 1u;
					const uint32_t I01 = I00 + 3u;
					const uint32_t I11 = I01 + 1u;
					FoliageSec.Indices.push_back(I00); FoliageSec.Indices.push_back(I01); FoliageSec.Indices.push_back(I10);
					FoliageSec.Indices.push_back(I10); FoliageSec.Indices.push_back(I01); FoliageSec.Indices.push_back(I11);
					AreaCm2 += ComputeTriangleArea(FoliageSec.Vertices[I00].Position, FoliageSec.Vertices[I01].Position, FoliageSec.Vertices[I10].Position);
					AreaCm2 += ComputeTriangleArea(FoliageSec.Vertices[I10].Position, FoliageSec.Vertices[I01].Position, FoliageSec.Vertices[I11].Position);
				}
			}
			return AreaCm2;
		}

		/** Emit real cascading 3D curved narrow lanceolate willow leaves along a hanging WeepingCurtain chain. */
		float AppendWeepingCurtainNanite3DLeaves(
			FTreeMeshSection& FoliageSec,
			const FTreeSkeleton& Skeleton,
			const FTreeBranchChain& Chain,
			const FTreeCoreParams& Params,
			float WidthScale,
			uint64_t Seed,
			int32_t& OutLeafCount)
		{
			if (Chain.NodeIds.size() < 2)
			{
				return 0.0f;
			}
			Rng Random(Seed ^ static_cast<uint64_t>(Chain.BranchId) * 2654435761ULL ^ 0x51A7F3ULL);
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const float FlutterAmp = Clamp(Params.Wind.LeafFlutterAmplitude, 0.0f, 2.5f);
			const float LeafBaseLen = Clamp(Params.Foliage.LeafLengthCm * WidthScale, 15.0f, 26.0f);
			// T_Single_WillowLeaf occupies ~42% of its 512px half-slot width, so quad width ~0.60*len yields a delicate lanceolate willow leaf!
			const float LeafBaseWid = std::max(8.5f, LeafBaseLen * 0.60f);

			float TotalArea = 0.0f;
			float AccDist = 0.0f;
			float NextStep = Random.NextRange(5.0f, 11.0f);
			const float BaseAz = Random.NextRange(0.0f, TwoPi);
			int32_t Emitted = 0;
			constexpr int32_t MaxLeavesPerChain = 40;

			for (size_t k = 0; k + 1 < Chain.NodeIds.size() && Emitted < MaxLeavesPerChain; ++k)
			{
				const FTreeNode& N0 = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k])];
				const FTreeNode& N1 = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k + 1])];
				const float SegLen = (N1.Position - N0.Position).Length();
				const float PrevDist = AccDist;
				AccDist += SegLen;
				while (NextStep <= AccDist && Emitted < MaxLeavesPerChain)
				{
					const float T = (SegLen > 1e-4f) ? Saturate((NextStep - PrevDist) / SegLen) : 0.0f;
					const Vec3 Pos = Vec3::Lerp(N0.Position, N1.Position, T);
					const float Frac = static_cast<float>(k) / static_cast<float>(Chain.NodeIds.size() - 1);
					const float Height01 = Saturate(Pos.Z / TreeHeight);
					const float TrunkWindW = Saturate(std::pow(Height01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
					const float BranchWindW = Saturate(Lerp(N0.BranchWindWeight, N1.BranchWindWeight, T) * Params.Wind.BranchBendAmplitude);
					const float Exposure = Lerp(N0.LightExposure, N1.LightExposure, T);

					// Alternate drooping opposite pairs spiraling along the slender pendulous withe
					const int32_t PairSize = (Emitted + 1 < MaxLeavesPerChain) ? 2 : 1;
					const float PairAz = BaseAz + static_cast<float>(Emitted) * GoldenAngleRad;
					for (int32_t p = 0; p < PairSize; ++p)
					{
						const float Az = PairAz + static_cast<float>(p) * Pi + Random.NextRange(-0.28f, 0.28f);
						const Vec3 Radial(std::cos(Az), std::sin(Az), 0.0f);
						const Vec3 LeafFwd = (Radial * Random.NextRange(0.32f, 0.56f) + Vec3(0.0f, 0.0f, Random.NextRange(-0.92f, -0.72f))).Normalized();
						const Vec3 LeafUp = (Radial * 0.85f + Vec3(0.0f, 0.0f, 0.35f)).Normalized();
						const float RollRad = DegToRad(Random.NextRange(-36.0f, 36.0f));
						const Vec3 RolledUp = RotateAroundAxis(LeafUp, LeafFwd, RollRad).Normalized(LeafUp);
						const float Jitter = Random.NextRange(0.78f, 1.24f) * Lerp(1.08f, 0.72f, SmoothStep(0.65f, 1.0f, Frac));
						const bool bYoung = (Random.NextFloat() < Lerp(0.28f, 0.76f, Frac));
						const float UMin = bYoung ? 0.515f : 0.015f;
						const float UMax = bYoung ? 0.985f : 0.485f;
						const float WillowHash = Saturate(Lerp(Chain.WindPhase01, Random.NextFloat(), 0.72f));
						TotalArea += AppendSingle3DContouredLeaf(
							FoliageSec,
							Pos + Radial * 0.35f,
							LeafFwd,
							RolledUp,
							LeafBaseLen * Jitter,
							LeafBaseWid * Jitter,
							UMin,
							UMax,
							Random.NextRange(0.0f, TwoPi),
							(Random.NextFloat() < 0.65f) ? 1.0f : -1.0f,
							Params,
							Skeleton.CanopyCenter,
							Skeleton.CanopyRadiusCm,
							TreeHeight,
							TrunkWindW,
							BranchWindW,
							1.0f,
							Chain.WindPhase01,
							WillowHash,
							Saturate(Exposure * FlutterAmp > 0.0f ? Exposure : 0.75f),
							/*bWideContour=*/false);
						++Emitted;
						++OutLeafCount;
					}
					NextStep += Random.NextRange(13.0f, 20.0f);
				}
			}
			return TotalArea;
		}

		/**
		 * Emit a single real 3D cupped 5-petal Yoshino Sakura blossom (11 verts, 10 tris ruffled bowl on BlossomSec)
		 * anchored to its parent twig/umbel hub via a slender tapered pedicel ribbon (2 tris on BarkSec).
		 * Compact 12-tri budget supports 60k-80k real 3D blossoms for lush billowing Yoshino cherry clouds!
		 */
		float AppendSingle3DSakuraFlower(
			FTreeMeshSection& BlossomSec,
			FTreeMeshSection* BarkSec,
			const Vec3& StemAnchor,
			const Vec3& FlowerCenter,
			const Vec3& FaceDir,
			float DiameterCm,
			float RotOffsetRad,
			float PetalWavePhase,
			const FTreeCoreParams& Params,
			const Vec3& CanopyCenter,
			float CanopyRadiusCm,
			float TreeHeightCm,
			float TrunkWindW,
			float BranchWindW,
			float BranchLevelNorm,
			float WindPhase01,
			float PhenologyOrderHash,
			float NodeLightExposure)
		{
			const float R = DiameterCm * 0.5f;
			const Vec3 NFace = FaceDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Vec3 T, B;
			BuildOrthonormalBasis(NFace, T, B);

			const float TransferW = std::min(0.10f, Clamp(Params.Foliage.CanopyNormalTransferWeight, 0.0f, 1.0f));
			const float FlutterAmp = Clamp(Params.Wind.LeafFlutterAmplitude, 0.0f, 2.5f);
			const float LightAO = Saturate(NodeLightExposure);
			const Vec3 CalyxPos = FlowerCenter - NFace * (R * 0.24f);

			// 1. Slender tapered pedicel ribbon connecting umbel hub cleanly to calyx back (2 tris, zero floating blossoms!)
			if (BarkSec && (FlowerCenter - StemAnchor).LengthSq() > 0.25f)
			{
				const Vec3 StemDir = (CalyxPos - StemAnchor).Normalized(NFace);
				const Vec3 Side = Vec3::Cross(StemDir, T).Normalized(B);
				const float WBase = 0.24f;
				const float WTip  = 0.14f;
				const uint32_t SBase = static_cast<uint32_t>(BarkSec->Vertices.size());
				auto EmitS = [&](const Vec3& P, float U, float V)
				{
					FTreeVertex SV;
					SV.Position = P;
					SV.Normal = Vec3::Cross(Side, StemDir).Normalized(NFace);
					SV.Tangent = Side;
					SV.UV0 = Vec2(U, V);
					SV.UV1 = Vec2(Saturate((P - CanopyCenter).Length() / std::max(1.0f, CanopyRadiusCm)), Saturate(P.Z / std::max(1.0f, TreeHeightCm)));
					SV.UV2 = Vec2(1.0f, WindPhase01);
					SV.UV3 = Vec2(V, LightAO);
					SV.Color = Vec4(TrunkWindW, BranchWindW, 0.0f, PhenologyOrderHash);
					BarkSec->Vertices.push_back(SV);
				};
				EmitS(StemAnchor - Side * WBase, 0.0f, 0.0f);
				EmitS(StemAnchor + Side * WBase, 0.2f, 0.0f);
				EmitS(CalyxPos   - Side * WTip,  0.0f, 0.25f);
				EmitS(CalyxPos   + Side * WTip,  0.2f, 0.25f);
				BarkSec->Indices.push_back(SBase + 0u); BarkSec->Indices.push_back(SBase + 1u); BarkSec->Indices.push_back(SBase + 2u);
				BarkSec->Indices.push_back(SBase + 1u); BarkSec->Indices.push_back(SBase + 3u); BarkSec->Indices.push_back(SBase + 2u);
			}

			// 2. Smooth 3D cupped 5-petal bowl (1 recessed center + 10 scalloped outer rim = 11 verts, 10 tris)
			const uint32_t BaseIdx = static_cast<uint32_t>(BlossomSec.Vertices.size());
			auto EmitFlowerVert = [&](const Vec3& Pos, const Vec3& LocalGeoN, const Vec2& UV0, float CupFrac)
			{
				Vec3 CanopyDir = Pos - CanopyCenter;
				CanopyDir.Z = std::max(CanopyDir.Z, -CanopyRadiusCm * 0.20f);
				const Vec3 CanopyN = CanopyDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				FTreeVertex V;
				V.Position = Pos;
				V.Normal = Vec3::Lerp(LocalGeoN, CanopyN, TransferW).Normalized(LocalGeoN);
				V.Tangent = T;
				V.UV0 = UV0;
				V.UV1 = Vec2(
					Saturate((Pos - CanopyCenter).Length() / std::max(1.0f, CanopyRadiusCm)),
					Saturate(Pos.Z / std::max(1.0f, TreeHeightCm)));
				V.UV2 = Vec2(BranchLevelNorm, WindPhase01);
				V.UV3 = Vec2(CupFrac, LightAO);
				V.Color = Vec4(TrunkWindW, BranchWindW, Saturate((0.25f + 0.75f * CupFrac) * FlutterAmp), PhenologyOrderHash);
				BlossomSec.Vertices.push_back(V);
			};

			// Vertex 0: recessed calyx throat center
			EmitFlowerVert(CalyxPos, NFace, Vec2(0.50f, 0.50f), 0.0f);

			// Vertices 1..10: 10 scalloped outer petal crest & sinus vertices
			for (int32_t j = 0; j < 10; ++j)
			{
				const bool bIsCrest = ((j % 2) == 0);
				const float LocalAng = static_cast<float>(j) * (TwoPi / 10.0f);
				const float WorldAng = LocalAng + RotOffsetRad;
				const Vec3 RadDir = T * std::cos(WorldAng) + B * std::sin(WorldAng);
				const float Wave = std::sin(static_cast<float>(j) * 1.9f + PetalWavePhase);
				const float RScale = bIsCrest ? 1.00f : 0.90f;
				const float CupLift = bIsCrest ? (0.34f + 0.10f * Wave) : (0.18f - 0.04f * Wave);
				const Vec3 Pos = FlowerCenter + RadDir * (R * RScale) + NFace * (R * CupLift);
				const Vec3 GeoN = (NFace - RadDir * 0.48f).Normalized(NFace);
				const Vec2 UV(0.50f + 0.49f * RScale * std::cos(LocalAng), 0.50f - 0.49f * RScale * std::sin(LocalAng));
				EmitFlowerVert(Pos, GeoN, UV, 1.0f);
			}

			float AreaCm2 = 0.0f;
			for (uint32_t j = 0; j < 10; ++j)
			{
				const uint32_t O0 = BaseIdx + 1u + j;
				const uint32_t O1 = BaseIdx + 1u + ((j + 1u) % 10u);
				BlossomSec.Indices.push_back(BaseIdx);
				BlossomSec.Indices.push_back(O0);
				BlossomSec.Indices.push_back(O1);
				AreaCm2 += ComputeTriangleArea(
					BlossomSec.Vertices[BaseIdx].Position,
					BlossomSec.Vertices[O0].Position,
					BlossomSec.Vertices[O1].Position);
			}
			return AreaCm2;
		}

		/** Emit a sleek 3D tapered luminous spirit light-curtain / blossom waterfall ribbon into Slot 2 (BlossomFruit) */
		void AppendMythicSpiritRibbonMesh(
			FTreeMeshSection& SpiritSec,
			const FTreeSkeleton& Skeleton,
			const FTreeBranchChain& Chain,
			const FTreeCoreParams& Params,
			uint64_t Seed)
		{
			if (Chain.NodeIds.size() < 3)
			{
				return;
			}
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const int32_t Sides = Params.bFastPreview ? 3 : 4;
			const size_t StartIdx = (Chain.ParentNodeId >= 0) ? 1u : 0u;
			const size_t Count = Chain.NodeIds.size() - StartIdx;
			if (Count < 2)
			{
				return;
			}

			const float PhaseOffset = static_cast<float>((Seed + static_cast<uint64_t>(Chain.BranchId) * 73u) % 97u) * 0.064f;
			const uint32_t BaseV = static_cast<uint32_t>(SpiritSec.Vertices.size());

			for (size_t k = 0; k < Count; ++k)
			{
				const FTreeNode& N = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[StartIdx + k])];
				const float Frac = static_cast<float>(k) / static_cast<float>(std::max<size_t>(1, Count - 1));
				const Vec3 Tan = N.Direction.Normalized(Vec3(0.0f, 0.0f, -1.0f));
				Vec3 Right, Fwd;
				BuildOrthonormalBasis(Tan, Right, Fwd);

				// Shimmering silk-and-pearl bead undulation along hanging spirit light streams!
				const float PearlPulse = 1.0f + 0.42f * std::sin(Frac * Pi * 5.0f + PhaseOffset);
				const float TipTaper = (k + 1 == Count) ? 0.14f : Lerp(1.05f, 0.42f, Frac);
				const float LocalR = std::max(3.5f, N.RadiusCm * PearlPulse * TipTaper);

				const float Height01 = Saturate(N.Position.Z / TreeHeight);
				const float TrunkWindW = Saturate(std::pow(Height01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
				const float BranchWindW = Saturate(N.BranchWindWeight * Params.Wind.BranchBendAmplitude);
				const float FlutterW = Saturate(Frac * 0.85f * Params.Wind.LeafFlutterAmplitude);

				for (int32_t s = 0; s < Sides; ++s)
				{
					const float Ang = (static_cast<float>(s) / static_cast<float>(Sides)) * TwoPi + Frac * 2.2f;
					const Vec3 Rad = (Right * std::cos(Ang) + Fwd * std::sin(Ang)).Normalized();
					FTreeVertex V;
					V.Position = N.Position + Rad * LocalR;
					V.Normal = Rad;
					V.Tangent = Tan;
					V.UV0 = Vec2(static_cast<float>(s) / static_cast<float>(Sides), Frac);
					V.UV1 = Vec2(Saturate((N.Position - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm)), Height01);
					V.UV2 = Vec2(1.0f, Chain.WindPhase01);
					V.UV3 = Vec2(Frac, 0.96f);
					V.Color = Vec4(TrunkWindW, BranchWindW, FlutterW, Chain.WindPhase01);
					SpiritSec.Vertices.push_back(V);
				}
			}

			for (size_t k = 0; k + 1 < Count; ++k)
			{
				const uint32_t R0 = BaseV + static_cast<uint32_t>(k) * static_cast<uint32_t>(Sides);
				const uint32_t R1 = BaseV + static_cast<uint32_t>(k + 1) * static_cast<uint32_t>(Sides);
				for (int32_t s = 0; s < Sides; ++s)
				{
					const uint32_t sn = static_cast<uint32_t>((s + 1) % Sides);
					SpiritSec.Indices.push_back(R0 + static_cast<uint32_t>(s));
					SpiritSec.Indices.push_back(R1 + static_cast<uint32_t>(s));
					SpiritSec.Indices.push_back(R0 + sn);

					SpiritSec.Indices.push_back(R0 + sn);
					SpiritSec.Indices.push_back(R1 + static_cast<uint32_t>(s));
					SpiritSec.Indices.push_back(R1 + sn);
				}
			}
		}

		/** Emit a 3D luminous Spirit Orb + Runic Halo, Faceted Jade/Astral Crystal, Immortal Spirit Peach, or Blossom Star */
		void AppendMythicSpiritAnchorMesh(
			FTreeMeshSection& SpiritSec,
			const FMythicSpiritAnchor& Anchor,
			const FTreeSkeleton& Skeleton,
			const FTreeCoreParams& Params)
		{
			const float R = std::max(8.0f, Anchor.RadiusCm);
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const float Height01 = Saturate(Anchor.Position.Z / TreeHeight);
			const float TrunkWindW = Saturate(std::pow(Height01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
			const float BranchWindW = Saturate(Anchor.WindWeight * Params.Wind.BranchBendAmplitude);
			const float FlutterW = Saturate(0.32f * Params.Wind.LeafFlutterAmplitude);
			const Vec2 UV1Val(
				Saturate((Anchor.Position - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm)),
				Height01);

			const Vec3 UpAxis = Anchor.Axis.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Vec3 AxisX, AxisY;
			BuildOrthonormalBasis(UpAxis, AxisX, AxisY);

			auto EmitVert = [&](const Vec3& Pos, const Vec3& Norm, const Vec2& UV0, float GlowFrac) -> uint32_t
			{
				FTreeVertex V;
				V.Position = Pos;
				V.Normal = Norm.Normalized(UpAxis);
				V.Tangent = AxisX;
				V.UV0 = UV0;
				V.UV1 = UV1Val;
				V.UV2 = Vec2(1.0f, Anchor.Phase01);
				V.UV3 = Vec2(GlowFrac, 1.0f);
				V.Color = Vec4(TrunkWindW, BranchWindW, FlutterW, Anchor.Phase01);
				const uint32_t Idx = static_cast<uint32_t>(SpiritSec.Vertices.size());
				SpiritSec.Vertices.push_back(V);
				return Idx;
			};

			if (Anchor.Kind == 1)
			{
				// Faceted Elongated Hexagonal Jade / Astral Floating Crystal Shard (crisp bevels & double spires!)
				constexpr int32_t Sides = 6;
				const float HalfLen = R * 2.15f;
				const float WaistZ = R * 0.52f;
				const float WaistR = R * 0.78f;

				const uint32_t TopIdx = EmitVert(Anchor.Position + UpAxis * HalfLen, UpAxis, Vec2(0.5f, 1.0f), 1.0f);
				const uint32_t BotIdx = EmitVert(Anchor.Position - UpAxis * HalfLen, -UpAxis, Vec2(0.5f, 0.0f), 0.75f);
				uint32_t UpperRing[Sides];
				uint32_t LowerRing[Sides];
				for (int32_t s = 0; s < Sides; ++s)
				{
					const float Ang = static_cast<float>(s) * (TwoPi / static_cast<float>(Sides)) + Anchor.Phase01 * TwoPi;
					const Vec3 Rad = (AxisX * std::cos(Ang) + AxisY * std::sin(Ang)).Normalized();
					UpperRing[s] = EmitVert(Anchor.Position + UpAxis * WaistZ + Rad * WaistR, (Rad + UpAxis * 0.25f).Normalized(), Vec2(static_cast<float>(s) / 6.0f, 0.68f), 0.94f);
					LowerRing[s] = EmitVert(Anchor.Position - UpAxis * WaistZ + Rad * (WaistR * 0.92f), (Rad - UpAxis * 0.25f).Normalized(), Vec2(static_cast<float>(s) / 6.0f, 0.32f), 0.85f);
				}
				for (int32_t s = 0; s < Sides; ++s)
				{
					const int32_t sn = (s + 1) % Sides;
					SpiritSec.Indices.push_back(TopIdx); SpiritSec.Indices.push_back(UpperRing[s]); SpiritSec.Indices.push_back(UpperRing[sn]);
					SpiritSec.Indices.push_back(UpperRing[s]); SpiritSec.Indices.push_back(LowerRing[s]); SpiritSec.Indices.push_back(UpperRing[sn]);
					SpiritSec.Indices.push_back(UpperRing[sn]); SpiritSec.Indices.push_back(LowerRing[s]); SpiritSec.Indices.push_back(LowerRing[sn]);
					SpiritSec.Indices.push_back(BotIdx); SpiritSec.Indices.push_back(LowerRing[sn]); SpiritSec.Indices.push_back(LowerRing[s]);
				}
				return;
			}

			if (Anchor.Kind == 2)
			{
				// Sculpted Immortal Spirit Peach (千年蟠桃: plump clefted heart-cheeks tapering to a pointed luminous tip!)
				constexpr int32_t Sides = 8;
				constexpr int32_t Rings = 4;
				const float RingZ[Rings] = {-0.75f, -0.15f, 0.45f, 0.95f};
				const float RingRad[Rings] = {0.72f, 1.08f, 0.88f, 0.44f};

				const uint32_t StemTop = EmitVert(Anchor.Position - UpAxis * (R * 0.92f), -UpAxis, Vec2(0.5f, 0.0f), 0.65f);
				const uint32_t PointTip = EmitVert(Anchor.Position + UpAxis * (R * 1.38f), UpAxis, Vec2(0.5f, 1.0f), 1.0f);
				uint32_t Grid[Rings][Sides];
				for (int32_t r = 0; r < Rings; ++r)
				{
					for (int32_t s = 0; s < Sides; ++s)
					{
						const float Ang = static_cast<float>(s) * (TwoPi / static_cast<float>(Sides));
						// Authentic subtle peach cleft indentation along one meridian
						const float Cleft = 1.0f - 0.14f * std::pow(std::max(0.0f, std::cos(Ang)), 4.0f);
						const Vec3 Rad = (AxisX * std::cos(Ang) + AxisY * std::sin(Ang)).Normalized();
						const Vec3 LocalP = Anchor.Position + UpAxis * (RingZ[r] * R) + Rad * (RingRad[r] * R * Cleft);
						const Vec3 Norm = (Rad + UpAxis * (RingZ[r] * 0.45f)).Normalized();
						Grid[r][s] = EmitVert(LocalP, Norm, Vec2(static_cast<float>(s) / static_cast<float>(Sides), static_cast<float>(r + 1) / 5.0f), Lerp(0.72f, 0.98f, static_cast<float>(r) / 3.0f));
					}
				}
				for (int32_t s = 0; s < Sides; ++s)
				{
					const int32_t sn = (s + 1) % Sides;
					SpiritSec.Indices.push_back(StemTop); SpiritSec.Indices.push_back(Grid[0][sn]); SpiritSec.Indices.push_back(Grid[0][s]);
					for (int32_t r = 0; r + 1 < Rings; ++r)
					{
						SpiritSec.Indices.push_back(Grid[r][s]); SpiritSec.Indices.push_back(Grid[r][sn]); SpiritSec.Indices.push_back(Grid[r + 1][s]);
						SpiritSec.Indices.push_back(Grid[r][sn]); SpiritSec.Indices.push_back(Grid[r + 1][sn]); SpiritSec.Indices.push_back(Grid[r + 1][s]);
					}
					SpiritSec.Indices.push_back(PointTip); SpiritSec.Indices.push_back(Grid[Rings - 1][s]); SpiritSec.Indices.push_back(Grid[Rings - 1][sn]);
				}
				return;
			}

			// Default (Kind 0 = Golden Runic Orb + Equatorial Halo Ring; Kind 3 = Luminous Blossom Star)
			{
				constexpr int32_t Sides = 8;
				const uint32_t TopIdx = EmitVert(Anchor.Position + UpAxis * R, UpAxis, Vec2(0.5f, 1.0f), 1.0f);
				const uint32_t BotIdx = EmitVert(Anchor.Position - UpAxis * R, -UpAxis, Vec2(0.5f, 0.0f), 0.85f);
				uint32_t UpR[Sides], MidR[Sides], LoR[Sides];
				for (int32_t s = 0; s < Sides; ++s)
				{
					const float Ang = static_cast<float>(s) * (TwoPi / static_cast<float>(Sides));
					const float StarMod = (Anchor.Kind == 3) ? ((s % 2 == 0) ? 1.38f : 0.62f) : 1.0f;
					const Vec3 Rad = (AxisX * std::cos(Ang) + AxisY * std::sin(Ang)).Normalized();
					UpR[s]  = EmitVert(Anchor.Position + UpAxis * (R * 0.56f) + Rad * (R * 0.82f * StarMod), (Rad * 0.82f + UpAxis * 0.56f).Normalized(), Vec2(0.5f, 0.75f), 0.96f);
					MidR[s] = EmitVert(Anchor.Position + Rad * (R * StarMod), Rad, Vec2(0.5f, 0.50f), 1.0f);
					LoR[s]  = EmitVert(Anchor.Position - UpAxis * (R * 0.56f) + Rad * (R * 0.82f * StarMod), (Rad * 0.82f - UpAxis * 0.56f).Normalized(), Vec2(0.5f, 0.25f), 0.92f);
				}
				for (int32_t s = 0; s < Sides; ++s)
				{
					const int32_t sn = (s + 1) % Sides;
					SpiritSec.Indices.push_back(TopIdx); SpiritSec.Indices.push_back(UpR[s]); SpiritSec.Indices.push_back(UpR[sn]);
					SpiritSec.Indices.push_back(UpR[s]); SpiritSec.Indices.push_back(MidR[s]); SpiritSec.Indices.push_back(UpR[sn]);
					SpiritSec.Indices.push_back(UpR[sn]); SpiritSec.Indices.push_back(MidR[s]); SpiritSec.Indices.push_back(MidR[sn]);
					SpiritSec.Indices.push_back(MidR[s]); SpiritSec.Indices.push_back(LoR[s]); SpiritSec.Indices.push_back(MidR[sn]);
					SpiritSec.Indices.push_back(MidR[sn]); SpiritSec.Indices.push_back(LoR[s]); SpiritSec.Indices.push_back(LoR[sn]);
					SpiritSec.Indices.push_back(BotIdx); SpiritSec.Indices.push_back(LoR[sn]); SpiritSec.Indices.push_back(LoR[s]);
				}

				// Delicate tilted luminous equatorial runic halo around Golden Orbs!
				if (Anchor.Kind == 0)
				{
					const Vec3 RingN = (UpAxis * 0.88f + AxisX * 0.47f).Normalized();
					Vec3 RX, RY;
					BuildOrthonormalBasis(RingN, RX, RY);
					constexpr int32_t HaloSegs = 10;
					uint32_t Inner[HaloSegs], Outer[HaloSegs];
					for (int32_t h = 0; h < HaloSegs; ++h)
					{
						const float Ang = static_cast<float>(h) * (TwoPi / static_cast<float>(HaloSegs));
						const Vec3 D = (RX * std::cos(Ang) + RY * std::sin(Ang)).Normalized();
						Inner[h] = EmitVert(Anchor.Position + D * (R * 1.38f), RingN, Vec2(0.0f, 0.5f), 0.90f);
						Outer[h] = EmitVert(Anchor.Position + D * (R * 1.68f), RingN, Vec2(1.0f, 0.5f), 1.0f);
					}
					for (int32_t h = 0; h < HaloSegs; ++h)
					{
						const int32_t hn = (h + 1) % HaloSegs;
						SpiritSec.Indices.push_back(Inner[h]); SpiritSec.Indices.push_back(Outer[h]); SpiritSec.Indices.push_back(Outer[hn]);
						SpiritSec.Indices.push_back(Inner[h]); SpiritSec.Indices.push_back(Outer[hn]); SpiritSec.Indices.push_back(Inner[hn]);
					}
				}
			}
		}

		/** Emit all phyllotaxis botanical sprigs, curtains, Nanite 3D micro-clusters & optional blossoms for LOD0 or LOD1 */
		void PopulatePhyllotaxisFoliage(
			FTreeMeshData& OutMesh,
			const FTreeSkeleton& Skeleton,
			const FTreeCoreParams& Params,
			uint64_t Seed,
			bool bSkipLOD1Pruned,
			float LeafAreaScaleMultiplier,
			int32_t LeafThinningStep)
		{
			if (!Params.Foliage.bGenerateFoliage || Params.Foliage.FoliageDensity <= 0.01f)
			{
				return;
			}

			const bool bIsNanite3D = (Params.Foliage.GeometryMode == ELeafGeometryMode::Nanite3DMicroCluster);
			const bool bIsSakura3D = bIsNanite3D && (Params.Foliage.SprigStyle == EFoliageSprigStyle::SakuraBlossomSprig);
			const bool bIsMythicWonder = IsMythicWonderArchitecture(Params.Architecture);
			const bool bWantBlossoms = (Params.Foliage.BlossomFruitRatio > 0.005f) || bIsSakura3D
				|| (bIsMythicWonder && Params.Mythic.bEnableMythicWonder);
			// Pre-create ALL sections BEFORE taking references so vector reallocation never invalidates them!
			OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Bark));
			OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Foliage));
			if (bWantBlossoms)
			{
				OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::BlossomFruit));
			}
			FTreeMeshSection& BarkSec = OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Bark));
			FTreeMeshSection& FoliageSec = OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Foliage));
			FTreeMeshSection* BlossomSec = bWantBlossoms
				? &OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::BlossomFruit))
				: nullptr;

			Rng Random(Seed ^ 0xA5A5F0F012345678ULL);
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const int32_t MinLvl = std::max(1, std::min(3, Params.Foliage.MinFoliageBranchLevel));
			const float LeafMul = Clamp(Skeleton.LeafDensityMultiplier, 0.0f, 2.5f);
			if (LeafMul <= 0.01f)
			{
				return;
			}
			const float ExactBaseLeaves = static_cast<float>(Params.Foliage.LeavesPerNode)
				* Params.Foliage.FoliageDensity * LeafMul * (Params.bFastPreview ? 0.50f : 1.0f);
			const int32_t Stride = std::max(1, LeafThinningStep);
			const bool bIsSprigMode = (Params.Foliage.GeometryMode == ELeafGeometryMode::BotanicalSprigCluster);

			int32_t GlobalLeafCounter = 0;
			float TotalLeafArea = 0.0f;

			// 1. Emit cascading 3D Weeping Willow curtains, arched Coconut Palm fronds & Mythic Spirit Ribbons/Orbs
			int32_t CurtainIdx = 0;
			int32_t SpiritRibbonIdx = 0;
			for (const FTreeBranchChain& Chain : Skeleton.Chains)
			{
				if (Chain.Role == ETreeChainRole::MythicSpiritRibbon)
				{
					++SpiritRibbonIdx;
					if (BlossomSec && (Stride <= 1 || (SpiritRibbonIdx % Stride == 0)))
					{
						AppendMythicSpiritRibbonMesh(*BlossomSec, Skeleton, Chain, Params, Seed);
						++OutMesh.BlossomInstanceCount;
					}
					continue;
				}
				if (Chain.Role == ETreeChainRole::PalmFrond)
				{
					TotalLeafArea += AppendPalmFrondRibbon(FoliageSec, Skeleton, Chain, Params, LeafAreaScaleMultiplier, bSkipLOD1Pruned ? 2 : 1, bIsNanite3D);
					++OutMesh.LeafInstanceCount;
					continue;
				}
				if (Chain.Role != ETreeChainRole::WeepingCurtain)
				{
					continue;
				}
				++CurtainIdx;
				if (Stride > 1 && (CurtainIdx % Stride != 0))
				{
					continue;
				}
				if (bIsNanite3D)
				{
					TotalLeafArea += AppendWeepingCurtainNanite3DLeaves(
						FoliageSec,
						Skeleton,
						Chain,
						Params,
						LeafAreaScaleMultiplier,
						Seed,
						OutMesh.LeafInstanceCount);
				}
				else
				{
					TotalLeafArea += AppendWeepingCurtainRibbons(
						FoliageSec,
						Skeleton,
						Chain,
						Params,
						/*bCrossedTwoPlanes=*/!bSkipLOD1Pruned,
						LeafAreaScaleMultiplier,
						Seed);
					++OutMesh.LeafInstanceCount;
				}
			}

			// 1b. Emit 3D floating & hanging Mythic Spirit Orbs, Faceted Jade/Astral Crystals & Immortal Spirit Peaches (Slot 2)
			if (BlossomSec && !Skeleton.SpiritAnchors.empty())
			{
				for (size_t a = 0; a < Skeleton.SpiritAnchors.size(); ++a)
				{
					if (Stride > 1 && (static_cast<int32_t>(a) % Stride != 0))
					{
						continue;
					}
					AppendMythicSpiritAnchorMesh(*BlossomSec, Skeleton.SpiritAnchors[a], Skeleton, Params);
					++OutMesh.BlossomInstanceCount;
				}
			}

			// 2. Emit phyllotaxis botanical sprigs along eligible TrunkOrBranch shoots
			if (Params.Architecture == ETreeArchitectureModel::PalmRosette)
			{
				OutMesh.TotalLeafSurfaceAreaCm2 = TotalLeafArea;
				return;
			}
			// Modulate airiness inversely with per-seed LeafDensityMultiplier so sparse individuals reveal branches while lush ones fill richly!
			const float AirinessSkip = Clamp(Params.Foliage.CrownAiriness + (1.0f - LeafMul) * 0.24f, 0.0f, 0.85f);
			const float MinLight = Clamp(Params.Foliage.MinLightExposureForLeaves + (1.0f - LeafMul) * 0.08f, 0.0f, 0.70f);
			for (const FTreeNode& Node : Skeleton.Nodes)
			{
				if (Node.Role != ETreeChainRole::TrunkOrBranch)
				{
					continue;
				}
				if (bSkipLOD1Pruned && Node.bPrunedForLOD1)
				{
					continue;
				}

				const bool bIsConifer = (Params.Architecture == ETreeArchitectureModel::ExcurrentWhorlConifer
					|| Params.Architecture == ETreeArchitectureModel::TieredGiantConifer
					|| Params.Architecture == ETreeArchitectureModel::FastigiateColumnar);
				const bool bIsCloudPine = (Params.Architecture == ETreeArchitectureModel::TieredCloudPine
					|| Params.Architecture == ETreeArchitectureModel::ColossalDragonPine
					|| Params.Architecture == ETreeArchitectureModel::XianxiaJianmuSpire);

				const bool bEligible = ((Node.BranchLevel >= MinLvl) && (Node.BranchLevel >= 2 || Node.BranchNormalizedT > 0.30f))
					|| (Node.bIsTerminalTip && Node.BranchLevel >= 1);
				if (!bEligible)
				{
					continue;
				}
				// Prevent broadleaf foliage sprigs from sprouting awkwardly directly out of thick bare trunks & primary limbs!
				if (!bIsConifer && !bIsMythicWonder)
				{
					const float MaxLeafAttachR = std::max(3.2f, Params.Trunk.BaseRadiusCm * 0.13f);
					const float HorizDistFromTrunk = std::sqrt(Node.Position.X * Node.Position.X + Node.Position.Y * Node.Position.Y);
					const float CrownBaseZ = TreeHeight * Clamp(Params.Trunk.CrownBaseRatio, 0.10f, 0.72f);
					if (Node.RadiusCm > MaxLeafAttachR)
					{
						continue;
					}
					if (Node.BranchLevel == 1 && (Node.BranchNormalizedT < 0.72f || !Node.bIsTerminalTip))
					{
						continue;
					}
					if (HorizDistFromTrunk < Params.Trunk.BaseRadiusCm * 1.90f && Node.Position.Z < CrownBaseZ * 1.28f)
					{
						continue;
					}
				}
				else if (bIsMythicWonder)
				{
					if (Node.BranchLevel < 2)
					{
						continue;
					}
				}
				if (Node.LightExposure < MinLight && !Node.bIsTerminalTip)
				{
					continue;
				}
				if (!Node.bIsTerminalTip && AirinessSkip > 0.01f && Random.NextFloat() < AirinessSkip)
				{
					continue;
				}

				const Vec3 ShootDir = Node.Direction.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				Vec3 ShootT, ShootB;
				BuildOrthonormalBasis(ShootDir, ShootT, ShootB);

				const float Height01 = Saturate(Node.Position.Z / TreeHeight);
				const float LevelNorm = static_cast<float>(Node.BranchLevel) / 3.0f;
				const float TrunkWindW = Saturate(std::pow(Height01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
				const float BranchWindW = Saturate(Node.BranchWindWeight * Params.Wind.BranchBendAmplitude);

				const bool bIsFlatUmbrella = (Params.Architecture == ETreeArchitectureModel::FlatTopUmbrella);
				const bool bIsConiferLike = bIsConifer || bIsCloudPine || bIsFlatUmbrella;
				const float TipBonusF = bIsNanite3D
					? (bIsSakura3D ? 3.5f
						: (bIsConiferLike ? 2.0f
							: ((Params.Architecture == ETreeArchitectureModel::PendulousWeeping) ? 4.0f : 11.0f)))
					: ((Params.Foliage.FoliageDensity * LeafMul >= 0.90f) ? (bIsSprigMode ? 1.1f : 2.0f) : 0.0f);
				float NodeLeavesF = ExactBaseLeaves + (Node.bIsTerminalTip ? TipBonusF : 0.0f);
				if (Params.Architecture == ETreeArchitectureModel::PendulousWeeping)
				{
					// Lush upper willow canopy draping smoothly into cascading curtains below
					NodeLeavesF = std::max((bIsNanite3D ? 6.0f : 2.0f) * LeafMul, NodeLeavesF * 0.68f);
				}
				int32_t NumLeavesHere = static_cast<int32_t>(std::floor(NodeLeavesF));
				if (Random.NextFloat() < (NodeLeavesF - static_cast<float>(NumLeavesHere)))
				{
					++NumLeavesHere;
				}
				if (Node.bIsTerminalTip)
				{
					NumLeavesHere = std::max(1, NumLeavesHere);
				}
				if (NumLeavesHere <= 0)
				{
					continue;
				}

				const float BaseAzimuth = Random.NextRange(0.0f, TwoPi);
				const Vec3 ParentPos = (Node.ParentId >= 0) ? Skeleton.Nodes[static_cast<size_t>(Node.ParentId)].Position : (Node.Position - ShootDir * 15.0f);

				// Pre-generate 3-4 short blunt woody sub-twiglet hubs per node for deciduous broadleaves under Nanite3D.
				// Disabled on evergreen conifers & Acacia flat-tops so needle sprays sit directly on lateral shoots with zero spikes!
				constexpr int32_t MaxSubHubs = 4;
				Vec3 SubHubs[MaxSubHubs];
				int32_t NumSubHubs = 0;
				if (bIsNanite3D && !bIsConiferLike)
				{
					NumSubHubs = Node.bIsTerminalTip ? 4 : 3;
					for (int32_t h = 0; h < NumSubHubs; ++h)
					{
						const float HAng = BaseAzimuth + static_cast<float>(h) * (TwoPi / static_cast<float>(NumSubHubs)) + Random.NextRange(-0.35f, 0.35f);
						const Vec3 HRad = (ShootT * std::cos(HAng) + ShootB * std::sin(HAng)).Normalized();
						const float HLen = Random.NextRange(8.5f, bIsSakura3D ? 18.0f : 21.0f);
						const float HAlong = Random.NextRange(0.35f, 1.0f);
						const Vec3 HBase = Vec3::Lerp(ParentPos, Node.Position, HAlong);
						const Vec3 HDir = (HRad * 0.78f + ShootDir * (Node.bIsTerminalTip ? 0.65f : 0.30f) + Vec3(0.0f, 0.0f, Random.NextRange(-0.08f, 0.38f))).Normalized(HRad);
						const Vec3 HTip = HBase + HDir * HLen;
						SubHubs[h] = HTip;

						// Short blunt fine woody spur twig (R1=0.32cm, zero toothpick needles in winter!)
						Vec3 ST, SB;
						BuildOrthonormalBasis(HDir, ST, SB);
						const uint32_t SBase = static_cast<uint32_t>(BarkSec.Vertices.size());
						const float R0 = std::min(0.66f, std::max(0.38f, Node.RadiusCm * 0.42f));
						const float R1 = 0.32f;
						for (int32_t ring = 0; ring < 2; ++ring)
						{
							const Vec3 RP = (ring == 0) ? HBase : HTip;
							const float RR = (ring == 0) ? R0 : R1;
							for (int32_t k = 0; k < 3; ++k)
							{
								const float A = static_cast<float>(k) * (TwoPi / 3.0f);
								const Vec3 Radial = ST * std::cos(A) + SB * std::sin(A);
								FTreeVertex SV;
								SV.Position = RP + Radial * RR;
								SV.Normal = Radial.Normalized();
								SV.Tangent = HDir;
								SV.UV0 = Vec2(static_cast<float>(k) / 3.0f, static_cast<float>(ring) * 0.45f);
								SV.UV1 = Vec2(Saturate((RP - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm)), Saturate(RP.Z / TreeHeight));
								SV.UV2 = Vec2(1.0f, Node.WindPhase01);
								SV.UV3 = Vec2(static_cast<float>(ring), Saturate(Node.LightExposure));
								SV.Color = Vec4(TrunkWindW, BranchWindW, 0.0f, Node.WindPhase01);
								BarkSec.Vertices.push_back(SV);
							}
						}
						for (uint32_t k = 0; k < 3; ++k)
						{
							const uint32_t kn = (k + 1u) % 3u;
							BarkSec.Indices.push_back(SBase + k);
							BarkSec.Indices.push_back(SBase + kn);
							BarkSec.Indices.push_back(SBase + 3u + k);
							BarkSec.Indices.push_back(SBase + kn);
							BarkSec.Indices.push_back(SBase + 3u + kn);
							BarkSec.Indices.push_back(SBase + 3u + k);
						}
					}
				}

				for (int32_t i = 0; i < NumLeavesHere; ++i)
				{
					++GlobalLeafCounter;
					if (Stride > 1 && (GlobalLeafCounter % Stride != 0))
					{
						continue;
					}

					const float InterNodeT = static_cast<float>(i) / static_cast<float>(std::max(1, NumLeavesHere));
					const Vec3 AttachPos = Vec3::Lerp(ParentPos, Node.Position, Lerp(0.28f, 1.0f, InterNodeT));

					float Azimuth = BaseAzimuth;
					float ElevationRad = DegToRad(Random.NextRange(28.0f, 64.0f));

					switch (Params.Foliage.Phyllotaxis)
					{
					case EPhyllotaxisMode::Alternate:
						Azimuth = BaseAzimuth + (i % 2 == 0 ? 0.0f : Pi) + Random.NextRange(-0.24f, 0.24f);
						break;
					case EPhyllotaxisMode::Opposite:
						Azimuth = BaseAzimuth + ((i / 2) % 2) * HalfPi + (i % 2) * Pi + Random.NextRange(-0.15f, 0.15f);
						break;
					case EPhyllotaxisMode::Whorled:
					{
						const int32_t WhorlSize = std::max(3, std::min(5, NumLeavesHere));
						Azimuth = BaseAzimuth + static_cast<float>(i % WhorlSize) * (TwoPi / static_cast<float>(WhorlSize)) + Random.NextRange(-0.12f, 0.12f);
						break;
					}
					case EPhyllotaxisMode::SpiralGoldenAngle:
						Azimuth = BaseAzimuth + static_cast<float>(i) * GoldenAngleRad + Random.NextRange(-0.10f, 0.10f);
						break;
					case EPhyllotaxisMode::ConiferNeedleCluster:
						Azimuth = BaseAzimuth + static_cast<float>(i) * GoldenAngleRad;
						ElevationRad = DegToRad(Random.NextRange(18.0f, 50.0f));
						break;
					}

					const Vec3 RadialVec = (ShootT * std::cos(Azimuth) + ShootB * std::sin(Azimuth)).Normalized();
					Vec3 LeafFwd = (ShootDir * std::cos(ElevationRad) + RadialVec * std::sin(ElevationRad)).Normalized();

					// Species-tailored foliage orientation for unmistakable real-world silhouettes!
					if (bIsCloudPine)
					{
						// Huangshan Pine cloud pads: sculptural domed bonsai cushions radiating upward & outward!
						Vec3 Horiz = Vec3(LeafFwd.X, LeafFwd.Y, 0.0f);
						if (Horiz.LengthSq() < 0.04f) Horiz = Vec3(std::cos(Azimuth), std::sin(Azimuth), 0.0f);
						LeafFwd = (Horiz.Normalized() * 0.80f + Vec3(0.0f, 0.0f, Random.NextRange(bIsNanite3D ? 0.14f : 0.08f, bIsNanite3D ? 0.68f : 0.42f))).Normalized();
					}
					else if (Params.Architecture == ETreeArchitectureModel::FastigiateColumnar)
					{
						// Mediterranean Cypress: tuck delicate scale sprays upright tightly along columnar flame envelope
						const Vec3 HorizOut = Vec3(ShootDir.X, ShootDir.Y, 0.0f).Normalized(RadialVec);
						LeafFwd = (HorizOut * 0.42f + Vec3(0.0f, 0.0f, Random.NextRange(0.72f, 0.96f))).Normalized();
					}
					else if (Params.Architecture == ETreeArchitectureModel::FlatTopUmbrella)
					{
						// Savanna Acacia: crisp horizontal flat-top umbrella pads!
						Vec3 Horiz = Vec3(LeafFwd.X, LeafFwd.Y, 0.0f);
						if (Horiz.LengthSq() < 0.04f) Horiz = Vec3(std::cos(Azimuth), std::sin(Azimuth), 0.0f);
						LeafFwd = (Horiz.Normalized() * 0.95f + Vec3(0.0f, 0.0f, Random.NextRange(-0.04f, 0.16f))).Normalized();
					}
					else if (bIsConifer)
					{
						// Alpine Spruce: fan feathery plumes outward along lateral whorls with slight downward gravity drape
						const Vec3 HorizOut = Vec3(ShootDir.X, ShootDir.Y, 0.0f).Normalized(RadialVec);
						const Vec3 LateralPerp(-HorizOut.Y, HorizOut.X, 0.0f);
						const float SideSign = (i % 2 == 0) ? -1.0f : 1.0f;
						LeafFwd = (HorizOut * 0.72f + LateralPerp * (SideSign * Random.NextRange(0.25f, 0.65f)) + Vec3(0.0f, 0.0f, Random.NextRange(-0.28f, 0.12f))).Normalized();
					}
					else if (Params.Architecture == ETreeArchitectureModel::PendulousWeeping)
					{
						// Weeping Willow upper dome: drape gracefully outward & downward — never vertical upward spikes!
						Vec3 HorizOut = Vec3(AttachPos.X - Skeleton.CanopyCenter.X, AttachPos.Y - Skeleton.CanopyCenter.Y, 0.0f);
						if (HorizOut.LengthSq() < 100.0f)
						{
							HorizOut = Vec3(std::cos(Azimuth), std::sin(Azimuth), 0.0f);
						}
						LeafFwd = (HorizOut.Normalized() * 0.80f + Vec3(0.0f, 0.0f, Random.NextRange(-0.52f, -0.10f))).Normalized();
					}
					else if (Params.Architecture == ETreeArchitectureModel::AstralCrystalWorldTree
						|| Params.Architecture == ETreeArchitectureModel::ImmortalSpiritPeach)
					{
						// Ethereal sweeping & softly draping blossom / astral starlight clouds!
						Vec3 HorizOut = Vec3(AttachPos.X - Skeleton.CanopyCenter.X, AttachPos.Y - Skeleton.CanopyCenter.Y, 0.0f);
						if (HorizOut.LengthSq() < 100.0f)
						{
							HorizOut = Vec3(std::cos(Azimuth), std::sin(Azimuth), 0.0f);
						}
						LeafFwd = (HorizOut.Normalized() * 0.82f + LeafFwd * 0.35f + Vec3(0.0f, 0.0f, Random.NextRange(-0.22f, 0.28f))).Normalized();
					}
					else
					{
						// Broadleaf / Birch / Maple / Sakura / Golden Erdtree: gentle phototropic lift toward sky
						LeafFwd = (LeafFwd + Vec3(0.0f, 0.0f, 0.24f)).Normalized();
					}

					Vec3 LeafUp = (Vec3(0.0f, 0.0f, 1.0f) + (AttachPos - Skeleton.CanopyCenter).Normalized() * 0.32f).Normalized();

					// Spruce sprays taper cleanly toward the top spire; Nanite3D Willow dome matches cascading curtain leaves
					const float SpireScale = bIsConifer
						? Lerp(1.12f, 0.56f, SmoothStep(0.35f, 0.98f, Height01))
						: ((Params.Architecture == ETreeArchitectureModel::PendulousWeeping) ? (bIsNanite3D ? 0.86f : 0.52f) : 1.0f);
					const float SizeJitter = Random.NextRange(0.80f, 1.24f) * LeafAreaScaleMultiplier * SpireScale;
					const float LeafLen = Params.Foliage.LeafLengthCm * SizeJitter;
					const float LeafWid = Params.Foliage.LeafWidthCm * SizeJitter;
					const float PhenologyHash = Saturate(Lerp(Node.WindPhase01, Random.NextFloat(), 0.55f));

					// Anchor deciduous Nanite3D rosettes onto real woody sub-twig hubs; conifers & Acacia sprays sit tight on lateral shoots
					Vec3 LeafOrigin;
					if (bIsNanite3D && NumSubHubs > 0)
					{
						const Vec3 Hub = SubHubs[i % NumSubHubs];
						const float HubSpread = Random.NextRange(1.5f, bIsSakura3D ? 11.5f : 14.0f);
						LeafOrigin = Hub + RadialVec * HubSpread + Vec3(0.0f, 0.0f, Random.NextRange(-5.5f, 8.0f));
					}
					else if (bIsNanite3D)
					{
						const float PadSpread = bIsCloudPine ? Random.NextRange(2.0f, 16.0f) : Random.NextRange(0.0f, 8.0f);
						const float PadZLo = bIsCloudPine ? -3.0f : -3.5f;
						const float PadZHi = bIsCloudPine ? 14.0f : 5.5f;
						LeafOrigin = AttachPos + RadialVec * (Node.RadiusCm * 0.55f + PadSpread)
							+ Vec3(0.0f, 0.0f, Random.NextRange(PadZLo, PadZHi));
					}
					else
					{
						const float ClusterSpreadCm = bIsSprigMode
							? (Random.NextRange(0.0f, 0.14f) * LeafLen)
							: (Random.NextRange(0.20f, 0.75f) * LeafLen);
						LeafOrigin = AttachPos + RadialVec * (Node.RadiusCm * 0.65f + ClusterSpreadCm)
							+ Vec3(0.0f, 0.0f, bIsCloudPine ? Random.NextRange(0.0f, 0.12f) * LeafLen : Random.NextRange(-0.08f, 0.12f) * LeafLen);
					}

					if (bIsSakura3D && BlossomSec)
					{
						// Lush billowing Yoshino Sakura umbel bouquet physically tethered to its wooden sub-twig hub!
						const int32_t FlowersInUmbel = (Random.NextFloat() < 0.65f) ? 5 : 4;
						const Vec3 Hub = (NumSubHubs > 0) ? SubHubs[i % NumSubHubs] : AttachPos;
						const Vec3 UmbelHub = Hub + RadialVec * Random.NextRange(0.5f, 6.5f) + Vec3(0.0f, 0.0f, Random.NextRange(-3.0f, 5.5f));
						const Vec3 UmbelAxis = (RadialVec * 0.72f + Vec3(0.0f, 0.0f, Random.NextRange(-0.18f, 0.55f))).Normalized(LeafFwd);
						Vec3 UT, UB;
						BuildOrthonormalBasis(UmbelAxis, UT, UB);
						const float UmbelPhase = Random.NextRange(0.0f, TwoPi);
						for (int32_t f = 0; f < FlowersInUmbel; ++f)
						{
							const float FAng = UmbelPhase + static_cast<float>(f) * (TwoPi / static_cast<float>(FlowersInUmbel)) + Random.NextRange(-0.32f, 0.32f);
							const float PedicelLen = Random.NextRange(3.2f, 8.2f);
							const Vec3 SpreadDir = (UmbelAxis * Random.NextRange(0.35f, 0.85f)
								+ (UT * std::cos(FAng) + UB * std::sin(FAng)) * Random.NextRange(0.52f, 0.96f)
								+ Vec3(0.0f, 0.0f, Random.NextRange(-0.28f, 0.42f))).Normalized();
							const Vec3 FlowerPos = UmbelHub + SpreadDir * PedicelLen;
							const Vec3 FaceDir = (SpreadDir + Vec3(Random.NextRange(-0.28f, 0.28f), Random.NextRange(-0.28f, 0.28f), Random.NextRange(-0.12f, 0.42f))).Normalized(SpreadDir);
							const float FlowerDiam = Params.Foliage.BlossomSizeCm * Random.NextRange(0.78f, 1.24f) * LeafAreaScaleMultiplier;
							const float FlowerHash = Saturate(Lerp(Node.WindPhase01, Random.NextFloat(), 0.76f));
							TotalLeafArea += AppendSingle3DSakuraFlower(
								*BlossomSec,
								&BarkSec,
								UmbelHub,
								FlowerPos,
								FaceDir,
								FlowerDiam,
								Random.NextRange(0.0f, TwoPi),
								Random.NextRange(0.0f, TwoPi),
								Params,
								Skeleton.CanopyCenter,
								Skeleton.CanopyRadiusCm,
								TreeHeight,
								TrunkWindW,
								BranchWindW,
								LevelNorm,
								Node.WindPhase01,
								FlowerHash,
								Node.LightExposure);
							++OutMesh.BlossomInstanceCount;
						}
						// Occasional delicate bronze-green young serrated cherry leaf tucked behind ~22% of umbels!
						if (Random.NextFloat() < 0.22f)
						{
							const float CLen = Random.NextRange(8.5f, 13.0f) * LeafAreaScaleMultiplier;
							const float CWid = CLen * 0.56f;
							const float RollRad = DegToRad(Random.NextRange(-42.0f, 42.0f));
							const Vec3 RolledUp = RotateAroundAxis(LeafUp, LeafFwd, RollRad).Normalized(LeafUp);
							TotalLeafArea += AppendSingle3DContouredLeaf(
								FoliageSec,
								UmbelHub,
								(LeafFwd + Vec3(0.0f, 0.0f, -0.18f)).Normalized(LeafFwd),
								RolledUp,
								CLen,
								CWid,
								0.02f,
								0.98f,
								Random.NextRange(0.0f, TwoPi),
								(Random.NextFloat() < 0.5f) ? 1.0f : -1.0f,
								Params,
								Skeleton.CanopyCenter,
								Skeleton.CanopyRadiusCm,
								TreeHeight,
								TrunkWindW,
								BranchWindW,
								LevelNorm,
								Node.WindPhase01,
								PhenologyHash,
								Node.LightExposure);
							++OutMesh.LeafInstanceCount;
						}
					}
					else if (bIsNanite3D)
					{
						// Real 3D individual contoured leaf or conifer/Acacia spray (dual-variant side-by-side vs full-width centered UV)
						const bool bDualUV = IsDualVariantSingleLeafAtlas(Params.Foliage.SprigStyle);
						const bool bWideUV = IsWideSingleLeafContour(Params.Foliage.SprigStyle);
						float UMin = 0.02f;
						float UMax = 0.98f;
						if (bDualUV)
						{
							const float YoungProb = Lerp(0.18f, 0.72f, Saturate(Node.LightExposure * 0.75f + (Node.bIsTerminalTip ? 0.35f : 0.0f)));
							const bool bYoung = (Random.NextFloat() < YoungProb);
							UMin = bYoung ? 0.515f : 0.015f;
							UMax = bYoung ? 0.985f : 0.485f;
						}
						const float MaxRollDeg = (bIsConiferLike && Params.Architecture != ETreeArchitectureModel::FastigiateColumnar)
							? (bIsCloudPine ? 26.0f : 16.0f)
							: 44.0f;
						const float RollRad = DegToRad(Random.NextRange(-MaxRollDeg, MaxRollDeg));
						const Vec3 RolledUp = RotateAroundAxis(LeafUp, LeafFwd, RollRad).Normalized(LeafUp);
						const float DirJitter = bIsConiferLike ? 0.14f : 0.28f;
						const Vec3 JitterFwd = (LeafFwd + RadialVec * Random.NextRange(-DirJitter * 0.75f, DirJitter) + Vec3(0.0f, 0.0f, Random.NextRange(-DirJitter * 0.8f, DirJitter * 0.85f))).Normalized(LeafFwd);
						const float LeafHash = Saturate(Lerp(Node.WindPhase01, Random.NextFloat(), 0.78f));
						TotalLeafArea += AppendSingle3DContouredLeaf(
							FoliageSec,
							LeafOrigin,
							JitterFwd,
							RolledUp,
							LeafLen,
							LeafWid,
							UMin,
							UMax,
							Random.NextRange(0.0f, TwoPi),
							(Random.NextFloat() < 0.75f) ? 1.0f : -1.0f,
							Params,
							Skeleton.CanopyCenter,
							Skeleton.CanopyRadiusCm,
							TreeHeight,
							TrunkWindW,
							BranchWindW,
							LevelNorm,
							Node.WindPhase01,
							LeafHash,
							Node.LightExposure,
							bWideUV);
						++OutMesh.LeafInstanceCount;
					}
					else
					{
						const bool bCrossFan = Node.bIsTerminalTip || (LeafMul >= 0.85f && Node.LightExposure > Lerp(0.50f, 0.24f, Clamp((LeafMul - 0.7f) * 1.4f, 0.0f, 1.0f)));
						TotalLeafArea += AppendLeafBlade(
							FoliageSec,
							LeafOrigin,
							LeafFwd,
							LeafUp,
							LeafLen,
							LeafWid,
							Params,
							Skeleton.CanopyCenter,
							Skeleton.CanopyRadiusCm,
							TreeHeight,
							TrunkWindW,
							BranchWindW,
							LevelNorm,
							// Lock UV2.Y to parent branch WindPhase01 so leaf petioles NEVER detach from swaying twigs!
							// Per-leaf random flutter phase rides cleanly in VertexColor.A (PhenologyHash)!
							Node.WindPhase01,
							PhenologyHash,
							Node.LightExposure,
							bCrossFan);
						++OutMesh.LeafInstanceCount;
					}

					if (!bIsSakura3D && BlossomSec && Random.NextFloat() < Params.Foliage.BlossomFruitRatio)
					{
						AppendBlossomCluster(
							*BlossomSec,
							AttachPos + LeafFwd * (LeafLen * 0.22f) + Vec3(0.0f, 0.0f, 2.0f),
							LeafUp,
							Params.Foliage.BlossomSizeCm * Random.NextRange(0.8f, 1.25f),
							Skeleton.CanopyCenter,
							Skeleton.CanopyRadiusCm,
							TreeHeight,
							TrunkWindW,
							BranchWindW,
							Node.WindPhase01,
							PhenologyHash,
							Node.LightExposure);
						++OutMesh.BlossomInstanceCount;
					}
				}
			}

			OutMesh.TotalLeafSurfaceAreaCm2 = TotalLeafArea;
		}

		/** Emit a 3D crossed curved Twig Cluster Card (2 intersecting cambered planes, 8 tris) for LOD2 */
		float AppendCrossedTwigClusterCard(
			FTreeMeshSection& CardSec,
			const Vec3& Center,
			const Vec3& ShootDir,
			float CardSizeCm,
			float RollRad,
			const FTreeCoreParams& Params,
			const Vec3& CanopyCenter,
			float CanopyRadiusCm,
			float TreeHeightCm,
			float TrunkWindW,
			float BranchWindW,
			float WindPhase01,
			float PhenologyOrderHash,
			float LightExposure)
		{
			const Vec3 Fwd = ShootDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Vec3 BaseRight, BaseUp;
			BuildOrthonormalBasis(Fwd, BaseRight, BaseUp);
			// Apply per-cluster roll so neighboring LOD2 clusters break up into irregular organic sub-lobes
			const Vec3 Right = RotateAroundAxis(BaseRight, Fwd, RollRad).Normalized(BaseRight);
			const Vec3 Up = Vec3::Cross(Fwd, Right).Normalized(BaseUp);
			const float HalfS = CardSizeCm * 0.5f;
			const float Camber = CardSizeCm * 0.16f;
			// Reduce smooth spherical normal transfer on LOD2 so twig clusters retain crisp faceted 3D leaf-clump lighting!
			const float TransferW = Clamp(Params.Foliage.CanopyNormalTransferWeight * 0.52f, 0.0f, 0.62f);

			auto EmitPlane = [&](const Vec3& AxisU, const Vec3& AxisV, const Vec3& PlaneN, float AspectU, float AspectV) -> float
			{
				const uint32_t BaseIdx = static_cast<uint32_t>(CardSec.Vertices.size());
				const float HU = HalfS * AspectU;
				const float HV = HalfS * AspectV;
				const Vec3 Offsets[5] = {
					-AxisU * HU - AxisV * HV,
					 AxisU * HU - AxisV * HV,
					 AxisU * HU + AxisV * HV,
					-AxisU * HU + AxisV * HV,
					 PlaneN * Camber
				};
				// V=1 at bottom, V=0 at top matches BakeTwigClusterAtlas orthographic projection!
				const Vec2 UVs[5] = {
					{0.0f, 1.0f},
					{1.0f, 1.0f},
					{1.0f, 0.0f},
					{0.0f, 0.0f},
					{0.5f, 0.5f}
				};
				const float FlutterW[5] = {0.2f, 0.2f, 1.0f, 1.0f, 0.6f};

				for (int i = 0; i < 5; ++i)
				{
					const Vec3 Pos = Center + Offsets[i];
					Vec3 CanopyDir = (Pos - CanopyCenter);
					CanopyDir.Z = std::max(CanopyDir.Z, -CanopyRadiusCm * 0.2f);
					const Vec3 CanopyN = CanopyDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));

					FTreeVertex V;
					V.Position = Pos;
					V.Normal = Vec3::Lerp(PlaneN, CanopyN, TransferW).Normalized(CanopyN);
					V.Tangent = AxisU;
					V.UV0 = UVs[i];
					V.UV1 = Vec2(
						Saturate((Pos - CanopyCenter).Length() / std::max(1.0f, CanopyRadiusCm)),
						Saturate(Pos.Z / std::max(1.0f, TreeHeightCm)));
					V.UV2 = Vec2(0.85f, WindPhase01);
					V.UV3 = Vec2(1.0f - UVs[i].Y, Saturate(LightExposure));
					V.Color = Vec4(TrunkWindW, BranchWindW, FlutterW[i] * Clamp(Params.Wind.LeafFlutterAmplitude, 0.0f, 2.0f), PhenologyOrderHash);
					CardSec.Vertices.push_back(V);
				}

				const uint32_t Tris[12] = {
					0, 1, 4,
					1, 2, 4,
					2, 3, 4,
					3, 0, 4
				};
				float Area = 0.0f;
				for (int i = 0; i < 12; i += 3)
				{
					const uint32_t A = BaseIdx + Tris[i];
					const uint32_t B = BaseIdx + Tris[i + 1];
					const uint32_t C = BaseIdx + Tris[i + 2];
					CardSec.Indices.push_back(A);
					CardSec.Indices.push_back(B);
					CardSec.Indices.push_back(C);
					Area += ComputeTriangleArea(CardSec.Vertices[A].Position, CardSec.Vertices[B].Position, CardSec.Vertices[C].Position);
				}
				return Area;
			};

			// Slightly oblique 76° crossed crown planes create richer 3D aerial coverage & irregular outer silhouette
			const Vec3 TiltedUp = (Up * 0.96f + Right * 0.24f).Normalized(Up);
			const Vec3 TiltedN = Vec3::Cross(TiltedUp, Fwd).Normalized(Right);
			float Area = EmitPlane(Right, Fwd, Up, 1.08f, 0.96f);
			Area += EmitPlane(TiltedUp, Fwd, TiltedN, 0.96f, 1.06f);
			return Area;
		}
	} // namespace

	FTreeMeshData FTreeMeshBuilder::BuildLOD0(
		const FTreeSkeleton& Skeleton,
		const FTreeCoreParams& Params,
		uint64_t Seed)
	{
		FTreeMeshData Mesh;
		Mesh.LODIndex = 0;

		FTreeMeshSection& BarkSec = Mesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Bark));
		const uint32_t NoiseSeed = static_cast<uint32_t>(Seed & 0xFFFFFFFFu);

		for (const FTreeBranchChain& Chain : Skeleton.Chains)
		{
			if (Chain.Role == ETreeChainRole::PalmFrond || Chain.Role == ETreeChainRole::MythicSpiritRibbon)
			{
				continue;
			}
			if (Chain.Role == ETreeChainRole::WeepingCurtain)
			{
				// Thin shoot core only in full LOD0; lush willow curtains are built in PopulatePhyllotaxisFoliage
				if (!Params.bFastPreview)
				{
					AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, 4, 2, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
				}
				continue;
			}

			int32_t BaseSegs = 6;
			if (Chain.Role == ETreeChainRole::SurfaceRoot)
			{
				BaseSegs = Params.bFastPreview ? 6 : 12;
			}
			else if (Chain.Role == ETreeChainRole::MythicRootArch)
			{
				BaseSegs = Params.bFastPreview ? 7 : 14;
			}
			else if (Chain.Role == ETreeChainRole::AerialPropRoot)
			{
				BaseSegs = Params.bFastPreview ? 5 : 8;
			}
			else
			{
				const int32_t Lvl = std::max(0, std::min(3, Chain.BranchLevel));
				BaseSegs = (Lvl == 0)
					? Params.Trunk.LOD0RadialSegments
					: Params.Levels[static_cast<size_t>(Lvl)].LOD0RadialSegments;
				if (Params.bFastPreview)
				{
					BaseSegs = std::max(4, BaseSegs / 2);
				}
			}
			AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, BaseSegs, 1, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
		}

		if (Params.Architecture == ETreeArchitectureModel::PalmRosette)
		{
			AppendPalmCoconutCluster(BarkSec, Skeleton);
		}
		PopulatePhyllotaxisFoliage(Mesh, Skeleton, Params, Seed, /*bSkipLOD1Pruned=*/false, /*LeafAreaScale=*/1.0f, /*Thinning=*/1);
		Mesh.ComputeBoundsAndSphere();
		return Mesh;
	}

	FTreeMeshData FTreeMeshBuilder::BuildSemanticLOD1(
		const FTreeSkeleton& Skeleton,
		const FTreeCoreParams& Params,
		uint64_t Seed,
		float TargetLOD0LeafAreaCm2)
	{
		FTreeMeshData Mesh;
		Mesh.LODIndex = 1;

		FTreeMeshSection& BarkSec = Mesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Bark));
		const uint32_t NoiseSeed = static_cast<uint32_t>(Seed & 0xFFFFFFFFu);

		// 1. Topology-aware bark reduction
		for (const FTreeBranchChain& Chain : Skeleton.Chains)
		{
			if (Chain.bPrunedForLOD1 || Chain.Role == ETreeChainRole::WeepingCurtain
				|| Chain.Role == ETreeChainRole::PalmFrond || Chain.Role == ETreeChainRole::MythicSpiritRibbon)
			{
				continue;
			}

			int32_t LOD1Segs = 4;
			int32_t AxialStride = 1;
			if (Chain.Role == ETreeChainRole::SurfaceRoot)
			{
				LOD1Segs = 5;
				AxialStride = 2;
			}
			else if (Chain.Role == ETreeChainRole::MythicRootArch)
			{
				LOD1Segs = 7;
				AxialStride = 2;
			}
			else if (Chain.Role == ETreeChainRole::AerialPropRoot)
			{
				LOD1Segs = 4;
				AxialStride = 2;
			}
			else
			{
				const int32_t Lvl = std::max(0, std::min(3, Chain.BranchLevel));
				const int32_t LOD0Segs = (Lvl == 0)
					? Params.Trunk.LOD0RadialSegments
					: Params.Levels[static_cast<size_t>(Lvl)].LOD0RadialSegments;
				LOD1Segs = std::max(3, static_cast<int32_t>(std::round(static_cast<float>(LOD0Segs) * 0.58f)));
				AxialStride = (Lvl <= 1) ? 2 : 1;
			}

			AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, LOD1Segs, AxialStride, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
		}

		// 2. Area-Preserving Leaf Expansion
		int32_t TotalFoliageNodes = 0;
		int32_t KeptFoliageNodes = 0;
		const int32_t MinLvl = std::max(1, std::min(3, Params.Foliage.MinFoliageBranchLevel));
		for (const FTreeNode& N : Skeleton.Nodes)
		{
			if (N.Role == ETreeChainRole::TrunkOrBranch && ((N.BranchLevel >= MinLvl) || N.bIsTerminalTip))
			{
				++TotalFoliageNodes;
				if (!N.bPrunedForLOD1)
				{
					++KeptFoliageNodes;
				}
			}
		}

		constexpr int32_t ThinningStep = 2;
		const float KeepFraction = (TotalFoliageNodes > 0)
			? (static_cast<float>(KeptFoliageNodes) / static_cast<float>(TotalFoliageNodes)) / static_cast<float>(ThinningStep)
			: 0.5f;
		const float IdealLinearScale = 1.0f / std::sqrt(std::max(0.15f, KeepFraction));
		const float CompensationScale = Clamp(IdealLinearScale, 1.05f, std::max(1.18f, Params.LOD.LOD1MaxAreaCompensationScale));

		PopulatePhyllotaxisFoliage(Mesh, Skeleton, Params, Seed, /*bSkipLOD1Pruned=*/true, CompensationScale, ThinningStep);

		if (TargetLOD0LeafAreaCm2 > Epsilon && Mesh.TotalLeafSurfaceAreaCm2 > Epsilon)
		{
			const float CurrentRatio = Mesh.TotalLeafSurfaceAreaCm2 / TargetLOD0LeafAreaCm2;
			if (CurrentRatio < 0.88f)
			{
				const float ExtraScale = Clamp(std::sqrt(0.95f / CurrentRatio), 1.0f, 1.45f);
				for (FTreeMeshSection& Sec : Mesh.Sections)
				{
					if (Sec.MaterialSlot == static_cast<int32_t>(ETreeMaterialSlot::Foliage)
						|| Sec.MaterialSlot == static_cast<int32_t>(ETreeMaterialSlot::BlossomFruit))
					{
						Sec.Vertices.clear();
						Sec.Indices.clear();
					}
				}
				Mesh.LeafInstanceCount = 0;
				Mesh.BlossomInstanceCount = 0;
				PopulatePhyllotaxisFoliage(Mesh, Skeleton, Params, Seed, /*bSkipLOD1Pruned=*/true, CompensationScale * ExtraScale, ThinningStep);
			}
		}

		Mesh.ComputeBoundsAndSphere();
		return Mesh;
	}

	FTreeMeshData FTreeMeshBuilder::BuildSemanticLOD2(
		const FTreeSkeleton& Skeleton,
		const FTreeCoreParams& Params,
		uint64_t Seed)
	{
		FTreeMeshData Mesh;
		Mesh.LODIndex = 2;

		FTreeMeshSection& BarkSec = Mesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Bark));
		const uint32_t NoiseSeed = static_cast<uint32_t>(Seed & 0xFFFFFFFFu);

		// 1. Keep Level 0 trunk, primary scaffold limbs, major Level-2 scaffold forks, main surface roots, and thick Banyan aerial roots
		int32_t AerialCounter = 0;
		int32_t Level2Counter = 0;
		for (const FTreeBranchChain& Chain : Skeleton.Chains)
		{
			if (Chain.Role == ETreeChainRole::WeepingCurtain || Chain.Role == ETreeChainRole::PalmFrond
				|| Chain.Role == ETreeChainRole::MythicSpiritRibbon)
			{
				continue;
			}
			if (Chain.Role == ETreeChainRole::SurfaceRoot || Chain.Role == ETreeChainRole::MythicRootArch)
			{
				AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, 5, 2, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
				continue;
			}
			if (Chain.Role == ETreeChainRole::AerialPropRoot)
			{
				if ((AerialCounter++ % 2) == 0)
				{
					AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, 4, 3, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
				}
				continue;
			}
			if (Chain.BranchLevel > 2)
			{
				continue;
			}
			if (Chain.BranchLevel == 2)
			{
				// Retain half of major non-pruned Level-2 limbs so mid-distance crowns show authentic skeletal branching arms!
				if (Chain.bPrunedForLOD1 || ((Level2Counter++ % 2) != 0))
				{
					continue;
				}
				AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, 4, 3, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
				continue;
			}
			const int32_t LOD2Segs = (Chain.BranchLevel == 0) ? 7 : 5;
			AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, LOD2Segs, 2, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
		}

		// 2. Replace fine twigs with 3D crossed Twig Cluster Cards (+ simplified hanging curtains for Willow!)
		if (Params.Foliage.bGenerateFoliage && Params.Foliage.FoliageDensity > 0.01f)
		{
			Mesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::TwigCard));
			if (Skeleton.WeepingCurtainChainCount > 0 || Skeleton.PalmFrondChainCount > 0)
			{
				Mesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Foliage));
			}
			FTreeMeshSection& CardSec = Mesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::TwigCard));
			FTreeMeshSection* CurtainSec = (Skeleton.WeepingCurtainChainCount > 0 || Skeleton.PalmFrondChainCount > 0)
				? &Mesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Foliage))
				: nullptr;

			Rng Random(Seed ^ 0x55AA123499887766ULL);
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const bool bIsSprigMode = (Params.Foliage.GeometryMode == ELeafGeometryMode::BotanicalSprigCluster);
			const float BaseCardSize = bIsSprigMode
			? Clamp(Params.Foliage.LeafLengthCm * 2.15f, 95.0f, 215.0f)
			: std::max(110.0f, Params.Foliage.LeafLengthCm * 4.8f * Clamp(Params.Foliage.FoliageDensity, 0.6f, 1.6f));
			float TotalCardArea = 0.0f;

			int32_t CurtainCounter = 0;
			for (const FTreeBranchChain& Chain : Skeleton.Chains)
			{
				if (Chain.NodeIds.size() < 2)
				{
					continue;
				}
				if (Chain.Role == ETreeChainRole::PalmFrond)
				{
					if (CurtainSec)
					{
						TotalCardArea += AppendPalmFrondRibbon(*CurtainSec, Skeleton, Chain, Params, 1.0f, 3);
						++Mesh.LeafInstanceCount;
					}
					continue;
				}
				if (Chain.Role == ETreeChainRole::WeepingCurtain)
				{
					// Retain 40% of single-plane hanging willow curtains so mid-distance willow keeps iconic silhouette
					if (CurtainSec && (CurtainCounter++ % 3 == 0))
					{
						TotalCardArea += AppendWeepingCurtainRibbons(*CurtainSec, Skeleton, Chain, Params, false, 1.25f, Seed);
						++Mesh.LeafInstanceCount;
					}
					continue;
				}
				if (Chain.Role != ETreeChainRole::TrunkOrBranch)
				{
					continue;
				}

				const bool bPlaceCard = (Chain.BranchLevel >= 2 && !Chain.bPrunedForLOD1)
					|| (Chain.BranchLevel == 1 && Chain.AvgLightExposure > 0.25f);
				if (!bPlaceCard)
				{
					continue;
				}

				const FTreeNode& TipNode = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds.back())];
				const FTreeNode& MidNode = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[Chain.NodeIds.size() / 2])];
				const Vec3 BasePos = (Chain.BranchLevel == 2) ? Vec3::Lerp(MidNode.Position, TipNode.Position, 0.55f) : TipNode.Position;
				const Vec3 CardPos = BasePos + Vec3(Random.NextRange(-18.0f, 18.0f), Random.NextRange(-18.0f, 18.0f), Random.NextRange(-14.0f, 18.0f));

				const float Height01 = Saturate(CardPos.Z / TreeHeight);
				const float TrunkWindW = Saturate(std::pow(Height01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
				const float BranchWindW = Saturate(0.75f * Params.Wind.BranchBendAmplitude);
				const float CardSize = BaseCardSize * Random.NextRange(0.66f, 1.38f);
				const float RollRad = Random.NextRange(0.0f, TwoPi);

				TotalCardArea += AppendCrossedTwigClusterCard(
					CardSec,
					CardPos,
					TipNode.Direction,
					CardSize,
					RollRad,
					Params,
					Skeleton.CanopyCenter,
					Skeleton.CanopyRadiusCm,
					TreeHeight,
					TrunkWindW,
					BranchWindW,
					Chain.WindPhase01,
					Random.NextFloat(),
					Chain.AvgLightExposure);
				++Mesh.LeafInstanceCount;
			}
			Mesh.TotalLeafSurfaceAreaCm2 = TotalCardArea;
		}

		Mesh.ComputeBoundsAndSphere();
		return Mesh;
	}

	FTreeMeshData FTreeMeshBuilder::BuildRepresentativeTwigCluster(
		const FTreeCoreParams& Params,
		uint64_t Seed)
	{
		FTreeSkeleton MiniSkel;
		MiniSkel.Seed = Seed;
		Rng Random(Seed ^ 0x336699CCULL);

		const bool bIsSprigMode = (Params.Foliage.GeometryMode == ELeafGeometryMode::BotanicalSprigCluster);
		const float TwigLen = (Params.Foliage.GeometryMode == ELeafGeometryMode::Nanite3DMicroCluster)
			? 145.0f
			: (bIsSprigMode
				? std::max(115.0f, Params.Foliage.LeafLengthCm * 2.15f)
				: std::max(55.0f, Params.Foliage.LeafLengthCm * 4.5f));

		auto AddMiniNode = [&](int32_t Parent, const Vec3& Pos, const Vec3& Dir, float R, int32_t Lvl, int32_t BId) -> int32_t
		{
			FTreeNode N;
			N.Id = static_cast<int32_t>(MiniSkel.Nodes.size());
			N.ParentId = Parent;
			N.Position = Pos;
			N.Direction = Dir.Normalized();
			N.RadiusCm = R;
			N.BranchLevel = Lvl;
			N.BranchId = BId;
			N.Role = ETreeChainRole::TrunkOrBranch;
			N.LightExposure = 0.85f;
			N.WindPhase01 = Random.NextFloat();
			if (Parent >= 0)
			{
				MiniSkel.Nodes[static_cast<size_t>(Parent)].Children.push_back(N.Id);
			}
			MiniSkel.Nodes.push_back(N);
			return N.Id;
		};

		int32_t P = AddMiniNode(-1, Vec3(0.0f, 0.0f, -TwigLen * 0.5f), Vec3(0.0f, 0.0f, 1.0f), 1.8f, 2, 0);
		for (int32_t i = 1; i <= 5; ++i)
		{
			const float T = static_cast<float>(i) / 5.0f;
			P = AddMiniNode(P, Vec3(std::sin(T * 2.5f) * 3.0f, 0.0f, -TwigLen * 0.5f + T * TwigLen), Vec3(0.0f, 0.0f, 1.0f), Lerp(1.6f, 0.5f, T), 2, 0);
			if (i == 2 || i == 3)
			{
				const float Sign = (i == 2) ? 1.0f : -1.0f;
				const Vec3 SideDir = Vec3(Sign * 0.72f, Sign * 0.18f, 0.66f).Normalized();
				const int32_t S1 = AddMiniNode(P, MiniSkel.Nodes[static_cast<size_t>(P)].Position + SideDir * (TwigLen * 0.28f), SideDir, 0.85f, 3, i);
				AddMiniNode(S1, MiniSkel.Nodes[static_cast<size_t>(S1)].Position + SideDir * (TwigLen * 0.24f), SideDir, 0.45f, 3, i);
			}
		}

		for (FTreeNode& N : MiniSkel.Nodes)
		{
			N.bIsTerminalTip = N.Children.empty();
			MiniSkel.Bounds.Expand(N.Position);
		}
		MiniSkel.CanopyCenter = Vec3(0.0f, 0.0f, 0.0f);
		MiniSkel.CanopyRadiusCm = TwigLen * 0.65f;

		for (int32_t Bid : {0, 2, 3})
		{
			FTreeBranchChain C;
			C.BranchId = Bid;
			C.BranchLevel = (Bid == 0) ? 2 : 3;
			C.Role = ETreeChainRole::TrunkOrBranch;
			for (const FTreeNode& N : MiniSkel.Nodes)
			{
				if (N.BranchId == Bid)
				{
					if (C.NodeIds.empty() && N.ParentId >= 0)
					{
						C.ParentNodeId = N.ParentId;
						C.NodeIds.push_back(N.ParentId);
					}
					C.NodeIds.push_back(N.Id);
				}
			}
			if (C.NodeIds.size() >= 2)
			{
				MiniSkel.Chains.push_back(std::move(C));
			}
		}

		FTreeCoreParams TwigParams = Params;
		TwigParams.bFastPreview = false;
		TwigParams.Architecture = ETreeArchitectureModel::DecurrentMultiCrown;
		TwigParams.Foliage.MinFoliageBranchLevel = 2;
		TwigParams.Foliage.FoliageDensity = std::max(1.0f, Params.Foliage.FoliageDensity);
		TwigParams.Foliage.CanopyNormalTransferWeight = 0.55f;

		return BuildLOD0(MiniSkel, TwigParams, Seed ^ 0xBEEF1234ULL);
	}
} // namespace PFT
