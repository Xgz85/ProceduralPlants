#include "Baking/ProceduralTreeEditorLibrary.h"

#include "Baking/FlowerAssetBuilder.h"
#include "Baking/TreeAssetFactory.h"
#include "Baking/TreeStaticMeshExporter.h"
#include "Benchmark/GroundEcologyBuilder.h"
#include "Benchmark/TreeBenchmarkSceneBuilder.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "LevelEditorViewport.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralTreeEditorModule.h"
#include "ShaderCompiler.h"
#include "TextureCompiler.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

namespace
{
	UWorld* ResolveEditorWorld(UObject* WorldContextObject)
	{
		if (WorldContextObject)
		{
			if (UWorld* W = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr)
			{
				return W;
			}
		}
		return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	}

	bool WriteFColorArrayAsPng(const TArray<FColor>& Pixels, int32 Width, int32 Height, const FString& OutputPngPath, bool bForceOpaqueAlpha = true)
	{
		if (Width <= 0 || Height <= 0 || Pixels.Num() < Width * Height)
		{
			return false;
		}

		TArray<FColor> Copy = Pixels;
		if (bForceOpaqueAlpha)
		{
			for (FColor& C : Copy)
			{
				C.A = 255;
			}
		}

		TArray64<uint8> PngBytes;
		FImageUtils::PNGCompressImageArray(Width, Height, TArrayView64<const FColor>(Copy.GetData(), static_cast<int64>(Width) * Height), PngBytes);
		if (PngBytes.IsEmpty())
		{
			return false;
		}

		const FString Dir = FPaths::GetPath(OutputPngPath);
		if (!Dir.IsEmpty())
		{
			IFileManager::Get().MakeDirectory(*Dir, true);
		}
		return FFileHelper::SaveArrayToFile(PngBytes, *OutputPngPath);
	}

	FLevelEditorViewportClient* FindPerspectiveViewportClient()
	{
		if (GCurrentLevelEditingViewportClient && GCurrentLevelEditingViewportClient->IsPerspective())
		{
			return GCurrentLevelEditingViewportClient;
		}
		if (GEditor)
		{
			for (FLevelEditorViewportClient* Client : GEditor->GetLevelViewportClients())
			{
				if (Client && Client->IsPerspective())
				{
					return Client;
				}
			}
		}
		return GCurrentLevelEditingViewportClient;
	}
} // namespace

bool UProceduralTreeEditorLibrary::InitializeCoreTreeAssets(const FString& RootPackageFolder)
{
	const FTreeCoreAssetBundle Bundle = FTreeAssetFactory::InitializeOrRebuildCoreAssets(RootPackageFolder);
	return Bundle.ClimateMPC != nullptr && Bundle.BarkMasterMaterial != nullptr && Bundle.FoliageMasterMaterial != nullptr && Bundle.ImpostorMasterMaterial != nullptr;
}

UStaticMesh* UProceduralTreeEditorLibrary::BakeSingleSpeciesTree(
	UTreeSpeciesDataAsset* SpeciesAsset,
	int32 Seed,
	const FString& OutputPackageFolder,
	const FString& BaseAssetName)
{
	if (!SpeciesAsset)
	{
		return nullptr;
	}
	const PFT::FTreeCoreParams Params = SpeciesAsset->ToCoreParams(-1.0f, /*bFastPreview=*/false);
	const FTreeBakeResult Res = FTreeStaticMeshExporter::BakeSingleTreeAsset(SpeciesAsset, Params, Seed, OutputPackageFolder, BaseAssetName);
	return Res.bSuccess ? Res.BakedStaticMesh.Get() : nullptr;
}

UStaticMesh* UProceduralTreeEditorLibrary::GenerateAndBakeMythicWonderTree(
	ETreeSpeciesPresetBP WonderPreset,
	int32 Seed,
	float TargetHeightMeters,
	const FString& OutputPackageFolder,
	const FString& BaseAssetName)
{
	PFT::FTreeCoreParams Params = PFT::MakePresetParams(static_cast<PFT::ETreeSpeciesPreset>(WonderPreset));
	if (TargetHeightMeters > 1.0f)
	{
		Params = PFT::ScaleTreeParamsToHeight(Params, TargetHeightMeters * 100.0f);
	}
	const FString ResolvedName = BaseAssetName.IsEmpty()
		? FString::Printf(TEXT("MythicWonder_P%d_S%d"), static_cast<int32>(WonderPreset), Seed)
		: BaseAssetName;
	const FTreeBakeResult Res = FTreeStaticMeshExporter::BakeSingleTreeAsset(nullptr, Params, Seed, OutputPackageFolder, ResolvedName);
	return Res.bSuccess ? Res.BakedStaticMesh.Get() : nullptr;
}

UTreeVariantPoolAsset* UProceduralTreeEditorLibrary::BakeSpeciesVariantPool(
	UTreeSpeciesDataAsset* SpeciesAsset,
	int32 VariantCount,
	int32 BaseSeed,
	const FString& OutputPackageFolder,
	const FString& PoolAssetName)
{
	return FTreeStaticMeshExporter::BakeVariantPoolAsset(SpeciesAsset, VariantCount, BaseSeed, OutputPackageFolder, PoolAssetName);
}

