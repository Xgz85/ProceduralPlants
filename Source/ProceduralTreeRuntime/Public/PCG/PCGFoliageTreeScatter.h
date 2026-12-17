#pragma once

#include "CoreMinimal.h"
#include "PCGElement.h"
#include "PCGSettings.h"
#include "PCGFoliageTreeScatter.generated.h"

class UTreeVariantPoolAsset;

/**
 * Custom UE 5.9 PCG Node: Filters input surface points by terrain slope, altitude-temperature viability,
 * and Poisson canopy spacing, then enriches surviving points with VariantIndex + all 8 PID[0..7]
 * climate/phenology/variation attributes for GPU-driven forests.
 */
UCLASS(BlueprintType, ClassGroup = (Procedural))
class PROCEDURALTREERUNTIME_API UPCGFoliageTreeScatterSettings : public UPCGSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings", meta = (PCG_Overridable))
	TObjectPtr<UTreeVariantPoolAsset> VariantPool;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Filtering", meta = (ClampMin = "0.0", ClampMax = "85.0", PCG_Overridable))
	float MaxSlopeDegrees = 38.0f;

	/** Minimum spacing between tree trunks as a multiple of average variant canopy radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Filtering", meta = (ClampMin = "0.25", ClampMax = "4.0", PCG_Overridable))
	float CanopySpacingMultiplier = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate Filtering", meta = (PCG_Overridable))
	float ReferenceBaseTempC = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate Filtering", meta = (PCG_Overridable))
	float AltitudeLapseRateCPer100m = -0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate Filtering", meta = (PCG_Overridable))
	float SeaLevelWorldZCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate Filtering", meta = (PCG_Overridable))
	float MinViableTempC = -15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Climate Filtering", meta = (PCG_Overridable))
	float MaxViableTempC = 38.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Variation", meta = (ClampMin = "0.2", ClampMax = "3.0", PCG_Overridable))
	float MinScale = 0.82f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Variation", meta = (ClampMin = "0.2", ClampMax = "3.0", PCG_Overridable))
	float MaxScale = 1.24f;

	/** Standard PCG attribute names written by this node and read by UPCGFoliageTreeSpawnerSettings */
	static const FName Attr_VariantIndex;
	static const FName Attr_PID0_ColorSeed;
	static const FName Attr_PID1_WindPhase;
	static const FName Attr_PID2_LocalTempOffsetC;
	static const FName Attr_PID3_PhenologyOffset;
	static const FName Attr_PID4_HealthVitality;
	static const FName Attr_PID5_SnowExposure;
	static const FName Attr_PID6_NormalizedAge;
	static const FName Attr_PID7_BarkMossOverride;

#if WITH_EDITOR
	virtual FName GetDefaultNodeName() const override { return FName(TEXT("ProceduralFoliageTreeScatter")); }
	virtual FText GetDefaultNodeTitle() const override;
	virtual EPCGSettingsType GetType() const override { return EPCGSettingsType::Filter; }
#endif

	virtual bool UseSeed() const override { return true; }

protected:
	virtual TArray<FPCGPinProperties> InputPinProperties() const override;
	virtual TArray<FPCGPinProperties> OutputPinProperties() const override;
	virtual FPCGElementPtr CreateElement() const override;
};

class FPCGFoliageTreeScatterElement : public IPCGElement
{
protected:
	virtual bool ExecuteInternal(FPCGContext* Context) const override;
};
