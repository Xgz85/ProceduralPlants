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

	ActionsCat.AddCustomRow(LOCTEXT("PresetsRowFilter", "Apply Botanical Preset"))
	.WholeRowContent()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetOak", "Broadleaf Oak"), ETreeSpeciesPresetBP::BroadleafOak)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetPine", "Ancient Pine"), ETreeSpeciesPresetBP::AncientPine)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetBanyan", "Ancient Banyan"), ETreeSpeciesPresetBP::AncientBanyan)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
		[
			MakePresetButton(LOCTEXT("PresetDeadwood", "Deadwood / Sapling"), ETreeSpeciesPresetBP::DeadwoodSapling)
		]
	];
}

#undef LOCTEXT_NAMESPACE
