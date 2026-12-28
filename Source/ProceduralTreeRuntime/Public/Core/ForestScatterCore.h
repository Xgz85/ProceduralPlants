#pragma once

#include "Core/TreeMathTypes.h"

#include <cmath>
#include <cstdint>
#include <vector>
#include <future>
#include <thread>
#include <atomic>

namespace PFT
{
	struct FForestCandidatePoint
	{
		Vec3 Position{0.0f, 0.0f, 0.0f};
		Vec3 SurfaceNormal{0.0f, 0.0f, 1.0f};
		uint32_t SeedHash = 0;
	};

	struct FForestScatterConfig
	{
		float MaxSlopeDegrees = 38.0f;
		float MinSpacingCm = 420.0f;
		float SeaLevelWorldZCm = 0.0f;
		float GlobalBaseTempC = 18.0f;
		float AltitudeLapseRateCPer100m = -0.65f;
		float MinViableTempC = -18.0f;
		float MaxViableTempC = 40.0f;
		float MicroclimateTempJitterC = 1.8f;
		float ScaleMin = 0.80f;
		float ScaleMax = 1.28f;
		float MaxSlopeTiltBlend = 0.18f;
		int32_t NumVariants = 1;
	};

	struct FForestAcceptedTree
	{
		int32_t SourceIndex = -1;
		Vec3 Position{0.0f, 0.0f, 0.0f};
		float YawDeg = 0.0f;
		float UniformScale = 1.0f;
		int32_t VariantIndex = 0;

		/** Packed PID[0..7] values for GPU climate, phenology, and visual individualization */
		float PID[8]{0.5f, 0.0f, 0.0f, 0.0f, 1.0f, 0.85f, 0.7f, 0.5f};
	};

