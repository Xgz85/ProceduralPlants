#pragma once

#include "Core/FlowerCoreParams.h"
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FlowerSpeciesDataAsset.generated.h"

UENUM(BlueprintType)
enum class EFlowerSpeciesPresetBP : uint8
{
	Rose = 0                   UMETA(DisplayName = "Rose (玫瑰/月季)"),
	Peony = 1                  UMETA(DisplayName = "Peony (牡丹)"),
	Tulip = 2                  UMETA(DisplayName = "Tulip (郁金香)"),
	Lotus = 3                  UMETA(DisplayName = "Lotus (荷花/睡莲)"),
	Sunflower = 4              UMETA(DisplayName = "Sunflower (向日葵)"),
	Lily = 5                   UMETA(DisplayName = "Lily (百合)"),
	Orchid = 6                 UMETA(DisplayName = "Orchid (蝴蝶兰)"),
	MorningGlory = 7           UMETA(DisplayName = "Morning Glory (牵牛花)"),
	LilyOfTheValley = 8        UMETA(DisplayName = "Lily of the Valley (铃兰)"),
	Lavender = 9               UMETA(DisplayName = "Lavender (薰衣草)"),
	Hydrangea = 10             UMETA(DisplayName = "Hydrangea (绣球花)"),
	Daisy = 11                 UMETA(DisplayName = "Daisy (雏菊)"),
	Poppy = 12                 UMETA(DisplayName = "Poppy (虞美人)"),
	SpiderLily = 13            UMETA(DisplayName = "Spider Lily (彼岸花)"),
	NinePetalSpiritLotus = 14  UMETA(DisplayName = "Nine-Petal Spirit Lotus (灵花·九瓣金莲)"),
	StarlightSpiritOrchid = 15 UMETA(DisplayName = "Starlight Spirit Orchid (灵花·星辉幽兰)"),
	NetherworldSpiritLily = 16 UMETA(DisplayName = "Netherworld Spirit Lily (灵花·九幽彼岸灵花)")
};

UENUM(BlueprintType)
enum class EPetalGeometryMethodBP : uint8
{
	ParametricCupped = 0   UMETA(DisplayName = "M1: Parametric Cupped Grid"),
	RuffledBuckled = 1     UMETA(DisplayName = "M2: Ruffled & Buckled Edge"),
	SpiralInvolute = 2     UMETA(DisplayName = "M3: Logarithmic Spiral Involute"),
	TrumpetBellLoft = 3    UMETA(DisplayName = "M4: Trumpet / Bell Revolution Loft"),
	ZygomorphicOrchid = 4  UMETA(DisplayName = "M5: Zygomorphic Bilateral Orchid/Lip")
};

UENUM(BlueprintType)
enum class EInflorescenceTypeBP : uint8
{
	Solitary = 0,
	ClusterUmbel = 1,
	HemisphereCorymb = 2,
	SpikeWhorled = 3,
	ArchingRaceme = 4,
	ClumpMultiStem = 5
};

UENUM(BlueprintType)
enum class EFlowerLeafStyleBP : uint8
{
	StrapClasping = 0,
	CordateHeart = 1,
	PeltateLotusPad = 2,
	SerratedOvate = 3,
	LanceolateSlender = 4,
	CompoundRose = 5
};

/**
 * Editable botanical & Xianxia Spirit Flower DataAsset driving the pure-C++ multi-method FlowerMeshBuilder (M1..M7).
 */
UCLASS(BlueprintType)
class PROCEDURALTREERUNTIME_API UFlowerSpeciesDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01 Species Preset")
	EFlowerSpeciesPresetBP SpeciesPreset = EFlowerSpeciesPresetBP::Rose;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01 Species Preset")
	EPetalGeometryMethodBP PetalMethod = EPetalGeometryMethodBP::SpiralInvolute;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01 Species Preset")
	EInflorescenceTypeBP Inflorescence = EInflorescenceTypeBP::Solitary;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "01 Species Preset")
	EFlowerLeafStyleBP LeafStyle = EFlowerLeafStyleBP::CompoundRose;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02 Morphology", meta = (ClampMin = "0.08", ClampMax = "1.0"))
	float BloomOpenness = 0.88f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02 Morphology", meta = (ClampMin = "8.0", ClampMax = "300.0"))
	float PlantHeightCm = 54.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02 Morphology", meta = (ClampMin = "1", ClampMax = "10"))
	int32 PetalLayers = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02 Morphology", meta = (ClampMin = "2", ClampMax = "36"))
	int32 PetalsPerLayer = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02 Morphology", meta = (ClampMin = "0.5", ClampMax = "40.0"))
	float PetalLengthCm = 7.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02 Morphology", meta = (ClampMin = "0.5", ClampMax = "30.0"))
	float PetalWidthCm = 7.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02 Morphology", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float RuffleAmplitudeCm = 0.28f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "02 Morphology", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float InvoluteEdgeCurl = 0.72f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03 Pigments & Optics")
	FLinearColor PetalBaseColor = FLinearColor(0.26f, 0.008f, 0.022f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03 Pigments & Optics")
	FLinearColor PetalMidColor = FLinearColor(0.58f, 0.022f, 0.055f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03 Pigments & Optics")
	FLinearColor PetalEdgeColor = FLinearColor(0.74f, 0.075f, 0.115f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03 Pigments & Optics")
	FLinearColor LabellumColor = FLinearColor(0.58f, 0.06f, 0.24f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03 Pigments & Optics")
	FLinearColor StamenColor = FLinearColor(0.72f, 0.50f, 0.04f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "03 Pigments & Optics")
	FLinearColor StemLeafColor = FLinearColor(0.036f, 0.115f, 0.028f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04 Spirit Flower")
	bool bIsSpiritFlower = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04 Spirit Flower")
	FLinearColor SpiritEmissiveColor = FLinearColor(2.8f, 1.85f, 0.28f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "04 Spirit Flower", meta = (ClampMin = "0.0", ClampMax = "10.0"))
	float SpiritEmissiveStrength = 0.0f;

	UFUNCTION(BlueprintCallable, Category = "Procedural Flower")
	void ApplyPreset(EFlowerSpeciesPresetBP InPreset);

	PFT::FFlowerCoreParams ToCoreParams() const;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
