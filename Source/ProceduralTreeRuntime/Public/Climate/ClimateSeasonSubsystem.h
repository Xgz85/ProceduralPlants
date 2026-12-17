#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ClimateSeasonSubsystem.generated.h"

class UMaterialParameterCollection;

USTRUCT(BlueprintType)
struct PROCEDURALTREERUNTIME_API FTreeClimateState
{
	GENERATED_BODY()

	/** Day of year in [0, 365): ~80 Spring, ~172 Summer, ~265 Autumn, ~355 Winter */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "0.0", ClampMax = "365.0"))
	float DayOfYear = 172.0f;

	/** Global sea-level reference temperature in Celsius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "-40.0", ClampMax = "50.0"))
	float GlobalBaseTemperatureC = 22.0f;

	/** Standard atmospheric lapse rate (°C per 100m elevation gain, typically -0.65) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "-2.0", ClampMax = "0.0"))
	float AltitudeLapseRateCPer100m = -0.65f;

	/** Reference sea-level Z height in world cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate")
	float SeaLevelWorldZCm = 0.0f;

	/** Global snow availability [0..1] (only settles where local altitude temp <= ~2°C) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SnowAccumulation = 0.0f;

	/** Precipitation / moisture multiplier [0..1] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Precipitation = 0.2f;

	/** Wind direction in world XY */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind")
	FVector2D WindDirectionXY = FVector2D(1.0f, 0.25f);

	/** Wind speed in meters per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind", meta = (ClampMin = "0.0", ClampMax = "40.0"))
	float WindSpeedMps = 4.5f;

	/** Wind gust turbulence strength [0..2] */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float WindGustStrength = 0.45f;

	/** Optional automatic time progression (days per real-time second; 0 = manual/static) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Progression", meta = (ClampMin = "0.0", ClampMax = "60.0"))
	float DaysPerSecond = 0.0f;

	/** Automatically derive seasonal temperature curve from DayOfYear when DaysPerSecond > 0 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Time Progression")
	bool bAutoDeriveSeasonalTemperature = false;
};

/**
 * Single centralized per-world climate & phenology subsystem.
 * Drives MPC_ClimateSeason once per frame (ZERO per-tree Tick, ZERO runtime mesh rebuilds).
 */
UCLASS()
class PROCEDURALTREERUNTIME_API UClimateSeasonSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickableInEditor() const override { return true; }
	virtual TStatId GetStatId() const override;

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Climate")
	void SetClimateMPC(UMaterialParameterCollection* InMPC);

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Climate")
	UMaterialParameterCollection* GetClimateMPC() const { return ClimateMPC; }

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Climate")
	void SetClimateState(const FTreeClimateState& NewState);

	UFUNCTION(BlueprintPure, Category = "Procedural Tree|Climate")
	const FTreeClimateState& GetClimateState() const { return ClimateState; }

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Climate")
	void SetSeasonAndTemperature(float DayOfYear, float BaseTemperatureC, float SnowAccumulation = 0.0f);

	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Climate")
	void SetWindParameters(FVector2D DirectionXY, float SpeedMps, float GustStrength);

	/** Compute local temperature (°C) at a given world Z height using lapse rate */
	UFUNCTION(BlueprintPure, Category = "Procedural Tree|Climate")
	float ComputeTemperatureAtWorldZ(float WorldZCm, float ExtraLocalOffsetC = 0.0f) const;

	/** Force-push current state + CVar VSM/degradation cutoffs to MPC_ClimateSeason immediately */
	UFUNCTION(BlueprintCallable, Category = "Procedural Tree|Climate")
	void PushParametersToMPC();

	/** Canonical MPC parameter names shared with FTreeAssetFactory and HLSL shaders */
	static const FName Param_SeasonDayNormalized;
	static const FName Param_GlobalBaseTempC;
	static const FName Param_AltitudeLapseRate;
	static const FName Param_SeaLevelWorldZCm;
	static const FName Param_SnowAccumulation;
	static const FName Param_WindSpeedMps;
	static const FName Param_WindGustStrength;
	static const FName Param_WindTimeAccumulated;
	static const FName Param_WPODisableDistanceCm;
	static const FName Param_WPOFadeStartCm;
	static const FName Param_SSSDisableDistanceCm;
	static const FName Param_DetailNormalDisableDistanceCm;
	static const FName Param_FreezeFarWindForVSM;
	static const FName Param_WindDirAndPrecip;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> ClimateMPC;

	UPROPERTY()
	FTreeClimateState ClimateState;

	double AccumulatedWindTime = 0.0;
};
