#include "Data/TreeVariantPoolAsset.h"

int32 UTreeVariantPoolAsset::SelectVariantIndex(uint32 DeterministicHash) const
{
	if (Variants.IsEmpty())
	{
		return INDEX_NONE;
	}

	float TotalWeight = 0.0f;
	for (const FTreeVariantEntry& Entry : Variants)
	{
		TotalWeight += FMath::Max(0.01f, Entry.SelectionWeight);
	}

	const float Normalized = static_cast<float>(DeterministicHash & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
	float Target = Normalized * TotalWeight;
	for (int32 i = 0; i < Variants.Num(); ++i)
	{
		Target -= FMath::Max(0.01f, Variants[i].SelectionWeight);
		if (Target <= 0.0f)
		{
			return i;
		}
	}
	return Variants.Num() - 1;
}

FPrimaryAssetId UTreeVariantPoolAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(FPrimaryAssetType(TEXT("TreeVariantPool")), GetFName());
}
