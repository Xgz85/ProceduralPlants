#include "Customization/TreeSpeciesDetailsCustomization.h"

#include "Data/TreeSpeciesDataAsset.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FTreeSpeciesDetailsCustomization"

TSharedRef<IDetailCustomization> FTreeSpeciesDetailsCustomization::MakeInstance()
{
	return MakeShared<FTreeSpeciesDetailsCustomization>();
}

void FTreeSpeciesDetailsCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	TArray<TWeakObjectPtr<UObject>> SelectedObjects;
	DetailBuilder.GetObjectsBeingCustomized(SelectedObjects);

	IDetailCategoryBuilder& ActionsCat = DetailBuilder.EditCategory(
		TEXT("Quick Botanical Presets"),
		LOCTEXT("QuickPresetsCat", "Quick Botanical Presets"),
		ECategoryPriority::Important);

	auto MakePresetButton = [SelectedObjects](const FText& Label, ETreeSpeciesPresetBP Preset) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.Text(Label)
			.OnClicked_Lambda([SelectedObjects, Preset]() -> FReply
			{
				for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
				{
					if (UTreeSpeciesDataAsset* Species = Cast<UTreeSpeciesDataAsset>(Obj.Get()))
					{
						Species->Modify();
						Species->ApplyPreset(Preset);
						Species->MarkPackageDirty();
					}
				}
				return FReply::Handled();
			});
	};

	ActionsCat.AddCustomRow(LOCTEXT("PresetsRowFilter", "Apply Botanical Preset Row 1"))
	.WholeRowContent()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetOak", "Broadleaf Oak"), ETreeSpeciesPresetBP::BroadleafOak)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetMaple", "Japanese Maple"), ETreeSpeciesPresetBP::JapaneseMaple)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetPine", "Ancient Pine"), ETreeSpeciesPresetBP::AncientPine)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetSpruce", "Alpine Spruce"), ETreeSpeciesPresetBP::AlpineSpruce)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetWillow", "Weeping Willow"), ETreeSpeciesPresetBP::WeepingWillow)
		]
	];

	ActionsCat.AddCustomRow(LOCTEXT("PresetsRowFilter2", "Apply Botanical Preset Row 2"))
	.WholeRowContent()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetBirch", "Silver Birch"), ETreeSpeciesPresetBP::SilverBirch)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetBanyan", "Ancient Banyan"), ETreeSpeciesPresetBP::AncientBanyan)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetSakura", "Sakura Cherry"), ETreeSpeciesPresetBP::SakuraCherry)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetDeadwood", "Deadwood Snag"), ETreeSpeciesPresetBP::DeadwoodSapling)
		]
	];

	ActionsCat.AddCustomRow(LOCTEXT("PresetsRowFilter3", "Apply Botanical Preset Row 3"))
	.WholeRowContent()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetGinkgo", "Ginkgo Biloba"), ETreeSpeciesPresetBP::GinkgoBiloba)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetCypress", "Med. Cypress"), ETreeSpeciesPresetBP::MediterraneanCypress)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetAcacia", "Savanna Acacia"), ETreeSpeciesPresetBP::SavannaAcacia)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetPalm", "Coconut Palm"), ETreeSpeciesPresetBP::TropicalCoconutPalm)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetBaobab", "Ancient Baobab"), ETreeSpeciesPresetBP::AncientBaobab)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetRedwood", "Coast Redwood"), ETreeSpeciesPresetBP::CoastRedwood)
		]
	];
}

#undef LOCTEXT_NAMESPACE
