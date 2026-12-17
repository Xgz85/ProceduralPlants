#pragma once

#include "Core/TreeCoreParams.h"
#include "Core/TreeMathTypes.h"

namespace PFT
{
	struct FPhenologyOutput
	{
		/** Effective ambient temperature at tree's altitude (°C) */
		float EffectiveTempC = 18.0f;
		/** [0..1] 0=dormant/spring bud, 1=full summer foliage maturity */
		float SpringMaturity = 1.0f;
		/** [0..1] 0=green summer, 1=peak autumn carotenoid/anthocyanin coloration */
		float AutumnFactor = 0.0f;
		/** [0..1] fraction of foliage retained (0=bare winter branches, 1=full canopy) */
		float LeafRetention = 1.0f;
		/** [0..1] blossom visibility pulse in spring */
		float BlossomVisibility = 0.0f;
		/** [0..1] snow coverage on upward surfaces */
		float SnowCoverage = 0.0f;
		/** Final blended linear leaf color */
		Vec3 BlendedLeafColor{0.11f, 0.27f, 0.07f};
	};

	/**
	 * Shared deterministic phenology & microclimate evaluation model.
	 * Matches the GPU math inside TreePhenologyClimate.ush so CPU diagnostics,
	 * CTest unit tests, Editor Preview, and GPU instanced forests stay 100% coherent.
	 */
	inline FPhenologyOutput EvaluatePhenology(
		float DayOfYear,
		float GlobalBaseTempC,
		float AltitudeMeters,
		float AltitudeLapseRateCPer100m,
		float LocalTempOffsetC,
		float PhenologyOffset,
		float HealthVitality,
		float GlobalSnowAmount,
		float SnowExposure,
		const FPhenologyCoreParams& Pheno,
		const FFoliageCoreParams& Foliage)
	{
		FPhenologyOutput Out;

		// Wrap day into [0, 365)
		float WrappedDay = std::fmod(DayOfYear, 365.0f);
		if (WrappedDay < 0.0f)
		{
			WrappedDay += 365.0f;
		}
		const float ShiftedDay = std::fmod(WrappedDay + PhenologyOffset * 365.0f + 365.0f, 365.0f);
		const float YearPhase = ShiftedDay / 365.0f; // 0=Jan1, 0.25=Apr, 0.5=Jul, 0.75=Oct

		// Environmental lapse rate: ~ -0.65 C per 100m altitude gain
		const float AltitudeDeltaC = (AltitudeMeters / 100.0f) * AltitudeLapseRateCPer100m;
		Out.EffectiveTempC = GlobalBaseTempC + AltitudeDeltaC + LocalTempOffsetC;

		// Spring budburst & summer maturation (thermal forcing + spring day window)
		const float SpringWindow = SmoothStep(0.14f, 0.36f, YearPhase);
		const float ThermalSpring = SmoothStep(Pheno.BudburstTempC - 6.0f, Pheno.BudburstTempC + 6.0f, Out.EffectiveTempC);
		Out.SpringMaturity = Pheno.bIsEvergreen ? 1.0f : Saturate(SpringWindow * 0.55f + ThermalSpring * 0.45f);

		// Autumn senescence (cooling below AutumnStartTempC during second half of year, or cold alpine zone)
		const float AutumnDayWeight = SmoothStep(0.58f, 0.78f, YearPhase) * (1.0f - SmoothStep(0.92f, 0.99f, YearPhase));
		const float ThermalCool = SmoothStep(Pheno.AutumnStartTempC + 3.0f, Pheno.LeafDropTempC - 1.0f, Out.EffectiveTempC);
		const float HealthYellow = (1.0f - Saturate(HealthVitality)) * 0.65f;
		Out.AutumnFactor = Pheno.bIsEvergreen
			? Saturate(HealthYellow * 0.35f)
			: Saturate(std::max(AutumnDayWeight * ThermalCool * 1.25f, ThermalCool * 0.85f) + HealthYellow);

		// Leaf abscission (deciduous drop when temp falls toward/below LeafDropTempC or deep winter)
		if (Pheno.bIsEvergreen)
		{
			Out.LeafRetention = Lerp(0.25f, 1.0f, Saturate(HealthVitality));
		}
		else
		{
			const float WinterDormancy = (YearPhase < 0.16f || YearPhase > 0.88f) ? 1.0f : 0.0f;
			const float FreezeAbscission = SmoothStep(Pheno.LeafDropTempC + 5.0f, Pheno.LeafDropTempC - 2.5f, Out.EffectiveTempC);
			const float SpringBudding = SmoothStep(0.14f, 0.28f, YearPhase) * SmoothStep(Pheno.BudburstTempC - 5.0f, Pheno.BudburstTempC + 2.0f, Out.EffectiveTempC);
			float BaseRetain = (YearPhase < 0.5f)
				? SpringBudding
				: (1.0f - FreezeAbscission);
			if (WinterDormancy > 0.5f && Out.EffectiveTempC < Pheno.BudburstTempC)
			{
				BaseRetain = std::min(BaseRetain, 1.0f - FreezeAbscission);
			}
			Out.LeafRetention = Saturate(BaseRetain * Lerp(0.15f, 1.0f, Saturate(HealthVitality)));
		}

		// Spring blossom bell curve centered on BlossomPeakDay
		const float DayDiff = std::fabs(ShiftedDay - Pheno.BlossomPeakDay);
		const float WrappedDiff = std::min(DayDiff, 365.0f - DayDiff);
		const float BlossomTempGate = SmoothStep(Pheno.BudburstTempC - 4.0f, Pheno.BudburstTempC + 2.0f, Out.EffectiveTempC);
		Out.BlossomVisibility = Saturate(std::exp(-(WrappedDiff * WrappedDiff) / (2.0f * 16.0f * 16.0f)) * BlossomTempGate * Saturate(HealthVitality));

		// Snow accumulation: requires sub-freezing / near-freezing local temperature + precipitation/global snow
		const float ColdSnowGate = SmoothStep(2.5f, -3.5f, Out.EffectiveTempC);
		Out.SnowCoverage = Saturate(GlobalSnowAmount * ColdSnowGate * Pheno.SnowRetentionFactor * Lerp(0.45f, 1.25f, Saturate(SnowExposure)));

		// Blend linear foliage color: Spring -> Summer -> Autumn
		const Vec3 SpringToSummer = Vec3::Lerp(Foliage.SpringLeafColor, Foliage.SummerLeafColor, SmoothStep(0.15f, 0.85f, Out.SpringMaturity));
		Out.BlendedLeafColor = Vec3::Lerp(SpringToSummer, Foliage.AutumnLeafColor, Out.AutumnFactor);

		return Out;
	}
} // namespace PFT