AActor* UProceduralTreeEditorLibrary::SpawnBenchmarkForest(
	UObject* WorldContextObject,
	int32 TargetTreeCount,
	float AreaSizeMeters,
	float MaxElevationMeters,
	bool bUseNanitePipeline)
{
	return FTreeBenchmarkSceneBuilder::SpawnBenchmarkForest(
		ResolveEditorWorld(WorldContextObject),
		TargetTreeCount,
		AreaSizeMeters,
		MaxElevationMeters,
		bUseNanitePipeline);
}

FString UProceduralTreeEditorLibrary::GeneratePerformanceAuditReport(UObject* WorldContextObject)
{
	return FTreeBenchmarkSceneBuilder::GeneratePerformanceAuditReport(ResolveEditorWorld(WorldContextObject));
}

void UProceduralTreeEditorLibrary::WaitForAllShaderCompilation()
{
	FTextureCompilingManager::Get().FinishAllCompilation();
	if (GShaderCompilingManager)
	{
		GShaderCompilingManager->FinishAllCompilation();
		FlushRenderingCommands();
	}
}

bool UProceduralTreeEditorLibrary::SetViewportGameView(bool bEnableGameView)
{
	FLevelEditorViewportClient* Client = FindPerspectiveViewportClient();
	if (!Client)
	{
		return false;
	}
	Client->SetGameView(bEnableGameView);
	Client->Invalidate();
	return true;
}

bool UProceduralTreeEditorLibrary::SetEditorViewportCamera(FVector Location, FRotator Rotation, float FOVDeg)
{
	FLevelEditorViewportClient* Client = FindPerspectiveViewportClient();
	if (!Client)
	{
		return false;
	}
	Client->SetRealtime(true);
	Client->SetViewLocation(Location);
	Client->SetViewRotation(Rotation);
	Client->ViewFOV = FMath::Clamp(FOVDeg, 20.0f, 120.0f);
	Client->Invalidate();
	return true;
}

bool UProceduralTreeEditorLibrary::ExecViewportCommand(const FString& Command)
{
	FLevelEditorViewportClient* Client = FindPerspectiveViewportClient();
	if (!Client || !Client->Viewport)
	{
		return false;
	}
	if (Command.StartsWith(TEXT("stat "), ESearchCase::IgnoreCase))
	{
		const FString StatName = Command.Mid(5).TrimStartAndEnd();
		TArray<FString> Stats;
		if (const TArray<FString>* Existing = Client->GetEnabledStats())
		{
			Stats = *Existing;
		}
		Stats.AddUnique(StatName);
		Client->SetEnabledStats(Stats);
		// Also execute via GEngine so stat group counters (RHI, Unit, ShadowRendering) activate in FStatGroupEnableManager!
		if (UWorld* World = Client->GetWorld())
		{
			if (GEngine)
			{
				GEngine->Exec(World, *Command, *GLog);
			}
		}
		Client->Invalidate();
		return true;
	}
	if (UWorld* World = Client->GetWorld())
	{
		if (GEngine)
		{
			const bool bOk = GEngine->Exec(World, *Command, *GLog);
			Client->Invalidate();
			return bOk;
		}
	}
	return false;
}

bool UProceduralTreeEditorLibrary::CaptureActiveViewportToPng(const FString& OutputPngPath)
{
	FLevelEditorViewportClient* Client = FindPerspectiveViewportClient();
	if (!Client || !Client->Viewport)
	{
		UE_LOG(LogProceduralTreeEditor, Warning, TEXT("CaptureActiveViewportToPng: No active LevelEditor viewport."));
		return false;
	}

	Client->Viewport->Draw(true);
	FlushRenderingCommands();

	TArray<FColor> Pixels;
	const FIntPoint Size = Client->Viewport->GetSizeXY();
	if (Size.X <= 0 || Size.Y <= 0)
	{
		return false;
	}

	FReadSurfaceDataFlags Flags(RCM_UNorm);
	Flags.SetLinearToGamma(false);
	if (!Client->Viewport->ReadPixels(Pixels, Flags))
	{
		UE_LOG(LogProceduralTreeEditor, Warning, TEXT("CaptureActiveViewportToPng: ReadPixels failed."));
		return false;
	}

	const bool bSaved = WriteFColorArrayAsPng(Pixels, Size.X, Size.Y, OutputPngPath, true);
	UE_LOG(LogProceduralTreeEditor, Log, TEXT("Captured Viewport (%dx%d) -> %s (ok=%d)"), Size.X, Size.Y, *OutputPngPath, bSaved ? 1 : 0);
	return bSaved;
}

