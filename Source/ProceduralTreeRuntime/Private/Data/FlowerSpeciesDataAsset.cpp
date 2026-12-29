#include "Data/FlowerSpeciesDataAsset.h"

void UFlowerSpeciesDataAsset::ApplyPreset(EFlowerSpeciesPresetBP InPreset)
{
	SpeciesPreset = InPreset;
	const PFT::FFlowerCoreParams Core = PFT::MakeFlowerPresetParams(static_cast<PFT::EFlowerSpeciesPreset>(InPreset));

	PetalMethod = static_cast<EPetalGeometryMethodBP>(Core.PetalMethod);
	Inflorescence = static_cast<EInflorescenceTypeBP>(Core.Inflorescence);
	LeafStyle = static_cast<EFlowerLeafStyleBP>(Core.LeafStyle);
	BloomOpenness = Core.BloomOpenness;
	PlantHeightCm = Core.PlantHeightCm;
	PetalLayers = Core.PetalLayers;
	PetalsPerLayer = Core.PetalsPerLayer;
	PetalLengthCm = Core.PetalLengthCm;
	PetalWidthCm = Core.PetalWidthCm;
	RuffleAmplitudeCm = Core.RuffleAmplitudeCm;
	InvoluteEdgeCurl = Core.InvoluteEdgeCurl;

	PetalBaseColor = FLinearColor(Core.PetalBaseColor.X, Core.PetalBaseColor.Y, Core.PetalBaseColor.Z, 1.0f);
	PetalMidColor  = FLinearColor(Core.PetalMidColor.X, Core.PetalMidColor.Y, Core.PetalMidColor.Z, 1.0f);
	PetalEdgeColor = FLinearColor(Core.PetalEdgeColor.X, Core.PetalEdgeColor.Y, Core.PetalEdgeColor.Z, 1.0f);
	LabellumColor  = FLinearColor(Core.LabellumColor.X, Core.LabellumColor.Y, Core.LabellumColor.Z, 1.0f);
	StamenColor    = FLinearColor(Core.StamenColor.X, Core.StamenColor.Y, Core.StamenColor.Z, 1.0f);
	StemLeafColor  = FLinearColor(Core.StemLeafColor.X, Core.StemLeafColor.Y, Core.StemLeafColor.Z, 1.0f);

	bIsSpiritFlower = Core.bIsSpiritFlower;
	SpiritEmissiveColor = FLinearColor(Core.SpiritEmissiveColor.X, Core.SpiritEmissiveColor.Y, Core.SpiritEmissiveColor.Z, 1.0f);
	SpiritEmissiveStrength = Core.SpiritEmissiveStrength;
}

PFT::FFlowerCoreParams UFlowerSpeciesDataAsset::ToCoreParams() const
{
	PFT::FFlowerCoreParams Out = PFT::MakeFlowerPresetParams(static_cast<PFT::EFlowerSpeciesPreset>(SpeciesPreset));
	Out.PetalMethod = static_cast<PFT::EPetalGeometryMethod>(PetalMethod);
	Out.Inflorescence = static_cast<PFT::EInflorescenceType>(Inflorescence);
	Out.LeafStyle = static_cast<PFT::EFlowerLeafStyle>(LeafStyle);
	Out.BloomOpenness = BloomOpenness;
	Out.PlantHeightCm = PlantHeightCm;
	Out.PetalLayers = PetalLayers;
	Out.PetalsPerLayer = PetalsPerLayer;
	Out.PetalLengthCm = PetalLengthCm;
	Out.PetalWidthCm = PetalWidthCm;
	Out.RuffleAmplitudeCm = RuffleAmplitudeCm;
	Out.InvoluteEdgeCurl = InvoluteEdgeCurl;

	Out.PetalBaseColor = PFT::Vec3(PetalBaseColor.R, PetalBaseColor.G, PetalBaseColor.B);
	Out.PetalMidColor  = PFT::Vec3(PetalMidColor.R, PetalMidColor.G, PetalMidColor.B);
	Out.PetalEdgeColor = PFT::Vec3(PetalEdgeColor.R, PetalEdgeColor.G, PetalEdgeColor.B);
	Out.LabellumColor  = PFT::Vec3(LabellumColor.R, LabellumColor.G, LabellumColor.B);
	Out.StamenColor    = PFT::Vec3(StamenColor.R, StamenColor.G, StamenColor.B);
	Out.StemLeafColor  = PFT::Vec3(StemLeafColor.R, StemLeafColor.G, StemLeafColor.B);

	Out.bIsSpiritFlower = bIsSpiritFlower;
	Out.SpiritEmissiveColor = PFT::Vec3(SpiritEmissiveColor.R, SpiritEmissiveColor.G, SpiritEmissiveColor.B);
	Out.SpiritEmissiveStrength = SpiritEmissiveStrength;
	return Out;
}

#if WITH_EDITOR
void UFlowerSpeciesDataAsset::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	if (PropertyChangedEvent.Property
		&& PropertyChangedEvent.Property->GetFName() == GET_MEMBER_NAME_CHECKED(UFlowerSpeciesDataAsset, SpeciesPreset))
	{
		ApplyPreset(SpeciesPreset);
	}
}
#endif
