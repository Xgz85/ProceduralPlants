#include "Customization/TreePreviewActorCustomization.h"

#include "Baking/TreeAssetFactory.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Preview/ProceduralTreePreviewActor.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FTreePreviewActorCustomization"

TSharedRef<IDetailCustomization> FTreePreviewActorCustomization::MakeInstance()
{
	return MakeShared<FTreePreviewActorCustomization>();
}

void FTreePreviewActorCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	TArray<TWeakObjectPtr<UObject>> SelectedObjects;
	DetailBuilder.GetObjectsBeingCustomized(SelectedObjects);

	IDetailCategoryBuilder& ToolCat = DetailBuilder.EditCategory(
		TEXT("Tree Authoring Actions"),
		LOCTEXT("TreeAuthoringCat", "Tree Authoring Actions"),
		ECategoryPriority::Important);

	ToolCat.AddCustomRow(LOCTEXT("PreviewActionsFilter", "Preview & Season Controls"))
	.WholeRowContent()
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("RebuildBtn", "Rebuild Preview"))
				.OnClicked_Lambda([SelectedObjects]() -> FReply
				{
					for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
					{
						if (AProceduralTreePreviewActor* Actor = Cast<AProceduralTreePreviewActor>(Obj.Get()))
						{
							Actor->RebuildPreviewAsync();
						}
					}
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("RandomSeedBtn", "Randomize Seed"))
				.OnClicked_Lambda([SelectedObjects]() -> FReply
				{
					for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
					{
						if (AProceduralTreePreviewActor* Actor = Cast<AProceduralTreePreviewActor>(Obj.Get()))
						{
							Actor->Modify();
							Actor->PreviewSeed = FMath::RandRange(1, 999999);
							Actor->RebuildPreviewAsync();
						}
					}
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("SeasonSpring", "Spring (14C)"))
				.OnClicked_Lambda([SelectedObjects]() -> FReply
				{
					for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
					{
						if (AProceduralTreePreviewActor* Actor = Cast<AProceduralTreePreviewActor>(Obj.Get()))
						{
							Actor->PreviewDayOfYear = 105.0f;
							Actor->PreviewTemperatureC = 14.0f;
							Actor->PreviewSnowAccumulation = 0.0f;
							Actor->SyncClimatePreviewToWorld();
						}
					}
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("SeasonSummer", "Summer (26C)"))
				.OnClicked_Lambda([SelectedObjects]() -> FReply
				{
					for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
					{
						if (AProceduralTreePreviewActor* Actor = Cast<AProceduralTreePreviewActor>(Obj.Get()))
						{
							Actor->PreviewDayOfYear = 185.0f;
							Actor->PreviewTemperatureC = 26.0f;
							Actor->PreviewSnowAccumulation = 0.0f;
							Actor->SyncClimatePreviewToWorld();
						}
					}
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("SeasonAutumn", "Autumn (8C)"))
				.OnClicked_Lambda([SelectedObjects]() -> FReply
				{
					for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
					{
						if (AProceduralTreePreviewActor* Actor = Cast<AProceduralTreePreviewActor>(Obj.Get()))
						{
							Actor->PreviewDayOfYear = 290.0f;
							Actor->PreviewTemperatureC = 8.0f;
							Actor->PreviewSnowAccumulation = 0.0f;
							Actor->SyncClimatePreviewToWorld();
						}
					}
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("SeasonWinter", "Winter (-5C Snow)"))
				.OnClicked_Lambda([SelectedObjects]() -> FReply
				{
					for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
					{
						if (AProceduralTreePreviewActor* Actor = Cast<AProceduralTreePreviewActor>(Obj.Get()))
						{
							Actor->PreviewDayOfYear = 15.0f;
							Actor->PreviewTemperatureC = -5.0f;
							Actor->PreviewSnowAccumulation = 0.90f;
							Actor->SyncClimatePreviewToWorld();
						}
					}
					return FReply::Handled();
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("BakeStaticMeshBtn", "Bake High-Res StaticMesh + Impostor"))
				.OnClicked_Lambda([SelectedObjects]() -> FReply
				{
					for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
					{
						if (AProceduralTreePreviewActor* Actor = Cast<AProceduralTreePreviewActor>(Obj.Get()))
						{
							Actor->BakeHighResStaticMesh();
						}
					}
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("BakeVariantPoolBtn", "Batch Generate Variant Pool"))
				.OnClicked_Lambda([SelectedObjects]() -> FReply
				{
					for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
					{
						if (AProceduralTreePreviewActor* Actor = Cast<AProceduralTreePreviewActor>(Obj.Get()))
						{
							Actor->BakeVariantSeedPool();
						}
					}
					return FReply::Handled();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("InitCoreAssetsBtn", "Init Core Materials / MPC / Presets"))
				.OnClicked_Lambda([]() -> FReply
				{
					FTreeAssetFactory::InitializeOrRebuildCoreAssets();
					return FReply::Handled();
				})
			]
		]
	];
}

#undef LOCTEXT_NAMESPACE