bool UProceduralTreeEditorLibrary::CaptureEditorWindowToPng(const FString& OutputPngPath)
{
	if (!FSlateApplication::IsInitialized())
	{
		return false;
	}

	TSharedPtr<SWindow> Window = FSlateApplication::Get().GetActiveTopLevelRegularWindow();
	if (!Window.IsValid())
	{
		const TArray<TSharedRef<SWindow>> Windows = FSlateApplication::Get().GetInteractiveTopLevelWindows();
		if (!Windows.IsEmpty())
		{
			Window = Windows[0];
		}
	}
	if (!Window.IsValid())
	{
		return false;
	}

	FlushRenderingCommands();
	TArray<FColor> Pixels;
	FIntVector Size(0, 0, 0);
	if (!FSlateApplication::Get().TakeScreenshot(Window.ToSharedRef(), Pixels, Size))
	{
		UE_LOG(LogProceduralTreeEditor, Warning, TEXT("CaptureEditorWindowToPng: Slate TakeScreenshot failed."));
		return false;
	}

	const bool bSaved = WriteFColorArrayAsPng(Pixels, Size.X, Size.Y, OutputPngPath, true);
	UE_LOG(LogProceduralTreeEditor, Log, TEXT("Captured Editor Window (%dx%d) -> %s (ok=%d)"), Size.X, Size.Y, *OutputPngPath, bSaved ? 1 : 0);
	return bSaved;
}

bool UProceduralTreeEditorLibrary::ForceStaticMeshComponentLOD(UStaticMeshComponent* StaticMeshComponent, int32 ForcedLodModel)
{
	if (!StaticMeshComponent)
	{
		return false;
	}
	StaticMeshComponent->SetForcedLodModel(FMath::Max(0, ForcedLodModel));
	StaticMeshComponent->MarkRenderStateDirty();
	return true;
}

bool UProceduralTreeEditorLibrary::ExportTexture2DToPng(UTexture2D* Texture, const FString& OutputPngPath)
{
	if (!Texture || !Texture->Source.IsValid())
	{
		return false;
	}

	const int32 W = Texture->Source.GetSizeX();
	const int32 H = Texture->Source.GetSizeY();
	if (W <= 0 || H <= 0 || Texture->Source.GetFormat() != TSF_BGRA8)
	{
		return false;
	}

	TArray64<uint8> RawData;
	if (!Texture->Source.GetMipData(RawData, 0) || RawData.Num() < static_cast<int64>(W) * H * 4)
	{
		return false;
	}

	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(W * H);
	FMemory::Memcpy(Pixels.GetData(), RawData.GetData(), static_cast<size_t>(W) * H * 4);

	const bool bSaved = WriteFColorArrayAsPng(Pixels, W, H, OutputPngPath, /*bForceOpaqueAlpha=*/false);
	UE_LOG(LogProceduralTreeEditor, Log, TEXT("Exported Texture2D '%s' (%dx%d) -> %s (ok=%d)"), *Texture->GetName(), W, H, *OutputPngPath, bSaved ? 1 : 0);
	return bSaved;
}

bool UProceduralTreeEditorLibrary::BuildAndPopulateGroundEcology(UObject* WorldContextObject, const FString& RootPackageFolder)
{
	return FGroundEcologyBuilder::BuildAndPopulateGroundEcology(ResolveEditorWorld(WorldContextObject), RootPackageFolder);
}

bool UProceduralTreeEditorLibrary::BuildBenchmarkLandscapeAndGrass(
	UObject* WorldContextObject,
	float AreaSizeMeters,
	float MaxElevationMeters,
	const FString& RootPackageFolder)
{
	return FGroundEcologyBuilder::BuildBenchmarkLandscapeAndGrass(
		ResolveEditorWorld(WorldContextObject), AreaSizeMeters, MaxElevationMeters, RootPackageFolder);
}

UStaticMesh* UProceduralTreeEditorLibrary::BakeFlowerPresetMesh(
	EFlowerSpeciesPresetBP SpeciesPreset,
	int32 Seed,
	bool bBuildClump,
	float BloomOpenness,
	const FString& OutputPackageFolder,
	const FString& AssetBaseName)
{
	const PFT::EFlowerSpeciesPreset CorePreset = static_cast<PFT::EFlowerSpeciesPreset>(SpeciesPreset);
	PFT::FFlowerCoreParams Params = PFT::MakeFlowerPresetParams(CorePreset);
	if (BloomOpenness >= 0.0f)
	{
		Params.BloomOpenness = PFT::Clamp(BloomOpenness, 0.08f, 1.0f);
	}
	const FString ResolvedName = AssetBaseName.IsEmpty()
		? FString::Printf(TEXT("Flower_%s_%s"), ANSI_TO_TCHAR(PFT::GetFlowerPresetName(CorePreset)), bBuildClump ? TEXT("Clump") : TEXT("Hero"))
		: AssetBaseName;
	const FFlowerBakeResult Res = FFlowerAssetBuilder::BakeFlowerStaticMesh(
		Params, Seed, bBuildClump, 4, 18.0f, OutputPackageFolder, ResolvedName);
	return Res.StaticMesh;
}

bool UProceduralTreeEditorLibrary::BuildFlowersShowcaseLevel(
	UObject* WorldContextObject,
	const FString& RootPackageFolder)
{
	return FFlowerAssetBuilder::BuildFlowersShowcaseLevel(
		ResolveEditorWorld(WorldContextObject), RootPackageFolder);
}
