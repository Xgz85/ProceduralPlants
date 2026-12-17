#include "ProceduralTreeEditorModule.h"

#include "Baking/TreeAssetFactory.h"
#include "Benchmark/TreeBenchmarkSceneBuilder.h"
#include "Customization/TreePreviewActorCustomization.h"
#include "Customization/TreeSpeciesDetailsCustomization.h"
#include "Data/TreeSpeciesDataAsset.h"
#include "Editor.h"
#include "Modules/ModuleManager.h"
#include "Preview/ProceduralTreePreviewActor.h"
#include "PropertyEditorModule.h"
#include "ToolMenus.h"

DEFINE_LOG_CATEGORY(LogProceduralTreeEditor);

#define LOCTEXT_NAMESPACE "FProceduralTreeEditorModule"

namespace
{
	UWorld* GetActiveEditorWorld()
	{
		return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	}

	void RegisterProceduralTreeMenus()
	{
		FToolMenuOwnerScoped OwnerScoped(UE_MODULE_NAME);
		if (UToolMenu* ToolsMenu = UToolMenus::Get()->ExtendMenu(TEXT("LevelEditor.MainMenu.Tools")))
		{
			FToolMenuSection& Section = ToolsMenu->FindOrAddSection(TEXT("ProceduralFoliageTree"));
			Section.Label = LOCTEXT("PFTToolsLabel", "Procedural Foliage Tree");

			Section.AddMenuEntry(
				TEXT("PFT_InitCoreAssets"),
				LOCTEXT("InitCoreAssetsLabel", "1. Initialize Core Tree Assets (MPC + Materials + 4 Presets)"),
				LOCTEXT("InitCoreAssetsTip", "Creates MPC_ClimateSeason, Master Bark/Foliage/Blossom/Impostor Materials with DitheredLODTransition, and 4 species preset DataAssets."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateLambda([]()
				{
					FTreeAssetFactory::InitializeOrRebuildCoreAssets();
				})));

			Section.AddMenuEntry(
				TEXT("PFT_BenchClassic20k"),
				LOCTEXT("BenchClassicLabel", "2. Spawn 20,000-Tree Benchmark Forest (Classic LOD + Impostor)"),
				LOCTEXT("BenchClassicTip", "Bakes variant pools and spawns a 20,000-tree multi-elevation mountain/valley forest using VSM-safe HISM."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateLambda([]()
				{
					FTreeBenchmarkSceneBuilder::SpawnBenchmarkForest(GetActiveEditorWorld(), 20000, 1600.0f, 450.0f, false);
				})));

			Section.AddMenuEntry(
				TEXT("PFT_BenchNanite20k"),
				LOCTEXT("BenchNaniteLabel", "3. Spawn 20,000-Tree Benchmark Forest (UE 5.9 Nanite Foliage)"),
				LOCTEXT("BenchNaniteTip", "Bakes UE 5.9 Nanite Voxelize variant pools and spawns a 20,000-tree multi-elevation forest using GPU-culled ISM."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateLambda([]()
				{
					FTreeBenchmarkSceneBuilder::SpawnBenchmarkForest(GetActiveEditorWorld(), 20000, 1600.0f, 450.0f, true);
				})));

			Section.AddMenuEntry(
				TEXT("PFT_AuditPerf"),
				LOCTEXT("AuditPerfLabel", "4. Run Forest Performance & VSM Compliance Audit"),
				LOCTEXT("AuditPerfTip", "Logs live instance counts, ISM/HISM component counts, VSM WPO cutoff compliance, and UE5.9 profiling commands."),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateLambda([]()
				{
					FTreeBenchmarkSceneBuilder::GeneratePerformanceAuditReport(GetActiveEditorWorld());
				})));
		}
	}
} // namespace

void FProceduralTreeEditorModule::StartupModule()
{
	FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	PropertyModule.RegisterCustomClassLayout(
		UTreeSpeciesDataAsset::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FTreeSpeciesDetailsCustomization::MakeInstance));
	PropertyModule.RegisterCustomClassLayout(
		AProceduralTreePreviewActor::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FTreePreviewActorCustomization::MakeInstance));
	PropertyModule.NotifyCustomizationModuleChanged();

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterProceduralTreeMenus));

	UE_LOG(LogProceduralTreeEditor, Log, TEXT("ProceduralTreeEditor module started with Details Customizations, Baking Tools & Benchmark Menu."));
}

void FProceduralTreeEditorModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);

	if (FModuleManager::Get().IsModuleLoaded(TEXT("PropertyEditor")))
	{
		FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		PropertyModule.UnregisterCustomClassLayout(UTreeSpeciesDataAsset::StaticClass()->GetFName());
		PropertyModule.UnregisterCustomClassLayout(AProceduralTreePreviewActor::StaticClass()->GetFName());
	}
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FProceduralTreeEditorModule, ProceduralTreeEditor)
