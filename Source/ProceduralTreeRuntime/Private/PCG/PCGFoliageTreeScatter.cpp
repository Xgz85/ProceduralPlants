#include "PCG/PCGFoliageTreeScatter.h"

#include "Core/ForestScatterCore.h"
#include "Data/PCGBasePointData.h"
#include "Data/TreeVariantPoolAsset.h"
#include "Metadata/PCGMetadata.h"
#include "Metadata/PCGMetadataAttributeTpl.h"
#include "PCGContext.h"
#include "PCGPin.h"

#define LOCTEXT_NAMESPACE "UPCGFoliageTreeScatterSettings"

const FName UPCGFoliageTreeScatterSettings::Attr_VariantIndex(TEXT("PFT_VariantIndex"));
const FName UPCGFoliageTreeScatterSettings::Attr_PID0_ColorSeed(TEXT("PFT_ColorSeed"));
const FName UPCGFoliageTreeScatterSettings::Attr_PID1_WindPhase(TEXT("PFT_WindPhase"));
const FName UPCGFoliageTreeScatterSettings::Attr_PID2_LocalTempOffsetC(TEXT("PFT_LocalTempOffsetC"));
const FName UPCGFoliageTreeScatterSettings::Attr_PID3_PhenologyOffset(TEXT("PFT_PhenologyOffset"));
const FName UPCGFoliageTreeScatterSettings::Attr_PID4_HealthVitality(TEXT("PFT_HealthVitality"));
const FName UPCGFoliageTreeScatterSettings::Attr_PID5_SnowExposure(TEXT("PFT_SnowExposure"));
const FName UPCGFoliageTreeScatterSettings::Attr_PID6_NormalizedAge(TEXT("PFT_NormalizedAge"));
const FName UPCGFoliageTreeScatterSettings::Attr_PID7_BarkMossOverride(TEXT("PFT_BarkMossOverride"));

#if WITH_EDITOR
FText UPCGFoliageTreeScatterSettings::GetDefaultNodeTitle() const
{
	return LOCTEXT("NodeTitle", "Procedural Tree Scatter & Climate Enrich");
}
#endif

TArray<FPCGPinProperties> UPCGFoliageTreeScatterSettings::InputPinProperties() const
{
	return Super::DefaultPointInputPinProperties();
}

TArray<FPCGPinProperties> UPCGFoliageTreeScatterSettings::OutputPinProperties() const
{
	return Super::DefaultPointOutputPinProperties();
}

FPCGElementPtr UPCGFoliageTreeScatterSettings::CreateElement() const
{
	return MakeShared<FPCGFoliageTreeScatterElement>();
}

