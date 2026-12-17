#include "Climate/ClimateSeasonSubsystem.h"

#include "Engine/World.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "ProceduralTreeRuntimeModule.h"

const FName UClimateSeasonSubsystem::Param_SeasonDayNormalized(TEXT("SeasonDayNormalized"));
const FName UClimateSeasonSubsystem::Param_GlobalBaseTempC(TEXT("GlobalBaseTempC"));
const FName UClimateSeasonSubsystem::Param_AltitudeLapseRate(TEXT("AltitudeLapseRate"));
const FName UClimateSeasonSubsystem::Param_SeaLevelWorldZCm(TEXT("SeaLevelWorldZCm"));
const FName UClimateSeasonSubsystem::Param_SnowAccumulation(TEXT("SnowAccumulation"));
const FName UClimateSeasonSubsystem::Param_WindSpeedMps(TEXT("WindSpeedMps"));
const FName UClimateSeasonSubsystem::Param_WindGustStrength(TEXT("WindGustStrength"));
const FName UClimateSeasonSubsystem::Param_WindTimeAccumulated(TEXT("WindTimeAccumulated"));
const FName UClimateSeasonSubsystem::Param_WPODisableDistanceCm(TEXT("WPODisableDistanceCm"));
const FName UClimateSeasonSubsystem::Param_WPOFadeStartCm(TEXT("WPOFadeStartCm"));
const FName UClimateSeasonSubsystem::Param_SSSDisableDistanceCm(TEXT("SSSDisableDistanceCm"));
const FName UClimateSeasonSubsystem::Param_DetailNormalDisableDistanceCm(TEXT("DetailNormalDisableDistanceCm"));
const FName UClimateSeasonSubsystem::Param_FreezeFarWindForVSM(TEXT("FreezeFarWindForVSM"));
const FName UClimateSeasonSubsystem::Param_WindDirAndPrecip(TEXT("WindDirAndPrecip"));

void UClimateSeasonSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Try to auto-discover default MPC created by FTreeAssetFactory if present
	static const TCHAR* DefaultMPCPath = TEXT("/Game/ProceduralTrees/Core/MPC_ClimateSeason.MPC_ClimateSeason");
	if (UMaterialParameterCollection* Found = LoadObject<UMaterialParameterCollection>(nullptr, DefaultMPCPath))
	{
		ClimateMPC = Found;
	}
	PushParametersToMPC();
}

void UClimateSeasonSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float ClampedDt = FMath::Clamp(DeltaTime, 0.0f, 0.1f);
	// Accumulate phase-continuous wind time weighted by wind speed (prevents phase jumps when changing speed!)
	AccumulatedWindTime += static_cast<double>(ClampedDt) * static_cast<double>(0.4f + ClimateState.WindSpeedMps * 0.18f);
	if (AccumulatedWindTime > 100000.0)
	{
		AccumulatedWindTime = FMath::Fmod(AccumulatedWindTime, 10000.0);
	}

	if (ClimateState.DaysPerSecond > 0.0f)
	{
		ClimateState.DayOfYear = FMath::Fmod(ClimateState.DayOfYear + ClimateState.DaysPerSecond * ClampedDt, 365.0f);
		if (ClimateState.bAutoDeriveSeasonalTemperature)
		{
			// Smooth Northern-hemisphere annual sinusoid (~28C mid-July, ~-2C mid-January)
			const float YearAngle = (ClimateState.DayOfYear - 20.0f) / 365.0f * UE_TWO_PI;
			ClimateState.GlobalBaseTemperatureC = 13.0f - 15.0f * FMath::Cos(YearAngle);
			ClimateState.SnowAccumulation = FMath::Clamp((-ClimateState.GlobalBaseTemperatureC + 3.0f) / 10.0f, 0.0f, 1.0f);
		}
	}

	PushParametersToMPC();
}

TStatId UClimateSeasonSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UClimateSeasonSubsystem, STATGROUP_Tickables);
}

void UClimateSeasonSubsystem::SetClimateMPC(UMaterialParameterCollection* InMPC)
{
	ClimateMPC = InMPC;
	PushParametersToMPC();
}

void UClimateSeasonSubsystem::SetClimateState(const FTreeClimateState& NewState)
{
	ClimateState = NewState;
	ClimateState.DayOfYear = FMath::Fmod(FMath::Max(0.0f, ClimateState.DayOfYear), 365.0f);
	PushParametersToMPC();
}