	/**
	 * Blazing-fast spatial-hash Poisson filter + altitude-temperature viability + PID[0..7] generator.
	 * Shared by UE 5.9 PCG Scatter Node, 50,000-tree Benchmark Builder, and pure-C++ CTest benchmarks.
	 */
	class FForestScatterSolver
	{
	public:
		static std::vector<FForestAcceptedTree> FilterAndEnrich(
			const std::vector<FForestCandidatePoint>& Candidates,
			const FForestScatterConfig& Config)
		{
			std::vector<FForestAcceptedTree> Accepted;
			Accepted.reserve(Candidates.size() / 2 + 16);

			const float MinCosSlope = std::cos(DegToRad(Clamp(Config.MaxSlopeDegrees, 0.0f, 89.0f)));
			const float MinDist = std::max(10.0f, Config.MinSpacingCm);
			const float MinDistSq = MinDist * MinDist;
			const float InvCell = 1.0f / MinDist;

			// Phase B: Flat Array Grid to eliminate unordered_map heap allocations & improve cache locality!
			int32_t MinX = 2000000000, MaxX = -2000000000;
			int32_t MinY = 2000000000, MaxY = -2000000000;
			for (const auto& Cand : Candidates)
			{
				int32_t cx = static_cast<int32_t>(std::floor(Cand.Position.X * InvCell));
				int32_t cy = static_cast<int32_t>(std::floor(Cand.Position.Y * InvCell));
				MinX = std::min(MinX, cx); MaxX = std::max(MaxX, cx);
				MinY = std::min(MinY, cy); MaxY = std::max(MaxY, cy);
			}
			int32_t GridW = MaxX - MinX + 1;
			int32_t GridH = MaxY - MinY + 1;
			if (GridW <= 0 || GridH <= 0 || static_cast<int64_t>(GridW) * GridH > 500000000LL) return Accepted; // Safety check
			std::vector<int32_t> GridHead(static_cast<size_t>(GridW * GridH), -1);
			std::vector<int32_t> GridNext;
			GridNext.reserve(Candidates.size() / 2 + 16);

			const int32_t SafeVariants = std::max(1, Config.NumVariants);

			for (size_t i = 0; i < Candidates.size(); ++i)
			{
				const FForestCandidatePoint& Cand = Candidates[i];
				const Vec3 N = Cand.SurfaceNormal.Normalized(Vec3(0.0f, 0.0f, 1.0f));
				if (N.Z < MinCosSlope)
				{
					continue;
				}

				// Altitude-based temperature viability filter
				const float AltitudeM = (Cand.Position.Z - Config.SeaLevelWorldZCm) * 0.01f;
				const float SiteTempC = Config.GlobalBaseTempC + (AltitudeM / 100.0f) * Config.AltitudeLapseRateCPer100m;
				if (SiteTempC < Config.MinViableTempC || SiteTempC > Config.MaxViableTempC)
				{
					continue;
				}

				const int32_t CX = static_cast<int32_t>(std::floor(Cand.Position.X * InvCell)) - MinX;
				const int32_t CY = static_cast<int32_t>(std::floor(Cand.Position.Y * InvCell)) - MinY;

				bool bTooClose = false;
				for (int32_t dy = -1; dy <= 1 && !bTooClose; ++dy)
				{
					const int32_t ny = CY + dy;
					if (ny < 0 || ny >= GridH) continue;
					for (int32_t dx = -1; dx <= 1 && !bTooClose; ++dx)
					{
						const int32_t nx = CX + dx;
						if (nx < 0 || nx >= GridW) continue;
						
						int32_t NodeIdx = GridHead[static_cast<size_t>(ny * GridW + nx)];
						while (NodeIdx != -1)
						{
							const Vec3& P = Accepted[static_cast<size_t>(NodeIdx)].Position;
							const float Dx = Cand.Position.X - P.X;
							const float Dy = Cand.Position.Y - P.Y;
							if (Dx * Dx + Dy * Dy < MinDistSq)
							{
								bTooClose = true;
								break;
							}
							NodeIdx = GridNext[static_cast<size_t>(NodeIdx)];
						}
					}
				}
				if (bTooClose)
				{
					continue;
				}

				Rng LocalRng(static_cast<uint64_t>(Cand.SeedHash) ^ (static_cast<uint64_t>(i) * 0x9E3779B97F4A7C15ULL));

				FForestAcceptedTree Out;
				Out.SourceIndex = static_cast<int32_t>(i);
				Out.Position = Cand.Position;
				Out.YawDeg = LocalRng.NextRange(0.0f, 360.0f);
				Out.UniformScale = LocalRng.NextRange(Config.ScaleMin, Config.ScaleMax);
				Out.VariantIndex = static_cast<int32_t>(LocalRng.NextU32() % static_cast<uint32_t>(SafeVariants));

				// South/North aspect microclimate delta (north-facing slope slightly cooler, steeper/high ridges windier)
				const float SlopeAspectTempC = -N.Y * 1.4f;
				const float RandomTempDelta = LocalRng.NextRange(-Config.MicroclimateTempJitterC, Config.MicroclimateTempJitterC);

				Out.PID[0] = LocalRng.NextFloat();                                          // TreeColorSeed
				Out.PID[1] = LocalRng.NextRange(0.0f, TwoPi);                               // WindPhaseOffset
				Out.PID[2] = SlopeAspectTempC + RandomTempDelta;                            // LocalTempOffsetC (world Z lapse applied on GPU!)
				Out.PID[3] = LocalRng.NextRange(-0.08f, 0.08f);                             // PhenologyOffset
				Out.PID[4] = Saturate(Lerp(0.72f, 1.0f, LocalRng.NextFloat()) - std::max(0.0f, (AltitudeM - 350.0f) * 0.001f)); // HealthVitality
				Out.PID[5] = Saturate(0.55f + 0.45f * N.Z + LocalRng.NextRange(-0.15f, 0.15f)); // SnowExposure
				Out.PID[6] = Saturate((Out.UniformScale - Config.ScaleMin) / std::max(0.01f, Config.ScaleMax - Config.ScaleMin)); // NormalizedAge
				Out.PID[7] = Saturate(0.45f + 0.35f * (1.0f - Saturate(AltitudeM / 500.0f)) + LocalRng.NextRange(-0.2f, 0.2f)); // BarkMossOverride

				const int32_t NewIdx = static_cast<int32_t>(Accepted.size());
				Accepted.push_back(Out);
				const size_t CellIdx = static_cast<size_t>(CY * GridW + CX);
				GridNext.push_back(GridHead[CellIdx]);
				GridHead[CellIdx] = NewIdx;
			}

			return Accepted;
		}
	};
} // namespace PFT
