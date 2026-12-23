#include "Core/BotanicalTextureSynthesizer.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace PFT
{
	namespace
	{
		inline uint8_t FloatToByte(float V)
		{
			return static_cast<uint8_t>(std::round(Saturate(V) * 255.0f));
		}

		inline float ByteToFloat(uint8_t B)
		{
			return static_cast<float>(B) * (1.0f / 255.0f);
		}

		inline int32_t WrapMod(int32_t A, int32_t M)
		{
			const int32_t R = A % M;
			return R < 0 ? (R + M) : R;
		}

		inline uint32_t HashU32(int32_t X, int32_t Y, uint32_t Seed)
		{
			uint32_t H = static_cast<uint32_t>(X) * 374761393u
				+ static_cast<uint32_t>(Y) * 668265263u
				+ Seed * 1442695041u;
			H = (H ^ (H >> 13)) * 1274126177u;
			return H ^ (H >> 16);
		}

		inline float Hash01(int32_t X, int32_t Y, uint32_t Seed)
		{
			return static_cast<float>(HashU32(X, Y, Seed) & 0x00FFFFFFu) * (1.0f / 16777215.0f);
		}

		inline float Quintic(float T)
		{
			return T * T * T * (T * (T * 6.0f - 15.0f) + 10.0f);
		}

		/** Strictly periodic 2D value noise over U,V in [0,1) with exact integer tiling period (PX, PY) */
		float PeriodicNoise2D(float U, float V, int32_t PX, int32_t PY, uint32_t Seed)
		{
			const float FX = (U - std::floor(U)) * static_cast<float>(PX);
			const float FY = (V - std::floor(V)) * static_cast<float>(PY);

			const int32_t X0 = WrapMod(static_cast<int32_t>(std::floor(FX)), PX);
			const int32_t Y0 = WrapMod(static_cast<int32_t>(std::floor(FY)), PY);
			const int32_t X1 = (X0 + 1) % PX;
			const int32_t Y1 = (Y0 + 1) % PY;

			const float TX = Quintic(FX - std::floor(FX));
			const float TY = Quintic(FY - std::floor(FY));

			const float C00 = Hash01(X0, Y0, Seed);
			const float C10 = Hash01(X1, Y0, Seed);
			const float C01 = Hash01(X0, Y1, Seed);
			const float C11 = Hash01(X1, Y1, Seed);

			const float A = Lerp(C00, C10, TX);
			const float B = Lerp(C01, C11, TX);
			return Lerp(A, B, TY);
		}

		/** Strictly periodic 2D FBM over [0,1)^2 */
		float PeriodicFbm2D(float U, float V, int32_t BasePX, int32_t BasePY, int32_t Octaves, uint32_t Seed)
		{
			float Sum = 0.0f;
			float Amp = 0.5f;
			float Norm = 0.0f;
			int32_t PX = std::max(1, BasePX);
			int32_t PY = std::max(1, BasePY);
			for (int32_t Oct = 0; Oct < Octaves; ++Oct)
			{
				Sum += Amp * PeriodicNoise2D(U, V, PX, PY, Seed + static_cast<uint32_t>(Oct) * 977u);
				Norm += Amp;
				Amp *= 0.5f;
				PX *= 2;
				PY *= 2;
			}
			return Norm > Epsilon ? (Sum / Norm) : 0.5f;
		}

		/** Strictly periodic 2D ridged noise for sharp bark furrows and fibrous crevices */
		float PeriodicRidgedFbm2D(float U, float V, int32_t BasePX, int32_t BasePY, int32_t Octaves, uint32_t Seed)
		{
			float Sum = 0.0f;
			float Amp = 0.5f;
			float Norm = 0.0f;
			int32_t PX = std::max(1, BasePX);
			int32_t PY = std::max(1, BasePY);
			for (int32_t Oct = 0; Oct < Octaves; ++Oct)
			{
				const float N = PeriodicNoise2D(U, V, PX, PY, Seed + static_cast<uint32_t>(Oct) * 1619u);
				const float Ridge = 1.0f - std::fabs(N * 2.0f - 1.0f);
				Sum += Amp * (Ridge * Ridge);
				Norm += Amp;
				Amp *= 0.5f;
				PX *= 2;
				PY *= 2;
			}
			return Norm > Epsilon ? (Sum / Norm) : 0.5f;
		}

		/** Strictly periodic 2D Voronoi returning F1, F2 and unique CellHash in [0,1] */
		void PeriodicVoronoi2D(
			float U,
			float V,
			int32_t PX,
			int32_t PY,
			uint32_t Seed,
			float& OutF1,
			float& OutF2,
			float& OutCellHash)
		{
			const float FX = (U - std::floor(U)) * static_cast<float>(PX);
			const float FY = (V - std::floor(V)) * static_cast<float>(PY);
			const int32_t CellX = static_cast<int32_t>(std::floor(FX));
			const int32_t CellY = static_cast<int32_t>(std::floor(FY));
			const float FracX = FX - static_cast<float>(CellX);
			const float FracY = FY - static_cast<float>(CellY);

			float Best1 = 1e9f;
			float Best2 = 1e9f;
			float BestHash = 0.5f;

			for (int32_t DY = -1; DY <= 1; ++DY)
			{
				for (int32_t DX = -1; DX <= 1; ++DX)
				{
					const int32_t NX = WrapMod(CellX + DX, PX);
					const int32_t NY = WrapMod(CellY + DY, PY);
					const float Jx = 0.12f + 0.76f * Hash01(NX, NY, Seed + 11u);
					const float Jy = 0.12f + 0.76f * Hash01(NX, NY, Seed + 29u);
					const float DistX = static_cast<float>(DX) + Jx - FracX;
					const float DistY = static_cast<float>(DY) + Jy - FracY;
					const float D2 = DistX * DistX + DistY * DistY;
					if (D2 < Best1)
					{
						Best2 = Best1;
						Best1 = D2;
						BestHash = Hash01(NX, NY, Seed + 73u);
					}
					else if (D2 < Best2)
					{
						Best2 = D2;
					}
				}
			}

			OutF1 = std::sqrt(Best1);
			OutF2 = std::sqrt(Best2);
			OutCellHash = BestHash;
		}

		/** High-precision floating-point canvas used during 2x2 MSAA botanical sprig rasterization */
		struct FSprigCanvas
		{
			int32_t W = 0;
			int32_t H = 0;
			std::vector<Vec3> Albedo;
			std::vector<float> Alpha;
			std::vector<Vec3> Normal;
			std::vector<float> SSS;
			std::vector<float> AO;
			std::vector<float> Roughness;
			std::vector<float> LeafMask; // 0 = woody stem, 1 = leaf/needle/petal
			std::vector<float> Depth;    // Layer Z for realistic overlapping self-shadowing

			void Resize(int32_t InW, int32_t InH)
			{
				W = InW;
				H = InH;
				const size_t N = static_cast<size_t>(W) * static_cast<size_t>(H);
				Albedo.assign(N, Vec3(0.0f));
				Alpha.assign(N, 0.0f);
				Normal.assign(N, Vec3(0.0f, 0.0f, 1.0f));
				SSS.assign(N, 0.5f);
				AO.assign(N, 1.0f);
				Roughness.assign(N, 0.55f);
				LeafMask.assign(N, 1.0f);
				Depth.assign(N, -10.0f);
			}

			void BlendPixel(
				int32_t X,
				int32_t Y,
				float Cov,
				float PixelDepth,
				const Vec3& Col,
				const Vec3& Norm,
				float InSSS,
				float InAO,
				float InRough,
				float InLeafMask)
			{
				if (X < 0 || X >= W || Y < 0 || Y >= H || Cov <= 0.001f)
				{
					return;
				}
				const size_t Idx = static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X);
				const float OldAlpha = Alpha[Idx];
				const float NewAlpha = Saturate(OldAlpha + Cov * (1.0f - OldAlpha));

				if (OldAlpha <= 0.001f)
				{
					Albedo[Idx] = Col;
					Normal[Idx] = Norm;
					SSS[Idx] = InSSS;
					AO[Idx] = InAO;
					Roughness[Idx] = InRough;
					LeafMask[Idx] = InLeafMask;
					Depth[Idx] = PixelDepth;
					Alpha[Idx] = Cov;
					return;
				}

				// If painting on top of existing layer, apply subtle soft cast shadow onto background leaf before over-blending
				if (PixelDepth >= Depth[Idx] - 0.02f)
				{
					const float Blend = Cov;
					Albedo[Idx] = Vec3::Lerp(Albedo[Idx], Col, Blend);
					Normal[Idx] = Vec3::Lerp(Normal[Idx], Norm, Blend).Normalized(Vec3(0.0f, 0.0f, 1.0f));
					SSS[Idx] = Lerp(SSS[Idx], InSSS, Blend);
					AO[Idx] = Lerp(AO[Idx] * 0.85f, InAO, Blend);
					Roughness[Idx] = Lerp(Roughness[Idx], InRough, Blend);
					LeafMask[Idx] = Lerp(LeafMask[Idx], InLeafMask, Blend);
					Depth[Idx] = Lerp(Depth[Idx], PixelDepth, Blend);
					Alpha[Idx] = NewAlpha;
				}
			}

			/** Cast subtle contact ambient occlusion halo onto already-drawn layers underneath */
			void ApplySoftShadowCircle(float U, float V, float RadiusUV, float Strength, float CasterDepth)
			{
				const int32_t MinX = std::max(0, static_cast<int32_t>(std::floor((U - RadiusUV) * static_cast<float>(W))));
				const int32_t MaxX = std::min(W - 1, static_cast<int32_t>(std::ceil((U + RadiusUV) * static_cast<float>(W))));
				const int32_t MinY = std::max(0, static_cast<int32_t>(std::floor((V - RadiusUV) * static_cast<float>(H))));
				const int32_t MaxY = std::min(H - 1, static_cast<int32_t>(std::ceil((V + RadiusUV) * static_cast<float>(H))));

				const float InvW = 1.0f / static_cast<float>(W);
				const float InvH = 1.0f / static_cast<float>(H);
				for (int32_t Y = MinY; Y <= MaxY; ++Y)
				{
					const float PV = (static_cast<float>(Y) + 0.5f) * InvH;
					for (int32_t X = MinX; X <= MaxX; ++X)
					{
						const size_t Idx = static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X);
						if (Alpha[Idx] < 0.05f || Depth[Idx] >= CasterDepth)
						{
							continue;
						}
						const float PU = (static_cast<float>(X) + 0.5f) * InvW;
						const float Dist = std::sqrt((PU - U) * (PU - U) + (PV - V) * (PV - V));
						if (Dist < RadiusUV)
						{
							const float Falloff = 1.0f - SmoothStep(0.0f, RadiusUV, Dist);
							AO[Idx] *= (1.0f - Strength * Falloff);
						}
					}
				}
			}
		};

		/** Distance from point P to segment AB plus parameter t in [0,1] */
		float DistanceToSegment2D(const Vec2& P, const Vec2& A, const Vec2& B, float& OutT, Vec2& OutPerp)
		{
			const Vec2 AB = B - A;
			const float LenSq = AB.LengthSq();
			if (LenSq < Epsilon * Epsilon)
			{
				OutT = 0.0f;
				OutPerp = Vec2(1.0f, 0.0f);
				return (P - A).Length();
			}
			const float T = Saturate(((P.X - A.X) * AB.X + (P.Y - A.Y) * AB.Y) / LenSq);
			OutT = T;
			const Vec2 Closest = A + AB * T;
			const Vec2 Diff = P - Closest;
			const float Dist = Diff.Length();
			const float InvLen = 1.0f / std::sqrt(LenSq);
			OutPerp = Vec2(-AB.Y * InvLen, AB.X * InvLen);
			return Dist;
		}

		/** Draw a tapered woody stem / twiglet polyline with cylindrical normal shading */
		void DrawWoodyTwig(
			FSprigCanvas& Canvas,
			const std::vector<Vec2>& Points,
			float StartRadiusUV,
			float EndRadiusUV,
			const Vec3& BarkColor,
			float LayerDepth,
			uint32_t Seed)
		{
			if (Points.size() < 2)
			{
				return;
			}
			const float InvW = 1.0f / static_cast<float>(Canvas.W);
			const float InvH = 1.0f / static_cast<float>(Canvas.H);
			const float PixelSize = std::max(InvW, InvH);

			for (size_t s = 0; s + 1 < Points.size(); ++s)
			{
				const float SegT0 = static_cast<float>(s) / static_cast<float>(Points.size() - 1);
				const float SegT1 = static_cast<float>(s + 1) / static_cast<float>(Points.size() - 1);
				const float R0 = Lerp(StartRadiusUV, EndRadiusUV, SegT0);
				const float R1 = Lerp(StartRadiusUV, EndRadiusUV, SegT1);
				const float MaxR = std::max(R0, R1) + PixelSize * 1.6f;

				const Vec2 A = Points[s];
				const Vec2 B = Points[s + 1];
				const int32_t MinX = std::max(0, static_cast<int32_t>(std::floor((std::min(A.X, B.X) - MaxR) * static_cast<float>(Canvas.W))));
				const int32_t MaxX = std::min(Canvas.W - 1, static_cast<int32_t>(std::ceil((std::max(A.X, B.X) + MaxR) * static_cast<float>(Canvas.W))));
				const int32_t MinY = std::max(0, static_cast<int32_t>(std::floor((std::min(A.Y, B.Y) - MaxR) * static_cast<float>(Canvas.H))));
				const int32_t MaxY = std::min(Canvas.H - 1, static_cast<int32_t>(std::ceil((std::max(A.Y, B.Y) + MaxR) * static_cast<float>(Canvas.H))));

				for (int32_t Y = MinY; Y <= MaxY; ++Y)
				{
					for (int32_t X = MinX; X <= MaxX; ++X)
					{
						float CovSum = 0.0f;
						float SideAccum = 0.0f;
						float TAccum = 0.0f;
						Vec2 PerpAccum(1.0f, 0.0f);

						for (int32_t sy = 0; sy < 2; ++sy)
						{
							for (int32_t sx = 0; sx < 2; ++sx)
							{
								const Vec2 P(
									(static_cast<float>(X) + (sx == 0 ? 0.25f : 0.75f)) * InvW,
									(static_cast<float>(Y) + (sy == 0 ? 0.25f : 0.75f)) * InvH);
								float T = 0.0f;
								Vec2 Perp(1.0f, 0.0f);
								const float D = DistanceToSegment2D(P, A, B, T, Perp);
								const float R = Lerp(R0, R1, T);
								if (D <= R)
								{
									CovSum += 0.25f;
									const Vec2 Closest = A + (B - A) * T;
									const float SignedSide = Clamp(((P.X - Closest.X) * Perp.X + (P.Y - Closest.Y) * Perp.Y) / std::max(R, Epsilon), -1.0f, 1.0f);
									SideAccum += SignedSide;
									TAccum += T;
									PerpAccum = Perp;
								}
							}
						}

						if (CovSum > 0.01f)
						{
							const float Count = CovSum * 4.0f;
							const float Side = Clamp(SideAccum / Count, -1.0f, 1.0f);
							const float AvgT = TAccum / Count;
							const float BarkGrain = Noise3D(Vec3(static_cast<float>(X) * 0.18f, static_cast<float>(Y) * 0.08f, AvgT * 5.0f), Seed);
							const Vec3 Col = BarkColor * (0.82f + 0.28f * BarkGrain - 0.16f * Side * Side);

							// Cylindrical stem tangent-space normal
							const float NZ = std::sqrt(std::max(0.05f, 1.0f - Side * Side));
							const Vec3 Norm = Vec3(PerpAccum.X * Side * 0.85f, PerpAccum.Y * Side * 0.85f, NZ).Normalized();

							Canvas.BlendPixel(X, Y, CovSum, LayerDepth, Col, Norm, 0.08f, 0.72f - 0.18f * Side * Side, 0.88f, 0.0f);
						}
					}
				}
			}
		}

		enum class ELeafOutlineKind : uint8_t
		{
			OakLobed,
			MaplePalmate,
			WillowLanceolate,
			BirchSerrated,
			BanyanElliptic,
			PineNeedle,
			SpruceNeedle,
			SakuraBlossom,
			CherryLeaf
		};

		struct FLeafDrawDesc
		{
			ELeafOutlineKind Kind = ELeafOutlineKind::OakLobed;
			Vec2 BaseUV{0.5f, 0.5f};
			Vec2 DirUV{0.0f, -1.0f}; // Unit vector in UV space from petiole base toward leaf tip
			float LengthUV = 0.18f;
			float WidthUV = 0.11f;
			float CurveAmount = 0.0f;
			float LayerDepth = 0.5f;
			float BrightnessJitter = 1.0f;
			float HueShift = 0.0f;
			float RoughnessBase = 0.44f;
			float RollTilt = 0.0f;
			uint32_t Seed = 1u;
		};

		/**
		 * Evaluate exact analytical botanical silhouette + vein ridge + normal perturbation + SSS thickness
		 * for a single sample in local leaf coordinates:
		 *   u in [0, 1] along leaf axis from petiole base (0) to tip (1)
		 *   v in [-1, 1] across leaf width (in units of half-width)
		 */
		bool EvaluateLeafLocal(
			const FLeafDrawDesc& Desc,
			float U,
			float V,
			Vec3& OutColor,
			Vec3& OutLocalNormal,
			float& OutSSS,
			float& OutAO,
			float& OutRough,
			float& OutLeafMask)
		{
			// Sakura 5-petal notched flower uses polar coordinates centered at (U = 0.5, V = 0.0)
			if (Desc.Kind == ELeafOutlineKind::SakuraBlossom)
			{
				const float PX = (U - 0.5f) * 2.0f;
				const float PY = V;
				const float R = std::sqrt(PX * PX + PY * PY);
				if (R > 1.06f)
				{
					return false;
				}
				const float Angle = std::atan2(PY, PX);
				// 5 petals with classic sakura apical notch
				const float Sector = std::fmod(Angle + TwoPi + Desc.RollTilt, TwoPi / 5.0f) / (TwoPi / 5.0f); // [0,1]
				const float Centered = std::fabs(Sector - 0.5f) * 2.0f; // 0 at petal midline, 1 at cleft between petals
				// Broad rounded petal that narrows near cleft AND has a delicate V-notch at midline tip!
				const float PetalProfile = std::pow(std::max(0.0f, std::cos(Centered * HalfPi * 0.96f)), 0.42f);
				const float ApicalNotch = 0.15f * std::exp(-Centered * Centered * 28.0f);
				const float MaxR = 0.16f + 0.84f * PetalProfile - ApicalNotch;
				if (R > MaxR)
				{
					return false;
				}

				// Petal subtle radial veining and soft cupped geometry
				const float CupSlope = R * 0.45f;
				const float VeinRib = std::sin(Centered * Pi * 6.0f) * 0.06f * SmoothStep(0.15f, 0.8f, R);
				const float CosA = std::cos(Angle);
				const float SinA = std::sin(Angle);
				OutLocalNormal = Vec3(-CosA * (CupSlope + VeinRib), -SinA * (CupSlope + VeinRib), 1.0f).Normalized();

				// Delicate sakura palette: luminous ivory-pink petals, rosy center blush, golden stamen filaments!
				const float CenterBlush = 1.0f - SmoothStep(0.05f, 0.58f, R);
				const float StamenCore = 1.0f - SmoothStep(0.04f, 0.24f, R);
				const float StamenSpokes = SmoothStep(0.65f, 0.96f, std::cos(Angle * 15.0f + Desc.RollTilt * 3.0f));
				const float AntherDot = SmoothStep(0.14f, 0.20f, R) * (1.0f - SmoothStep(0.20f, 0.27f, R)) * StamenSpokes;

				Vec3 PetalCol(
					Lerp(0.98f, 0.95f, CenterBlush),
					Lerp(0.92f, 0.66f, CenterBlush),
					Lerp(0.94f, 0.74f, CenterBlush));
				// Warm golden stamen center
				const Vec3 StamenCol(1.05f, 0.78f, 0.20f);
				PetalCol = Vec3::Lerp(PetalCol, StamenCol, Saturate(StamenCore * 0.65f + AntherDot * 0.90f));

				OutColor = PetalCol * Desc.BrightnessJitter;
				OutSSS = Lerp(0.94f, 0.35f, StamenCore);
				OutAO = Lerp(0.98f, 0.62f, CenterBlush * 0.85f);
				OutRough = Lerp(0.36f, 0.65f, StamenCore);
				OutLeafMask = 1.0f;
				return true;
			}

			if (U < -0.05f || U >= 0.996f)
			{
				return false;
			}

			// Delicate slender petiole stem at base (U in [-0.045, 0.035]) for broadleaf leaves
			if (U < 0.035f
				&& Desc.Kind != ELeafOutlineKind::PineNeedle
				&& Desc.Kind != ELeafOutlineKind::SpruceNeedle
				&& Desc.Kind != ELeafOutlineKind::MaplePalmate)
			{
				const float PetioleHalfW = 0.036f;
				if (std::fabs(V) <= PetioleHalfW && U >= -0.045f)
				{
					const float Side = Clamp(V / PetioleHalfW, -1.0f, 1.0f);
					OutColor = Vec3(0.14f, 0.11f, 0.07f);
					OutLocalNormal = Vec3(0.0f, Side * 0.7f, std::sqrt(std::max(0.1f, 1.0f - Side * Side * 0.5f))).Normalized();
					OutSSS = 0.12f;
					OutAO = 0.68f;
					OutRough = 0.84f;
					OutLeafMask = 0.0f;
					return true;
				}
				if (U < 0.0f)
				{
					return false;
				}
			}
			if (U < 0.0f && Desc.Kind != ELeafOutlineKind::MaplePalmate)
			{
				return false;
			}

			// Safe positive sine helper to prevent pow(negative_epsilon, exp) -> NaN bars at U near 0 or 1!
			const float SafeU = Clamp(U, 0.001f, 0.995f);
			const float SafeSinU = std::max(0.0f, std::sin(SafeU * Pi));

			// Slight natural curve along leaf length
			const float CurvedV = V - Desc.CurveAmount * SafeU * SafeU;
			const float AbsV = std::fabs(CurvedV);
			float HalfWidth = 0.0f;
			float VeinStrength = 0.0f;
			float VeinHeight = 0.0f;
			float MidribWidth = 0.045f;

			switch (Desc.Kind)
			{
				case ELeafOutlineKind::OakLobed:
				{
					// Authentic 5-lobe English Oak (Quercus robur) broad obovate silhouette with rounded lobes
					const float BaseEnv = std::max(0.0f, std::sin(std::pow(SafeU, 0.76f) * Pi));
					const float UpperBulge = 0.74f + 0.36f * SmoothStep(0.12f, 0.65f, SafeU);
					const float LobeWave = 0.74f + 0.28f * std::sin(SafeU * Pi * 7.5f - 0.85f);
					const float TipRound = 1.0f - SmoothStep(0.90f, 0.995f, SafeU) * 0.38f;
					HalfWidth = BaseEnv * UpperBulge * LobeWave * TipRound;
					MidribWidth = Lerp(0.052f, 0.012f, SafeU);

					const float LatCoord = SafeU * 5.5f - AbsV * 1.45f;
					const float LatDist = std::fabs(LatCoord - std::round(LatCoord));
					const float LatVein = (1.0f - SmoothStep(0.02f, 0.09f, LatDist)) * SmoothStep(0.08f, 0.25f, SafeU) * (1.0f - SmoothStep(0.85f, 1.0f, AbsV / std::max(HalfWidth, 0.05f)));
					const float MidVein = 1.0f - SmoothStep(0.0f, MidribWidth, AbsV);
					VeinStrength = std::max(MidVein, LatVein * 0.65f);
					VeinHeight = MidVein * 0.35f + LatVein * 0.16f;
					break;
				}
				case ELeafOutlineKind::MaplePalmate:
				{
					// Lush iconic 5-lobe Japanese Maple palmate star centered at U=0.34 (zero detached tips!)
					const float PX = (U - 0.34f) * 1.52f;
					const float PY = CurvedV * 1.04f;
					const float R = std::sqrt(PX * PX + PY * PY);
					if (R > 1.15f || PX < -0.52f)
					{
						return false;
					}
					const float Ang = std::atan2(PY, PX);
					static constexpr float LobeAngles[5] = {0.0f, 0.86f, -0.86f, 1.72f, -1.72f};
					static constexpr float LobeLengths[5] = {1.06f, 0.92f, 0.92f, 0.64f, 0.64f};
					static constexpr float LobeWidths[5] = {0.48f, 0.44f, 0.44f, 0.40f, 0.40f};
					float MaxR = 0.30f;
					float BestVein = 0.0f;
					for (int32_t L = 0; L < 5; ++L)
					{
						float DA = std::fabs(Ang - LobeAngles[L]);
						if (DA > Pi) DA = TwoPi - DA;
						const float NormA = DA / LobeWidths[L];
						if (NormA < 1.0f)
						{
							const float TipSharp = std::pow(std::max(0.0f, 1.0f - NormA * NormA), 1.15f);
							const float Teeth = 1.0f + 0.065f * std::sin(R * 34.0f + static_cast<float>(L) * 1.7f) * SmoothStep(0.25f, 0.82f, R) * (1.0f - SmoothStep(0.82f, 0.98f, R));
							const float LobeR = LobeLengths[L] * TipSharp * Teeth;
							MaxR = std::max(MaxR, LobeR);
						}
						const float VeinMask = (1.0f - SmoothStep(0.015f, 0.060f, DA)) * (1.0f - SmoothStep(LobeLengths[L] * 0.78f, LobeLengths[L] * 0.96f, R));
						BestVein = std::max(BestVein, VeinMask);
					}
					if (R > MaxR)
					{
						return false;
					}
					const float Edge01 = Saturate(R / std::max(MaxR, 0.05f));
					const float MicroGrain = Noise3D(Vec3(SafeU * 26.0f, V * 26.0f, static_cast<float>(Desc.Seed % 97u)), Desc.Seed);
					Vec3 LeafCol(
						Lerp(0.86f, 0.98f, Edge01) + 0.06f * MicroGrain + Desc.HueShift * 0.08f,
						Lerp(0.84f, 0.78f, Edge01) + 0.05f * MicroGrain - Desc.HueShift * 0.05f,
						Lerp(0.76f, 0.68f, Edge01) + 0.03f * MicroGrain);
					LeafCol = Vec3::Lerp(LeafCol, Vec3(1.06f, 0.94f, 0.74f), BestVein * 0.30f);
					OutColor = LeafCol * Desc.BrightnessJitter;
					OutLocalNormal = Vec3(
						-0.18f * PX + 0.14f * std::sin(Ang * 5.0f) * Edge01,
						-0.22f * PY + Desc.RollTilt * 0.25f,
						1.0f).Normalized();
					OutSSS = Lerp(0.92f, 0.28f, BestVein);
					OutAO = Lerp(0.76f, 1.0f, SmoothStep(0.0f, 0.45f, R));
					OutRough = Lerp(Desc.RoughnessBase, 0.62f, BestVein);
					OutLeafMask = 1.0f;
					return true;
				}
				case ELeafOutlineKind::WillowLanceolate:
				{
					HalfWidth = std::pow(SafeSinU, 0.85f) * (1.10f - 0.36f * SafeU);
					MidribWidth = Lerp(0.08f, 0.022f, SafeU);
					const float MidVein = 1.0f - SmoothStep(0.0f, MidribWidth, AbsV);
					VeinStrength = MidVein;
					VeinHeight = MidVein * 0.26f;
					break;
				}
				case ELeafOutlineKind::BirchSerrated:
				{
					const float BaseEnv = (SafeU < 0.35f)
						? std::pow(std::max(0.0f, SafeU / 0.35f), 0.62f)
						: std::pow(std::max(0.0f, (1.0f - SafeU) / 0.65f), 0.92f);
					const float Teeth = 1.0f + 0.11f * std::fabs(std::sin(SafeU * Pi * 9.5f)) * SmoothStep(0.14f, 0.25f, SafeU) * (1.0f - SmoothStep(0.86f, 0.98f, SafeU));
					HalfWidth = BaseEnv * Teeth;
					MidribWidth = Lerp(0.06f, 0.015f, SafeU);
					const float LatCoord = SafeU * 7.5f - AbsV * 2.2f;
					const float LatDist = std::fabs(LatCoord - std::round(LatCoord));
					const float LatVein = (1.0f - SmoothStep(0.02f, 0.085f, LatDist)) * SmoothStep(0.08f, 0.20f, SafeU);
					const float MidVein = 1.0f - SmoothStep(0.0f, MidribWidth, AbsV);
					VeinStrength = std::max(MidVein, LatVein * 0.70f);
					VeinHeight = MidVein * 0.34f + LatVein * 0.20f;
					break;
				}
				case ELeafOutlineKind::BanyanElliptic:
				{
					const float BaseEnv = std::pow(SafeSinU, 0.68f);
					const float DripTip = (SafeU > 0.82f) ? Lerp(1.0f, 0.45f, SmoothStep(0.82f, 0.96f, SafeU)) : 1.0f;
					HalfWidth = BaseEnv * DripTip;
					MidribWidth = Lerp(0.065f, 0.016f, SafeU);
					const float LatCoord = SafeU * 6.0f - AbsV * 1.4f;
					const float LatDist = std::fabs(LatCoord - std::round(LatCoord));
					const float LatVein = (1.0f - SmoothStep(0.015f, 0.065f, LatDist)) * SmoothStep(0.10f, 0.25f, SafeU);
					const float MidVein = 1.0f - SmoothStep(0.0f, MidribWidth, AbsV);
					VeinStrength = std::max(MidVein, LatVein * 0.50f);
					VeinHeight = MidVein * 0.38f + LatVein * 0.14f;
					break;
				}
				case ELeafOutlineKind::CherryLeaf:
				{
					const float BaseEnv = std::pow(SafeSinU, 0.78f);
					const float Teeth = 1.0f + 0.08f * std::sin(SafeU * Pi * 14.0f) * SmoothStep(0.10f, 0.88f, SafeU);
					HalfWidth = BaseEnv * Teeth;
					MidribWidth = Lerp(0.06f, 0.015f, SafeU);
					const float MidVein = 1.0f - SmoothStep(0.0f, MidribWidth, AbsV);
					VeinStrength = MidVein;
					VeinHeight = MidVein * 0.28f;
					break;
				}
				case ELeafOutlineKind::PineNeedle:
				case ELeafOutlineKind::SpruceNeedle:
				{
					// Crisp straight/gently arched conifer needle tapering sharply at tip
					HalfWidth = (U < 0.82f) ? (0.95f - 0.15f * U) : std::max(0.0f, (1.0f - U) / 0.18f);
					if (AbsV > HalfWidth)
					{
						return false;
					}
					const float Side = Clamp(CurvedV / std::max(HalfWidth, 0.05f), -1.0f, 1.0f);
					const float NZ = std::sqrt(std::max(0.10f, 1.0f - Side * Side * 0.75f));
					OutLocalNormal = Vec3(-0.08f * U, Side * 0.78f, NZ).Normalized();

					// Dark woody sheath near needle base (U < 0.10), vibrant luminous needle shaft + faint silver-glaucous center line
					const float BaseSheath = 1.0f - SmoothStep(0.03f, 0.12f, U);
					const float TipGlow = SmoothStep(0.55f, 0.98f, U);
					const float StomataBand = 1.0f - SmoothStep(0.0f, 0.35f, std::fabs(Side));
					Vec3 NeedleCol(
						Lerp(0.72f, 0.92f, TipGlow) + (Desc.Kind == ELeafOutlineKind::SpruceNeedle ? 0.08f * StomataBand : 0.0f),
						Lerp(0.84f, 1.02f, TipGlow) + 0.05f * StomataBand,
						Lerp(0.66f, 0.78f, TipGlow) + (Desc.Kind == ELeafOutlineKind::SpruceNeedle ? 0.14f * StomataBand : 0.0f));
					NeedleCol = Vec3::Lerp(NeedleCol, Vec3(0.32f, 0.24f, 0.14f), BaseSheath * 0.75f);
					OutColor = NeedleCol * Desc.BrightnessJitter;
					OutSSS = Lerp(0.68f, 0.22f, BaseSheath);
					OutAO = Lerp(0.58f, 1.0f, SmoothStep(0.0f, 0.30f, U));
					OutRough = Lerp(Desc.RoughnessBase, 0.72f, BaseSheath);
					OutLeafMask = 1.0f - BaseSheath * 0.6f;
					return true;
				}
				default:
					break;
			}

			if (AbsV > HalfWidth)
			{
				return false;
			}

			// Broadleaf surface shading: V-fold across midrib, curved cup along length, lateral vein bumps
			const float NormV = CurvedV / std::max(HalfWidth, 0.05f); // [-1, 1]
			const float SignV = (CurvedV >= 0.0f) ? 1.0f : -1.0f;
			const float MicroGrain = Noise3D(Vec3(U * 24.0f, V * 18.0f, static_cast<float>(Desc.Seed % 89u)), Desc.Seed);

			// Sculpted normal: gentle midrib V-crease + vein ribs + longitudinal arch
			const float Nx = -0.22f * (U - 0.38f) + VeinHeight * 0.45f * std::cos(U * 14.0f);
			const float Ny = SignV * 0.26f + NormV * 0.14f + Desc.RollTilt * 0.22f;
			OutLocalNormal = Vec3(Nx, Ny, 1.0f).Normalized();

			// High-detail neutral-bright chlorophyll base (designed to multiply smoothly with SeasonalLeafColor!)
			const float EdgeGrad = SmoothStep(0.45f, 1.0f, std::fabs(NormV));
			const float BaseDark = 1.0f - SmoothStep(0.0f, 0.25f, U);
			Vec3 LeafCol(
				Lerp(0.84f, 0.76f, EdgeGrad) + 0.08f * MicroGrain + Desc.HueShift * 0.09f,
				Lerp(0.95f, 0.84f, EdgeGrad) + 0.07f * MicroGrain - Desc.HueShift * 0.04f,
				Lerp(0.76f, 0.64f, EdgeGrad) + 0.04f * MicroGrain);

			// Pale luminous midrib & lateral veins
			const Vec3 VeinTint(1.08f, 1.10f, 0.82f);
			LeafCol = Vec3::Lerp(LeafCol, VeinTint, VeinStrength * 0.34f);

			// Cherry young leaves on Sakura sprig should subtly contrast against pink blossoms
			if (Desc.Kind == ELeafOutlineKind::CherryLeaf)
			{
				LeafCol = Vec3(0.42f, 0.68f, 0.32f) * (0.90f + 0.14f * MicroGrain);
			}

			OutColor = LeafCol * (1.0f - 0.14f * BaseDark) * Desc.BrightnessJitter;
			OutSSS = Lerp(0.92f, 0.24f, VeinStrength);
			OutAO = Lerp(0.74f, 1.0f, SmoothStep(0.0f, 0.32f, U)) * (1.0f - 0.12f * VeinStrength);
			OutRough = Lerp(Desc.RoughnessBase, 0.68f, VeinStrength);
			OutLeafMask = 1.0f;
			return true;
		}

		/** Rasterize one botanical leaf/needle/blossom into FSprigCanvas using tight AABB + 2x2 MSAA */
		void DrawBotanicalLeaf(FSprigCanvas& Canvas, const FLeafDrawDesc& Desc)
		{
			const Vec2 Dir = (Desc.DirUV.Length() > Epsilon) ? (Desc.DirUV / Desc.DirUV.Length()) : Vec2(0.0f, -1.0f);
			const Vec2 Perp(-Dir.Y, Dir.X);

			// Tight conservative AABB around leaf
			const float HalfW = Desc.WidthUV * 0.56f + std::fabs(Desc.CurveAmount) * Desc.WidthUV * 0.5f;
			const float BackPad = Desc.LengthUV * 0.12f;
			const float FrontPad = Desc.LengthUV * 1.08f;

			const Vec2 Corners[4] = {
				Desc.BaseUV - Dir * BackPad - Perp * HalfW,
				Desc.BaseUV - Dir * BackPad + Perp * HalfW,
				Desc.BaseUV + Dir * FrontPad - Perp * HalfW,
				Desc.BaseUV + Dir * FrontPad + Perp * HalfW
			};

			float MinU = 1.0f, MaxU = 0.0f, MinV = 1.0f, MaxV = 0.0f;
			for (const Vec2& C : Corners)
			{
				MinU = std::min(MinU, C.X);
				MaxU = std::max(MaxU, C.X);
				MinV = std::min(MinV, C.Y);
				MaxV = std::max(MaxV, C.Y);
			}

			const int32_t MinX = std::max(0, static_cast<int32_t>(std::floor(MinU * static_cast<float>(Canvas.W))) - 1);
			const int32_t MaxX = std::min(Canvas.W - 1, static_cast<int32_t>(std::ceil(MaxU * static_cast<float>(Canvas.W))) + 1);
			const int32_t MinY = std::max(0, static_cast<int32_t>(std::floor(MinV * static_cast<float>(Canvas.H))) - 1);
			const int32_t MaxY = std::min(Canvas.H - 1, static_cast<int32_t>(std::ceil(MaxV * static_cast<float>(Canvas.H))) + 1);

			if (MinX > MaxX || MinY > MaxY)
			{
				return;
			}

			// Cast soft depth shadow onto underlying leaves before drawing foreground leaf
			if (Desc.Kind != ELeafOutlineKind::PineNeedle && Desc.Kind != ELeafOutlineKind::SpruceNeedle)
			{
				const Vec2 CenterUV = Desc.BaseUV + Dir * (Desc.LengthUV * 0.48f);
				Canvas.ApplySoftShadowCircle(CenterUV.X, CenterUV.Y, std::max(Desc.LengthUV, Desc.WidthUV) * 0.45f, 0.20f, Desc.LayerDepth);
			}

			const float InvW = 1.0f / static_cast<float>(Canvas.W);
			const float InvH = 1.0f / static_cast<float>(Canvas.H);
			const float InvLen = 1.0f / std::max(Desc.LengthUV, 1e-4f);
			const float InvHalfW = 1.0f / std::max(Desc.WidthUV * 0.5f, 1e-4f);

			for (int32_t Y = MinY; Y <= MaxY; ++Y)
			{
				for (int32_t X = MinX; X <= MaxX; ++X)
				{
					float Cov = 0.0f;
					Vec3 ColSum(0.0f);
					Vec3 NormSum(0.0f);
					float SSSSum = 0.0f;
					float AOSum = 0.0f;
					float RoughSum = 0.0f;
					float MaskSum = 0.0f;

					for (int32_t sy = 0; sy < 2; ++sy)
					{
						for (int32_t sx = 0; sx < 2; ++sx)
						{
							const Vec2 P(
								(static_cast<float>(X) + (sx == 0 ? 0.25f : 0.75f)) * InvW,
								(static_cast<float>(Y) + (sy == 0 ? 0.25f : 0.75f)) * InvH);
							const Vec2 Rel = P - Desc.BaseUV;
							const float LocalU = (Rel.X * Dir.X + Rel.Y * Dir.Y) * InvLen;
							const float LocalV = (Rel.X * Perp.X + Rel.Y * Perp.Y) * InvHalfW;

							Vec3 SCol, SLocalN;
							float SSSS = 0.0f, SAO = 1.0f, SRough = 0.5f, SMask = 1.0f;
							if (EvaluateLeafLocal(Desc, LocalU, LocalV, SCol, SLocalN, SSSS, SAO, SRough, SMask))
							{
								// Rotate local leaf normal (X along Dir, Y along Perp) into texture UV tangent space!
								const Vec3 TexNorm(
									SLocalN.X * Dir.X + SLocalN.Y * Perp.X,
									SLocalN.X * Dir.Y + SLocalN.Y * Perp.Y,
									SLocalN.Z);
								Cov += 0.25f;
								ColSum += SCol;
								NormSum += TexNorm.Normalized();
								SSSSum += SSSS;
								AOSum += SAO;
								RoughSum += SRough;
								MaskSum += SMask;
							}
						}
					}

					if (Cov > 0.01f)
					{
						const float InvCnt = 1.0f / (Cov * 4.0f);
						Canvas.BlendPixel(
							X,
							Y,
							Cov,
							Desc.LayerDepth,
							ColSum * InvCnt,
							(NormSum * InvCnt).Normalized(Vec3(0.0f, 0.0f, 1.0f)),
							SSSSum * InvCnt,
							AOSum * InvCnt,
							RoughSum * InvCnt,
							MaskSum * InvCnt);
					}
				}
			}
		}

		/** Multi-pass border dilation so mipmaps never bleed black background around alpha edges */
		void DilateRGBA8Channels(
			std::vector<uint8_t>& BaseColorOpacity,
			std::vector<uint8_t>& NormalSSS,
			std::vector<uint8_t>& RoughAO,
			int32_t W,
			int32_t H,
			int32_t Passes)
		{
			const size_t Count = static_cast<size_t>(W) * static_cast<size_t>(H);
			std::vector<uint8_t> Valid(Count, 0u);
			for (size_t i = 0; i < Count; ++i)
			{
				Valid[i] = (BaseColorOpacity[i * 4u + 3u] >= 24u) ? 1u : 0u;
			}

			std::vector<uint8_t> NextBC = BaseColorOpacity;
			std::vector<uint8_t> NextNS = NormalSSS;
			std::vector<uint8_t> NextRA = RoughAO;
			std::vector<uint8_t> NextValid = Valid;

			for (int32_t Pass = 0; Pass < Passes; ++Pass)
			{
				bool bAnyChanged = false;
				for (int32_t Y = 0; Y < H; ++Y)
				{
					for (int32_t X = 0; X < W; ++X)
					{
						const size_t Idx = static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X);
						if (Valid[Idx] != 0u)
						{
							continue;
						}
						int32_t SumBC[3] = {0, 0, 0};
						int32_t SumNS[4] = {0, 0, 0, 0};
						int32_t SumRA[3] = {0, 0, 0};
						int32_t Cnt = 0;

						for (int32_t DY = -1; DY <= 1; ++DY)
						{
							const int32_t NY = Y + DY;
							if (NY < 0 || NY >= H) continue;
							for (int32_t DX = -1; DX <= 1; ++DX)
							{
								const int32_t NX = X + DX;
								if (NX < 0 || NX >= W || (DX == 0 && DY == 0)) continue;
								const size_t NIdx = static_cast<size_t>(NY) * static_cast<size_t>(W) + static_cast<size_t>(NX);
								if (Valid[NIdx] != 0u)
								{
									for (int32_t c = 0; c < 3; ++c) SumBC[c] += BaseColorOpacity[NIdx * 4u + static_cast<size_t>(c)];
									for (int32_t c = 0; c < 4; ++c) SumNS[c] += NormalSSS[NIdx * 4u + static_cast<size_t>(c)];
									for (int32_t c = 0; c < 3; ++c) SumRA[c] += RoughAO[NIdx * 4u + static_cast<size_t>(c)];
									++Cnt;
								}
							}
						}

						if (Cnt > 0)
						{
							for (int32_t c = 0; c < 3; ++c) NextBC[Idx * 4u + static_cast<size_t>(c)] = static_cast<uint8_t>(SumBC[c] / Cnt);
							for (int32_t c = 0; c < 4; ++c) NextNS[Idx * 4u + static_cast<size_t>(c)] = static_cast<uint8_t>(SumNS[c] / Cnt);
							for (int32_t c = 0; c < 3; ++c) NextRA[Idx * 4u + static_cast<size_t>(c)] = static_cast<uint8_t>(SumRA[c] / Cnt);
							NextValid[Idx] = 1u;
							bAnyChanged = true;
						}
					}
				}
				BaseColorOpacity.swap(NextBC);
				NormalSSS.swap(NextNS);
				RoughAO.swap(NextRA);
				Valid.swap(NextValid);
				NextBC = BaseColorOpacity;
				NextNS = NormalSSS;
				NextRA = RoughAO;
				NextValid = Valid;
				if (!bAnyChanged)
				{
					break;
				}
			}
		}

		Vec2 Rotate2D(const Vec2& V, float AngleRad)
		{
			const float C = std::cos(AngleRad);
			const float S = std::sin(AngleRad);
			return Vec2(V.X * C - V.Y * S, V.X * S + V.Y * C);
		}
	} // namespace

	uint8_t FBotanicalTextureSynthesizer::LinearToSRGBByte(float Linear)
	{
		const float C = Saturate(Linear);
		const float S = (C <= 0.0031308f)
			? (C * 12.92f)
			: (1.055f * std::pow(C, 1.0f / 2.4f) - 0.055f);
		return FloatToByte(S);
	}

	float FBotanicalTextureSynthesizer::SRGBByteToLinear(uint8_t Byte)
	{
		const float S = ByteToFloat(Byte);
		return (S <= 0.04045f)
			? (S / 12.92f)
			: std::pow((S + 0.055f) / 1.055f, 2.4f);
	}

	Vec4 FBotanicalTextureSynthesizer::SampleRGBA8Bilinear(
		const std::vector<uint8_t>& Data,
		int32_t W,
		int32_t H,
		float U,
		float V,
		bool bWrap)
	{
		if (W <= 0 || H <= 0 || Data.size() < static_cast<size_t>(W) * static_cast<size_t>(H) * 4u)
		{
			return Vec4(1.0f, 1.0f, 1.0f, 1.0f);
		}

		float SU = bWrap ? (U - std::floor(U)) : Saturate(U);
		float SV = bWrap ? (V - std::floor(V)) : Saturate(V);

		const float FX = SU * static_cast<float>(W) - 0.5f;
		const float FY = SV * static_cast<float>(H) - 0.5f;

		int32_t X0 = static_cast<int32_t>(std::floor(FX));
		int32_t Y0 = static_cast<int32_t>(std::floor(FY));
		const float TX = FX - static_cast<float>(X0);
		const float TY = FY - static_cast<float>(Y0);

		int32_t X1 = X0 + 1;
		int32_t Y1 = Y0 + 1;

		if (bWrap)
		{
			X0 = WrapMod(X0, W);
			X1 = WrapMod(X1, W);
			Y0 = WrapMod(Y0, H);
			Y1 = WrapMod(Y1, H);
		}
		else
		{
			X0 = std::max(0, std::min(W - 1, X0));
			X1 = std::max(0, std::min(W - 1, X1));
			Y0 = std::max(0, std::min(H - 1, Y0));
			Y1 = std::max(0, std::min(H - 1, Y1));
		}

		auto Load = [&](int32_t X, int32_t Y) -> Vec4
		{
			const size_t Idx = (static_cast<size_t>(Y) * static_cast<size_t>(W) + static_cast<size_t>(X)) * 4u;
			return Vec4(
				ByteToFloat(Data[Idx + 0u]),
				ByteToFloat(Data[Idx + 1u]),
				ByteToFloat(Data[Idx + 2u]),
				ByteToFloat(Data[Idx + 3u]));
		};

		const Vec4 C00 = Load(X0, Y0);
		const Vec4 C10 = Load(X1, Y0);
		const Vec4 C01 = Load(X0, Y1);
		const Vec4 C11 = Load(X1, Y1);

		auto Lerp4 = [](const Vec4& A, const Vec4& B, float T) -> Vec4
		{
			return Vec4(
				Lerp(A.X, B.X, T),
				Lerp(A.Y, B.Y, T),
				Lerp(A.Z, B.Z, T),
				Lerp(A.W, B.W, T));
		};

		return Lerp4(Lerp4(C00, C10, TX), Lerp4(C01, C11, TX), TY);
	}

	Vec3 FBotanicalTextureSynthesizer::GetBarkStyleReferenceColor(EBarkTextureStyle Style)
	{
		switch (Style)
		{
			case EBarkTextureStyle::FissuredBroadleaf: return Vec3(0.135f, 0.104f, 0.079f);
			case EBarkTextureStyle::PlatedConifer:     return Vec3(0.227f, 0.133f, 0.102f);
			case EBarkTextureStyle::PeelingBirch:      return Vec3(0.599f, 0.562f, 0.500f);
			case EBarkTextureStyle::FibrousAncient:    return Vec3(0.189f, 0.145f, 0.097f);
			case EBarkTextureStyle::CherryLenticel:    return Vec3(0.123f, 0.066f, 0.048f);
			case EBarkTextureStyle::SmoothMaple:       return Vec3(0.229f, 0.193f, 0.139f);
			case EBarkTextureStyle::ScalySpruce:       return Vec3(0.164f, 0.119f, 0.100f);
			case EBarkTextureStyle::RopeyWillow:        return Vec3(0.118f, 0.094f, 0.066f);
			case EBarkTextureStyle::WeatheredDeadwood:  return Vec3(0.355f, 0.310f, 0.273f);
			case EBarkTextureStyle::GinkgoRidged:       return Vec3(0.137f, 0.119f, 0.091f);
			case EBarkTextureStyle::CypressShreddy:     return Vec3(0.173f, 0.136f, 0.104f);
			case EBarkTextureStyle::AcaciaCracked:      return Vec3(0.060f, 0.043f, 0.030f);
			case EBarkTextureStyle::PalmRinged:         return Vec3(0.179f, 0.139f, 0.096f);
			case EBarkTextureStyle::BaobabSmoothBottle: return Vec3(0.246f, 0.204f, 0.165f);
			case EBarkTextureStyle::RedwoodCinnamon:    return Vec3(0.184f, 0.039f, 0.017f);
			default:                                    return Vec3(0.135f, 0.104f, 0.079f);
		}
	}

	FPBRBarkTextureSet FBotanicalTextureSynthesizer::SynthesizeBarkTextures(
		EBarkTextureStyle Style,
		int32_t Resolution,
		uint32_t Seed)
	{
		const int32_t Res = std::max(64, std::min(2048, Resolution));
		FPBRBarkTextureSet Out;
		Out.Width = Res;
		Out.Height = Res;
		const size_t Count = static_cast<size_t>(Res) * static_cast<size_t>(Res);
		Out.AlbedoRGBA8.resize(Count * 4u);
		Out.NormalRGBA8.resize(Count * 4u);
		Out.ORMRGBA8.resize(Count * 4u);

		std::vector<float> HeightField(Count, 0.5f);
		const float InvRes = 1.0f / static_cast<float>(Res);
		float NormalStrength = 4.2f;

		for (int32_t Y = 0; Y < Res; ++Y)
		{
			const float V = static_cast<float>(Y) * InvRes;
			for (int32_t X = 0; X < Res; ++X)
			{
				const float U = static_cast<float>(X) * InvRes;
				const size_t Idx = static_cast<size_t>(Y) * static_cast<size_t>(Res) + static_cast<size_t>(X);

				// Strictly periodic domain warp for organic, non-repeating bark grain
				const float WarpU = (PeriodicFbm2D(U, V, 4, 2, 3, Seed + 17u) - 0.5f) * 0.085f;
				const float WarpV = (PeriodicFbm2D(U, V, 3, 3, 3, Seed + 43u) - 0.5f) * 0.055f;
				const float WU = U + WarpU;
				const float WV = V + WarpV;

				float H = 0.5f;
				float Rough = 0.86f;
				float AO = 0.85f;
				Vec3 Col(0.12f, 0.09f, 0.07f);

				switch (Style)
				{
					case EBarkTextureStyle::FissuredBroadleaf:
					case EBarkTextureStyle::SmoothMaple:
					case EBarkTextureStyle::CherryLenticel:
					case EBarkTextureStyle::GinkgoRidged:
					case EBarkTextureStyle::AcaciaCracked:
					case EBarkTextureStyle::BaobabSmoothBottle:
					{
						// Crisp high-frequency vertical fissured oak / maple bark plates + fine woody fibers + subtle lichen specks
						NormalStrength = 5.6f;
						const float MacroFurrow = PeriodicRidgedFbm2D(WU, WV, 18, 4, 4, Seed + 101u);
						const float PlateSplit = PeriodicRidgedFbm2D(WU + 0.13f, WV, 36, 8, 3, Seed + 211u);
						const float MicroFiber = PeriodicRidgedFbm2D(WU, WV, 72, 16, 3, Seed + 307u);
						const float CrossCrack = PeriodicRidgedFbm2D(U, V, 8, 22, 2, Seed + 409u);

						const float FissureRaw = MacroFurrow * 0.56f + PlateSplit * 0.28f + MicroFiber * 0.16f;
						const float RidgePlateau = SmoothStep(0.20f, 0.70f, FissureRaw);
						const float CrossDip = 1.0f - 0.18f * (1.0f - SmoothStep(0.0f, 0.25f, CrossCrack));
						H = Saturate(RidgePlateau * CrossDip * 0.80f + MicroFiber * 0.20f);

						const Vec3 DeepCreviceCol(0.032f, 0.024f, 0.019f);
						const Vec3 MidBarkCol(0.115f, 0.088f, 0.066f);
						const Vec3 WeatheredRidgeCol(0.195f, 0.162f, 0.132f);
						Col = Vec3::Lerp(DeepCreviceCol, MidBarkCol, SmoothStep(0.10f, 0.52f, H));
						Col = Vec3::Lerp(Col, WeatheredRidgeCol, SmoothStep(0.55f, 0.92f, H) * (0.55f + 0.45f * MicroFiber));

						const float LichenNoise = PeriodicFbm2D(U, V, 12, 12, 4, Seed + 523u);
						const float LichenMask = SmoothStep(0.67f, 0.79f, LichenNoise) * SmoothStep(0.55f, 0.80f, H);
						Col = Vec3::Lerp(Col, Vec3(0.22f, 0.25f, 0.19f), LichenMask * 0.36f);

						AO = Lerp(0.26f, 1.0f, SmoothStep(0.05f, 0.62f, H));
						Rough = Lerp(0.95f, 0.78f, SmoothStep(0.20f, 0.88f, H)) - 0.05f * MicroFiber;
						break;
					}
					case EBarkTextureStyle::PlatedConifer:
					case EBarkTextureStyle::ScalySpruce:
					{
						// Photorealistic fine-scale flaky reddish-brown / slate-gray pine & alpine spruce bark plates
						NormalStrength = 5.2f;
						const float PineWarpU = WU + (PeriodicFbm2D(U, V, 8, 6, 3, Seed + 587u) - 0.5f) * 0.055f;
						float F1 = 0.0f, F2 = 0.0f, CellHash = 0.5f;
						PeriodicVoronoi2D(PineWarpU, WV, 16, 9, Seed + 601u, F1, F2, CellHash);
						const float PlateBorder = SmoothStep(0.025f, 0.18f, F2 - F1);

						float SubF1 = 0.0f, SubF2 = 0.0f, SubHash = 0.5f;
						PeriodicVoronoi2D(PineWarpU + 0.27f, WV + 0.11f, 32, 16, Seed + 709u, SubF1, SubF2, SubHash);
						const float SubScale = SmoothStep(0.025f, 0.14f, SubF2 - SubF1);

						const float FineFiber = PeriodicRidgedFbm2D(PineWarpU, WV, 64, 24, 3, Seed + 811u);
						const float PlateTilt = Clamp(0.76f + 0.24f * (CellHash - 0.5f), 0.58f, 1.0f);
						H = Saturate(PlateBorder * (0.68f + 0.20f * SubScale) * PlateTilt + FineFiber * 0.16f);

						const Vec3 DarkCrack(0.035f, 0.022f, 0.018f);
						const Vec3 RedCinnamonPlate(0.175f, 0.095f, 0.062f);
						const Vec3 SlateWeatheredPlate(0.115f, 0.098f, 0.088f);
						const Vec3 PlateCol = Vec3::Lerp(RedCinnamonPlate, SlateWeatheredPlate, SmoothStep(0.24f, 0.78f, CellHash));

						Col = Vec3::Lerp(DarkCrack, PlateCol, SmoothStep(0.06f, 0.42f, PlateBorder));
						Col = Col * (0.80f + 0.36f * FineFiber);
						Col = Vec3::Lerp(Col * 0.64f, Col, SmoothStep(0.05f, 0.35f, SubScale));

						AO = Lerp(0.28f, 1.0f, SmoothStep(0.05f, 0.55f, PlateBorder * 0.72f + SubScale * 0.28f));
						Rough = Lerp(0.94f, 0.76f, H) + 0.05f * (CellHash - 0.5f);
						break;
					}
					case EBarkTextureStyle::PeelingBirch:
					{
						// Authentic Silver Birch: chalk-white papery bark, subtle creamy-peach bands, sharp horizontal black lenticels & knots!
						NormalStrength = 2.6f;
						const float HorizontalBand = PeriodicFbm2D(U, V + WarpV * 0.25f, 2, 16, 4, Seed + 907u);
						const float PaperyGrain = PeriodicFbm2D(U, V, 16, 64, 3, Seed + 971u);
						// Sharp horizontal lenticel dashes (stretched strongly along U, thin along V)
						const float LenticelRaw = PeriodicNoise2D(U + WarpU * 0.2f, V, 8, 96, Seed + 1013u);
						const float LenticelMod = PeriodicNoise2D(U, V, 24, 32, Seed + 1061u);
						const float LenticelMask = SmoothStep(0.74f, 0.86f, LenticelRaw * 0.65f + LenticelMod * 0.35f);

						// Occasional dark rough triangular birch bark knots / eyes
						float KnotF1 = 0.0f, KnotF2 = 0.0f, KnotHash = 0.0f;
						PeriodicVoronoi2D(U, V, 3, 4, Seed + 1117u, KnotF1, KnotF2, KnotHash);
						const float KnotActive = (KnotHash > 0.74f) ? 1.0f : 0.0f;
						const float KnotMask = KnotActive * (1.0f - SmoothStep(0.06f, 0.21f, KnotF1 + (PaperyGrain - 0.5f) * 0.06f));

						// Subtle peeling curl flap edge
						const float PeelEdge = SmoothStep(0.68f, 0.76f, HorizontalBand) * (1.0f - SmoothStep(0.76f, 0.82f, HorizontalBand));

						H = Saturate(0.74f + 0.14f * PaperyGrain - 0.28f * LenticelMask - 0.52f * KnotMask + 0.14f * PeelEdge);

						const Vec3 ChalkWhite(0.66f, 0.64f, 0.60f);
						const Vec3 WarmCreamInner(0.46f, 0.36f, 0.27f);
						const Vec3 CharcoalLenticel(0.045f, 0.038f, 0.035f);
						const Vec3 DarkKnot(0.032f, 0.028f, 0.026f);

						Col = Vec3::Lerp(ChalkWhite, WarmCreamInner, SmoothStep(0.58f, 0.84f, HorizontalBand) * 0.45f);
						Col = Col * (0.90f + 0.18f * PaperyGrain);
						Col = Vec3::Lerp(Col, CharcoalLenticel, LenticelMask * 0.90f);
						Col = Vec3::Lerp(Col, DarkKnot, KnotMask * 0.94f);

						AO = Lerp(1.0f, 0.32f, Saturate(LenticelMask * 0.45f + KnotMask * 0.85f));
						Rough = Lerp(0.62f, 0.92f, Saturate(LenticelMask * 0.6f + KnotMask * 0.9f + (1.0f - PaperyGrain) * 0.25f));
						break;
					}
					case EBarkTextureStyle::FibrousAncient:
					case EBarkTextureStyle::RopeyWillow:
					case EBarkTextureStyle::WeatheredDeadwood:
					case EBarkTextureStyle::CypressShreddy:
					case EBarkTextureStyle::PalmRinged:
					case EBarkTextureStyle::RedwoodCinnamon:
					{
						// Sinuous twisted fibrous flutes for ancient Banyan, Weeping Willow, and weathered Deadwood
						NormalStrength = 4.6f;
						const float TwistU = U + 0.07f * std::sin(V * TwoPi * 2.0f) + WarpU * 1.35f;
						const float LongFlute = PeriodicRidgedFbm2D(TwistU, WV, 16, 2, 4, Seed + 1201u);
						const float FineStrand = PeriodicRidgedFbm2D(TwistU, WV, 48, 8, 3, Seed + 1303u);
						const float MacroWeave = PeriodicFbm2D(TwistU, WV, 6, 4, 3, Seed + 1409u);

						H = Saturate(LongFlute * 0.56f + FineStrand * 0.30f + MacroWeave * 0.14f);

						const Vec3 DeepGroove(0.038f, 0.032f, 0.026f);
						const Vec3 FibrousMid(0.135f, 0.115f, 0.092f);
						const Vec3 SunBleachedCrest(0.235f, 0.212f, 0.184f);

						Col = Vec3::Lerp(DeepGroove, FibrousMid, SmoothStep(0.12f, 0.58f, H));
						Col = Vec3::Lerp(Col, SunBleachedCrest, SmoothStep(0.62f, 0.94f, H));

						AO = Lerp(0.28f, 1.0f, SmoothStep(0.08f, 0.65f, H));
						Rough = Lerp(0.94f, 0.76f, H);
						break;
					}
				}

				HeightField[Idx] = H;
				Out.AlbedoRGBA8[Idx * 4u + 0u] = LinearToSRGBByte(Col.X);
				Out.AlbedoRGBA8[Idx * 4u + 1u] = LinearToSRGBByte(Col.Y);
				Out.AlbedoRGBA8[Idx * 4u + 2u] = LinearToSRGBByte(Col.Z);
				Out.AlbedoRGBA8[Idx * 4u + 3u] = 255u;

				Out.ORMRGBA8[Idx * 4u + 0u] = FloatToByte(AO);
				Out.ORMRGBA8[Idx * 4u + 1u] = FloatToByte(Clamp(Rough, 0.35f, 0.98f));
				Out.ORMRGBA8[Idx * 4u + 2u] = FloatToByte(H);
				Out.ORMRGBA8[Idx * 4u + 3u] = 255u;
			}
		}

		// Compute strictly periodic Sobel tangent-space normal map from HeightField
		const float ResScale = static_cast<float>(Res) / 512.0f;
		const float GradScale = NormalStrength * ResScale * 0.5f;
		for (int32_t Y = 0; Y < Res; ++Y)
		{
			const int32_t YM = (Y - 1 + Res) % Res;
			const int32_t YP = (Y + 1) % Res;
			for (int32_t X = 0; X < Res; ++X)
			{
				const int32_t XM = (X - 1 + Res) % Res;
				const int32_t XP = (X + 1) % Res;

				const float H00 = HeightField[static_cast<size_t>(YM) * static_cast<size_t>(Res) + static_cast<size_t>(XM)];
				const float H10 = HeightField[static_cast<size_t>(YM) * static_cast<size_t>(Res) + static_cast<size_t>(X)];
				const float H20 = HeightField[static_cast<size_t>(YM) * static_cast<size_t>(Res) + static_cast<size_t>(XP)];
				const float H01 = HeightField[static_cast<size_t>(Y) * static_cast<size_t>(Res) + static_cast<size_t>(XM)];
				const float H21 = HeightField[static_cast<size_t>(Y) * static_cast<size_t>(Res) + static_cast<size_t>(XP)];
				const float H02 = HeightField[static_cast<size_t>(YP) * static_cast<size_t>(Res) + static_cast<size_t>(XM)];
				const float H12 = HeightField[static_cast<size_t>(YP) * static_cast<size_t>(Res) + static_cast<size_t>(X)];
				const float H22 = HeightField[static_cast<size_t>(YP) * static_cast<size_t>(Res) + static_cast<size_t>(XP)];

				const float dHdx = (H20 + 2.0f * H21 + H22) - (H00 + 2.0f * H01 + H02);
				const float dHdy = (H02 + 2.0f * H12 + H22) - (H00 + 2.0f * H10 + H20);

				const Vec3 N = Vec3(-dHdx * GradScale, -dHdy * GradScale, 1.0f).Normalized();
				const size_t Idx = (static_cast<size_t>(Y) * static_cast<size_t>(Res) + static_cast<size_t>(X)) * 4u;
				Out.NormalRGBA8[Idx + 0u] = FloatToByte(N.X * 0.5f + 0.5f);
				Out.NormalRGBA8[Idx + 1u] = FloatToByte(N.Y * 0.5f + 0.5f);
				Out.NormalRGBA8[Idx + 2u] = FloatToByte(N.Z * 0.5f + 0.5f);
				Out.NormalRGBA8[Idx + 3u] = 255u;
			}
		}

		return Out;
	}

	FPBRFoliageSprigSet FBotanicalTextureSynthesizer::SynthesizeFoliageSprigTextures(
		EFoliageSprigStyle Style,
		const FFoliageCoreParams& FoliageParams,
		int32_t Resolution,
		uint32_t Seed)
	{
		(void)FoliageParams;
		const int32_t Res = std::max(128, std::min(2048, Resolution));
		FSprigCanvas Canvas;
		Canvas.Resize(Res, Res);
		Rng Rand(static_cast<uint64_t>(Seed) * 2654435761ULL + static_cast<uint64_t>(Style) * 1013ULL);

		auto SamplePolyline = [](const std::vector<Vec2>& Pts, float T, Vec2& OutPos, Vec2& OutTan)
		{
			const float Scaled = Saturate(T) * static_cast<float>(Pts.size() - 1);
			const size_t I0 = std::min(Pts.size() - 2, static_cast<size_t>(std::floor(Scaled)));
			const float Frac = Scaled - static_cast<float>(I0);
			OutPos = Pts[I0] + (Pts[I0 + 1] - Pts[I0]) * Frac;
			const Vec2 Diff = Pts[I0 + 1] - Pts[I0];
			OutTan = (Diff.Length() > Epsilon) ? (Diff / Diff.Length()) : Vec2(0.0f, -1.0f);
		};

		switch (Style)
		{
			case EFoliageSprigStyle::OakLobedSprig:
			{
				const Vec3 TwigCol(0.13f, 0.095f, 0.065f);
				const std::vector<Vec2> MainTwig = {{0.50f, 0.96f}, {0.49f, 0.72f}, {0.51f, 0.45f}, {0.50f, 0.16f}};
				const std::vector<Vec2> LeftTwig = {{0.495f, 0.70f}, {0.36f, 0.56f}, {0.24f, 0.40f}};
				const std::vector<Vec2> RightTwig = {{0.505f, 0.62f}, {0.64f, 0.48f}, {0.76f, 0.32f}};

				DrawWoodyTwig(Canvas, MainTwig, 0.015f, 0.005f, TwigCol, 0.40f, Seed + 1u);
				DrawWoodyTwig(Canvas, LeftTwig, 0.010f, 0.004f, TwigCol, 0.38f, Seed + 2u);
				DrawWoodyTwig(Canvas, RightTwig, 0.010f, 0.004f, TwigCol, 0.38f, Seed + 3u);

				// Place 17 lush lobed oak leaves in natural spiral/clustered phyllotaxis
				auto AddOakLeaf = [&](const Vec2& Base, const Vec2& Dir, float Len, float Wid, float Depth)
				{
					FLeafDrawDesc D;
					D.Kind = ELeafOutlineKind::OakLobed;
					D.BaseUV = Base;
					D.DirUV = Dir;
					D.LengthUV = Len;
					D.WidthUV = Wid;
					D.CurveAmount = Rand.NextRange(-0.14f, 0.14f);
					D.LayerDepth = Depth;
					D.BrightnessJitter = Rand.NextRange(0.76f, 1.12f);
					D.HueShift = Rand.NextRange(-0.45f, 0.45f);
					D.RoughnessBase = 0.44f;
					D.RollTilt = Rand.NextRange(-0.35f, 0.35f);
					D.Seed = Rand.NextU32();
					DrawBotanicalLeaf(Canvas, D);
				};

				for (int32_t i = 0; i < 8; ++i)
				{
					Vec2 P, T;
					const float Frac = 0.18f + 0.11f * static_cast<float>(i);
					SamplePolyline(MainTwig, Frac, P, T);
					const float Side = (i % 2 == 0) ? -1.0f : 1.0f;
					AddOakLeaf(P, Rotate2D(T, Side * Rand.NextRange(0.45f, 0.88f)), Rand.NextRange(0.22f, 0.28f), Rand.NextRange(0.15f, 0.20f), 0.24f + 0.07f * static_cast<float>(i));
				}
				for (int32_t i = 0; i < 5; ++i)
				{
					Vec2 P, T;
					SamplePolyline(LeftTwig, 0.20f + 0.19f * static_cast<float>(i), P, T);
					const float Side = (i % 2 == 0) ? -1.0f : 1.0f;
					AddOakLeaf(P, Rotate2D(T, Side * Rand.NextRange(0.28f, 0.72f)), Rand.NextRange(0.19f, 0.24f), Rand.NextRange(0.13f, 0.17f), 0.35f + 0.08f * static_cast<float>(i));
				}
				for (int32_t i = 0; i < 5; ++i)
				{
					Vec2 P, T;
					SamplePolyline(RightTwig, 0.20f + 0.19f * static_cast<float>(i), P, T);
					const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
					AddOakLeaf(P, Rotate2D(T, Side * Rand.NextRange(0.28f, 0.72f)), Rand.NextRange(0.19f, 0.24f), Rand.NextRange(0.13f, 0.17f), 0.38f + 0.08f * static_cast<float>(i));
				}
				AddOakLeaf({0.50f, 0.20f}, Rotate2D({0.0f, -1.0f}, -0.45f), 0.22f, 0.15f, 0.80f);
				AddOakLeaf({0.50f, 0.20f}, Rotate2D({0.0f, -1.0f}, 0.45f), 0.22f, 0.15f, 0.84f);
				AddOakLeaf({0.50f, 0.17f}, {0.0f, -1.0f}, 0.23f, 0.16f, 0.90f);
				break;
			}
			case EFoliageSprigStyle::MaplePalmateSprig:
			{
				const Vec3 TwigCol(0.15f, 0.068f, 0.052f);
				const std::vector<Vec2> MainTwig = {{0.50f, 0.96f}, {0.50f, 0.68f}, {0.49f, 0.42f}, {0.50f, 0.18f}};
				const std::vector<Vec2> LTwig = {{0.50f, 0.68f}, {0.35f, 0.54f}, {0.22f, 0.44f}};
				const std::vector<Vec2> RTwig = {{0.50f, 0.68f}, {0.65f, 0.54f}, {0.78f, 0.44f}};
				DrawWoodyTwig(Canvas, MainTwig, 0.010f, 0.0035f, TwigCol, 0.40f, Seed + 11u);
				DrawWoodyTwig(Canvas, LTwig, 0.007f, 0.0028f, TwigCol, 0.38f, Seed + 12u);
				DrawWoodyTwig(Canvas, RTwig, 0.007f, 0.0028f, TwigCol, 0.38f, Seed + 13u);

				auto AddMaple = [&](const Vec2& Base, const Vec2& Dir, float Size, float Depth)
				{
					const Vec2 Tip = Base + Dir * (Size * 0.16f);
					DrawWoodyTwig(Canvas, {Base, Tip + Dir * (Size * 0.10f)}, 0.0024f, 0.0016f, TwigCol, Depth - 0.01f, Rand.NextU32());
					FLeafDrawDesc D;
					D.Kind = ELeafOutlineKind::MaplePalmate;
					D.BaseUV = Tip;
					D.DirUV = Dir;
					D.LengthUV = Size;
					D.WidthUV = Size * 1.12f;
					D.LayerDepth = Depth;
					D.BrightnessJitter = Rand.NextRange(0.80f, 1.14f);
					D.HueShift = Rand.NextRange(-0.45f, 0.45f);
					D.RoughnessBase = 0.42f;
					D.RollTilt = Rand.NextRange(-0.35f, 0.35f);
					D.Seed = Rand.NextU32();
					DrawBotanicalLeaf(Canvas, D);
				};

				const float Pairs[4] = {0.22f, 0.46f, 0.70f, 0.92f};
				for (int32_t i = 0; i < 4; ++i)
				{
					Vec2 P, T;
					SamplePolyline(MainTwig, Pairs[i], P, T);
					const float Sz = Lerp(0.28f, 0.22f, static_cast<float>(i) / 3.0f);
					AddMaple(P, Rotate2D(T, -0.75f + 0.10f * static_cast<float>(i)), Sz, 0.28f + 0.15f * static_cast<float>(i));
					AddMaple(P, Rotate2D(T, 0.75f - 0.10f * static_cast<float>(i)), Sz, 0.32f + 0.15f * static_cast<float>(i));
				}
				for (int32_t i = 0; i < 4; ++i)
				{
					Vec2 PL, TL, PR, TR;
					SamplePolyline(LTwig, 0.22f + 0.25f * static_cast<float>(i), PL, TL);
					SamplePolyline(RTwig, 0.22f + 0.25f * static_cast<float>(i), PR, TR);
					AddMaple(PL, Rotate2D(TL, (i == 3) ? 0.0f : (i % 2 == 0 ? -0.55f : 0.52f)), 0.23f, 0.42f + 0.10f * static_cast<float>(i));
					AddMaple(PR, Rotate2D(TR, (i == 3) ? 0.0f : (i % 2 == 0 ? 0.55f : -0.52f)), 0.23f, 0.45f + 0.10f * static_cast<float>(i));
				}
				AddMaple({0.50f, 0.19f}, {0.0f, -1.0f}, 0.24f, 0.92f);
				break;
			}
			case EFoliageSprigStyle::PineNeedleFan:
			{
				// Huangshan / Ancient Pine cloud-pad needle fascicle fan (220+ razor-crisp slender radiating needles!)
				const Vec3 BarkCol(0.15f, 0.092f, 0.060f);
				const std::vector<Vec2> MainShoot = {{0.50f, 0.95f}, {0.50f, 0.68f}, {0.50f, 0.42f}};
				const std::vector<Vec2> LShoot = {{0.50f, 0.74f}, {0.34f, 0.56f}, {0.24f, 0.46f}};
				const std::vector<Vec2> RShoot = {{0.50f, 0.74f}, {0.66f, 0.56f}, {0.76f, 0.46f}};
				DrawWoodyTwig(Canvas, MainShoot, 0.018f, 0.008f, BarkCol, 0.35f, Seed + 21u);
				DrawWoodyTwig(Canvas, LShoot, 0.013f, 0.006f, BarkCol, 0.33f, Seed + 22u);
				DrawWoodyTwig(Canvas, RShoot, 0.013f, 0.006f, BarkCol, 0.33f, Seed + 23u);

				const Vec2 TuftCenters[7] = {
					{0.24f, 0.46f}, {0.36f, 0.56f},
					{0.76f, 0.46f}, {0.64f, 0.56f},
					{0.50f, 0.60f}, {0.42f, 0.42f}, {0.58f, 0.42f}
				};
				const float TuftBiasAngle[7] = {-0.55f, -0.35f, 0.55f, 0.35f, 0.0f, -0.18f, 0.18f};

				for (int32_t t = 0; t < 7; ++t)
				{
					const int32_t NeedlesInTuft = 32;
					for (int32_t n = 0; n < NeedlesInTuft; ++n)
					{
						const float U01 = static_cast<float>(n) / static_cast<float>(NeedlesInTuft - 1);
						const float FanAng = Lerp(-1.50f, 1.50f, U01) + TuftBiasAngle[t] + Rand.NextRange(-0.07f, 0.07f);
						FLeafDrawDesc D;
						D.Kind = ELeafOutlineKind::PineNeedle;
						D.BaseUV = TuftCenters[t] + Vec2(Rand.NextRange(-0.014f, 0.014f), Rand.NextRange(-0.014f, 0.014f));
						D.DirUV = Rotate2D({0.0f, -1.0f}, FanAng);
						D.LengthUV = Rand.NextRange(0.22f, 0.35f);
						D.WidthUV = Rand.NextRange(0.009f, 0.013f);
						D.CurveAmount = Rand.NextRange(-0.08f, 0.08f);
						D.LayerDepth = 0.30f + 0.62f * Rand.NextFloat();
						D.BrightnessJitter = Rand.NextRange(0.72f, 1.18f);
						D.RoughnessBase = 0.52f;
						D.Seed = Rand.NextU32();
						DrawBotanicalLeaf(Canvas, D);
					}
				}
				for (int32_t n = 0; n < 30; ++n)
				{
					const float Ang = Lerp(-1.30f, 1.30f, static_cast<float>(n) / 29.0f) + Rand.NextRange(-0.05f, 0.05f);
					FLeafDrawDesc D;
					D.Kind = ELeafOutlineKind::PineNeedle;
					D.BaseUV = Vec2(0.50f, 0.40f);
					D.DirUV = Rotate2D({0.0f, -1.0f}, Ang);
					D.LengthUV = Rand.NextRange(0.25f, 0.36f);
					D.WidthUV = 0.011f;
					D.CurveAmount = Rand.NextRange(-0.06f, 0.06f);
					D.LayerDepth = 0.72f + 0.25f * Rand.NextFloat();
					D.BrightnessJitter = Rand.NextRange(0.84f, 1.18f);
					D.RoughnessBase = 0.50f;
					D.Seed = Rand.NextU32();
					DrawBotanicalLeaf(Canvas, D);
				}
				break;
			}
			case EFoliageSprigStyle::SpruceNeedleSpray:
			case EFoliageSprigStyle::CypressScaleSpray:
			case EFoliageSprigStyle::RedwoodFlatSpray:
			{
				// Classic Alpine Spruce / Fir feathery triangular comb spray (240+ crisp short needles!)
				const Vec3 ShootCol(0.15f, 0.10f, 0.065f);
				const std::vector<Vec2> Leader = {{0.50f, 0.96f}, {0.50f, 0.54f}, {0.50f, 0.08f}};
				DrawWoodyTwig(Canvas, Leader, 0.014f, 0.004f, ShootCol, 0.42f, Seed + 31u);

				auto PopulateCombNeedles = [&](const std::vector<Vec2>& ShootPts, int32_t NumPairs, float BaseNeedleLen, float LayerBase)
				{
					for (int32_t i = 0; i < NumPairs; ++i)
					{
						const float T = 0.06f + 0.90f * (static_cast<float>(i) / static_cast<float>(std::max(1, NumPairs - 1)));
						Vec2 P, Dir;
						SamplePolyline(ShootPts, T, P, Dir);
						const float Taper = 1.0f - 0.35f * T;
						for (int32_t SideIdx = -1; SideIdx <= 1; SideIdx += 2)
						{
							FLeafDrawDesc D;
							D.Kind = ELeafOutlineKind::SpruceNeedle;
							D.BaseUV = P;
							D.DirUV = Rotate2D(Dir, static_cast<float>(SideIdx) * Rand.NextRange(0.68f, 0.95f));
							D.LengthUV = BaseNeedleLen * Taper * Rand.NextRange(0.85f, 1.12f);
							D.WidthUV = 0.014f;
							D.CurveAmount = static_cast<float>(SideIdx) * 0.06f;
							D.LayerDepth = LayerBase + 0.18f * Rand.NextFloat();
							D.BrightnessJitter = Rand.NextRange(0.74f, 1.14f);
							D.RoughnessBase = 0.48f;
							D.Seed = Rand.NextU32();
							DrawBotanicalLeaf(Canvas, D);
						}
					}
				};

				PopulateCombNeedles(Leader, 26, 0.095f, 0.45f);

				// 4 symmetrical pairs of lateral feathery spruce boughlets tapering toward tip
				for (int32_t Tier = 0; Tier < 4; ++Tier)
				{
					const float AttachV = 0.82f - 0.19f * static_cast<float>(Tier);
					const float Span = Lerp(0.36f, 0.14f, static_cast<float>(Tier) / 3.0f);
					const float Rise = Span * 0.58f;
					for (int32_t Side = -1; Side <= 1; Side += 2)
					{
						const std::vector<Vec2> SubShoot = {
							{0.50f, AttachV},
							{0.50f + static_cast<float>(Side) * Span * 0.55f, AttachV - Rise * 0.48f},
							{0.50f + static_cast<float>(Side) * Span, AttachV - Rise}
						};
						DrawWoodyTwig(Canvas, SubShoot, 0.009f, 0.003f, ShootCol, 0.38f, Seed + 35u + static_cast<uint32_t>(Tier * 2 + (Side > 0 ? 1 : 0)));
						PopulateCombNeedles(SubShoot, 16 - Tier * 2, 0.088f - 0.01f * static_cast<float>(Tier), 0.35f + 0.10f * static_cast<float>(Tier));
					}
				}
				break;
			}
			case EFoliageSprigStyle::WillowHangingFrond:
			case EFoliageSprigStyle::PalmFrond:
			{
				// Long pendulous willow shoot with 38+ slender lanceolate leaves cascading along its length!
				// Note: V=0.98 is stem attachment base, V=0.02 is trailing frond tip.
				const Vec3 ShootCol(0.14f, 0.16f, 0.065f);
				const std::vector<Vec2> MainThread = {
					{0.50f, 0.98f}, {0.48f, 0.74f}, {0.52f, 0.48f}, {0.49f, 0.24f}, {0.50f, 0.03f}
				};
				const std::vector<Vec2> SideThreadL = {
					{0.48f, 0.84f}, {0.34f, 0.62f}, {0.30f, 0.36f}, {0.32f, 0.14f}
				};
				const std::vector<Vec2> SideThreadR = {
					{0.51f, 0.78f}, {0.66f, 0.56f}, {0.70f, 0.30f}, {0.68f, 0.10f}
				};
				DrawWoodyTwig(Canvas, MainThread, 0.008f, 0.003f, ShootCol, 0.42f, Seed + 41u);
				DrawWoodyTwig(Canvas, SideThreadL, 0.006f, 0.0025f, ShootCol, 0.36f, Seed + 42u);
				DrawWoodyTwig(Canvas, SideThreadR, 0.006f, 0.0025f, ShootCol, 0.36f, Seed + 43u);

				auto PopulateWillowThread = [&](const std::vector<Vec2>& Pts, int32_t Count, float LayerBase)
				{
					for (int32_t i = 0; i < Count; ++i)
					{
						const float T = 0.04f + 0.92f * (static_cast<float>(i) / static_cast<float>(std::max(1, Count - 1)));
						Vec2 P, Dir;
						SamplePolyline(Pts, T, P, Dir);
						const float Side = (i % 2 == 0) ? -1.0f : 1.0f;
						FLeafDrawDesc D;
						D.Kind = ELeafOutlineKind::WillowLanceolate;
						D.BaseUV = P;
						// Point gracefully forward along the trailing shoot (which hangs downward in 3D!)
						D.DirUV = Rotate2D(Dir, Side * Rand.NextRange(0.24f, 0.54f));
						D.LengthUV = Rand.NextRange(0.14f, 0.21f) * (1.0f - 0.22f * T);
						D.WidthUV = Rand.NextRange(0.032f, 0.044f);
						D.CurveAmount = -Side * 0.18f;
						D.LayerDepth = LayerBase + 0.25f * Rand.NextFloat();
						D.BrightnessJitter = Rand.NextRange(0.76f, 1.14f);
						D.HueShift = Rand.NextRange(-0.35f, 0.35f);
						D.RoughnessBase = 0.42f;
						D.Seed = Rand.NextU32();
						DrawBotanicalLeaf(Canvas, D);
					}
				};

				PopulateWillowThread(MainThread, 24, 0.50f);
				PopulateWillowThread(SideThreadL, 16, 0.35f);
				PopulateWillowThread(SideThreadR, 16, 0.38f);
				break;
			}
			case EFoliageSprigStyle::BirchSerratedSprig:
			case EFoliageSprigStyle::GinkgoFanSprig:
			case EFoliageSprigStyle::AcaciaBipinnateSpray:
			{
				// Delicate airy Silver Birch twig with 20 small serrated diamond-ovate leaves
				const Vec3 BirchTwigCol(0.11f, 0.075f, 0.068f);
				const std::vector<Vec2> MainTwig = {{0.50f, 0.96f}, {0.48f, 0.66f}, {0.52f, 0.38f}, {0.50f, 0.12f}};
				const std::vector<Vec2> LTwig = {{0.485f, 0.72f}, {0.32f, 0.56f}, {0.20f, 0.38f}};
				const std::vector<Vec2> RTwig = {{0.495f, 0.60f}, {0.67f, 0.44f}, {0.79f, 0.26f}};
				DrawWoodyTwig(Canvas, MainTwig, 0.008f, 0.003f, BirchTwigCol, 0.40f, Seed + 51u);
				DrawWoodyTwig(Canvas, LTwig, 0.006f, 0.0025f, BirchTwigCol, 0.38f, Seed + 52u);
				DrawWoodyTwig(Canvas, RTwig, 0.006f, 0.0025f, BirchTwigCol, 0.38f, Seed + 53u);

				auto AddBirchLeaves = [&](const std::vector<Vec2>& Pts, int32_t Count, float LayerBase)
				{
					for (int32_t i = 0; i < Count; ++i)
					{
						const float T = 0.18f + 0.78f * (static_cast<float>(i) / static_cast<float>(std::max(1, Count - 1)));
						Vec2 P, Dir;
						SamplePolyline(Pts, T, P, Dir);
						const float Side = (i % 2 == 0) ? -1.0f : 1.0f;
						FLeafDrawDesc D;
						D.Kind = ELeafOutlineKind::BirchSerrated;
						D.BaseUV = P;
						D.DirUV = Rotate2D(Dir, (i == Count - 1) ? 0.0f : (Side * Rand.NextRange(0.45f, 0.88f)));
						D.LengthUV = Rand.NextRange(0.13f, 0.17f);
						D.WidthUV = Rand.NextRange(0.095f, 0.13f);
						D.CurveAmount = Rand.NextRange(-0.10f, 0.10f);
						D.LayerDepth = LayerBase + 0.30f * Rand.NextFloat();
						D.BrightnessJitter = Rand.NextRange(0.80f, 1.16f);
						D.HueShift = Rand.NextRange(-0.35f, 0.40f);
						D.RoughnessBase = 0.40f;
						D.Seed = Rand.NextU32();
						DrawBotanicalLeaf(Canvas, D);
					}
				};
				AddBirchLeaves(MainTwig, 8, 0.45f);
				AddBirchLeaves(LTwig, 6, 0.35f);
				AddBirchLeaves(RTwig, 6, 0.38f);
				break;
			}
			case EFoliageSprigStyle::BanyanLaurelSprig:
			case EFoliageSprigStyle::BaobabCompoundSprig:
			{
				// Lush tropical Banyan / Fig sprig with broad glossy elliptic leaves
				const Vec3 TwigCol(0.14f, 0.11f, 0.085f);
				const std::vector<Vec2> MainTwig = {{0.50f, 0.96f}, {0.50f, 0.64f}, {0.49f, 0.34f}, {0.50f, 0.16f}};
				const std::vector<Vec2> LTwig = {{0.50f, 0.66f}, {0.34f, 0.50f}, {0.24f, 0.38f}};
				const std::vector<Vec2> RTwig = {{0.50f, 0.60f}, {0.66f, 0.44f}, {0.76f, 0.32f}};
				DrawWoodyTwig(Canvas, MainTwig, 0.016f, 0.006f, TwigCol, 0.40f, Seed + 61u);
				DrawWoodyTwig(Canvas, LTwig, 0.011f, 0.005f, TwigCol, 0.36f, Seed + 62u);
				DrawWoodyTwig(Canvas, RTwig, 0.011f, 0.005f, TwigCol, 0.36f, Seed + 63u);

				auto AddBanyanLeaves = [&](const std::vector<Vec2>& Pts, int32_t Count, float LayerBase)
				{
					for (int32_t i = 0; i < Count; ++i)
					{
						const float T = 0.22f + 0.74f * (static_cast<float>(i) / static_cast<float>(std::max(1, Count - 1)));
						Vec2 P, Dir;
						SamplePolyline(Pts, T, P, Dir);
						const float Side = (i % 2 == 0) ? -1.0f : 1.0f;
						FLeafDrawDesc D;
						D.Kind = ELeafOutlineKind::BanyanElliptic;
						D.BaseUV = P;
						D.DirUV = Rotate2D(Dir, (i == Count - 1) ? 0.0f : (Side * Rand.NextRange(0.45f, 0.92f)));
						D.LengthUV = Rand.NextRange(0.20f, 0.26f);
						D.WidthUV = Rand.NextRange(0.115f, 0.155f);
						D.CurveAmount = Rand.NextRange(-0.12f, 0.12f);
						D.LayerDepth = LayerBase + 0.35f * Rand.NextFloat();
						D.BrightnessJitter = Rand.NextRange(0.74f, 1.12f);
						D.HueShift = Rand.NextRange(-0.25f, 0.25f);
						D.RoughnessBase = 0.30f; // Glossy waxy tropical banyan cuticle!
						D.Seed = Rand.NextU32();
						DrawBotanicalLeaf(Canvas, D);
					}
				};
				AddBanyanLeaves(MainTwig, 7, 0.46f);
				AddBanyanLeaves(LTwig, 5, 0.35f);
				AddBanyanLeaves(RTwig, 5, 0.38f);
				break;
			}
			case EFoliageSprigStyle::SakuraBlossomSprig:
			{
				// Iconic Yoshino Sakura cherry blossom cluster sprig: mahogany twig + young cherry leaves + 20 lush 5-petal blossoms!
				const Vec3 CherryBarkCol(0.10f, 0.055f, 0.048f);
				const std::vector<Vec2> MainTwig = {{0.50f, 0.96f}, {0.49f, 0.66f}, {0.51f, 0.38f}, {0.50f, 0.16f}};
				const std::vector<Vec2> LTwig = {{0.495f, 0.70f}, {0.33f, 0.56f}, {0.22f, 0.42f}};
				const std::vector<Vec2> RTwig = {{0.505f, 0.62f}, {0.67f, 0.46f}, {0.78f, 0.32f}};
				DrawWoodyTwig(Canvas, MainTwig, 0.015f, 0.005f, CherryBarkCol, 0.32f, Seed + 71u);
				DrawWoodyTwig(Canvas, LTwig, 0.010f, 0.004f, CherryBarkCol, 0.30f, Seed + 72u);
				DrawWoodyTwig(Canvas, RTwig, 0.010f, 0.004f, CherryBarkCol, 0.30f, Seed + 73u);

				// Draw 7 young background cherry leaves peeking behind blossom clusters
				const Vec2 LeafAnchors[7] = {
					{0.42f, 0.72f}, {0.58f, 0.68f}, {0.26f, 0.50f},
					{0.74f, 0.42f}, {0.38f, 0.34f}, {0.62f, 0.28f}, {0.50f, 0.18f}
				};
				for (int32_t i = 0; i < 7; ++i)
				{
					FLeafDrawDesc DL;
					DL.Kind = ELeafOutlineKind::CherryLeaf;
					DL.BaseUV = LeafAnchors[i];
					DL.DirUV = Rotate2D({0.0f, -1.0f}, Rand.NextRange(-1.1f, 1.1f));
					DL.LengthUV = Rand.NextRange(0.14f, 0.19f);
					DL.WidthUV = Rand.NextRange(0.08f, 0.11f);
					DL.LayerDepth = 0.24f + 0.02f * static_cast<float>(i);
					DL.BrightnessJitter = Rand.NextRange(0.85f, 1.10f);
					DL.RoughnessBase = 0.42f;
					DL.Seed = Rand.NextU32();
					DrawBotanicalLeaf(Canvas, DL);
				}

				// Draw 22 lush overlapping 5-petal notched Sakura blossoms clustered along the branches!
				const Vec2 BlossomAnchors[22] = {
					{0.50f, 0.78f}, {0.40f, 0.68f}, {0.60f, 0.66f},
					{0.31f, 0.58f}, {0.22f, 0.46f}, {0.30f, 0.38f},
					{0.68f, 0.50f}, {0.77f, 0.38f}, {0.69f, 0.30f},
					{0.44f, 0.54f}, {0.56f, 0.50f}, {0.48f, 0.42f},
					{0.38f, 0.44f}, {0.60f, 0.40f}, {0.45f, 0.30f},
					{0.56f, 0.28f}, {0.36f, 0.26f}, {0.64f, 0.24f},
					{0.50f, 0.22f}, {0.44f, 0.18f}, {0.56f, 0.18f}, {0.50f, 0.12f}
				};
				for (int32_t i = 0; i < 22; ++i)
				{
					const float Sz = Rand.NextRange(0.145f, 0.205f);
					FLeafDrawDesc DB;
					DB.Kind = ELeafOutlineKind::SakuraBlossom;
					// Center flower at anchor by offsetting BaseUV by -0.5 * Sz
					DB.DirUV = Vec2(0.0f, -1.0f);
					DB.BaseUV = BlossomAnchors[i] + Vec2(Rand.NextRange(-0.02f, 0.02f), Sz * 0.5f + Rand.NextRange(-0.02f, 0.02f));
					DB.LengthUV = Sz;
					DB.WidthUV = Sz;
					DB.LayerDepth = 0.42f + 0.025f * static_cast<float>(i);
					DB.BrightnessJitter = Rand.NextRange(0.84f, 1.08f);
					DB.RollTilt = Rand.NextRange(0.0f, TwoPi);
					DB.RoughnessBase = 0.38f;
					DB.Seed = Rand.NextU32();
					DrawBotanicalLeaf(Canvas, DB);
				}
				break;
			}
		}

		// Pack float canvas into RGBA8 outputs
		FPBRFoliageSprigSet Out;
		Out.Width = Res;
		Out.Height = Res;
		const size_t Count = static_cast<size_t>(Res) * static_cast<size_t>(Res);
		Out.BaseColorOpacityRGBA8.resize(Count * 4u, 0u);
		Out.NormalSSSRGBA8.resize(Count * 4u, 0u);
		Out.RoughAORGBA8.resize(Count * 4u, 0u);

		for (size_t i = 0; i < Count; ++i)
		{
			const Vec3& C = Canvas.Albedo[i];
			const Vec3 N = Canvas.Normal[i].Normalized(Vec3(0.0f, 0.0f, 1.0f));
			Out.BaseColorOpacityRGBA8[i * 4u + 0u] = LinearToSRGBByte(C.X);
			Out.BaseColorOpacityRGBA8[i * 4u + 1u] = LinearToSRGBByte(C.Y);
			Out.BaseColorOpacityRGBA8[i * 4u + 2u] = LinearToSRGBByte(C.Z);
			Out.BaseColorOpacityRGBA8[i * 4u + 3u] = FloatToByte(Canvas.Alpha[i]);

			Out.NormalSSSRGBA8[i * 4u + 0u] = FloatToByte(N.X * 0.5f + 0.5f);
			Out.NormalSSSRGBA8[i * 4u + 1u] = FloatToByte(N.Y * 0.5f + 0.5f);
			Out.NormalSSSRGBA8[i * 4u + 2u] = FloatToByte(N.Z * 0.5f + 0.5f);
			Out.NormalSSSRGBA8[i * 4u + 3u] = FloatToByte(Canvas.SSS[i]);

			Out.RoughAORGBA8[i * 4u + 0u] = FloatToByte(Canvas.AO[i]);
			Out.RoughAORGBA8[i * 4u + 1u] = FloatToByte(Canvas.Roughness[i]);
			Out.RoughAORGBA8[i * 4u + 2u] = FloatToByte(Canvas.LeafMask[i]);
			Out.RoughAORGBA8[i * 4u + 3u] = 255u;
		}

		// Dilate border pixels so mipmap downsampling never bleeds dark background into leaf margins
		DilateRGBA8Channels(Out.BaseColorOpacityRGBA8, Out.NormalSSSRGBA8, Out.RoughAORGBA8, Res, Res, 10);
		return Out;
	}
} // namespace PFT