void UClimateSeasonSubsystem::SetSeasonAndTemperature(float DayOfYear, float BaseTemperatureC, float SnowAccumulation)
{
	ClimateState.DayOfYear = FMath::Fmod(FMath::Max(0.0f, DayOfYear), 365.0f);
	ClimateState.GlobalBaseTemperatureC = BaseTemperatureC;
	ClimateState.SnowAccumulation = FMath::Clamp(SnowAccumulation, 0.0f, 1.0f);
	PushParametersToMPC();
}

void UClimateSeasonSubsystem::SetWindParameters(FVector2D DirectionXY, float SpeedMps, float GustStrength)
{
	ClimateState.WindDirectionXY = DirectionXY.IsNearlyZero() ? FVector2D(1.0f, 0.0f) : DirectionXY.GetSafeNormal();
	ClimateState.WindSpeedMps = FMath::Max(0.0f, SpeedMps);
	ClimateState.WindGustStrength = FMath::Clamp(GustStrength, 0.0f, 2.5f);
	PushParametersToMPC();
}

float UClimateSeasonSubsystem::ComputeTemperatureAtWorldZ(float WorldZCm, float ExtraLocalOffsetC) const
{
	const float AltitudeMeters = (WorldZCm - ClimateState.SeaLevelWorldZCm) * 0.01f;
	return ClimateState.GlobalBaseTemperatureC + (AltitudeMeters / 100.0f) * ClimateState.AltitudeLapseRateCPer100m + ExtraLocalOffsetC;
}

void UClimateSeasonSubsystem::PushParametersToMPC()
{
	UWorld* World = GetWorld();
	if (!World || !ClimateMPC)
	{
		return;
	}

	UMaterialParameterCollectionInstance* MPCInst = World->GetParameterCollectionInstance(ClimateMPC);
	if (!MPCInst)
	{
		return;
	}

	const float WPODisable = static_cast<float>(FProceduralTreeRuntimeModule::GetWPODisableDistanceCm());
	const float WPOFadeStart = WPODisable * 0.72f;
	const FVector2D WindDir = ClimateState.WindDirectionXY.IsNearlyZero() ? FVector2D(1.0f, 0.0f) : ClimateState.WindDirectionXY.GetSafeNormal();

	MPCInst->SetScalarParameterValue(Param_SeasonDayNormalized, FMath::Clamp(ClimateState.DayOfYear / 365.0f, 0.0f, 1.0f));
	MPCInst->SetScalarParameterValue(Param_GlobalBaseTempC, ClimateState.GlobalBaseTemperatureC);
	MPCInst->SetScalarParameterValue(Param_AltitudeLapseRate, ClimateState.AltitudeLapseRateCPer100m);
	MPCInst->SetScalarParameterValue(Param_SeaLevelWorldZCm, ClimateState.SeaLevelWorldZCm);
	MPCInst->SetScalarParameterValue(Param_SnowAccumulation, FMath::Clamp(ClimateState.SnowAccumulation, 0.0f, 1.0f));
	MPCInst->SetScalarParameterValue(Param_WindSpeedMps, ClimateState.WindSpeedMps);
	MPCInst->SetScalarParameterValue(Param_WindGustStrength, ClimateState.WindGustStrength);
	MPCInst->SetScalarParameterValue(Param_WindTimeAccumulated, static_cast<float>(AccumulatedWindTime));
	MPCInst->SetScalarParameterValue(Param_WPODisableDistanceCm, WPODisable);
	MPCInst->SetScalarParameterValue(Param_WPOFadeStartCm, WPOFadeStart);
	MPCInst->SetScalarParameterValue(Param_SSSDisableDistanceCm, FProceduralTreeRuntimeModule::GetSSSDisableDistanceCm());
	MPCInst->SetScalarParameterValue(Param_DetailNormalDisableDistanceCm, FProceduralTreeRuntimeModule::GetDetailNormalDisableDistanceCm());
	MPCInst->SetScalarParameterValue(Param_FreezeFarWindForVSM, FProceduralTreeRuntimeModule::ShouldFreezeFarWindForVSM() ? 1.0f : 0.0f);

	MPCInst->SetVectorParameterValue(
		Param_WindDirAndPrecip,
		FLinearColor(WindDir.X, WindDir.Y, 0.85f + ClimateState.WindGustStrength * 0.5f, ClimateState.Precipitation));
}
