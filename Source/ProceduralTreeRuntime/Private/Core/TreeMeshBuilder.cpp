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

		/** Append one tubular branch chain with parallel transport frame, root flare/skirt, collar weld, and seamless UVs */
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

			// 1. Collect axial ring samples (prepending downward terrain-conforming root skirt for Level 0 trunk)
			std::vector<FRingSample> Rings;
			Rings.reserve(Chain.NodeIds.size() + 6);

			const bool bIsTrunk = (Chain.BranchLevel == 0 && Chain.ParentNodeId < 0);
			if (bIsTrunk && Params.Root.bEnableRootFlare && Params.Root.TerrainRootExtensionCm > 1.0f)
			{
				const FTreeNode& RootNode = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[0])];
				const float SlopeRad = DegToRad(Clamp(Params.Root.TerrainSlopeDegrees, 0.0f, 55.0f));
				const float ExtraSlopeDrop = std::tan(SlopeRad) * RootNode.RadiusCm * Params.Root.FlareRadiusMultiplier;
				const float SkirtDepth = Params.Root.TerrainRootExtensionCm + ExtraSlopeDrop;
				const int32_t SkirtRings = Params.bFastPreview ? 2 : 3;

				for (int32_t r = SkirtRings; r >= 1; --r)
				{
					const float Frac = static_cast<float>(r) / static_cast<float>(SkirtRings);
					FRingSample S;
					S.Center = RootNode.Position - Vec3(0.0f, 0.0f, SkirtDepth * Frac);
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

			// Optional Branch Collar Weld rings for non-trunk child branches
			const bool bHasCollar = (!bIsTrunk && Chain.ParentNodeId >= 0 && Chain.NodeIds.size() >= 2);
			const float CollarFlareMax = Clamp(Params.Levels[static_cast<size_t>(std::min(3, Chain.BranchLevel))].BranchCollarFlare, 1.0f, 2.0f);

			float AccumArc = 0.0f;
			for (size_t k = 0; k < Chain.NodeIds.size(); ++k)
			{
				const bool bIsFirst = (k == 0);
				const bool bIsLast = (k + 1 == Chain.NodeIds.size());
				if (!bIsFirst && !bIsLast && AxialStride > 1 && (static_cast<int32_t>(k) % AxialStride != 0))
				{
					continue;
				}

				const FTreeNode& N = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k])];
				if (k > 0)
				{
					const FTreeNode& PrevN = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k - 1])];
					AccumArc += (N.Position - PrevN.Position).Length();
				}

				// Tangent along chain
				Vec3 Tan = N.Direction;
				if (!bIsFirst && !bIsLast)
				{
					const Vec3 PPrev = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k - 1])].Position;
					const Vec3 PNext = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[k + 1])].Position;
					Tan = (PNext - PPrev).Normalized(N.Direction);
				}
				else if (bIsFirst && Chain.NodeIds.size() >= 2)
				{
					const Vec3 PNext = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[1])].Position;
					Tan = (PNext - N.Position).Normalized(N.Direction);
				}

				if (bHasCollar && bIsFirst)
				{
					// Embed ring 0 slightly inside parent branch + flared collar shoulder at ring 1
					const FTreeNode& ChildNode = Skeleton.Nodes[static_cast<size_t>(Chain.NodeIds[1])];
					const float ChildBaseR = ChildNode.RadiusCm;
					const float EmbedOffset = std::min(N.RadiusCm * 0.42f, ChildBaseR * 0.85f);

					FRingSample CollarRoot;
					CollarRoot.Center = N.Position - Tan * EmbedOffset;
					CollarRoot.Tangent = Tan;
					CollarRoot.RadiusCm = std::min(N.RadiusCm * 0.92f, ChildBaseR * CollarFlareMax);
					CollarRoot.ArcLengthCm = -EmbedOffset;
					CollarRoot.BranchT = 0.0f;
					CollarRoot.TreeHeight01 = Saturate(CollarRoot.Center.Z / TreeHeight);
					CollarRoot.CanopyRadial01 = Saturate((CollarRoot.Center - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm));
					CollarRoot.LightExposure = N.LightExposure * 0.65f; // junction crevice AO
					CollarRoot.CollarFlare = CollarFlareMax;
					CollarRoot.CollarNormalBlend = 0.55f;
					CollarRoot.ParentNormalHint = Vec3::Cross(N.Direction, Vec3::Cross(Tan, N.Direction)).Normalized(Tan);
					Rings.push_back(CollarRoot);

					// Mid-collar smooth weld shoulder ring
					const float ShoulderDist = std::min((ChildNode.Position - N.Position).Length() * 0.32f, ChildBaseR * 1.4f);
					if (ShoulderDist > 1.0f)
					{
						FRingSample Shoulder;
						Shoulder.Center = N.Position + Tan * ShoulderDist;
						Shoulder.Tangent = Tan;
						Shoulder.RadiusCm = ChildBaseR * Lerp(1.0f, CollarFlareMax, 0.35f);
						Shoulder.ArcLengthCm = ShoulderDist;
						Shoulder.BranchT = Saturate(ShoulderDist / std::max(1.0f, Chain.TotalLengthCm));
						Shoulder.TreeHeight01 = Saturate(Shoulder.Center.Z / TreeHeight);
						Shoulder.CanopyRadial01 = Saturate((Shoulder.Center - Skeleton.CanopyCenter).Length() / std::max(1.0f, Skeleton.CanopyRadiusCm));
						Shoulder.LightExposure = Lerp(N.LightExposure * 0.72f, ChildNode.LightExposure, 0.5f);
						Shoulder.CollarNormalBlend = 0.22f;
						Shoulder.ParentNormalHint = CollarRoot.ParentNormalHint;
						Rings.push_back(Shoulder);
					}
					continue;
				}

				FRingSample S;
				S.Center = N.Position;
				S.Tangent = Tan;
				S.RadiusCm = N.RadiusCm;
				// Optional subtle trunk taper profile modulation below crown base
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
				S.bIsRootZone = (bIsTrunk && Params.Root.bEnableRootFlare && N.Position.Z <= FlareHeightCm);
				Rings.push_back(S);
			}

			if (Rings.size() < 2)
			{
				return;
			}

			// 2. Propagate twist-free Parallel Transport Frame along rings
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
				// Re-orthogonalize against CurT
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

			// 3. Emit vertices (Segs + 1 per ring for clean seamless cylindrical UV0.X = 0..1)
			const uint32_t BaseVertexIdx = static_cast<uint32_t>(BarkSection.Vertices.size());
			const int32_t VertsPerRing = Segs + 1;
			const float SlopeAzRad = DegToRad(Params.Root.TerrainSlopeAzimuthDeg);
			const float SlopeRad = DegToRad(Clamp(Params.Root.TerrainSlopeDegrees, 0.0f, 55.0f));
			const float SlopeTan = std::tan(SlopeRad);
			const float ButtressCountF = static_cast<float>(std::max(3, Params.Root.ButtressCount));
			const float ButtressExp = Lerp(1.0f, 3.2f, Saturate(Params.Root.ButtressRidgeSharpness));
			const float LevelNorm = static_cast<float>(Chain.BranchLevel) / 3.0f;

			BarkSection.Vertices.reserve(BarkSection.Vertices.size() + Rings.size() * static_cast<size_t>(VertsPerRing));

			for (size_t r = 0; r < Rings.size(); ++r)
			{
				const FRingSample& Ring = Rings[r];
				const float TwistAngle = bIsTrunk ? (TwistTotalRad * Ring.TreeHeight01) : (TwistTotalRad * 0.35f * Ring.BranchT);

				// Wind & stiffness encoding
				const float TrunkWindW = Saturate(std::pow(Ring.TreeHeight01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
				const float BranchWindW = (Chain.BranchLevel == 0)
					? 0.0f
					: Saturate(std::pow(Ring.BranchT, 1.35f) * Params.Wind.BranchBendAmplitude * (0.45f + 0.55f * LevelNorm));
				const float InvStiffness = Saturate(1.0f / std::max(0.5f, Ring.RadiusCm * 0.12f));
				const float RootMossMask = bIsTrunk
					? (1.0f - SmoothStep(0.0f, std::max(10.0f, MossHeightCm), std::max(0.0f, Ring.Center.Z)))
					: 0.0f;
				const float CreviceAO = Saturate(Lerp(0.32f, 1.0f, Ring.LightExposure));

				for (int32_t s = 0; s <= Segs; ++s)
				{
					const float U = static_cast<float>(s) / static_cast<float>(Segs);
					const float Angle = U * TwoPi;
					const float TwistedAngle = Angle + TwistAngle;

					const Vec3 RadialDir = (Ring.FrameRight * std::cos(Angle) + Ring.FrameForward * std::sin(Angle)).Normalized();
					float LocalRadius = Ring.RadiusCm;

					// Root Flare & Multi-Lobe Buttresses on Level 0 lower trunk
					float SlopeDropZ = 0.0f;
					if (Ring.bIsRootZone)
					{
						const float HeightAboveGround = std::max(0.0f, Ring.Center.Z);
						const float FlareT = 1.0f - SmoothStep(0.0f, std::max(1.0f, FlareHeightCm), HeightAboveGround);
						const float ButtressWave = 0.5f + 0.5f * std::cos(TwistedAngle * ButtressCountF + static_cast<float>(NoiseSeed % 17u));
						const float Ridge = std::pow(ButtressWave, ButtressExp);
						const float RootNoise = Fbm3D(Vec3(std::cos(Angle) * 2.1f, std::sin(Angle) * 2.1f, HeightAboveGround * 0.015f), 2, NoiseSeed + 51u);

						const float FlareMul = 1.0f + (Params.Root.FlareRadiusMultiplier - 1.0f) * std::pow(FlareT, 1.65f)
							* (0.45f + 0.85f * Ridge + RootNoise * Params.Root.RootNoiseAmplitude);
						LocalRadius *= std::max(1.0f, FlareMul);

						// Conform root skirt Z downward on sloped terrain side
						if (SlopeTan > 1e-4f)
						{
							const float DownhillAlignment = std::cos(Angle - SlopeAzRad);
							SlopeDropZ = -std::max(0.0f, DownhillAlignment) * LocalRadius * SlopeTan * FlareT;
						}
					}

					// Organic bark knot/burl bumps on trunk & heavy limbs
					if (Params.Trunk.KnotBumpStrength > 0.005f && Chain.BranchLevel <= 1 && !Ring.bIsRootSkirt)
					{
						const Vec3 NoiseSamplePos = (Ring.Center + RadialDir * LocalRadius) * 0.022f;
						const float BarkNoise = Fbm3D(NoiseSamplePos, 2, NoiseSeed + 193u);
						const float KnotRidge = std::max(0.0f, BarkNoise - 0.15f);
						LocalRadius *= (1.0f + KnotRidge * Params.Trunk.KnotBumpStrength * 0.85f);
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
					V.UV0 = Vec2(U, Ring.ArcLengthCm * UVVScale);
					V.UV1 = Vec2(Ring.CanopyRadial01, Ring.TreeHeight01);
					V.UV2 = Vec2(LevelNorm, Chain.WindPhase01);
					V.UV3 = Vec2(Ring.BranchT, InvStiffness);
					V.Color = Vec4(TrunkWindW, BranchWindW, RootMossMask, CreviceAO);
					BarkSection.Vertices.push_back(V);
				}
			}

			// 4. Triangulate quad strips cleanly (counter-clockwise outward winding for UE left-handed Z-up)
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

			// 5. Smooth vertex normals across rings (keeping seam normals welded across s=0 and s=Segs!)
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
				// Ensure seam vertex s=Segs matches s=0 normal identically
				BarkSection.Vertices[Row + static_cast<uint32_t>(Segs)].Normal = BarkSection.Vertices[Row].Normal;
			}

			// 6. Cap terminal tip cleanly so no open cylinder holes exist
			if (Chain.NodeIds.size() >= 2)
			{
				const FRingSample& TipRing = Rings.back();
				if (TipRing.RadiusCm > 0.05f)
				{
					const uint32_t TipCenterIdx = static_cast<uint32_t>(BarkSection.Vertices.size());
					FTreeVertex TipV = BarkSection.Vertices[BaseVertexIdx + static_cast<uint32_t>(RingCount - 1) * static_cast<uint32_t>(VertsPerRing)];
					TipV.Position = TipRing.Center + TipRing.Tangent * (TipRing.RadiusCm * 0.45f);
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
		 * Emit one curved botanical leaf blade (OpaqueSolidLeaf = 8 verts / 6 tris with midrib V-fold & curl,
		 * or TightCutoutCard = 6 verts / 4 tris hugging the leaf contour) with Canopy Normal Transfer.
		 * Returns the leaf's surface area in cm^2.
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
			float PhenologyOrderHash)
		{
			const Vec3 Fwd = ForwardDir.Normalized(Vec3(1.0f, 0.0f, 0.0f));
			const Vec3 Side = Vec3::Cross(UpDir, Fwd).Normalized(Vec3(0.0f, 1.0f, 0.0f));
			const Vec3 Up = Vec3::Cross(Fwd, Side).Normalized();

			const float Curl = Clamp(Params.Foliage.LeafCurlAmount, 0.0f, 1.0f) * LengthCm * 0.28f;
			const float Midrib = Clamp(Params.Foliage.LeafMidribFold, 0.0f, 1.0f) * WidthCm * 0.22f;
			const float TransferW = Clamp(Params.Foliage.CanopyNormalTransferWeight, 0.0f, 1.0f);
			const float FlutterAmp = Clamp(Params.Wind.LeafFlutterAmplitude, 0.0f, 2.5f);

			auto MakeLeafVert = [&](float U, float V, float XFrac, float YFrac, float ZOffset) -> FTreeVertex
			{
				const Vec3 LocalPos = Origin
					+ Fwd * (YFrac * LengthCm)
					+ Side * (XFrac * WidthCm * 0.5f)
					+ Up * ZOffset;

				// Geometric normal (slightly tilted across midrib for crisp specular catch)
				const Vec3 GeoN = (Up - Side * (XFrac * Params.Foliage.LeafMidribFold * 0.8f) + Fwd * (YFrac * Params.Foliage.LeafCurlAmount * 0.6f)).Normalized(Up);

				// Smooth spherical/hemispherical Canopy Normal Transfer
				Vec3 CanopyDir = (LocalPos - CanopyCenter);
				CanopyDir.Z = std::max(CanopyDir.Z, -CanopyRadiusCm * 0.25f); // upward-biased canopy dome normal
				const Vec3 CanopyN = CanopyDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				const Vec3 BlendedN = Vec3::Lerp(GeoN, CanopyN, TransferW).Normalized(CanopyN);

				FTreeVertex Vert;
				Vert.Position = LocalPos;
				Vert.Normal = BlendedN;
				Vert.Tangent = Fwd;
				Vert.UV0 = Vec2(U, V);
				Vert.UV1 = Vec2(
					Saturate((LocalPos - CanopyCenter).Length() / std::max(1.0f, CanopyRadiusCm)),
					Saturate(LocalPos.Z / std::max(1.0f, TreeHeightCm)));
				Vert.UV2 = Vec2(BranchLevelNorm, WindPhase01);
				Vert.UV3 = Vec2(Saturate(YFrac), Saturate(std::fabs(XFrac)));
				Vert.Color = Vec4(
					TrunkWindW,
					BranchWindW,
					Saturate(YFrac * FlutterAmp), // B = LeafFlutterWeight (0 at petiole -> 1 at tip)
					PhenologyOrderHash);          // A = Per-leaf deterministic color/abscission order
				return Vert;
			};

			const uint32_t BaseIdx = static_cast<uint32_t>(FoliageSec.Vertices.size());
			float AreaCm2 = 0.0f;

			if (Params.Foliage.GeometryMode == ELeafGeometryMode::OpaqueSolidLeaf)
			{
				// 8-vertex, 6-triangle curved ovate solid leaf blade (zero alpha overdraw for UE 5.9 Nanite!)
				//   0: Petiole base (0, 0)
				//   1: Lower-left  (-0.78, 0.28)
				//   2: Midrib lower (0, 0.30)
				//   3: Lower-right (+0.78, 0.28)
				//   4: Upper-left  (-0.88, 0.66)
				//   5: Midrib upper (0, 0.68)
				//   6: Upper-right (+0.88, 0.66)
				//   7: Leaf apex tip (0, 1.0)
				const FTreeVertex V0 = MakeLeafVert(0.50f, 0.00f,  0.00f, 0.00f,  0.0f);
				const FTreeVertex V1 = MakeLeafVert(0.11f, 0.28f, -0.78f, 0.28f,  Midrib - Curl * 0.08f);
				const FTreeVertex V2 = MakeLeafVert(0.50f, 0.30f,  0.00f, 0.30f, -Midrib * 0.25f - Curl * 0.06f);
				const FTreeVertex V3 = MakeLeafVert(0.89f, 0.28f,  0.78f, 0.28f,  Midrib - Curl * 0.08f);
				const FTreeVertex V4 = MakeLeafVert(0.06f, 0.66f, -0.88f, 0.66f,  Midrib * 0.90f - Curl * 0.45f);
				const FTreeVertex V5 = MakeLeafVert(0.50f, 0.68f,  0.00f, 0.68f, -Midrib * 0.20f - Curl * 0.42f);
				const FTreeVertex V6 = MakeLeafVert(0.94f, 0.66f,  0.88f, 0.66f,  Midrib * 0.90f - Curl * 0.45f);
				const FTreeVertex V7 = MakeLeafVert(0.50f, 1.00f,  0.00f, 1.00f, -Curl);

				const FTreeVertex Verts[8] = {V0, V1, V2, V3, V4, V5, V6, V7};
				FoliageSec.Vertices.insert(FoliageSec.Vertices.end(), Verts, Verts + 8);

				const uint32_t LocalTris[18] = {
					0, 1, 2,
					0, 2, 3,
					1, 4, 5,
					1, 5, 2,
					2, 5, 6,
					2, 6, 3
				};
				// Plus 2 apex triangles (4-7-5, 5-7-6) -> 8 triangles total, super crisp botanical leaf outline!
				const uint32_t ApexTris[6] = {
					4, 7, 5,
					5, 7, 6
				};

				for (int i = 0; i < 18; i += 3)
				{
					const uint32_t A = BaseIdx + LocalTris[i];
					const uint32_t B = BaseIdx + LocalTris[i + 1];
					const uint32_t C = BaseIdx + LocalTris[i + 2];
					FoliageSec.Indices.push_back(A);
					FoliageSec.Indices.push_back(B);
					FoliageSec.Indices.push_back(C);
					AreaCm2 += ComputeTriangleArea(FoliageSec.Vertices[A].Position, FoliageSec.Vertices[B].Position, FoliageSec.Vertices[C].Position);
				}
				for (int i = 0; i < 6; i += 3)
				{
					const uint32_t A = BaseIdx + ApexTris[i];
					const uint32_t B = BaseIdx + ApexTris[i + 1];
					const uint32_t C = BaseIdx + ApexTris[i + 2];
					FoliageSec.Indices.push_back(A);
					FoliageSec.Indices.push_back(B);
					FoliageSec.Indices.push_back(C);
					AreaCm2 += ComputeTriangleArea(FoliageSec.Vertices[A].Position, FoliageSec.Vertices[B].Position, FoliageSec.Vertices[C].Position);
				}
			}
			else
			{
				// TightCutoutCard: 6-vertex, 4-triangle tight diamond/hex silhouette hugging leaf alpha contour
				// Minimizes transparent corner pixels to keep overdraw low in Classic LOD mode
				const FTreeVertex V0 = MakeLeafVert(0.50f, 0.00f,  0.00f, 0.00f,  0.0f);
				const FTreeVertex V1 = MakeLeafVert(0.05f, 0.35f, -0.95f, 0.35f,  Midrib * 0.75f - Curl * 0.15f);
				const FTreeVertex V2 = MakeLeafVert(0.95f, 0.35f,  0.95f, 0.35f,  Midrib * 0.75f - Curl * 0.15f);
				const FTreeVertex V3 = MakeLeafVert(0.12f, 0.72f, -0.82f, 0.72f,  Midrib * 0.55f - Curl * 0.52f);
				const FTreeVertex V4 = MakeLeafVert(0.88f, 0.72f,  0.82f, 0.72f,  Midrib * 0.55f - Curl * 0.52f);
				const FTreeVertex V5 = MakeLeafVert(0.50f, 1.00f,  0.00f, 1.00f, -Curl);

				const FTreeVertex Verts[6] = {V0, V1, V2, V3, V4, V5};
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
			float PhenologyOrderHash)
		{
			Vec3 T, B;
			const Vec3 Up = OutwardDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			BuildOrthonormalBasis(Up, T, B);

			const uint32_t BaseIdx = static_cast<uint32_t>(BlossomSec.Vertices.size());
			const Vec3 CanopyN = (Origin - CanopyCenter).Normalized(Vec3(0.0f, 0.0f, 1.0f));

			// Cupped 5-petal blossom / berry rosette (6 verts, 5 tris)
			FTreeVertex CenterV;
			CenterV.Position = Origin;
			CenterV.Normal = CanopyN;
			CenterV.Tangent = T;
			CenterV.UV0 = Vec2(0.5f, 0.5f);
			CenterV.UV1 = Vec2(Saturate((Origin - CanopyCenter).Length() / std::max(1.0f, CanopyRadiusCm)), Saturate(Origin.Z / std::max(1.0f, TreeHeightCm)));
			CenterV.UV2 = Vec2(1.0f, WindPhase01);
			CenterV.UV3 = Vec2(0.5f, 0.5f);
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

		/** Emit all phyllotaxis leaves & optional blossoms for LOD0 or LOD1 (with scale compensation) */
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

			const bool bWantBlossoms = (Params.Foliage.BlossomFruitRatio > 0.005f);
			// Pre-create sections before taking references so vector reallocation cannot invalidate references
			OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Foliage));
			if (bWantBlossoms)
			{
				OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::BlossomFruit));
			}
			FTreeMeshSection& FoliageSec = OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Foliage));
			FTreeMeshSection* BlossomSec = bWantBlossoms
				? &OutMesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::BlossomFruit))
				: nullptr;

			Rng Random(Seed ^ 0xA5A5F0F012345678ULL);
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const int32_t MinLvl = std::max(1, std::min(3, Params.Foliage.MinFoliageBranchLevel));
			const int32_t BaseLeavesPerNode = std::max(1, static_cast<int32_t>(std::round(
				static_cast<float>(Params.Foliage.LeavesPerNode) * Params.Foliage.FoliageDensity * (Params.bFastPreview ? 0.45f : 1.0f))));
			const int32_t Stride = std::max(1, LeafThinningStep);

			int32_t GlobalLeafCounter = 0;
			float TotalLeafArea = 0.0f;

			for (const FTreeNode& Node : Skeleton.Nodes)
			{
				if (bSkipLOD1Pruned && Node.bPrunedForLOD1)
				{
					continue;
				}
				const bool bEligible = ((Node.BranchLevel >= MinLvl) && (Node.BranchLevel >= 2 || Node.BranchNormalizedT > 0.45f))
					|| Node.bIsTerminalTip;
				if (!bEligible)
				{
					continue;
				}
				// Skip very dark interior nodes to prevent wasted occluded geometry
				if (Node.LightExposure < 0.14f && !Node.bIsTerminalTip)
				{
					continue;
				}

				const Vec3 ShootDir = Node.Direction.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				Vec3 ShootT, ShootB;
				BuildOrthonormalBasis(ShootDir, ShootT, ShootB);

				const float Height01 = Saturate(Node.Position.Z / TreeHeight);
				const float LevelNorm = static_cast<float>(Node.BranchLevel) / 3.0f;
				const float TrunkWindW = Saturate(std::pow(Height01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
				const float BranchWindW = Saturate(std::pow(Node.BranchNormalizedT, 1.25f) * Params.Wind.BranchBendAmplitude * (0.45f + 0.55f * LevelNorm));

				const int32_t NumLeavesHere = Node.bIsTerminalTip
					? std::max(2, BaseLeavesPerNode + 2)
					: std::max(1, BaseLeavesPerNode);

				const float BaseAzimuth = Random.NextRange(0.0f, TwoPi);
				const Vec3 ParentPos = (Node.ParentId >= 0) ? Skeleton.Nodes[static_cast<size_t>(Node.ParentId)].Position : (Node.Position - ShootDir * 15.0f);

				for (int32_t i = 0; i < NumLeavesHere; ++i)
				{
					++GlobalLeafCounter;
					if (Stride > 1 && (GlobalLeafCounter % Stride != 0))
					{
						continue;
					}

					const float InterNodeT = static_cast<float>(i) / static_cast<float>(std::max(1, NumLeavesHere));
					const Vec3 AttachPos = Vec3::Lerp(ParentPos, Node.Position, Lerp(0.25f, 1.0f, InterNodeT));

					float Azimuth = BaseAzimuth;
					float ElevationRad = DegToRad(Random.NextRange(25.0f, 62.0f));

					switch (Params.Foliage.Phyllotaxis)
					{
					case EPhyllotaxisMode::Alternate:
						Azimuth = BaseAzimuth + (i % 2 == 0 ? 0.0f : Pi) + Random.NextRange(-0.22f, 0.22f);
						break;
					case EPhyllotaxisMode::Opposite:
						// Decussate opposite pairs rotated 90° every pair
						Azimuth = BaseAzimuth + ((i / 2) % 2) * HalfPi + (i % 2) * Pi + Random.NextRange(-0.14f, 0.14f);
						break;
					case EPhyllotaxisMode::Whorled:
					{
						const int32_t WhorlSize = std::max(3, std::min(5, NumLeavesHere));
						Azimuth = BaseAzimuth + static_cast<float>(i % WhorlSize) * (TwoPi / static_cast<float>(WhorlSize)) + Random.NextRange(-0.12f, 0.12f);
						break;
					}
					case EPhyllotaxisMode::SpiralGoldenAngle:
						// True botanical golden angle 137.5077° spiral divergence!
						Azimuth = BaseAzimuth + static_cast<float>(i) * GoldenAngleRad + Random.NextRange(-0.08f, 0.08f);
						break;
					case EPhyllotaxisMode::ConiferNeedleCluster:
						// Radiating needle fascicle tufts angled forward along conifer shoots
						Azimuth = BaseAzimuth + static_cast<float>(i) * GoldenAngleRad;
						ElevationRad = DegToRad(Random.NextRange(18.0f, 52.0f));
						break;
					}

					const Vec3 RadialVec = (ShootT * std::cos(Azimuth) + ShootB * std::sin(Azimuth)).Normalized();
					Vec3 LeafFwd = (ShootDir * std::cos(ElevationRad) + RadialVec * std::sin(ElevationRad)).Normalized();
					// Slight phototropic upward tilt so leaves catch sunlight naturally
					LeafFwd = (LeafFwd + Vec3(0.0f, 0.0f, 0.22f)).Normalized();
					Vec3 LeafUp = (Vec3(0.0f, 0.0f, 1.0f) + (AttachPos - Skeleton.CanopyCenter).Normalized() * 0.35f).Normalized();

					const float SizeJitter = Random.NextRange(0.82f, 1.32f) * LeafAreaScaleMultiplier;
					const float LeafLen = Params.Foliage.LeafLengthCm * SizeJitter;
					const float LeafWid = Params.Foliage.LeafWidthCm * SizeJitter;
					const float LeafPhase = Random.NextFloat();
					// Deterministic per-leaf abscission/color-shift order biased slightly by node hash so clusters shift organically
					const float PhenologyHash = Saturate(Lerp(Node.WindPhase01, Random.NextFloat(), 0.55f));
					// Fan compound leaf-sprigs naturally outward around shoot internodes for lush volumetric crown clusters
					const float ClusterSpreadCm = Random.NextRange(0.25f, 0.95f) * LeafLen * (Node.bIsTerminalTip ? 1.15f : 0.75f);
					const Vec3 LeafOrigin = AttachPos + RadialVec * (Node.RadiusCm * 0.75f + ClusterSpreadCm)
						+ Vec3(0.0f, 0.0f, Random.NextRange(-0.20f, 0.35f) * LeafLen);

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
						LeafPhase,
						PhenologyHash);
					++OutMesh.LeafInstanceCount;

					if (BlossomSec && Random.NextFloat() < Params.Foliage.BlossomFruitRatio)
					{
						AppendBlossomCluster(
							*BlossomSec,
							AttachPos + LeafFwd * (LeafLen * 0.25f) + Vec3(0.0f, 0.0f, 2.0f),
							LeafUp,
							Params.Foliage.BlossomSizeCm * Random.NextRange(0.8f, 1.25f),
							Skeleton.CanopyCenter,
							Skeleton.CanopyRadiusCm,
							TreeHeight,
							TrunkWindW,
							BranchWindW,
							LeafPhase,
							PhenologyHash);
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
			const FTreeCoreParams& Params,
			const Vec3& CanopyCenter,
			float CanopyRadiusCm,
			float TreeHeightCm,
			float TrunkWindW,
			float BranchWindW,
			float WindPhase01,
			float PhenologyOrderHash)
		{
			const Vec3 Fwd = ShootDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Vec3 Right, Up;
			BuildOrthonormalBasis(Fwd, Right, Up);
			const float HalfS = CardSizeCm * 0.5f;
			const float Camber = CardSizeCm * 0.14f;
			const float TransferW = Clamp(Params.Foliage.CanopyNormalTransferWeight, 0.0f, 1.0f);

			auto EmitPlane = [&](const Vec3& AxisU, const Vec3& AxisV, const Vec3& PlaneN) -> float
			{
				const uint32_t BaseIdx = static_cast<uint32_t>(CardSec.Vertices.size());
				// 5-vertex cambered quad (4 corners + raised center for volumetric parallax at grazing angles)
				const Vec3 Offsets[5] = {
					-AxisU * HalfS - AxisV * HalfS,
					 AxisU * HalfS - AxisV * HalfS,
					 AxisU * HalfS + AxisV * HalfS,
					-AxisU * HalfS + AxisV * HalfS,
					 PlaneN * Camber
				};
				const Vec2 UVs[5] = {
					{0.0f, 0.0f},
					{1.0f, 0.0f},
					{1.0f, 1.0f},
					{0.0f, 1.0f},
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
					V.UV3 = Vec2(UVs[i].Y, 0.5f);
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

			// Two crossed planes at 90 degrees around ShootDir so silhouette never flattens from any viewing angle
			float Area = EmitPlane(Right, Fwd, Up);
			Area += EmitPlane(Up, Fwd, Right);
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
			const int32_t Lvl = std::max(0, std::min(3, Chain.BranchLevel));
			int32_t BaseSegs = (Lvl == 0)
				? Params.Trunk.LOD0RadialSegments
				: Params.Levels[static_cast<size_t>(Lvl)].LOD0RadialSegments;
			if (Params.bFastPreview)
			{
				BaseSegs = std::max(4, BaseSegs / 2);
			}
			AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, BaseSegs, 1, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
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

		// 1. Topology-aware bark reduction: lower radial rings + axial skip + drop occluded interior L3 twigs
		for (const FTreeBranchChain& Chain : Skeleton.Chains)
		{
			if (Chain.bPrunedForLOD1)
			{
				continue;
			}
			const int32_t Lvl = std::max(0, std::min(3, Chain.BranchLevel));
			const int32_t LOD0Segs = (Lvl == 0)
				? Params.Trunk.LOD0RadialSegments
				: Params.Levels[static_cast<size_t>(Lvl)].LOD0RadialSegments;
			const int32_t LOD1Segs = std::max(3, static_cast<int32_t>(std::round(static_cast<float>(LOD0Segs) * 0.58f)));
			const int32_t AxialStride = (Lvl <= 1) ? 2 : 1;

			AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, LOD1Segs, AxialStride, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
		}

		// 2. Calculate Area-Preserving Leaf Expansion factor to compensate for pruned interior twigs & thinned leaf count
		int32_t TotalFoliageNodes = 0;
		int32_t KeptFoliageNodes = 0;
		const int32_t MinLvl = std::max(1, std::min(3, Params.Foliage.MinFoliageBranchLevel));
		for (const FTreeNode& N : Skeleton.Nodes)
		{
			if ((N.BranchLevel >= MinLvl) || N.bIsTerminalTip)
			{
				++TotalFoliageNodes;
				if (!N.bPrunedForLOD1)
				{
					++KeptFoliageNodes;
				}
			}
		}

		// Keep ~50% of leaves on retained outer shoots, then scale each kept leaf linearly by sqrt(AreaRatio)
		// so total projected foliage area matches LOD0 without thinning or balding!
		constexpr int32_t ThinningStep = 2;
		const float KeepFraction = (TotalFoliageNodes > 0)
			? (static_cast<float>(KeptFoliageNodes) / static_cast<float>(TotalFoliageNodes)) / static_cast<float>(ThinningStep)
			: 0.5f;
		const float IdealLinearScale = 1.0f / std::sqrt(std::max(0.15f, KeepFraction));
		const float CompensationScale = Clamp(IdealLinearScale, 1.05f, std::max(1.15f, Params.LOD.LOD1MaxAreaCompensationScale));

		PopulatePhyllotaxisFoliage(Mesh, Skeleton, Params, Seed, /*bSkipLOD1Pruned=*/true, CompensationScale, ThinningStep);

		// Optional second-order exact adjustment if LOD0 reference area was provided and still undershoots
		if (TargetLOD0LeafAreaCm2 > Epsilon && Mesh.TotalLeafSurfaceAreaCm2 > Epsilon)
		{
			const float CurrentRatio = Mesh.TotalLeafSurfaceAreaCm2 / TargetLOD0LeafAreaCm2;
			if (CurrentRatio < 0.88f)
			{
				const float ExtraScale = Clamp(std::sqrt(0.95f / CurrentRatio), 1.0f, 1.35f);
				// Re-emit foliage section only with refined scale so area conservation is tightly satisfied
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

		// 1. Keep Level 0 trunk + core Level 1 primary scaffold limbs only (low radial segments)
		for (const FTreeBranchChain& Chain : Skeleton.Chains)
		{
			if (Chain.BranchLevel > 1)
			{
				continue;
			}
			const int32_t LOD2Segs = (Chain.BranchLevel == 0) ? 7 : 5;
			AppendBranchChainMesh(BarkSec, Skeleton, Chain, Params, LOD2Segs, 2, NoiseSeed + static_cast<uint32_t>(Chain.BranchId) * 37u);
		}

		// 2. Replace Level 2-3 twigs & individual leaves with 3D crossed Twig Cluster Cards
		if (Params.Foliage.bGenerateFoliage && Params.Foliage.FoliageDensity > 0.01f)
		{
			FTreeMeshSection& CardSec = Mesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::TwigCard));
			Rng Random(Seed ^ 0x55AA123499887766ULL);
			const float TreeHeight = std::max(100.0f, Skeleton.Bounds.Max.Z - std::min(0.0f, Skeleton.Bounds.Min.Z));
			const float BaseCardSize = std::max(110.0f, Params.Foliage.LeafLengthCm * 4.8f * Clamp(Params.Foliage.FoliageDensity, 0.6f, 1.6f));
			float TotalCardArea = 0.0f;

			for (const FTreeBranchChain& Chain : Skeleton.Chains)
			{
				// Place crossed twig cluster cards along Level 2 & outer Level 1 limbs to match LOD0 canopy volume
				if (Chain.NodeIds.size() < 2)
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
				const Vec3 CardPos = (Chain.BranchLevel == 2) ? Vec3::Lerp(MidNode.Position, TipNode.Position, 0.55f) : TipNode.Position;

				const float Height01 = Saturate(CardPos.Z / TreeHeight);
				const float TrunkWindW = Saturate(std::pow(Height01, 1.45f) * Params.Wind.TrunkSwayAmplitude);
				const float BranchWindW = Saturate(0.75f * Params.Wind.BranchBendAmplitude);
				const float CardSize = BaseCardSize * Random.NextRange(0.78f, 1.28f);

				TotalCardArea += AppendCrossedTwigClusterCard(
					CardSec,
					CardPos,
					TipNode.Direction,
					CardSize,
					Params,
					Skeleton.CanopyCenter,
					Skeleton.CanopyRadiusCm,
					TreeHeight,
					TrunkWindW,
					BranchWindW,
					Chain.WindPhase01,
					Random.NextFloat());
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
		// Build a compact realistic miniature twig (central stem + 2 side shoots + dense phyllotaxis leaves)
		// used for offscreen baking of LOD2 Twig Cluster Card textures.
		FTreeSkeleton MiniSkel;
		MiniSkel.Seed = Seed;
		Rng Random(Seed ^ 0x336699CCULL);

		const float TwigLen = std::max(55.0f, Params.Foliage.LeafLengthCm * 4.5f);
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
			N.LightExposure = 1.0f;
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
			P = AddMiniNode(P, Vec3(std::sin(T * 2.5f) * 2.5f, 0.0f, -TwigLen * 0.5f + T * TwigLen), Vec3(0.0f, 0.0f, 1.0f), Lerp(1.6f, 0.5f, T), 2, 0);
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

		// Build 3 chains (main twig + 2 side shoots)
		for (int32_t Bid : {0, 2, 3})
		{
			FTreeBranchChain C;
			C.BranchId = Bid;
			C.BranchLevel = (Bid == 0) ? 2 : 3;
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
		TwigParams.Foliage.MinFoliageBranchLevel = 2;
		TwigParams.Foliage.FoliageDensity = std::max(1.1f, Params.Foliage.FoliageDensity);
		TwigParams.Foliage.CanopyNormalTransferWeight = 0.55f;

		FTreeMeshData TwigMesh = BuildLOD0(MiniSkel, TwigParams, Seed ^ 0xBEEF1234ULL);
		return TwigMesh;
	}
} // namespace PFT
