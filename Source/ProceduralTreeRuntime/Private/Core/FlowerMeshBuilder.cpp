#include "Core/FlowerMeshBuilder.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace PFT
{
	namespace
	{
		constexpr int32_t kSlotStemLeaf   = static_cast<int32_t>(ETreeMaterialSlot::Bark);
		constexpr int32_t kSlotPetal      = static_cast<int32_t>(ETreeMaterialSlot::Foliage);
		constexpr int32_t kSlotStamenAura = static_cast<int32_t>(ETreeMaterialSlot::BlossomFruit);

		struct FGridConfig
		{
			int32_t NU = 7;
			int32_t NV = 6; // must be even >= 2 so v=0 midrib lies on an exact vertex column!
			int32_t StemRadialSegs = 6;
			int32_t StemLengthSteps = 7;
			int32_t LeafNU = 5;
			int32_t LeafNV = 4;
			float PetalCountScale = 1.0f;
			float PetalSizeBoost = 1.0f;
			float DiscSeedScale = 1.0f;
			float StamenScale = 1.0f;
			bool bBuildStamens = true;
			bool bBuildSpiritOrbs = true;
			bool bBuildCalyx = true;
		};

		FGridConfig GetLODGridConfig(int32_t LODIndex)
		{
			FGridConfig C;
			if (LODIndex <= 0)
			{
				C.NU = 8;
				C.NV = 6;
				C.StemRadialSegs = 7;
				C.StemLengthSteps = 8;
				C.LeafNU = 6;
				C.LeafNV = 4;
				C.PetalCountScale = 1.0f;
				C.PetalSizeBoost = 1.0f;
				C.DiscSeedScale = 1.0f;
				C.StamenScale = 1.0f;
				C.bBuildStamens = true;
				C.bBuildSpiritOrbs = true;
				C.bBuildCalyx = true;
			}
			else if (LODIndex == 1)
			{
				C.NU = 4;
				C.NV = 4;
				C.StemRadialSegs = 5;
				C.StemLengthSteps = 5;
				C.LeafNU = 3;
				C.LeafNV = 2;
				C.PetalCountScale = 0.72f;
				C.PetalSizeBoost = 1.12f;
				C.DiscSeedScale = 0.35f;
				C.StamenScale = 0.50f;
				C.bBuildStamens = true;
				C.bBuildSpiritOrbs = true;
				C.bBuildCalyx = true;
			}
			else
			{
				C.NU = 2;
				C.NV = 2;
				C.StemRadialSegs = 3;
				C.StemLengthSteps = 3;
				C.LeafNU = 2;
				C.LeafNV = 2;
				C.PetalCountScale = 0.42f;
				C.PetalSizeBoost = 1.28f;
				C.DiscSeedScale = 0.0f; // Smooth domed disc only on LOD2
				C.StamenScale = 0.0f;
				C.bBuildStamens = false;
				C.bBuildSpiritOrbs = false;
				C.bBuildCalyx = false;
			}
			return C;
		}

		/** Evaluate normalized petal width profile w(u) in [0..1] with safe non-zero peak */
		float EvalPetalWidthProfile(float U, float PowerA, float PowerB)
		{
			const float Cu = Clamp(U, 0.0f, 1.0f);
			const float A = std::max(0.12f, PowerA);
			const float B = std::max(0.12f, PowerB);
			const float PeakU = A / (A + B);
			const float PeakVal = std::max(1e-4f, std::pow(PeakU, A) * std::pow(1.0f - PeakU, B));
			const float Raw = std::pow(std::max(1e-4f, Cu), A) * std::pow(std::max(1e-4f, 1.0f - Cu), B);
			return Saturate(Raw / PeakVal);
		}

		/**
		 * Append a smooth curved tubular stem / filament / pedicel along ControlPts.
		 * UV0 = (ringU, lengthV), Color = (StemWindW, 0, AO, SeedHash).
		 */
		void AppendTubeMesh(
			FTreeMeshSection& Sec,
			const std::vector<Vec3>& SpinePts,
			const std::vector<float>& SpineRadii,
			int32_t RadialSegs,
			float PlantHeightCm,
			float WindAmp,
			float WindPhase01,
			float HueHash,
			float SubPartRole)
		{
			const size_t N = SpinePts.size();
			if (N < 2 || RadialSegs < 3)
			{
				return;
			}

			const uint32_t BaseV = static_cast<uint32_t>(Sec.Vertices.size());
			const int32_t RingVerts = RadialSegs + 1;
			const float InvH = 1.0f / std::max(5.0f, PlantHeightCm);

			Vec3 PrevT = (SpinePts[1] - SpinePts[0]).Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Vec3 Right, Forward;
			BuildOrthonormalBasis(PrevT, Right, Forward);

			for (size_t i = 0; i < N; ++i)
			{
				const float V = static_cast<float>(i) / static_cast<float>(N - 1);
				Vec3 Tang;
				if (i == 0) Tang = (SpinePts[1] - SpinePts[0]).Normalized(PrevT);
				else if (i + 1 == N) Tang = (SpinePts[i] - SpinePts[i - 1]).Normalized(PrevT);
				else Tang = (SpinePts[i + 1] - SpinePts[i - 1]).Normalized(PrevT);

				// Parallel-transport frame along curved stem to eliminate twist artifacts
				const Vec3 Axis = Vec3::Cross(PrevT, Tang);
				const float SinA = Axis.Length();
				if (SinA > 1e-4f)
				{
					const float CosA = Clamp(Vec3::Dot(PrevT, Tang), -1.0f, 1.0f);
					const float Ang = std::atan2(SinA, CosA);
					Right = RotateAroundAxis(Right, Axis / SinA, Ang).Normalized(Right);
				}
				Forward = Vec3::Cross(Tang, Right).Normalized(Forward);
				Right = Vec3::Cross(Forward, Tang).Normalized(Right);
				PrevT = Tang;

				const float R = std::max(0.04f, SpineRadii[i]);
				const float Height01 = Saturate(SpinePts[i].Z * InvH);
				const float StemWind = Saturate(std::pow(Height01, 1.45f) * WindAmp);

				for (int32_t s = 0; s <= RadialSegs; ++s)
				{
					const float U = static_cast<float>(s) / static_cast<float>(RadialSegs);
					const float Ang = U * TwoPi;
					const Vec3 OutN = (Right * std::cos(Ang) + Forward * std::sin(Ang)).Normalized();

					FTreeVertex Vert;
					Vert.Position = SpinePts[i] + OutN * R;
					Vert.Normal = OutN;
					Vert.Tangent = Tang;
					Vert.UV0 = Vec2(V, U);
					Vert.UV1 = Vec2(0.0f, HueHash);
					Vert.UV2 = Vec2(0.35f, WindPhase01);
					Vert.UV3 = Vec2(SubPartRole, Lerp(0.55f, 1.0f, Height01));
					Vert.Color = Vec4(StemWind, 0.0f, Lerp(0.65f, 1.0f, V), HueHash);
					Sec.Vertices.push_back(Vert);
				}
			}

			for (size_t i = 0; i + 1 < N; ++i)
			{
				for (int32_t s = 0; s < RadialSegs; ++s)
				{
					const uint32_t R0 = BaseV + static_cast<uint32_t>(i * static_cast<size_t>(RingVerts) + static_cast<size_t>(s));
					const uint32_t R1 = R0 + static_cast<uint32_t>(RingVerts);
					Sec.Indices.push_back(R0);
					Sec.Indices.push_back(R1);
					Sec.Indices.push_back(R0 + 1);
					Sec.Indices.push_back(R0 + 1);
					Sec.Indices.push_back(R1);
					Sec.Indices.push_back(R1 + 1);
				}
			}
		}

		/** Emit a crisp faceted 3D octahedral gem / anther / Vogel seed floret / floating spirit orb */
		void AppendFacetedEllipsoid(
			FTreeMeshSection& Sec,
			const Vec3& Center,
			const Vec3& AxisX,
			const Vec3& AxisY,
			const Vec3& AxisZ,
			float Rx,
			float Ry,
			float Rz,
			float PlantHeightCm,
			float WindAmp,
			float WindPhase01,
			float HueHash,
			float SubPartRole,
			float AO)
		{
			const uint32_t Base = static_cast<uint32_t>(Sec.Vertices.size());
			const Vec3 Offs[6] = {
				 AxisZ * Rz,
				 AxisX * Rx,
				 AxisY * Ry,
				-AxisX * Rx,
				-AxisY * Ry,
				-AxisZ * Rz
			};
			const Vec3 Norms[6] = {
				 AxisZ, AxisX, AxisY, -AxisX, -AxisY, -AxisZ
			};
			const Vec2 UVs[6] = {
				{1.0f, 0.5f}, {0.5f, 0.0f}, {0.5f, 0.25f},
				{0.5f, 0.5f}, {0.5f, 0.75f}, {0.0f, 0.5f}
			};
			const float Height01 = Saturate(Center.Z / std::max(5.0f, PlantHeightCm));
			const float StemWind = Saturate(std::pow(Height01, 1.45f) * WindAmp);

			for (int i = 0; i < 6; ++i)
			{
				FTreeVertex V;
				V.Position = Center + Offs[i];
				V.Normal = Norms[i].Normalized();
				V.Tangent = AxisX;
				V.UV0 = UVs[i];
				V.UV1 = Vec2(0.5f, HueHash);
				V.UV2 = Vec2(0.65f, WindPhase01);
				V.UV3 = Vec2(SubPartRole, AO);
				V.Color = Vec4(StemWind, 0.18f * WindAmp, AO, HueHash);
				Sec.Vertices.push_back(V);
			}

			const uint32_t Tris[24] = {
				0, 1, 2,  0, 2, 3,  0, 3, 4,  0, 4, 1,
				5, 2, 1,  5, 3, 2,  5, 4, 3,  5, 1, 4
			};
			for (int i = 0; i < 24; ++i)
			{
				Sec.Indices.push_back(Base + Tris[i]);
			}
		}

		/**
		 * M1 + M2 + M3 Core: Parametric Profile + Dual-Curvature + Differential Edge Buckling + Involute Curl Petal Grid.
		 * Analytically recomputes smooth vertex normals across the curved 3D petal sheet!
		 */
		struct FPetalEmitSpec
		{
			Vec3 AttachPos{0.0f, 0.0f, 0.0f};
			Vec3 RadialDir{1.0f, 0.0f, 0.0f}; // Outward direction in flower plane
			Vec3 FlowerUp{0.0f, 0.0f, 1.0f};  // Flower axis (up from receptacle)
			float LengthCm = 6.0f;
			float WidthCm = 4.0f;
			float BaseTiltDeg = 55.0f;        // Angle from FlowerUp toward RadialDir at base u=0
			float LongitudinalCurlDeg = 35.0f;// Cumulative pitch change from u=0 to u=1 (+ = flare outward/recurve, - = cup inward)
			float CupCurvature = 0.25f;
			float MidribFold = 0.10f;
			float InvoluteEdgeCurl = 0.0f;
			float ShapePowerA = 0.45f;
			float ShapePowerB = 0.35f;
			float TipNotchDepth = 0.0f;
			float RuffleAmpCm = 0.0f;
			float RuffleFreq = 4.0f;
			float RufflePhase = 0.0f;
			float Layer01 = 0.5f;
			float HueHash = 0.5f;
			float SubPartRole = 0.0f;         // 0.0 = standard petal, 0.5 = orchid labellum lip, 1.0 = inner/sepal
			float CreviceAO = 1.0f;
			float PlantHeightCm = 50.0f;
			float WindAmp = 1.0f;
			float WindPhase01 = 0.0f;
		};

		void AppendParametricPetal(
			FTreeMeshSection& Sec,
			const FPetalEmitSpec& S,
			int32_t NU,
			int32_t NV)
		{
			const int32_t SafeNU = std::max(2, NU);
			const int32_t SafeNV = std::max(2, (NV % 2 == 0) ? NV : (NV + 1));

			const Vec3 Up = S.FlowerUp.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Vec3 Rad = (S.RadialDir - Up * Vec3::Dot(S.RadialDir, Up)).Normalized(Vec3(1.0f, 0.0f, 0.0f));
			const Vec3 Side = Vec3::Cross(Up, Rad).Normalized();

			const int32_t Stride = SafeNV + 1;
			std::vector<Vec3> GridPos(static_cast<size_t>((SafeNU + 1) * Stride));
			std::vector<Vec2> GridUV(static_cast<size_t>((SafeNU + 1) * Stride));

			// Integrate longitudinal spine curve along u in [0..1]
			std::vector<Vec3> SpineP(static_cast<size_t>(SafeNU + 1));
			std::vector<Vec3> SpineT(static_cast<size_t>(SafeNU + 1));
			std::vector<Vec3> SpineN(static_cast<size_t>(SafeNU + 1));

			const float Du = 1.0f / static_cast<float>(SafeNU);
			const float BasePitchRad = DegToRad(S.BaseTiltDeg);
			const float CurlRad = DegToRad(S.LongitudinalCurlDeg);

			Vec3 CurP = S.AttachPos;
			for (int32_t iu = 0; iu <= SafeNU; ++iu)
			{
				const float U = static_cast<float>(iu) * Du;
				// Smooth quadratic pitch progression (gently upright at throat, flaring/curling strongly toward tip!)
				const float Pitch = BasePitchRad + CurlRad * (0.35f * U + 0.65f * U * U);
				const Vec3 Tang = (Up * std::cos(Pitch) + Rad * std::sin(Pitch)).Normalized();
				// Normal pointing inward toward flower axis / upward face of petal
				const Vec3 SurfN = Vec3::Cross(Tang, Side).Normalized();

				SpineP[static_cast<size_t>(iu)] = CurP;
				SpineT[static_cast<size_t>(iu)] = Tang;
				SpineN[static_cast<size_t>(iu)] = SurfN;

				if (iu < SafeNU)
				{
					const float UMid = (static_cast<float>(iu) + 0.5f) * Du;
					const float PitchMid = BasePitchRad + CurlRad * (0.35f * UMid + 0.65f * UMid * UMid);
					const Vec3 MidT = (Up * std::cos(PitchMid) + Rad * std::sin(PitchMid)).Normalized();
					CurP += MidT * (S.LengthCm * Du);
				}
			}

			const float HalfMaxW = std::max(0.15f, S.WidthCm * 0.5f);

			for (int32_t iu = 0; iu <= SafeNU; ++iu)
			{
				const float U = static_cast<float>(iu) * Du;
				const float RawProf = EvalPetalWidthProfile(U, S.ShapePowerA, S.ShapePowerB);
				// Maintain tiny non-degenerate base & tip width (>= 4% of width) so triangles stay clean & valid!
				const float BaseSupport = (U < 0.15f) ? Lerp(0.14f, 0.0f, U / 0.15f) : 0.0f;
				const float TipMin = (iu == SafeNU) ? 0.045f : 0.06f;
				const float HalfW = HalfMaxW * std::max(TipMin, RawProf + BaseSupport * (1.0f - RawProf));

				const Vec3& SP = SpineP[static_cast<size_t>(iu)];
				const Vec3& ST = SpineT[static_cast<size_t>(iu)];
				const Vec3& SN = SpineN[static_cast<size_t>(iu)];

				for (int32_t iv = 0; iv <= SafeNV; ++iv)
				{
					const float V01 = static_cast<float>(iv) / static_cast<float>(SafeNV);
					const float V = V01 * 2.0f - 1.0f; // [-1 .. +1], 0 = midrib
					const float AbsV = std::fabs(V);

					// Heart-shaped apical notch (pulls center tip slightly back along -ST)
					const float NotchBack = (S.TipNotchDepth > 1e-4f && U > 0.62f)
						? (-S.TipNotchDepth * S.LengthCm * SmoothStep(0.62f, 1.0f, U) * (1.0f - AbsV * AbsV))
						: 0.0f;

					// Transverse bowl cupping + midrib V-fold
					const float CupArch = S.CupCurvature * HalfW * (1.0f - V * V) * SmoothStep(0.0f, 0.25f, U);
					const float MidFold = S.MidribFold * HalfW * (AbsV - 0.5f) * SmoothStep(0.0f, 0.30f, U);

					// M3: Involute rose-lip backward curl along outer tip corners (u > 0.52)
					const float InvoluteMask = SmoothStep(0.48f, 1.0f, U) * (0.35f + 0.65f * AbsV * AbsV);
					const float InvoluteBack = -S.InvoluteEdgeCurl * HalfMaxW * 0.48f * InvoluteMask;
					const float InvoluteLip = S.InvoluteEdgeCurl * S.LengthCm * 0.08f * SmoothStep(0.70f, 1.0f, U) * (AbsV * AbsV);

					// M2: Differential edge buckling / multi-frequency silk ruffles!
					float RuffleN = 0.0f;
					float RuffleT = 0.0f;
					if (S.RuffleAmpCm > 1e-4f)
					{
						const float EdgeWeight = std::pow(U, 1.25f) * (0.20f + 0.80f * AbsV * AbsV);
						const float W1 = std::sin(S.RuffleFreq * Pi * V01 + S.RufflePhase + U * 2.1f);
						const float W2 = 0.42f * std::sin(S.RuffleFreq * 2.13f * Pi * V01 - S.RufflePhase * 1.4f + U * 4.5f);
						RuffleN = S.RuffleAmpCm * EdgeWeight * (W1 + W2);
						RuffleT = S.RuffleAmpCm * 0.22f * EdgeWeight * std::cos(S.RuffleFreq * Pi * V01 + S.RufflePhase);
					}

					// Pull lateral width slightly inward when deeply cupped so arc length stays physical
					const float WidthShrink = 1.0f - 0.14f * std::fabs(S.CupCurvature) * (AbsV * AbsV);
					const Vec3 Pos = SP
						+ Side * (V * HalfW * WidthShrink)
						+ ST * (NotchBack + RuffleT + InvoluteLip)
						+ SN * (CupArch + MidFold + InvoluteBack + RuffleN);

					const size_t Idx = static_cast<size_t>(iu * Stride + iv);
					GridPos[Idx] = Pos;
					GridUV[Idx] = Vec2(U, V01);
				}
			}

			// Analytically compute smooth vertex normals from finite differences on the curved 3D grid!
			const uint32_t BaseV = static_cast<uint32_t>(Sec.Vertices.size());
			const float InvH = 1.0f / std::max(5.0f, S.PlantHeightCm);

			for (int32_t iu = 0; iu <= SafeNU; ++iu)
			{
				const int32_t iu0 = std::max(0, iu - 1);
				const int32_t iu1 = std::min(SafeNU, iu + 1);
				const float U = static_cast<float>(iu) * Du;

				for (int32_t iv = 0; iv <= SafeNV; ++iv)
				{
					const int32_t iv0 = std::max(0, iv - 1);
					const int32_t iv1 = std::min(SafeNV, iv + 1);
					const size_t Idx = static_cast<size_t>(iu * Stride + iv);

					const Vec3 dPdu = GridPos[static_cast<size_t>(iu1 * Stride + iv)] - GridPos[static_cast<size_t>(iu0 * Stride + iv)];
					const Vec3 dPdv = GridPos[static_cast<size_t>(iu * Stride + iv1)] - GridPos[static_cast<size_t>(iu * Stride + iv0)];
					Vec3 N = Vec3::Cross(dPdu, dPdv).Normalized(SpineN[static_cast<size_t>(iu)]);
					// Ensure normal points consistently toward upper/inner surface
					if (Vec3::Dot(N, SpineN[static_cast<size_t>(iu)]) < 0.0f)
					{
						N = -N;
					}
					const Vec3 T = dPdu.Normalized(SpineT[static_cast<size_t>(iu)]);

					const Vec3& Pos = GridPos[Idx];
					const float Height01 = Saturate(Pos.Z * InvH);
					const float StemWind = Saturate(std::pow(Height01, 1.45f) * S.WindAmp);
					const float FlutterW = Saturate(U * U * (0.45f + 0.55f * std::fabs(GridUV[Idx].Y * 2.0f - 1.0f)) * S.WindAmp);
					const float PetalAO = Saturate(S.CreviceAO * Lerp(0.56f, 1.04f, SmoothStep(0.0f, 0.55f, U)));

					FTreeVertex Vert;
					Vert.Position = Pos;
					Vert.Normal = N;
					Vert.Tangent = T;
					Vert.UV0 = GridUV[Idx];
					Vert.UV1 = Vec2(S.Layer01, S.HueHash);
					Vert.UV2 = Vec2(0.85f, S.WindPhase01);
					Vert.UV3 = Vec2(S.SubPartRole, PetalAO);
					Vert.Color = Vec4(StemWind, FlutterW, PetalAO, S.HueHash);
					Sec.Vertices.push_back(Vert);
				}
			}

			for (int32_t iu = 0; iu < SafeNU; ++iu)
			{
				for (int32_t iv = 0; iv < SafeNV; ++iv)
				{
					const uint32_t A = BaseV + static_cast<uint32_t>(iu * Stride + iv);
					const uint32_t B = A + 1;
					const uint32_t C = A + static_cast<uint32_t>(Stride);
					const uint32_t D = C + 1;
					Sec.Indices.push_back(A);
					Sec.Indices.push_back(C);
					Sec.Indices.push_back(B);
					Sec.Indices.push_back(B);
					Sec.Indices.push_back(C);
					Sec.Indices.push_back(D);
				}
			}
		}

		/**
		 * M4: Seamless Surface of Revolution / Flared Trumpet & Hanging Bell Corolla (Morning Glory, Lily of the Valley).
		 */
		void AppendTrumpetBellCorolla(
			FTreeMeshSection& Sec,
			const Vec3& BaseCenter,
			const Vec3& AxisDir,
			const FFlowerCoreParams& Params,
			const FGridConfig& Cfg,
			float SizeScale,
			float HueHash,
			float WindPhase01)
		{
			const Vec3 Up = AxisDir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Vec3 RefX, RefY;
			BuildOrthonormalBasis(Up, RefX, RefY);

			const int32_t NU = std::max(3, Cfg.NU);
			const int32_t NTheta = std::max(10, Params.TrumpetLobeCount * ((Cfg.NV >= 6) ? 6 : (Cfg.NV >= 4 ? 4 : 2)));
			const int32_t Stride = NTheta + 1;

			const float Open = Clamp(Params.BloomOpenness, 0.15f, 1.0f);
			const float Len = Params.PetalLengthCm * SizeScale * Cfg.PetalSizeBoost;
			const float TubeR = std::max(0.18f, Params.TrumpetTubeRadiusCm * SizeScale);
			const float MouthR = std::max(TubeR * 1.4f, Params.PetalWidthCm * 0.52f * SizeScale * Cfg.PetalSizeBoost * Lerp(0.32f, 1.0f, Open));
			const bool bIsBell = (Params.TrumpetFlarePower < 1.0f);

			std::vector<Vec3> GridPos(static_cast<size_t>((NU + 1) * Stride));
			std::vector<Vec2> GridUV(static_cast<size_t>((NU + 1) * Stride));

			for (int32_t iu = 0; iu <= NU; ++iu)
			{
				const float U = static_cast<float>(iu) / static_cast<float>(NU);
				float BaseR = 0.0f;
				float ZOff = 0.0f;
				if (bIsBell)
				{
					// Rounded hanging bell (Lily of the Valley): balloons gently then flares slightly at scalloped teeth!
					const float BellProfile = std::sin(U * 0.78f * Pi);
					const float TipFlare = SmoothStep(0.74f, 1.0f, U) * 0.28f;
					BaseR = Lerp(TubeR * 0.35f, MouthR, Saturate(BellProfile * 0.85f + TipFlare));
					ZOff = Len * std::pow(U, 0.92f);
				}
				else
				{
					// Flared trumpet (Morning Glory): slender throat flaring gracefully outward with rolled lip!
					const float FlareT = std::pow(U, Params.TrumpetFlarePower);
					BaseR = Lerp(TubeR * 0.45f, MouthR, FlareT);
					// Forward advance slows at outer rolled lip (u > 0.72) as trumpet flares radially
					const float CurlBack = SmoothStep(0.72f, 1.0f, U) * DegToRad(Params.LongitudinalCurlDeg) * 0.16f;
					ZOff = Len * (U - CurlBack * U * 0.55f);
				}

				for (int32_t it = 0; it <= NTheta; ++it)
				{
					const float T01 = static_cast<float>(it) / static_cast<float>(NTheta);
					const float Theta = T01 * TwoPi;
					const float LobeCos = std::cos(static_cast<float>(Params.TrumpetLobeCount) * Theta);
					const float RibWave = Params.TrumpetLobeAmplitude * SmoothStep(0.25f, 1.0f, U) * LobeCos;
					const float R = std::max(0.08f, BaseR * (1.0f + RibWave));
					const float ScallopZ = bIsBell
						? (Len * 0.14f * SmoothStep(0.72f, 1.0f, U) * LobeCos)
						: (Len * 0.035f * SmoothStep(0.45f, 1.0f, U) * LobeCos);

					const Vec3 RadVec = RefX * std::cos(Theta) + RefY * std::sin(Theta);
					const size_t Idx = static_cast<size_t>(iu * Stride + it);
					GridPos[Idx] = BaseCenter + Up * (ZOff + ScallopZ) + RadVec * R;
					// Map UV0.x = u (throat->rim), UV0.y = symmetric lobe-rib coordinate [0..1] for crisp star pleats!
					const float LobeV = 0.5f + 0.5f * LobeCos;
					GridUV[Idx] = Vec2(U, LobeV);
				}
			}

			const uint32_t BaseV = static_cast<uint32_t>(Sec.Vertices.size());
			const float InvH = 1.0f / std::max(5.0f, Params.PlantHeightCm);
			for (int32_t iu = 0; iu <= NU; ++iu)
			{
				const int32_t iu0 = std::max(0, iu - 1);
				const int32_t iu1 = std::min(NU, iu + 1);
				const float U = static_cast<float>(iu) / static_cast<float>(NU);

				for (int32_t it = 0; it <= NTheta; ++it)
				{
					const int32_t it0 = (it == 0) ? (NTheta - 1) : (it - 1);
					const int32_t it1 = (it == NTheta) ? 1 : (it + 1);
					const size_t Idx = static_cast<size_t>(iu * Stride + it);

					const Vec3 dPdu = GridPos[static_cast<size_t>(iu1 * Stride + it)] - GridPos[static_cast<size_t>(iu0 * Stride + it)];
					const Vec3 dPdt = GridPos[static_cast<size_t>(iu * Stride + it1)] - GridPos[static_cast<size_t>(iu * Stride + it0)];
					const Vec3 N = Vec3::Cross(dPdt, dPdu).Normalized(Up);
					const Vec3 T = dPdu.Normalized(Up);

					const Vec3& Pos = GridPos[Idx];
					const float Height01 = Saturate(Pos.Z * InvH);
					const float StemWind = Saturate(std::pow(Height01, 1.45f) * Params.WindSwayAmplitude);
					const float FlutterW = Saturate(U * U * 0.75f * Params.WindSwayAmplitude);
					const float AO = Lerp(0.45f, 1.0f, SmoothStep(0.0f, 0.55f, U));

					FTreeVertex V;
					V.Position = Pos;
					V.Normal = N;
					V.Tangent = T;
					V.UV0 = GridUV[Idx];
					V.UV1 = Vec2(U, HueHash);
					V.UV2 = Vec2(0.85f, WindPhase01);
					V.UV3 = Vec2(0.0f, AO);
					V.Color = Vec4(StemWind, FlutterW, AO, HueHash);
					Sec.Vertices.push_back(V);
				}
			}

			for (int32_t iu = 0; iu < NU; ++iu)
			{
				for (int32_t it = 0; it < NTheta; ++it)
				{
					const uint32_t A = BaseV + static_cast<uint32_t>(iu * Stride + it);
					const uint32_t B = A + 1;
					const uint32_t C = A + static_cast<uint32_t>(Stride);
					const uint32_t D = C + 1;
					Sec.Indices.push_back(A);
					Sec.Indices.push_back(B);
					Sec.Indices.push_back(C);
					Sec.Indices.push_back(B);
					Sec.Indices.push_back(D);
					Sec.Indices.push_back(C);
				}
			}
		}

		/**
		 * M5: Strictly Bilateral Zygomorphic Orchid (Phalaenopsis / Starlight Spirit Orchid) & Bilabiate Lavender Floret!
		 */
		void AppendZygomorphicOrchidHead(
			FTreeMeshSection& PetalSec,
			FTreeMeshSection& StamenSec,
			const Vec3& Center,
			const Vec3& FaceDir, // Direction the orchid faces outward from the arching stalk
			const Vec3& WorldUpRef,
			const FFlowerCoreParams& Params,
			const FGridConfig& Cfg,
			float SizeScale,
			float HueHash,
			float WindPhase01,
			Rng& Random)
		{
			const Vec3 Fwd = FaceDir.Normalized(Vec3(1.0f, 0.0f, 0.0f));
			Vec3 Top = (WorldUpRef - Fwd * Vec3::Dot(WorldUpRef, Fwd)).Normalized(Vec3(0.0f, 0.0f, 1.0f));
			const Vec3 Right = Vec3::Cross(Top, Fwd).Normalized();
			Top = Vec3::Cross(Fwd, Right).Normalized();

			const float Open = Clamp(Params.BloomOpenness, 0.25f, 1.0f);
			const float L = Params.PetalLengthCm * SizeScale * Cfg.PetalSizeBoost;
			const float W = Params.PetalWidthCm * SizeScale * Cfg.PetalSizeBoost;

			// Compact bilabiate floret for Lavender spikes (2-lobed hood + 3-lobed lower lip)
			if (Params.Inflorescence == EInflorescenceType::SpikeWhorled)
			{
				const int32_t NU = std::max(2, Cfg.NU / 2);
				const int32_t NV = 2;
				auto EmitHood = [&](const Vec3& Dir, float LenMul, float WidMul, float TiltDeg, float Role)
				{
					FPetalEmitSpec P;
					P.AttachPos = Center;
					P.FlowerUp = Fwd;
					P.RadialDir = Dir;
					P.LengthCm = L * LenMul;
					P.WidthCm = W * WidMul;
					P.BaseTiltDeg = TiltDeg * Lerp(0.55f, 1.0f, Open);
					P.LongitudinalCurlDeg = 28.0f;
					P.CupCurvature = 0.28f;
					P.ShapePowerA = 0.40f;
					P.ShapePowerB = 0.45f;
					P.HueHash = HueHash;
					P.SubPartRole = Role;
					P.PlantHeightCm = Params.PlantHeightCm;
					P.WindAmp = Params.WindSwayAmplitude;
					P.WindPhase01 = WindPhase01;
					AppendParametricPetal(PetalSec, P, NU, NV);
				};
				EmitHood(Top, 1.05f, 0.92f, 38.0f, 0.0f);
				EmitHood(-Top, 0.95f, 1.10f, 56.0f, 0.5f);
				if (Cfg.NU >= 4)
				{
					EmitHood((Right - Top * 0.4f).Normalized(), 0.72f, 0.65f, 48.0f, 0.0f);
					EmitHood((-Right - Top * 0.4f).Normalized(), 0.72f, 0.65f, 48.0f, 0.0f);
				}
				return;
			}

			// Full Phalaenopsis / Spirit Orchid: 3 Sepals (back plane) + 2 Broad Wings + Sculpted Trilobed Labellum Lip + Column!
			const Vec3 BackOrigin = Center - Fwd * (L * 0.06f);
			const int32_t SepNU = std::max(2, Cfg.NU - 1);
			const int32_t SepNV = std::max(2, Cfg.NV - 2);

			auto EmitPart = [&](const Vec3& Origin, const Vec3& Dir, float LenMul, float WidMul,
				float TiltDeg, float CurlDeg, float Cup, float Ruffle, float PowA, float PowB, float Notch,
				float Role, float Layer01, int32_t NU, int32_t NV)
			{
				FPetalEmitSpec P;
				P.AttachPos = Origin;
				P.FlowerUp = Fwd;
				P.RadialDir = Dir;
				P.LengthCm = L * LenMul;
				P.WidthCm = W * WidMul;
				P.BaseTiltDeg = TiltDeg * Lerp(0.42f, 1.0f, Open);
				P.LongitudinalCurlDeg = CurlDeg;
				P.CupCurvature = Cup;
				P.MidribFold = 0.12f;
				P.ShapePowerA = PowA;
				P.ShapePowerB = PowB;
				P.TipNotchDepth = Notch;
				P.RuffleAmpCm = Ruffle * SizeScale;
				P.RuffleFreq = Params.RuffleFrequency;
				P.RufflePhase = Random.NextRange(0.0f, TwoPi);
				P.Layer01 = Layer01;
				P.HueHash = HueHash;
				P.SubPartRole = Role;
				P.CreviceAO = Lerp(0.86f, 1.0f, Layer01);
				P.PlantHeightCm = Params.PlantHeightCm;
				P.WindAmp = Params.WindSwayAmplitude;
				P.WindPhase01 = WindPhase01;
				AppendParametricPetal(PetalSec, P, NU, NV);
			};

			// 1. Dorsal Sepal (straight up) & 2 Lateral Sepals (lower left/right +-128 deg)
			EmitPart(BackOrigin, Top, 0.96f, 0.56f, 78.0f, 18.0f, 0.16f, Params.RuffleAmplitudeCm * 0.5f, 0.44f, 0.58f, 0.0f, 0.0f, 0.85f, SepNU, SepNV);
			const Vec3 LatSepR = (Right * 0.78f - Top * 0.62f).Normalized();
			const Vec3 LatSepL = (-Right * 0.78f - Top * 0.62f).Normalized();
			EmitPart(BackOrigin, LatSepR, 0.92f, 0.52f, 80.0f, 22.0f, 0.14f, Params.RuffleAmplitudeCm * 0.5f, 0.44f, 0.58f, 0.0f, 0.0f, 0.85f, SepNU, SepNV);
			EmitPart(BackOrigin, LatSepL, 0.92f, 0.52f, 80.0f, 22.0f, 0.14f, Params.RuffleAmplitudeCm * 0.5f, 0.44f, 0.58f, 0.0f, 0.0f, 0.85f, SepNU, SepNV);

			// 2. Two Broad Sweeping Orchid Wings (lateral petals at +-80 deg, signature moth silhouette!)
			const Vec3 WingR = (Right * 0.985f + Top * 0.17f).Normalized();
			const Vec3 WingL = (-Right * 0.985f + Top * 0.17f).Normalized();
			EmitPart(Center, WingR, 1.08f, 0.96f, 76.0f, 24.0f, 0.20f, Params.RuffleAmplitudeCm, 0.36f, 0.28f, 0.04f, 0.0f, 0.55f, Cfg.NU, Cfg.NV);
			EmitPart(Center, WingL, 1.08f, 0.96f, 76.0f, 24.0f, 0.20f, Params.RuffleAmplitudeCm, 0.36f, 0.28f, 0.04f, 0.0f, 0.55f, Cfg.NU, Cfg.NV);

			// 3. Sculpted Trilobed Labellum (Orchid Lip — contrasting vivid color via SubPartRole = 0.5!)
			const float LipS = Params.LabellumScale;
			const Vec3 LipOrigin = Center + Fwd * (L * 0.08f);
			// Central forward-projecting ruffled tongue
			EmitPart(LipOrigin, -Top, 0.62f * LipS, 0.42f * LipS, 46.0f, 64.0f, 0.42f, Params.RuffleAmplitudeCm * 1.15f, 0.35f, 0.48f, 0.14f, 0.5f, 0.20f, SepNU, SepNV);
			// Two upturned cheek lobes framing the glowing throat
			if (Cfg.NU >= 4)
			{
				const Vec3 CheekR = (Right * 0.82f - Top * 0.57f).Normalized();
				const Vec3 CheekL = (-Right * 0.82f - Top * 0.57f).Normalized();
				EmitPart(LipOrigin, CheekR, 0.40f * LipS, 0.34f * LipS, 32.0f, -18.0f, 0.48f, 0.08f, 0.40f, 0.32f, 0.0f, 0.5f, 0.15f, 3, 2);
				EmitPart(LipOrigin, CheekL, 0.40f * LipS, 0.34f * LipS, 32.0f, -18.0f, 0.48f, 0.08f, 0.40f, 0.32f, 0.0f, 0.5f, 0.15f, 3, 2);
			}

			// 4. Central Orchid Column & Throat Crest (on StamenAura slot!)
			AppendFacetedEllipsoid(
				StamenSec,
				Center + Fwd * (L * 0.20f) + Top * (L * 0.05f),
				Right, Top, Fwd,
				L * 0.11f, L * 0.10f, L * 0.19f,
				Params.PlantHeightCm, Params.WindSwayAmplitude, WindPhase01, HueHash, 0.35f, 0.92f);
		}

		/**
		 * M6: Vogel Fibonacci Seed Disc / Lotus Conical Seedpod Receptacle + Curved Tubular Stamens + Anthers + Calyx!
		 */
		void AppendFlowerCenterAndCalyx(
			FTreeMeshSection& StemSec,
			FTreeMeshSection& StamenSec,
			const Vec3& Center,
			const Vec3& Up,
			const FFlowerCoreParams& Params,
			const FGridConfig& Cfg,
			float SizeScale,
			float HueHash,
			float WindPhase01,
			Rng& Random)
		{
			Vec3 RefX, RefY;
			BuildOrthonormalBasis(Up, RefX, RefY);

			// 1. Calyx Sepals underneath corolla base
			if (Params.bGenerateCalyx && Cfg.bBuildCalyx && Params.CalyxSepalCount > 0)
			{
				const int32_t Sepals = std::max(3, Params.CalyxSepalCount);
				const float SepLen = std::max(1.4f, Params.PetalLengthCm * 0.38f) * SizeScale;
				const float SepWid = std::max(0.55f, Params.DiscRadiusCm * 0.72f) * SizeScale;
				for (int32_t s = 0; s < Sepals; ++s)
				{
					const float Ang = (static_cast<float>(s) + 0.35f) * (TwoPi / static_cast<float>(Sepals));
					const Vec3 Dir = RefX * std::cos(Ang) + RefY * std::sin(Ang);
					FPetalEmitSpec Sep;
					Sep.AttachPos = Center - Up * (0.28f * SizeScale) + Dir * (Params.DiscRadiusCm * 0.35f * SizeScale);
					Sep.FlowerUp = Up;
					Sep.RadialDir = Dir;
					Sep.LengthCm = SepLen;
					Sep.WidthCm = SepWid;
					Sep.BaseTiltDeg = 82.0f;
					Sep.LongitudinalCurlDeg = 32.0f;
					Sep.CupCurvature = 0.14f;
					Sep.ShapePowerA = 0.25f;
					Sep.ShapePowerB = 0.85f; // Pointed green calyx sepals!
					Sep.HueHash = HueHash;
					Sep.SubPartRole = 0.85f;
					Sep.CreviceAO = 0.72f;
					Sep.PlantHeightCm = Params.PlantHeightCm;
					Sep.WindAmp = Params.WindSwayAmplitude;
					Sep.WindPhase01 = WindPhase01;
					AppendParametricPetal(StemSec, Sep, std::max(2, Cfg.LeafNU / 2), 2);
				}
			}

			// 2. Domed Receptacle Cushion or Sculpted Lotus Conical Seedpod + Vogel Fibonacci Floret/Seed Array
			const float DiscR = Params.DiscRadiusCm * SizeScale;
			const float DomeH = Params.DiscDomeHeightCm * SizeScale;
			const bool bIsLotusPod = (Params.Species == EFlowerSpeciesPreset::Lotus
				|| Params.Species == EFlowerSpeciesPreset::NinePetalSpiritLotus);

			if (DiscR > 0.25f && (Params.DiscSeedCount > 0 || Params.StamenCount > 0 || bIsLotusPod))
			{
				const int32_t Segs = (Cfg.NU >= 6) ? 16 : (Cfg.NU >= 4 ? 10 : 6);
				const int32_t Rings = (Cfg.NU >= 6) ? 4 : 2;
				const uint32_t BaseV = static_cast<uint32_t>(StamenSec.Vertices.size());
				const float InvH = 1.0f / std::max(5.0f, Params.PlantHeightCm);

				// Center apex vertex
				{
					const Vec3 TopPos = Center + Up * DomeH;
					FTreeVertex V;
					V.Position = TopPos;
					V.Normal = Up;
					V.Tangent = RefX;
					V.UV0 = Vec2(0.0f, 0.5f);
					V.UV1 = Vec2(0.0f, HueHash);
					V.UV2 = Vec2(0.5f, WindPhase01);
					V.UV3 = Vec2(0.25f, 1.0f);
					V.Color = Vec4(Saturate(std::pow(Saturate(TopPos.Z * InvH), 1.45f) * Params.WindSwayAmplitude), 0.0f, 1.0f, HueHash);
					StamenSec.Vertices.push_back(V);
				}

				for (int32_t r = 1; r <= Rings; ++r)
				{
					const float T = static_cast<float>(r) / static_cast<float>(Rings);
					// Lotus seedpod: inverted flat-topped chalice cone; Sunflower/Daisy: rounded hemispherical cushion!
					const float RingR = bIsLotusPod
						? (DiscR * Lerp(0.95f, 0.42f, std::pow(T, 1.6f)))
						: (DiscR * std::sin(T * HalfPi));
					const float RingZ = bIsLotusPod
						? (DomeH * (1.0f - SmoothStep(0.35f, 1.0f, T)))
						: (DomeH * std::cos(T * HalfPi));

					for (int32_t s = 0; s <= Segs; ++s)
					{
						const float Ang = (static_cast<float>(s) / static_cast<float>(Segs)) * TwoPi;
						const Vec3 Rad = RefX * std::cos(Ang) + RefY * std::sin(Ang);
						const Vec3 Pos = Center + Up * RingZ + Rad * RingR;
						const Vec3 N = bIsLotusPod
							? ((T < 0.45f) ? Up : (Rad * 0.85f - Up * 0.35f).Normalized())
							: (Rad * std::sin(T * HalfPi) + Up * std::cos(T * HalfPi)).Normalized();

						FTreeVertex V;
						V.Position = Pos;
						V.Normal = N;
						V.Tangent = Vec3::Cross(Up, Rad).Normalized(RefX);
						V.UV0 = Vec2(T, static_cast<float>(s) / static_cast<float>(Segs));
						V.UV1 = Vec2(T, HueHash);
						V.UV2 = Vec2(0.5f, WindPhase01);
						V.UV3 = Vec2(0.25f, Lerp(1.0f, 0.62f, T));
						V.Color = Vec4(Saturate(std::pow(Saturate(Pos.Z * InvH), 1.45f) * Params.WindSwayAmplitude), 0.0f, Lerp(1.0f, 0.62f, T), HueHash);
						StamenSec.Vertices.push_back(V);
					}
				}

				const int32_t RingStride = Segs + 1;
				// Top fan
				for (int32_t s = 0; s < Segs; ++s)
				{
					StamenSec.Indices.push_back(BaseV);
					StamenSec.Indices.push_back(BaseV + 1 + static_cast<uint32_t>(s));
					StamenSec.Indices.push_back(BaseV + 1 + static_cast<uint32_t>(s + 1));
				}
				// Rings
				for (int32_t r = 1; r < Rings; ++r)
				{
					const uint32_t R0 = BaseV + 1 + static_cast<uint32_t>((r - 1) * RingStride);
					const uint32_t R1 = R0 + static_cast<uint32_t>(RingStride);
					for (int32_t s = 0; s < Segs; ++s)
					{
						StamenSec.Indices.push_back(R0 + static_cast<uint32_t>(s));
						StamenSec.Indices.push_back(R1 + static_cast<uint32_t>(s));
						StamenSec.Indices.push_back(R0 + static_cast<uint32_t>(s + 1));
						StamenSec.Indices.push_back(R0 + static_cast<uint32_t>(s + 1));
						StamenSec.Indices.push_back(R1 + static_cast<uint32_t>(s));
						StamenSec.Indices.push_back(R1 + static_cast<uint32_t>(s + 1));
					}
				}

				// Vogel Fibonacci Spiral Seed / Floret Array!
				const int32_t SeedCount = static_cast<int32_t>(std::round(static_cast<float>(Params.DiscSeedCount) * Cfg.DiscSeedScale));
				if (SeedCount > 0)
				{
					const float MaxSeedR = DiscR * (bIsLotusPod ? 0.80f : 0.94f);
					const float PipR = std::max(0.14f, MaxSeedR / std::sqrt(static_cast<float>(SeedCount)) * (bIsLotusPod ? 0.50f : 0.62f));
					for (int32_t k = 0; k < SeedCount; ++k)
					{
						const float Frac = (static_cast<float>(k) + 0.5f) / static_cast<float>(SeedCount);
						const float RDist = MaxSeedR * std::sqrt(Frac);
						const float Theta = static_cast<float>(k) * GoldenAngleRad;
						const Vec3 Rad = RefX * std::cos(Theta) + RefY * std::sin(Theta);
						const float Z = bIsLotusPod
							? (DomeH + PipR * 0.35f)
							: (DomeH * std::sqrt(std::max(0.0f, 1.0f - Frac * 0.88f)));
						const Vec3 SeedPos = Center + Up * Z + Rad * RDist;
						const Vec3 SeedUp = bIsLotusPod ? Up : (Up * std::sqrt(std::max(0.05f, 1.0f - Frac * 0.82f)) + Rad * (std::sqrt(Frac) * 0.72f)).Normalized();
						Vec3 SX, SY;
						BuildOrthonormalBasis(SeedUp, SX, SY);
						AppendFacetedEllipsoid(
							StamenSec, SeedPos, SX, SY, SeedUp,
							PipR, PipR, PipR * (bIsLotusPod ? 0.65f : 1.15f),
							Params.PlantHeightCm, Params.WindSwayAmplitude, WindPhase01,
							Saturate(HueHash * 0.6f + Frac * 0.4f),
							0.15f, Lerp(0.68f, 1.0f, 1.0f - Frac * 0.45f));
					}
				}
			}

			// 3. Curved Tubular Filaments + Bilobed Anthers (Lily, Spider Lily, Lotus, Peony, Poppy, Tulip, Spirit Flowers)
			const int32_t Stamens = Cfg.bBuildStamens
				? static_cast<int32_t>(std::round(static_cast<float>(Params.StamenCount) * Cfg.StamenScale))
				: 0;
			if (Stamens > 0 && Params.StamenLengthCm > 0.3f)
			{
				const float SLen = Params.StamenLengthCm * SizeScale;
				const float SpreadRad = DegToRad(Params.StamenSpreadDeg);
				const float RingR = std::max(0.18f, DiscR * (bIsLotusPod ? 0.88f : 0.48f));
				const bool bLongUpswept = (Params.Species == EFlowerSpeciesPreset::SpiderLily
					|| Params.Species == EFlowerSpeciesPreset::NetherworldSpiritLily
					|| Params.Species == EFlowerSpeciesPreset::Lily);

				for (int32_t k = 0; k < Stamens; ++k)
				{
					const float Ang = static_cast<float>(k) * (TwoPi / static_cast<float>(Stamens)) + Random.NextRange(-0.12f, 0.12f);
					const Vec3 Rad = RefX * std::cos(Ang) + RefY * std::sin(Ang);
					const float LenVar = SLen * Random.NextRange(0.84f, 1.16f);
					const float Tilt = SpreadRad * Random.NextRange(0.75f, 1.25f);

					std::vector<Vec3> Pts(5);
					std::vector<float> Rads(5);
					const Vec3 BaseP = Center + Rad * RingR + Up * (bIsLotusPod ? (DomeH * 0.28f) : (DomeH * 0.35f));
					for (int32_t j = 0; j < 5; ++j)
					{
						const float T = static_cast<float>(j) / 4.0f;
						// Graceful outward sweep + upward curve at filament tip (classic Lily / Spider Lily!)
						const float OutCurve = bLongUpswept ? (std::sin(T * HalfPi) * 0.92f) : (T * 0.85f);
						const float UpCurve = bLongUpswept ? (T * 0.65f + std::pow(T, 2.6f) * 0.52f) : (std::pow(T, 0.88f));
						Pts[static_cast<size_t>(j)] = BaseP
							+ Rad * (LenVar * std::sin(Tilt) * OutCurve + (bLongUpswept ? LenVar * 0.35f * T : 0.0f))
							+ Up * (LenVar * std::cos(Tilt) * UpCurve);
						Rads[static_cast<size_t>(j)] = std::max(0.055f, Lerp(0.11f, 0.055f, T) * SizeScale);
					}
					AppendTubeMesh(StamenSec, Pts, Rads, (Cfg.NU >= 6) ? 4 : 3, Params.PlantHeightCm, Params.WindSwayAmplitude, WindPhase01, HueHash, 0.50f);

					// Bilobed Anther perched cleanly on filament tip!
					const Vec3 TipPos = Pts.back();
					const Vec3 TipDir = (Pts[4] - Pts[3]).Normalized(Up);
					Vec3 AX, AY;
					BuildOrthonormalBasis(TipDir, AX, AY);
					const float AntherR = std::max(0.18f, std::min(0.68f, LenVar * 0.095f));
					AppendFacetedEllipsoid(
						StamenSec, TipPos + TipDir * (AntherR * 0.4f), AX, AY, TipDir,
						AntherR * 1.45f, AntherR * 0.68f, AntherR * 0.58f,
						Params.PlantHeightCm, Params.WindSwayAmplitude, WindPhase01, HueHash, 0.72f, 1.0f);
				}
			}
		}

		/**
		 * Append a complete single blossom head using the preset's selected PetalMethod (M1..M5) + M6 Center/Calyx!
		 */
		void AppendSingleFlowerHead(
			FTreeMeshSection& StemSec,
			FTreeMeshSection& PetalSec,
			FTreeMeshSection& StamenSec,
			const Vec3& HeadCenter,
			const Vec3& HeadUp,
			const Vec3& WorldUpRef,
			const FFlowerCoreParams& Params,
			const FGridConfig& Cfg,
			float SizeScale,
			float HueHash,
			float WindPhase01,
			Rng& Random)
		{
			const Vec3 Up = HeadUp.Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Vec3 RefX, RefY;
			BuildOrthonormalBasis(Up, RefX, RefY);

			if (Params.PetalMethod == EPetalGeometryMethod::TrumpetBellLoft)
			{
				AppendTrumpetBellCorolla(PetalSec, HeadCenter, Up, Params, Cfg, SizeScale, HueHash, WindPhase01);
				AppendFlowerCenterAndCalyx(StemSec, StamenSec, HeadCenter, Up, Params, Cfg, SizeScale, HueHash, WindPhase01, Random);
				return;
			}

			if (Params.PetalMethod == EPetalGeometryMethod::ZygomorphicOrchid)
			{
				AppendZygomorphicOrchidHead(PetalSec, StamenSec, HeadCenter, Up, WorldUpRef, Params, Cfg, SizeScale, HueHash, WindPhase01, Random);
				return;
			}

			// M1 (ParametricCupped), M2 (RuffledBuckled), M3 (SpiralInvolute): Layered collision-free petal builder!
			const float Open = Clamp(Params.BloomOpenness, 0.08f, 1.0f);
			const int32_t Layers = std::max(1, (Cfg.PetalCountScale < 0.5f && Params.PetalLayers > 2)
				? std::max(1, Params.PetalLayers / 2)
				: Params.PetalLayers);
			const int32_t PerLayer = std::max(3, static_cast<int32_t>(std::round(static_cast<float>(Params.PetalsPerLayer) * Cfg.PetalCountScale)));
			const bool bIsSpiral = (Params.PetalMethod == EPetalGeometryMethod::SpiralInvolute);

			float GlobalIdx = 0.0f;
			const float TotalPetals = static_cast<float>(std::max(1, Layers * PerLayer));
			const float BaseAzimuth = Random.NextRange(0.0f, TwoPi);

			for (int32_t l = 0; l < Layers; ++l)
			{
				// Layer01: 0 = innermost heart layer, 1 = outermost flaring layer
				const float Layer01 = (Layers == 1) ? 1.0f : (static_cast<float>(l) / static_cast<float>(Layers - 1));
				const float LayerTiltBase = Lerp(Params.InnerTiltDeg, Params.OuterTiltDeg, std::pow(Layer01, 0.85f));
				const float EffectiveTilt = Lerp(LayerTiltBase * 0.22f + 4.0f, LayerTiltBase, Open);
				// Positive curl (outward flare/recurve) increases with openness; negative curl (inward goblet cup) tightens in buds & relaxes in bloom!
				const float EffectiveCurl = (Params.LongitudinalCurlDeg >= 0.0f)
					? (Params.LongitudinalCurlDeg * Lerp(0.20f, 1.0f, Open))
					: Lerp(Params.LongitudinalCurlDeg * 1.35f, Params.LongitudinalCurlDeg * 0.82f, Open);

				// Strictly monotonic radial clearance per layer -> mathematical zero layer-to-layer interpenetration!
				const float BaseRadialOffset = (Params.DiscRadiusCm * 0.82f + Layer01 * (Params.PetalLengthCm * 0.14f + 0.35f * static_cast<float>(l))) * SizeScale;
				const float BaseHeightOffset = (1.0f - Layer01) * (Params.PetalLengthCm * 0.055f) * SizeScale;
				const float LayerLenScale = Lerp(bIsSpiral ? 0.56f : 0.84f, 1.06f, Layer01);
				const float LayerWidScale = Lerp(bIsSpiral ? 0.62f : 0.88f, 1.08f, Layer01);
				const float LayerInvolute = Params.InvoluteEdgeCurl * SmoothStep(0.18f, 0.92f, Layer01) * Open;
				const float LayerRuffle = Params.RuffleAmplitudeCm * Lerp(0.55f, 1.15f, Layer01);

				for (int32_t p = 0; p < PerLayer; ++p)
				{
					const float SpiralFrac = GlobalIdx / TotalPetals;
					const float Azimuth = bIsSpiral
						? (BaseAzimuth + GlobalIdx * GoldenAngleRad)
						: (BaseAzimuth + (static_cast<float>(p) + 0.5f * static_cast<float>(l)) * (TwoPi / static_cast<float>(PerLayer)) + Random.NextRange(-0.06f, 0.06f));
					const Vec3 RadDir = RefX * std::cos(Azimuth) + RefY * std::sin(Azimuth);

					// Tiny per-petal monotonic spiral radius offset for M3 roses/lotuses
					const float MicroRad = bIsSpiral ? (SpiralFrac * 0.55f * SizeScale) : 0.0f;

					FPetalEmitSpec Spec;
					Spec.AttachPos = HeadCenter + RadDir * (BaseRadialOffset + MicroRad) + Up * BaseHeightOffset;
					Spec.FlowerUp = Up;
					Spec.RadialDir = RadDir;
					Spec.LengthCm = Params.PetalLengthCm * LayerLenScale * SizeScale * Cfg.PetalSizeBoost * Random.NextRange(0.94f, 1.06f);
					Spec.WidthCm = Params.PetalWidthCm * LayerWidScale * SizeScale * Cfg.PetalSizeBoost * Random.NextRange(0.94f, 1.06f);
					Spec.BaseTiltDeg = EffectiveTilt + Random.NextRange(-3.5f, 3.5f);
					Spec.LongitudinalCurlDeg = EffectiveCurl * Lerp(0.45f, 1.15f, Layer01) + Random.NextRange(-4.0f, 4.0f);
					Spec.CupCurvature = Params.CupCurvature * Lerp(1.25f, 0.85f, Layer01);
					Spec.MidribFold = Params.MidribFold;
					Spec.InvoluteEdgeCurl = LayerInvolute;
					Spec.ShapePowerA = Params.PetalShapePowerA;
					Spec.ShapePowerB = Params.PetalShapePowerB;
					Spec.TipNotchDepth = Params.TipNotchDepth;
					Spec.RuffleAmpCm = LayerRuffle * SizeScale;
					Spec.RuffleFreq = Params.RuffleFrequency;
					Spec.RufflePhase = Random.NextRange(0.0f, TwoPi);
					Spec.Layer01 = Layer01;
					Spec.HueHash = Saturate(HueHash + Random.NextRange(-0.07f, 0.07f));
					Spec.SubPartRole = 0.0f;
					Spec.CreviceAO = Lerp(0.68f, 1.0f, Layer01);
					Spec.PlantHeightCm = Params.PlantHeightCm;
					Spec.WindAmp = Params.WindSwayAmplitude;
					Spec.WindPhase01 = WindPhase01;

					AppendParametricPetal(PetalSec, Spec, Cfg.NU, Cfg.NV);
					GlobalIdx += 1.0f;
				}
			}

			AppendFlowerCenterAndCalyx(StemSec, StamenSec, HeadCenter, Up, Params, Cfg, SizeScale, HueHash, WindPhase01, Random);
		}

		/**
		 * Emit 3D sculpted botanical leaves along the stem or basal rosette (6 distinct botanical silhouettes, 0 alpha cutout!)
		 */
		void AppendBotanicalFoliage(
			FTreeMeshSection& StemSec,
			const std::vector<Vec3>& StemPts,
			const FFlowerCoreParams& Params,
			const FGridConfig& Cfg,
			float SizeScale,
			float HueHash,
			float WindPhase01,
			Rng& Random)
		{
			if (Params.LeafCount <= 0 || StemPts.size() < 2)
			{
				return;
			}
			const int32_t Count = (Cfg.NU <= 2) ? std::max(1, Params.LeafCount / 3) : Params.LeafCount;

			// Special case: Peltate floating/elevated circular Lotus Pads (Lotus & NinePetalSpiritLotus)!
			if (Params.LeafStyle == EFlowerLeafStyle::PeltateLotusPad)
			{
				const int32_t PadSegs = (Cfg.LeafNU >= 5) ? 20 : (Cfg.LeafNU >= 3 ? 12 : 7);
				const int32_t PadRings = (Cfg.LeafNU >= 5) ? 3 : 2;
				const float InvH = 1.0f / std::max(5.0f, Params.PlantHeightCm);

				for (int32_t k = 0; k < Count; ++k)
				{
					const float Ang = static_cast<float>(k) * (TwoPi / static_cast<float>(Count)) + Random.NextRange(-0.35f, 0.35f);
					const float PadRadius = Params.LeafLengthCm * 0.5f * SizeScale * Random.NextRange(0.76f, 1.15f);
					const float PadHeight = Params.PlantHeightCm * Lerp(0.16f, 0.44f, Random.NextFloat());
					const float Reach = PadRadius * Random.NextRange(0.85f, 1.35f);
					const Vec3 PadCenter(std::cos(Ang) * Reach, std::sin(Ang) * Reach, PadHeight);

					// Curved aquatic petiole stalk from root base to center of peltate pad
					std::vector<Vec3> Petiole(5);
					std::vector<float> PRads(5);
					for (int32_t j = 0; j < 5; ++j)
					{
						const float T = static_cast<float>(j) / 4.0f;
						Petiole[static_cast<size_t>(j)] = Vec3(
							PadCenter.X * std::sin(T * HalfPi),
							PadCenter.Y * std::sin(T * HalfPi),
							PadCenter.Z * T);
						PRads[static_cast<size_t>(j)] = Lerp(0.45f, 0.28f, T) * SizeScale;
					}
					AppendTubeMesh(StemSec, Petiole, PRads, std::max(3, Cfg.StemRadialSegs - 2), Params.PlantHeightCm, Params.WindSwayAmplitude, WindPhase01, HueHash, 0.0f);

					// Undulating shallow-cup circular lotus pad mesh!
					const uint32_t BaseV = static_cast<uint32_t>(StemSec.Vertices.size());
					const float Phase = Random.NextRange(0.0f, TwoPi);
					const float TiltX = Random.NextRange(-0.16f, 0.16f);
					const float TiltY = Random.NextRange(-0.16f, 0.16f);
					const Vec3 PadUp = Vec3(TiltX, TiltY, 1.0f).Normalized();
					Vec3 PX, PY;
					BuildOrthonormalBasis(PadUp, PX, PY);

					// Center funnel navel
					{
						FTreeVertex CV;
						CV.Position = PadCenter - PadUp * (PadRadius * 0.08f);
						CV.Normal = PadUp;
						CV.Tangent = PX;
						CV.UV0 = Vec2(0.0f, 0.5f);
						CV.UV1 = Vec2(0.0f, HueHash);
						CV.UV2 = Vec2(0.6f, WindPhase01);
						CV.UV3 = Vec2(0.68f, 0.78f);
						CV.Color = Vec4(Saturate(std::pow(Saturate(PadCenter.Z * InvH), 1.45f) * Params.WindSwayAmplitude), 0.1f, 0.75f, HueHash);
						StemSec.Vertices.push_back(CV);
					}
					for (int32_t r = 1; r <= PadRings; ++r)
					{
						const float U = static_cast<float>(r) / static_cast<float>(PadRings);
						for (int32_t s = 0; s <= PadSegs; ++s)
						{
							const float Th = (static_cast<float>(s) / static_cast<float>(PadSegs)) * TwoPi;
							const Vec3 Dir = PX * std::cos(Th) + PY * std::sin(Th);
							const float RimWave = std::sin(Th * 7.0f + Phase) * (PadRadius * 0.065f) * U * U;
							const float CupZ = PadRadius * 0.10f * U * U + RimWave;
							const float R = PadRadius * U * (1.0f + 0.045f * std::cos(Th * 9.0f + Phase));
							const Vec3 Pos = PadCenter + Dir * R + PadUp * CupZ;
							const Vec3 N = (PadUp - Dir * (0.18f * U) + Vec3(0.0f, 0.0f, 0.05f * std::cos(Th * 7.0f + Phase))).Normalized();

							FTreeVertex V;
							V.Position = Pos;
							V.Normal = N;
							V.Tangent = Dir;
							V.UV0 = Vec2(U, static_cast<float>(s) / static_cast<float>(PadSegs));
							V.UV1 = Vec2(U, HueHash);
							V.UV2 = Vec2(0.6f, WindPhase01);
							V.UV3 = Vec2(0.68f, Lerp(0.80f, 1.0f, U));
							V.Color = Vec4(Saturate(std::pow(Saturate(Pos.Z * InvH), 1.45f) * Params.WindSwayAmplitude), 0.35f * U * Params.WindSwayAmplitude, Lerp(0.78f, 1.0f, U), HueHash);
							StemSec.Vertices.push_back(V);
						}
					}
					const int32_t Stride = PadSegs + 1;
					for (int32_t s = 0; s < PadSegs; ++s)
					{
						StemSec.Indices.push_back(BaseV);
						StemSec.Indices.push_back(BaseV + 1 + static_cast<uint32_t>(s));
						StemSec.Indices.push_back(BaseV + 1 + static_cast<uint32_t>(s + 1));
					}
					for (int32_t r = 1; r < PadRings; ++r)
					{
						const uint32_t R0 = BaseV + 1 + static_cast<uint32_t>((r - 1) * Stride);
						const uint32_t R1 = R0 + static_cast<uint32_t>(Stride);
						for (int32_t s = 0; s < PadSegs; ++s)
						{
							StemSec.Indices.push_back(R0 + static_cast<uint32_t>(s));
							StemSec.Indices.push_back(R1 + static_cast<uint32_t>(s));
							StemSec.Indices.push_back(R0 + static_cast<uint32_t>(s + 1));
							StemSec.Indices.push_back(R0 + static_cast<uint32_t>(s + 1));
							StemSec.Indices.push_back(R1 + static_cast<uint32_t>(s));
							StemSec.Indices.push_back(R1 + static_cast<uint32_t>(s + 1));
						}
					}
				}
				return;
			}

			// Standard botanical 3D curved leaves attached along basal rosette or stem nodes!
			const bool bBasalRosette = (Params.LeafStyle == EFlowerLeafStyle::StrapClasping
				|| Params.Inflorescence == EInflorescenceType::ArchingRaceme
				|| Params.Inflorescence == EInflorescenceType::SpikeWhorled);

			for (int32_t k = 0; k < Count; ++k)
			{
				const float Frac = static_cast<float>(k) / static_cast<float>(std::max(1, Count));
				const float StemT = bBasalRosette ? Lerp(0.02f, 0.14f, Frac) : Lerp(0.16f, 0.72f, Frac);
				const float FIdx = StemT * static_cast<float>(StemPts.size() - 1);
				const size_t I0 = static_cast<size_t>(std::min<int32_t>(static_cast<int32_t>(StemPts.size()) - 2, static_cast<int32_t>(FIdx)));
				const float LocalT = FIdx - static_cast<float>(I0);
				const Vec3 Attach = Vec3::Lerp(StemPts[I0], StemPts[I0 + 1], LocalT);
				const Vec3 StemUp = (StemPts[I0 + 1] - StemPts[I0]).Normalized(Vec3(0.0f, 0.0f, 1.0f));
				Vec3 RX, RY;
				BuildOrthonormalBasis(StemUp, RX, RY);

				const float Az = static_cast<float>(k) * GoldenAngleRad + Random.NextRange(-0.18f, 0.18f);
				const Vec3 Dir = RX * std::cos(Az) + RY * std::sin(Az);
				const float LenScale = Lerp(1.12f, 0.72f, StemT) * SizeScale * Random.NextRange(0.86f, 1.14f);

				auto EmitLeafBlade = [&](const Vec3& Pos, const Vec3& BladeDir, const Vec3& BladeUp, float Len, float Wid, float TiltDeg)
				{
					FPetalEmitSpec Lf;
					Lf.AttachPos = Pos;
					Lf.FlowerUp = BladeUp;
					Lf.RadialDir = BladeDir;
					Lf.LengthCm = Len;
					Lf.WidthCm = Wid;
					Lf.BaseTiltDeg = TiltDeg;
					Lf.LongitudinalCurlDeg = Params.LeafCurlDeg;
					Lf.CupCurvature = (Params.LeafStyle == EFlowerLeafStyle::StrapClasping) ? 0.34f : 0.14f;
					Lf.MidribFold = 0.24f;
					Lf.ShapePowerA = (Params.LeafStyle == EFlowerLeafStyle::CordateHeart) ? 0.24f : 0.42f;
					Lf.ShapePowerB = (Params.LeafStyle == EFlowerLeafStyle::StrapClasping || Params.LeafStyle == EFlowerLeafStyle::LanceolateSlender) ? 0.72f : 0.52f;
					Lf.RuffleAmpCm = (Params.LeafStyle == EFlowerLeafStyle::SerratedOvate) ? (0.35f * SizeScale) : 0.08f;
					Lf.RuffleFreq = 7.0f;
					Lf.RufflePhase = Random.NextRange(0.0f, TwoPi);
					Lf.HueHash = HueHash;
					// Tag leaf venation family in UV3.x: 0.45 = dicot pinnate/reticulated, 0.56 = monocot parallel-veined strap/lance!
					const bool bMonocotParallel = (Params.LeafStyle == EFlowerLeafStyle::StrapClasping
						|| Params.LeafStyle == EFlowerLeafStyle::LanceolateSlender);
					Lf.SubPartRole = bMonocotParallel ? 0.56f : 0.45f;
					Lf.CreviceAO = Lerp(0.76f, 0.98f, StemT);
					Lf.PlantHeightCm = Params.PlantHeightCm;
					Lf.WindAmp = Params.WindSwayAmplitude;
					Lf.WindPhase01 = WindPhase01;
					AppendParametricPetal(StemSec, Lf, Cfg.LeafNU, Cfg.LeafNV);
				};

				if (Params.LeafStyle == EFlowerLeafStyle::CompoundRose && Cfg.LeafNU >= 3)
				{
					// Trifoliate rose compound leaf: terminal leaflet + 2 lateral leaflets!
					const float L = Params.LeafLengthCm * LenScale;
					const float W = Params.LeafWidthCm * LenScale;
					const Vec3 PetioleTip = Attach + Dir * (L * 0.36f) + StemUp * (L * 0.18f);
					const Vec3 Side = Vec3::Cross(StemUp, Dir).Normalized();
					EmitLeafBlade(PetioleTip, Dir, StemUp, L * 0.58f, W * 0.46f, 58.0f);
					EmitLeafBlade(Vec3::Lerp(Attach, PetioleTip, 0.65f), (Dir * 0.55f + Side * 0.83f).Normalized(), StemUp, L * 0.44f, W * 0.38f, 62.0f);
					EmitLeafBlade(Vec3::Lerp(Attach, PetioleTip, 0.65f), (Dir * 0.55f - Side * 0.83f).Normalized(), StemUp, L * 0.44f, W * 0.38f, 62.0f);
				}
				else
				{
					const float Tilt = bBasalRosette ? Random.NextRange(22.0f, 52.0f) : Random.NextRange(48.0f, 72.0f);
					EmitLeafBlade(Attach, Dir, StemUp, Params.LeafLengthCm * LenScale, Params.LeafWidthCm * LenScale, Tilt);
				}
			}
		}

		/**
		 * Emit floating luminous spirit orbs / starlight motes around the 3 Xianxia Spirit Flowers!
		 */
		void AppendSpiritOrbs(
			FTreeMeshSection& StamenSec,
			const Vec3& CrownCenter,
			const FFlowerCoreParams& Params,
			const FGridConfig& Cfg,
			float SizeScale,
			float HueHash,
			float WindPhase01,
			Rng& Random)
		{
			if (!Params.bIsSpiritFlower || !Cfg.bBuildSpiritOrbs || Params.SpiritOrbCount <= 0)
			{
				return;
			}
			const int32_t Count = (Cfg.NU >= 6) ? Params.SpiritOrbCount : std::max(4, Params.SpiritOrbCount / 2);
			const float HaloR = std::max(10.0f, Params.PetalLengthCm * 1.45f) * SizeScale;
			for (int32_t i = 0; i < Count; ++i)
			{
				const float Ang = static_cast<float>(i) * GoldenAngleRad + Random.NextRange(-0.25f, 0.25f);
				const float Rad = HaloR * Random.NextRange(0.45f, 1.25f);
				const float ZOff = HaloR * Random.NextRange(-0.25f, 1.15f);
				const Vec3 OrbPos = CrownCenter + Vec3(std::cos(Ang) * Rad, std::sin(Ang) * Rad, ZOff);
				const float R = Random.NextRange(0.38f, 0.88f) * SizeScale;
				AppendFacetedEllipsoid(
					StamenSec, OrbPos,
					Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f),
					R, R, R * 1.25f,
					Params.PlantHeightCm, Params.WindSwayAmplitude * 1.35f,
					Saturate(WindPhase01 + static_cast<float>(i) * 0.13f),
					HueHash,
					1.0f, // SubPartRole = 1.0 -> pure radiant HDR Spirit Orb!
					1.0f);
			}
		}

		/** Core single-plant assembly (supports all 6 Inflorescence architectures at any LOD!) */
		void AppendSingleFlowerPlant(
			FTreeMeshSection& StemSec,
			FTreeMeshSection& PetalSec,
			FTreeMeshSection& StamenSec,
			const Vec3& PlantOrigin,
			float YawRad,
			float PlantScale,
			const FFlowerCoreParams& Params,
			const FGridConfig& Cfg,
			uint64_t PlantSeed)
		{
			Rng Random(PlantSeed);
			const float WindPhase01 = Random.NextFloat();
			const float PlantHueHash = Random.NextFloat();
			const Vec3 WorldUp(0.0f, 0.0f, 1.0f);
			const Vec3 CurveDir(std::cos(YawRad), std::sin(YawRad), 0.0f);
			const Vec3 CurveSide(-std::sin(YawRad), std::cos(YawRad), 0.0f);

			const int32_t NumStems = (Params.Inflorescence == EInflorescenceType::ClumpMultiStem
				|| Params.Inflorescence == EInflorescenceType::SpikeWhorled)
				? std::max(1, (Cfg.NU <= 2) ? std::max(1, (Params.StemCount + 1) / 2) : Params.StemCount)
				: 1;

			Vec3 PrimarySummit = PlantOrigin + Vec3(0.0f, 0.0f, Params.PlantHeightCm * PlantScale);

			for (int32_t st = 0; st < NumStems; ++st)
			{
				const float StemFrac = (NumStems == 1) ? 0.0f : (static_cast<float>(st) / static_cast<float>(NumStems));
				const float StemAz = YawRad + static_cast<float>(st) * GoldenAngleRad + Random.NextRange(-0.22f, 0.22f);
				const Vec3 SDir(std::cos(StemAz), std::sin(StemAz), 0.0f);
				const float HeightScale = PlantScale * ((NumStems == 1) ? 1.0f : Random.NextRange(0.76f, 1.14f));
				const float StemH = Params.PlantHeightCm * HeightScale;
				const float SpreadR = (NumStems == 1) ? 0.0f : (Params.InflorescenceSpreadCm * 0.45f * PlantScale * std::sqrt(StemFrac + 0.12f));

				// Build smooth curved stem spine
				const int32_t Steps = std::max(2, Cfg.StemLengthSteps);
				std::vector<Vec3> SpinePts(static_cast<size_t>(Steps + 1));
				std::vector<float> SpineRads(static_cast<size_t>(Steps + 1));
				const float BendReach = StemH * Params.StemCurveAmount * Random.NextRange(0.78f, 1.22f);
				const bool bArching = (Params.Inflorescence == EInflorescenceType::ArchingRaceme);

				for (int32_t j = 0; j <= Steps; ++j)
				{
					const float T = static_cast<float>(j) / static_cast<float>(Steps);
					Vec3 P;
					if (bArching)
					{
						// Graceful fountain arch (Orchid / Lily of the Valley): rises vertically, arches elegantly outward & nods!
						const float Reach = StemH * Params.StemCurveAmount * std::pow(T, 1.75f);
						const float Z = StemH * (std::sin(T * 0.62f * Pi) * 1.06f);
						P = PlantOrigin + SDir * (SpreadR * T + Reach) + Vec3(0.0f, 0.0f, Z);
					}
					else
					{
						const float SCurve = std::sin(T * HalfPi) * BendReach * T;
						const float SwaySide = std::sin(T * Pi) * BendReach * 0.18f * ((st % 2 == 0) ? 1.0f : -1.0f);
						P = PlantOrigin + SDir * (SpreadR * std::sqrt(T) + SCurve) + CurveSide * SwaySide + Vec3(0.0f, 0.0f, StemH * T);
					}
					SpinePts[static_cast<size_t>(j)] = P;
					SpineRads[static_cast<size_t>(j)] = Lerp(Params.StemBaseRadiusCm, Params.StemTipRadiusCm, T) * HeightScale;
				}

				AppendTubeMesh(StemSec, SpinePts, SpineRads, Cfg.StemRadialSegs, Params.PlantHeightCm, Params.WindSwayAmplitude, WindPhase01, PlantHueHash, 0.0f);

				// Attach botanical leaves (on primary stem or first 2 clump stems to keep triangle budget clean)
				if (st < 2)
				{
					FFlowerCoreParams LeafParams = Params;
					if (NumStems > 1)
					{
						LeafParams.LeafCount = std::max(2, Params.LeafCount / std::min(2, NumStems));
					}
					AppendBotanicalFoliage(StemSec, SpinePts, LeafParams, Cfg, HeightScale, PlantHueHash, WindPhase01, Random);
				}

				const Vec3 Summit = SpinePts.back();
				const Vec3 SummitTang = (SpinePts.back() - SpinePts[SpinePts.size() - 2]).Normalized(WorldUp);
				if (st == 0)
				{
					PrimarySummit = Summit;
				}

				// Attach flower head(s) according to Inflorescence architecture!
				switch (Params.Inflorescence)
				{
				case EInflorescenceType::Solitary:
				case EInflorescenceType::ClumpMultiStem:
				{
					// Sunflower & Morning Glory tilt dramatically outward toward sunlight!
					Vec3 HeadUp = SummitTang;
					if (Params.Species == EFlowerSpeciesPreset::Sunflower)
					{
						HeadUp = (WorldUp * 0.42f + SDir * 0.91f).Normalized();
					}
					else if (Params.Species == EFlowerSpeciesPreset::MorningGlory)
					{
						HeadUp = (WorldUp * 0.65f + SDir * 0.76f).Normalized();
					}
					else
					{
						HeadUp = (WorldUp * 0.88f + SDir * 0.24f).Normalized();
					}
					AppendSingleFlowerHead(
						StemSec, PetalSec, StamenSec, Summit, HeadUp, WorldUp,
						Params, Cfg, HeightScale, Saturate(PlantHueHash + Random.NextRange(-0.10f, 0.10f)), WindPhase01, Random);
					break;
				}
				case EInflorescenceType::ClusterUmbel:
				{
					// Radial umbel (Lily, Spider Lily, Netherworld Spirit Lily): florets radiate from stem summit on short pedicels!
					const int32_t Florets = std::max(2, (Cfg.NU <= 2) ? std::max(2, Params.FloretCount / 2) : Params.FloretCount);
					const float PedLen = Params.InflorescenceSpreadCm * HeightScale;
					for (int32_t f = 0; f < Florets; ++f)
					{
						const float FAz = StemAz + static_cast<float>(f) * (TwoPi / static_cast<float>(Florets)) + Random.NextRange(-0.12f, 0.12f);
						const Vec3 FRad(std::cos(FAz), std::sin(FAz), 0.0f);
						const float Elev = (Params.Species == EFlowerSpeciesPreset::Lily) ? 0.58f : 0.34f;
						const Vec3 FDir = (FRad * (1.0f - Elev * 0.35f) + WorldUp * Elev).Normalized();
						const Vec3 FPos = Summit + FDir * PedLen;

						std::vector<Vec3> PedPts = {Summit, Vec3::Lerp(Summit, FPos, 0.5f) + WorldUp * (PedLen * 0.15f), FPos};
						std::vector<float> PedRads = {Params.StemTipRadiusCm * 0.65f * HeightScale, Params.StemTipRadiusCm * 0.48f * HeightScale, Params.StemTipRadiusCm * 0.40f * HeightScale};
						AppendTubeMesh(StemSec, PedPts, PedRads, std::max(3, Cfg.StemRadialSegs - 2), Params.PlantHeightCm, Params.WindSwayAmplitude, WindPhase01, PlantHueHash, 0.0f);

						AppendSingleFlowerHead(
							StemSec, PetalSec, StamenSec, FPos, FDir, WorldUp,
							Params, Cfg, HeightScale * Random.NextRange(0.90f, 1.08f),
							Saturate(PlantHueHash + Random.NextRange(-0.10f, 0.10f)), WindPhase01, Random);
					}
					break;
				}
				case EInflorescenceType::HemisphereCorymb:
				{
					// Hydrangea globe: Fibonacci-packed florets across a hemispherical dome!
					const int32_t Florets = std::max(8, static_cast<int32_t>(std::round(static_cast<float>(Params.FloretCount) * Cfg.PetalCountScale)));
					const float DomeR = Params.InflorescenceSpreadCm * HeightScale;
					const Vec3 DomeCenter = Summit + WorldUp * (DomeR * 0.25f);
					for (int32_t f = 0; f < Florets; ++f)
					{
						// Fibonacci hemisphere point distribution (polar angle 0..108 deg)
						const float Frac = (static_cast<float>(f) + 0.5f) / static_cast<float>(Florets);
						const float CosPhi = Lerp(1.0f, -0.25f, Frac);
						const float SinPhi = std::sqrt(std::max(0.0f, 1.0f - CosPhi * CosPhi));
						const float Th = static_cast<float>(f) * GoldenAngleRad + StemAz;
						const Vec3 OutN(SinPhi * std::cos(Th), SinPhi * std::sin(Th), CosPhi);
						const Vec3 FPos = DomeCenter + OutN * (DomeR * Random.NextRange(0.88f, 1.06f));
						// Rich pH blue->violet->pink variation across the hydrangea globe!
						const float FloretHue = Saturate(PlantHueHash * 0.55f + Frac * 0.35f + Random.NextRange(-0.18f, 0.18f));

						AppendSingleFlowerHead(
							StemSec, PetalSec, StamenSec, FPos, OutN, WorldUp,
							Params, Cfg, HeightScale * Random.NextRange(0.84f, 1.16f),
							FloretHue, WindPhase01, Random);
					}
					break;
				}
				case EInflorescenceType::SpikeWhorled:
				{
					// Lavender flower spike: stacked verticillaster whorls along upper 34% of stem!
					const int32_t Whorls = (Cfg.NU >= 6) ? 6 : (Cfg.NU >= 4 ? 4 : 3);
					const int32_t PerWhorl = (Cfg.NU >= 6) ? 6 : (Cfg.NU >= 4 ? 4 : 3);
					for (int32_t w = 0; w < Whorls; ++w)
					{
						const float WF = static_cast<float>(w) / static_cast<float>(std::max(1, Whorls - 1));
						const float StemT = Lerp(0.64f, 0.99f, WF);
						const float FIdx = StemT * static_cast<float>(SpinePts.size() - 1);
						const size_t I0 = static_cast<size_t>(std::min<int32_t>(static_cast<int32_t>(SpinePts.size()) - 2, static_cast<int32_t>(FIdx)));
						const Vec3 WPos = Vec3::Lerp(SpinePts[I0], SpinePts[I0 + 1], FIdx - static_cast<float>(I0));
						const Vec3 WUp = (SpinePts[I0 + 1] - SpinePts[I0]).Normalized(WorldUp);
						Vec3 WX, WY;
						BuildOrthonormalBasis(WUp, WX, WY);
						const float WScale = HeightScale * Lerp(1.08f, 0.68f, WF);

						for (int32_t p = 0; p < PerWhorl; ++p)
						{
							const float Az = (static_cast<float>(p) + 0.5f * static_cast<float>(w)) * (TwoPi / static_cast<float>(PerWhorl));
							const Vec3 Rad = WX * std::cos(Az) + WY * std::sin(Az);
							const Vec3 FDir = (Rad * 0.85f + WUp * 0.52f).Normalized();
							AppendSingleFlowerHead(
								StemSec, PetalSec, StamenSec,
								WPos + Rad * (0.38f * HeightScale), FDir, WUp,
								Params, Cfg, WScale, Saturate(PlantHueHash + Random.NextRange(-0.15f, 0.15f)), WindPhase01, Random);
						}
					}
					break;
				}
				case EInflorescenceType::ArchingRaceme:
				{
					// Orchid & Lily of the Valley: alternating blossoms arranged along the gracefully curving upper stalk!
					const int32_t Florets = std::max(3, (Cfg.NU <= 2) ? std::max(3, Params.FloretCount / 2) : Params.FloretCount);
					const bool bHangingBells = (Params.Species == EFlowerSpeciesPreset::LilyOfTheValley);
					for (int32_t f = 0; f < Florets; ++f)
					{
						const float FF = static_cast<float>(f) / static_cast<float>(std::max(1, Florets - 1));
						const float StemT = Lerp(0.46f, 0.99f, FF);
						const float FIdx = StemT * static_cast<float>(SpinePts.size() - 1);
						const size_t I0 = static_cast<size_t>(std::min<int32_t>(static_cast<int32_t>(SpinePts.size()) - 2, static_cast<int32_t>(FIdx)));
						const Vec3 NodeP = Vec3::Lerp(SpinePts[I0], SpinePts[I0 + 1], FIdx - static_cast<float>(I0));
						const float SideSign = (f % 2 == 0) ? 1.0f : -1.0f;
						const Vec3 SideDir = (CurveSide * SideSign * 0.65f + SDir * 0.76f).Normalized();
						const float PedLen = (bHangingBells ? 2.4f : 3.2f) * HeightScale;

						const Vec3 FPos = bHangingBells
							? (NodeP + SideDir * (PedLen * 0.65f) - WorldUp * (PedLen * 0.75f))
							: (NodeP + SideDir * PedLen + WorldUp * (PedLen * 0.22f));
						const Vec3 FDir = bHangingBells
							? (SideDir * 0.25f - WorldUp * 0.96f).Normalized() // Hanging white bells point down!
							: (SideDir * 0.88f + SDir * 0.42f + WorldUp * 0.14f).Normalized(); // Orchid faces gracefully outward!

						std::vector<Vec3> PedPts = {NodeP, Vec3::Lerp(NodeP, FPos, 0.5f) + WorldUp * (PedLen * 0.20f), FPos};
						std::vector<float> PedRads = {Params.StemTipRadiusCm * 0.70f * HeightScale, Params.StemTipRadiusCm * 0.50f * HeightScale, Params.StemTipRadiusCm * 0.42f * HeightScale};
						AppendTubeMesh(StemSec, PedPts, PedRads, std::max(3, Cfg.StemRadialSegs - 2), Params.PlantHeightCm, Params.WindSwayAmplitude, WindPhase01, PlantHueHash, 0.0f);

						// Tip buds slightly smaller than lower fully-opened blooms (authentic botanical raceme gradient!)
						FFlowerCoreParams FloretParams = Params;
						FloretParams.BloomOpenness = Clamp(Params.BloomOpenness * Lerp(1.0f, 0.72f, FF), 0.35f, 1.0f);
						const float FloretScale = HeightScale * Lerp(1.06f, 0.78f, FF);

						AppendSingleFlowerHead(
							StemSec, PetalSec, StamenSec, FPos, FDir, WorldUp,
							FloretParams, Cfg, FloretScale,
							Saturate(PlantHueHash + Random.NextRange(-0.08f, 0.08f)), WindPhase01, Random);
					}
					break;
				}
				}
			}

			// Floating spirit orbs for the 3 Xianxia Spirit Flowers!
			AppendSpiritOrbs(StamenSec, PrimarySummit, Params, Cfg, PlantScale, PlantHueHash, WindPhase01, Random);
		}

		FTreeMeshData BuildFlowerAtLOD(const FFlowerCoreParams& Params, uint64_t Seed, int32_t LODIndex)
		{
			FTreeMeshData Mesh;
			Mesh.LODIndex = LODIndex;
			Mesh.Sections.reserve(4);

			Mesh.FindOrAddSection(kSlotStemLeaf);
			Mesh.FindOrAddSection(kSlotPetal);
			Mesh.FindOrAddSection(kSlotStamenAura);
			FTreeMeshSection& StemSec   = Mesh.FindOrAddSection(kSlotStemLeaf);
			FTreeMeshSection& PetalSec  = Mesh.FindOrAddSection(kSlotPetal);
			FTreeMeshSection& StamenSec = Mesh.FindOrAddSection(kSlotStamenAura);

			const FGridConfig Cfg = GetLODGridConfig(LODIndex);
			Rng R(Seed ^ 0xF10FE751ULL);
			AppendSingleFlowerPlant(StemSec, PetalSec, StamenSec, Vec3(0.0f, 0.0f, 0.0f), R.NextRange(0.0f, TwoPi), 1.0f, Params, Cfg, Seed);

			Mesh.BlossomInstanceCount = std::max(1, Params.FloretCount);
			Mesh.LeafInstanceCount = Params.LeafCount;
			Mesh.ComputeBoundsAndSphere();
			return Mesh;
		}
	} // namespace

	FTreeMeshData FFlowerMeshBuilder::BuildFlowerLOD0(const FFlowerCoreParams& Params, uint64_t Seed)
	{
		return BuildFlowerAtLOD(Params, Seed, 0);
	}

	FTreeMeshData FFlowerMeshBuilder::BuildFlowerLOD1(const FFlowerCoreParams& Params, uint64_t Seed)
	{
		return BuildFlowerAtLOD(Params, Seed, 1);
	}

	FTreeMeshData FFlowerMeshBuilder::BuildFlowerLOD2(const FFlowerCoreParams& Params, uint64_t Seed)
	{
		return BuildFlowerAtLOD(Params, Seed, 2);
	}

	FTreeMeshData FFlowerMeshBuilder::BuildFlowerClumpLOD(
		const FFlowerCoreParams& Params,
		uint64_t Seed,
		int32_t LODIndex,
		int32_t PlantCount,
		float ClumpRadiusCm)
	{
		FTreeMeshData Mesh;
		Mesh.LODIndex = LODIndex;
		Mesh.Sections.reserve(4);

		Mesh.FindOrAddSection(kSlotStemLeaf);
		Mesh.FindOrAddSection(kSlotPetal);
		Mesh.FindOrAddSection(kSlotStamenAura);
		FTreeMeshSection& StemSec   = Mesh.FindOrAddSection(kSlotStemLeaf);
		FTreeMeshSection& PetalSec  = Mesh.FindOrAddSection(kSlotPetal);
		FTreeMeshSection& StamenSec = Mesh.FindOrAddSection(kSlotStamenAura);

		const FGridConfig Cfg = GetLODGridConfig(LODIndex);
		const int32_t SafeCount = std::max(1, std::min(12, (LODIndex >= 2) ? std::max(2, (PlantCount + 1) / 2) : PlantCount));
		Rng R(Seed ^ 0xC10B55EEDULL);

		for (int32_t i = 0; i < SafeCount; ++i)
		{
			const float Frac = (SafeCount == 1) ? 0.0f : (static_cast<float>(i) / static_cast<float>(SafeCount));
			const float Dist = (i == 0) ? 0.0f : (ClumpRadiusCm * std::sqrt(Frac) * R.NextRange(0.75f, 1.15f));
			const float Ang = static_cast<float>(i) * GoldenAngleRad + R.NextRange(-0.25f, 0.25f);
			const Vec3 Pos(std::cos(Ang) * Dist, std::sin(Ang) * Dist, 0.0f);
			const float Scale = (i == 0) ? R.NextRange(0.96f, 1.08f) : R.NextRange(0.72f, 1.04f);

			// Natural bloom-stage diversity within the clump (full blooms paired with half-open buds!)
			FFlowerCoreParams LocalParams = Params;
			LocalParams.BloomOpenness = Clamp(Params.BloomOpenness * R.NextRange(0.68f, 1.05f), 0.28f, 1.0f);

			AppendSingleFlowerPlant(
				StemSec, PetalSec, StamenSec,
				Pos, R.NextRange(0.0f, TwoPi), Scale,
				LocalParams, Cfg, Seed + static_cast<uint64_t>(i + 1) * 7919ULL);
		}

		Mesh.BlossomInstanceCount = SafeCount * std::max(1, Params.FloretCount);
		Mesh.LeafInstanceCount = SafeCount * Params.LeafCount;
		Mesh.ComputeBoundsAndSphere();
		return Mesh;
	}
} // namespace PFT