bool FPCGFoliageTreeScatterElement::ExecuteInternal(FPCGContext* Context) const
{
	const UPCGFoliageTreeScatterSettings* Settings = Context->GetInputSettings<UPCGFoliageTreeScatterSettings>();
	check(Settings);

	const UTreeVariantPoolAsset* Pool = Settings->VariantPool;
	const int32 NumVariants = (Pool && !Pool->Variants.IsEmpty()) ? Pool->Variants.Num() : 1;

	float AvgCanopyRadiusCm = 420.0f;
	if (Pool && !Pool->Variants.IsEmpty())
	{
		float SumR = 0.0f;
		for (const FTreeVariantEntry& Entry : Pool->Variants)
		{
			SumR += FMath::Max(80.0f, Entry.CanopyRadiusCm);
		}
		AvgCanopyRadiusCm = SumR / static_cast<float>(Pool->Variants.Num());
	}

	PFT::FForestScatterConfig ScatterCfg;
	ScatterCfg.MaxSlopeDegrees = Settings->MaxSlopeDegrees;
	ScatterCfg.MinSpacingCm = AvgCanopyRadiusCm * FMath::Max(0.25f, Settings->CanopySpacingMultiplier);
	ScatterCfg.SeaLevelWorldZCm = Settings->SeaLevelWorldZCm;
	ScatterCfg.GlobalBaseTempC = Settings->ReferenceBaseTempC;
	ScatterCfg.AltitudeLapseRateCPer100m = Settings->AltitudeLapseRateCPer100m;
	ScatterCfg.MinViableTempC = Settings->MinViableTempC;
	ScatterCfg.MaxViableTempC = Settings->MaxViableTempC;
	ScatterCfg.ScaleMin = Settings->MinScale;
	ScatterCfg.ScaleMax = FMath::Max(Settings->MinScale, Settings->MaxScale);
	ScatterCfg.NumVariants = NumVariants;

	const TArray<FPCGTaggedData> Inputs = Context->InputData.GetInputsByPin(PCGPinConstants::DefaultInputLabel);
	for (const FPCGTaggedData& Input : Inputs)
	{
		const UPCGBasePointData* InPointData = Cast<UPCGBasePointData>(Input.Data);
		if (!InPointData || InPointData->IsEmpty())
		{
			continue;
		}

		const int32 InCount = InPointData->GetNumPoints();
		const TConstPCGValueRange<FTransform> InTransforms = InPointData->GetConstTransformValueRange();
		const TConstPCGValueRange<int32> InSeeds = InPointData->GetConstSeedValueRange();

		std::vector<PFT::FForestCandidatePoint> Candidates;
		Candidates.reserve(static_cast<size_t>(InCount));
		for (int32 i = 0; i < InCount; ++i)
		{
			const FTransform& Xform = InTransforms[i];
			PFT::FForestCandidatePoint Cand;
			Cand.Position = PFT::FromFVector(Xform.GetLocation());
			Cand.SurfaceNormal = PFT::FromFVector(Xform.GetUnitAxis(EAxis::Z));
			Cand.SeedHash = static_cast<uint32_t>(InSeeds[i]) ^ static_cast<uint32_t>(Settings->Seed);
			Candidates.push_back(Cand);
		}

		const std::vector<PFT::FForestAcceptedTree> Accepted = PFT::FForestScatterSolver::FilterAndEnrich(Candidates, ScatterCfg);

		UPCGBasePointData* OutPointData = FPCGContext::NewPointData_AnyThread(Context);
		OutPointData->InitializeFromData(InPointData);
		OutPointData->AllocateProperties(EPCGPointNativeProperties::Transform | EPCGPointNativeProperties::Seed | EPCGPointNativeProperties::MetadataEntry);
		OutPointData->SetNumPoints(static_cast<int32>(Accepted.size()), true);

		UPCGMetadata* OutMeta = OutPointData->MutableMetadata();
		FPCGMetadataAttribute<int32>* VariantAttr = OutMeta->FindOrCreateAttribute<int32>(UPCGFoliageTreeScatterSettings::Attr_VariantIndex, 0);
		FPCGMetadataAttribute<float>* PIDAttrs[8] = {
			OutMeta->FindOrCreateAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID0_ColorSeed, 0.5f),
			OutMeta->FindOrCreateAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID1_WindPhase, 0.0f),
			OutMeta->FindOrCreateAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID2_LocalTempOffsetC, 0.0f),
			OutMeta->FindOrCreateAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID3_PhenologyOffset, 0.0f),
			OutMeta->FindOrCreateAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID4_HealthVitality, 1.0f),
			OutMeta->FindOrCreateAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID5_SnowExposure, 0.85f),
			OutMeta->FindOrCreateAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID6_NormalizedAge, 0.7f),
			OutMeta->FindOrCreateAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID7_BarkMossOverride, 0.5f)
		};

		TPCGValueRange<FTransform> OutTransforms = OutPointData->GetTransformValueRange(true);
		TPCGValueRange<int32> OutSeeds = OutPointData->GetSeedValueRange(true);
		TPCGValueRange<int64> OutEntries = OutPointData->GetMetadataEntryValueRange(true);

		for (int32 idx = 0; idx < static_cast<int32>(Accepted.size()); ++idx)
		{
			const PFT::FForestAcceptedTree& Tree = Accepted[static_cast<size_t>(idx)];
			const int32 SrcIdx = Tree.SourceIndex;

			// Keep tree upright with random yaw and slight organic ground tilt
			const FQuat YawRot(FVector::UpVector, FMath::DegreesToRadians(Tree.YawDeg));
			const FTransform OutXform(YawRot, PFT::ToFVector(Tree.Position), FVector(Tree.UniformScale));
			OutTransforms[idx] = OutXform;
			OutSeeds[idx] = InSeeds[SrcIdx];

			int32 ChosenVariant = Tree.VariantIndex;
			if (Pool && !Pool->Variants.IsEmpty())
			{
				ChosenVariant = Pool->SelectVariantIndex(static_cast<uint32>(InSeeds[SrcIdx]) ^ static_cast<uint32>(idx * 2654435761u));
			}

			PCGMetadataEntryKey EntryKey = OutEntries[idx];
			OutMeta->InitializeOnSet(EntryKey);
			OutEntries[idx] = EntryKey;

			if (VariantAttr)
			{
				VariantAttr->SetValue(EntryKey, ChosenVariant);
			}
			for (int32 p = 0; p < 8; ++p)
			{
				if (PIDAttrs[p])
				{
					PIDAttrs[p]->SetValue(EntryKey, Tree.PID[p]);
				}
			}
		}

		FPCGTaggedData& OutTagged = Context->OutputData.TaggedData.Add_GetRef(Input);
		OutTagged.Data = OutPointData;
	}

	return true;
}

#undef LOCTEXT_NAMESPACE
