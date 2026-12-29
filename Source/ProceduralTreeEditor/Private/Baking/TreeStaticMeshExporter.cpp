#include "Baking/TreeStaticMeshExporter.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Baking/TreeAssetFactory.h"
#include "Core/BotanicalTextureSynthesizer.h"
#include "Core/OctahedralImpostorBaker.h"
#include "Core/TreeMeshBuilder.h"
#include "Core/TreeSkeletonGenerator.h"
#include "Data/TreeSpeciesDataAsset.h"
#include "Data/TreeVariantPoolAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Misc/PackageName.h"
#include "ProceduralTreeEditorModule.h"
#include "Runtime/TreeStaticMeshBuilder.h"
#include "TextureCompiler.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace
{
	template <typename TAsset>
	TAsset* CreateOrLoadAsset(const FString& Folder, const FString& Name)
	{
		const FString FullPkg = Folder / Name;
		UPackage* Pkg = CreatePackage(*FullPkg);
		if (!Pkg)
		{
			return nullptr;
		}
		Pkg->FullyLoad();
		if (TAsset* Existing = FindObject<TAsset>(Pkg, *Name))
		{
			return Existing;
		}
		TAsset* Obj = NewObject<TAsset>(Pkg, *Name, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Obj);
		return Obj;
	}

	bool SavePackageToDisk(UObject* Asset)
	{
		if (!Asset)
		{
			return false;
		}
		UPackage* Pkg = Asset->GetOutermost();
		if (!Pkg)
		{
			return false;
		}
		Asset->MarkPackageDirty();
		const FString Filename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.SaveFlags = SAVE_NoError;
		return UPackage::SavePackage(Pkg, Asset, *Filename, Args);
	}

	void ApplySpeciesPhenologyParamsToMIC(UMaterialInstanceConstant* MIC, const PFT::FTreeCoreParams& Params)
	{
		if (!MIC)
		{
			return;
		}
		MIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("IsEvergreen")), Params.Phenology.bIsEvergreen ? 1.0f : 0.0f);
		MIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BudburstTempC")), Params.Phenology.BudburstTempC);
		MIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("AutumnStartTempC")), Params.Phenology.AutumnStartTempC);
		MIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("LeafDropTempC")), Params.Phenology.LeafDropTempC);
		MIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SnowRetentionFactor")), Params.Phenology.SnowRetentionFactor);

		MIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpringLeafColor")),
			FLinearColor(Params.Foliage.SpringLeafColor.X, Params.Foliage.SpringLeafColor.Y, Params.Foliage.SpringLeafColor.Z, 1.0f));
		MIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SummerLeafColor")),
			FLinearColor(Params.Foliage.SummerLeafColor.X, Params.Foliage.SummerLeafColor.Y, Params.Foliage.SummerLeafColor.Z, 1.0f));
		MIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("AutumnLeafColor")),
			FLinearColor(Params.Foliage.AutumnLeafColor.X, Params.Foliage.AutumnLeafColor.Y, Params.Foliage.AutumnLeafColor.Z, 1.0f));
		MIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("MossColor")),
			FLinearColor(Params.Trunk.MossColor.X, Params.Trunk.MossColor.Y, Params.Trunk.MossColor.Z, 1.0f));
	}

	/** Cached CPU copies of bundled photographic (or fallback synthesized) PBR bark/sprig maps for Impostor & LOD2 Twig baking */
	const PFT::FPBRBarkTextureSet& GetCachedCPUBarkSet(PFT::EBarkTextureStyle Style)
	{
		static TMap<PFT::EBarkTextureStyle, PFT::FPBRBarkTextureSet> Cache;
		if (const PFT::FPBRBarkTextureSet* Found = Cache.Find(Style))
		{
			return *Found;
		}
		PFT::FPBRBarkTextureSet Set;
		if (!FTreeAssetFactory::LoadBundledBarkTextureSet(Style, Set))
		{
			const uint32 Seed = 101u + static_cast<uint32>(Style) * 919u;
			Set = PFT::FBotanicalTextureSynthesizer::SynthesizeBarkTextures(Style, 512, Seed);
		}
		return Cache.Add(Style, MoveTemp(Set));
	}

	const PFT::FPBRFoliageSprigSet& GetCachedCPUFoliageSet(PFT::EFoliageSprigStyle Style, const PFT::FFoliageCoreParams& FoliageParams, bool& bOutIsPhoto)
	{
		static TMap<PFT::EFoliageSprigStyle, PFT::FPBRFoliageSprigSet> Cache;
		static TMap<PFT::EFoliageSprigStyle, bool> PhotoFlags;
		if (const PFT::FPBRFoliageSprigSet* Found = Cache.Find(Style))
		{
			bOutIsPhoto = PhotoFlags.FindRef(Style);
			return *Found;
		}
		PFT::FPBRFoliageSprigSet Set;
		const bool bLoadedPhoto = FTreeAssetFactory::LoadBundledFoliageTextureSet(Style, Set);
		if (!bLoadedPhoto)
		{
			const uint32 Seed = 202u + static_cast<uint32>(Style) * 1237u;
			Set = PFT::FBotanicalTextureSynthesizer::SynthesizeFoliageSprigTextures(Style, FoliageParams, 512, Seed);
		}
		bOutIsPhoto = bLoadedPhoto;
		PhotoFlags.Add(Style, bLoadedPhoto);
		return Cache.Add(Style, MoveTemp(Set));
	}
} // namespace

UTexture2D* FTreeStaticMeshExporter::SaveAtlasToTexture2D(
	const FString& PackageFolder,
	const FString& AssetName,
	int32 Width,
	int32 Height,
	const std::vector<uint8_t>& RGBA8Data,
	bool bSRGB)
{
	if (Width <= 0 || Height <= 0 || RGBA8Data.size() != static_cast<size_t>(Width * Height * 4))
	{
		return nullptr;
	}

	UTexture2D* Tex = CreateOrLoadAsset<UTexture2D>(PackageFolder, AssetName);
	if (!Tex)
	{
		return nullptr;
	}

	// UE FTextureSource TSF_BGRA8 expects BGRA byte ordering
	TArray<uint8> BGRA;
	BGRA.SetNumUninitialized(Width * Height * 4);
	for (int32 i = 0; i < Width * Height; ++i)
	{
		const int32 Base = i * 4;
		BGRA[Base + 0] = RGBA8Data[static_cast<size_t>(Base + 2)]; // B
		BGRA[Base + 1] = RGBA8Data[static_cast<size_t>(Base + 1)]; // G
		BGRA[Base + 2] = RGBA8Data[static_cast<size_t>(Base + 0)]; // R
		BGRA[Base + 3] = RGBA8Data[static_cast<size_t>(Base + 3)]; // A
	}

	Tex->PreEditChange(nullptr);
	Tex->SRGB = bSRGB;
	// Use DXT5/BC3 compression (TC_Default) for both sRGB and linear RGBA atlases — 4x less VRAM than uncompressed TC_VectorDisplacementmap!
	Tex->CompressionSettings = TC_Default;
	// Keep Mip 0 resident because Octahedral Impostor samples TextureObjectParameter inside Custom HLSL (opaque to Texture Streamer UV metrics)!
	Tex->NeverStream = true;
	Tex->AddressX = TA_Clamp;
	Tex->AddressY = TA_Clamp;
	Tex->MipGenSettings = TMGS_FromTextureGroup;
	Tex->Source.Init(Width, Height, 1, 1, TSF_BGRA8, BGRA.GetData());
	Tex->UpdateResource();
	Tex->PostEditChange();
	// Ensure async DXT5/BC3 mip compilation completes BEFORE saving/rendering (prevents UE 5.9 32x32 opaque alpha=1.0 placeholders!)
	FTextureCompilingManager::Get().FinishCompilation({Tex});

	SavePackageToDisk(Tex);
	return Tex;
}

FTreeBakeResult FTreeStaticMeshExporter::BakeSingleTreeAsset(
	const UTreeSpeciesDataAsset* SpeciesAsset,
	const PFT::FTreeCoreParams& InCoreParams,
	int32 Seed,
	const FString& OutputPackageFolder,
	const FString& BaseAssetName)
{
	FTreeBakeResult Result;
	const double StartSec = FPlatformTime::Seconds();

	PFT::FTreeCoreParams Params = InCoreParams;
	Params.bFastPreview = false;
	const uint64 Seed64 = static_cast<uint64>(static_cast<uint32>(Seed));

	// 1. Generate high-res botanical skeleton & semantic LOD0 (skip heavy LOD1..4 & impostor ray-baking for pure Nanite3D hero mode!)
	const bool bUseNanitePipeline = (Params.LOD.PipelineMode == PFT::ETreeRenderPipelineMode::NaniteFoliage);
	const bool bIsNanite3D = (Params.Foliage.GeometryMode == PFT::ELeafGeometryMode::Nanite3DMicroCluster);
	const bool bIsSakura3D = bIsNanite3D && (Params.Foliage.SprigStyle == PFT::EFoliageSprigStyle::SakuraBlossomSprig);

	const PFT::FTreeSkeleton Skeleton = PFT::FTreeSkeletonGenerator::Generate(Params, Seed64);
	const PFT::FTreeMeshData LOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skeleton, Params, Seed64);

	PFT::FTreeMeshData LOD1;
	PFT::FTreeMeshData LOD2;
	PFT::FTreeMeshData LOD3;
	PFT::FTreeMeshData LOD4;
	bool bUsingPhotoFoliage = false;
	float PhotoMode = 0.0f;
	int32 ImpGridSize = Params.LOD.ImpostorGridSize;
	bool bImpHemi = Params.LOD.bHemisphereOctahedron;

	if (!bUseNanitePipeline)
	{
		LOD1 = PFT::FTreeMeshBuilder::BuildSemanticLOD1(Skeleton, Params, Seed64, LOD0.TotalLeafSurfaceAreaCm2);
		LOD2 = PFT::FTreeMeshBuilder::BuildSemanticLOD2(Skeleton, Params, Seed64);

		// 2. Offscreen-bake LOD2 Twig Cluster Atlas & LOD3/LOD4 Octahedral Impostor Atlases
		const PFT::FPBRBarkTextureSet& CPUBarkTex = GetCachedCPUBarkSet(Params.Trunk.BarkStyle);
		const PFT::FPBRFoliageSprigSet& CPUFoliageTex = GetCachedCPUFoliageSet(Params.Foliage.SprigStyle, Params.Foliage, bUsingPhotoFoliage);
		PhotoMode = bUsingPhotoFoliage ? FTreeAssetFactory::GetSprigPhotoColorMode(Params.Foliage.SprigStyle) : 0.0f;

		const PFT::FTreeMeshData TwigClusterMesh = PFT::FTreeMeshBuilder::BuildRepresentativeTwigCluster(Params, Seed64);
		const PFT::FImpostorAtlasData TwigAtlas = PFT::FOctahedralImpostorBaker::BakeTwigClusterAtlas(
			TwigClusterMesh, Params, Params.LOD.TwigCardAtlasResolution, &CPUBarkTex, &CPUFoliageTex, bUsingPhotoFoliage);

		const PFT::FImpostorAtlasData ImpostorAtlas = PFT::FOctahedralImpostorBaker::BakeOctahedralImpostor(
			LOD0, Params, Params.LOD.ImpostorGridSize, Params.LOD.ImpostorAtlasResolution, Params.LOD.bHemisphereOctahedron,
			&CPUBarkTex, &CPUFoliageTex, bUsingPhotoFoliage);
		ImpGridSize = ImpostorAtlas.GridSize;
		bImpHemi = ImpostorAtlas.bHemisphere;

		LOD3 = PFT::FOctahedralImpostorBaker::BuildImpostorLODMesh(
			ImpostorAtlas.BoundingSphereCenter, ImpostorAtlas.BoundingSphereRadius, 3, true, Params.LOD.bLOD3ThreePlaneStar ? 3 : 2);
		LOD4 = PFT::FOctahedralImpostorBaker::BuildImpostorLODMesh(
			ImpostorAtlas.BoundingSphereCenter, ImpostorAtlas.BoundingSphereRadius, 4, true, 2);

		// 3. Save baked atlas textures
		const FString TexFolder = OutputPackageFolder / TEXT("Textures");
		Result.ImpostorBaseColorTex = SaveAtlasToTexture2D(TexFolder, FString::Printf(TEXT("T_%s_Imp_BC_A"), *BaseAssetName),
			ImpostorAtlas.Width, ImpostorAtlas.Height, ImpostorAtlas.BaseColorOpacityRGBA8, true);
		Result.ImpostorNormalDepthTex = SaveAtlasToTexture2D(TexFolder, FString::Printf(TEXT("T_%s_Imp_N_D"), *BaseAssetName),
			ImpostorAtlas.Width, ImpostorAtlas.Height, ImpostorAtlas.NormalDepthRGBA8, false);
		Result.ImpostorMaskSSSTex = SaveAtlasToTexture2D(TexFolder, FString::Printf(TEXT("T_%s_Imp_MaskSSS"), *BaseAssetName),
			ImpostorAtlas.Width, ImpostorAtlas.Height, ImpostorAtlas.MaskSSSRGBA8, false);
		Result.TwigCardBaseColorTex = SaveAtlasToTexture2D(TexFolder, FString::Printf(TEXT("T_%s_Twig_BC_A"), *BaseAssetName),
			TwigAtlas.Width, TwigAtlas.Height, TwigAtlas.BaseColorOpacityRGBA8, true);
		SaveAtlasToTexture2D(TexFolder, FString::Printf(TEXT("T_%s_Twig_N_D"), *BaseAssetName),
			TwigAtlas.Width, TwigAtlas.Height, TwigAtlas.NormalDepthRGBA8, false);
		SaveAtlasToTexture2D(TexFolder, FString::Printf(TEXT("T_%s_Twig_MaskSSS"), *BaseAssetName),
			TwigAtlas.Width, TwigAtlas.Height, TwigAtlas.MaskSSSRGBA8, false);
	}
	else
	{
		bUsingPhotoFoliage = true;
		// Preserve native photo color grading (3.0 = crimson Maple, 2.0 = green leaves/conifers/cherry leaf)
		PhotoMode = bIsSakura3D ? 2.0f : FTreeAssetFactory::GetSprigPhotoColorMode(Params.Foliage.SprigStyle);
	}

	// 4. Resolve or auto-initialize Master Materials & 1024x1024 PBR Bark/Sprig/Single-Leaf Textures
	UMaterialInterface* BarkMaster = (SpeciesAsset && !SpeciesAsset->BarkMasterMaterial.IsNull())
		? SpeciesAsset->BarkMasterMaterial.LoadSynchronous() : nullptr;
	UMaterialInterface* FoliageMaster = (SpeciesAsset && !SpeciesAsset->FoliageMasterMaterial.IsNull())
		? SpeciesAsset->FoliageMasterMaterial.LoadSynchronous() : nullptr;
	UMaterialInterface* BlossomMaster = (SpeciesAsset && !SpeciesAsset->BlossomFruitMasterMaterial.IsNull())
		? SpeciesAsset->BlossomFruitMasterMaterial.LoadSynchronous() : nullptr;
	UMaterialInterface* ImpostorMaster = (SpeciesAsset && !SpeciesAsset->ImpostorMasterMaterial.IsNull())
		? SpeciesAsset->ImpostorMasterMaterial.LoadSynchronous() : nullptr;

	if (!BarkMaster || !FoliageMaster || !ImpostorMaster)
	{
		const FTreeCoreAssetBundle CoreBundle = FTreeAssetFactory::InitializeOrRebuildCoreAssets();
		if (!BarkMaster)     BarkMaster = CoreBundle.BarkMasterMaterial;
		if (!FoliageMaster)  FoliageMaster = CoreBundle.FoliageMasterMaterial;
		if (!BlossomMaster)  BlossomMaster = CoreBundle.BlossomFruitMasterMaterial;
		if (!ImpostorMaster) ImpostorMaster = CoreBundle.ImpostorMasterMaterial;
	}

	// Resolve PBR Bark & Botanical Sprig Texture2D assets (user overrides or built-in 1024x1024 synthesized sets)
	FTreeBarkTextureAssetSet BarkTexSet;
	if (SpeciesAsset)
	{
		BarkTexSet.Albedo = SpeciesAsset->BarkAlbedoTex.LoadSynchronous();
		BarkTexSet.Normal = SpeciesAsset->BarkNormalTex.LoadSynchronous();
		BarkTexSet.ORM    = SpeciesAsset->BarkORMTex.LoadSynchronous();
	}
	if (!BarkTexSet.Albedo || !BarkTexSet.Normal || !BarkTexSet.ORM)
	{
		BarkTexSet = FTreeAssetFactory::GetOrSynthesizeBarkTextureSet(Params.Trunk.BarkStyle);
	}

	FTreeFoliageTextureAssetSet FoliageTexSet;
	FTreeFoliageTextureAssetSet BlossomTexSet;
	if (bIsNanite3D)
	{
		if (const TCHAR* SingleTag = FTreeAssetFactory::GetSingleLeafTextureTag(Params.Foliage.SprigStyle))
		{
			FoliageTexSet = FTreeAssetFactory::GetOrLoadSingleLeafTextureSet(SingleTag);
		}
		if (bIsSakura3D)
		{
			BlossomTexSet = FTreeAssetFactory::GetOrLoadSingleLeafTextureSet(TEXT("SakuraBlossom"));
		}
	}
	if (!FoliageTexSet.BaseColorAlpha || !FoliageTexSet.NormalSSS || !FoliageTexSet.RoughAO)
	{
		if (SpeciesAsset)
		{
			FoliageTexSet.BaseColorAlpha = SpeciesAsset->FoliageBaseColorAlphaTex.LoadSynchronous();
			FoliageTexSet.NormalSSS      = SpeciesAsset->FoliageNormalSSSTex.LoadSynchronous();
			FoliageTexSet.RoughAO        = SpeciesAsset->FoliageRoughAOTex.LoadSynchronous();
		}
	}
	if (!FoliageTexSet.BaseColorAlpha || !FoliageTexSet.NormalSSS || !FoliageTexSet.RoughAO)
	{
		FoliageTexSet = FTreeAssetFactory::GetOrSynthesizeFoliageTextureSet(Params.Foliage.SprigStyle);
	}

	const FString MatFolder = OutputPackageFolder / TEXT("Materials");
	FTreeStaticMeshMaterialSet MatSet;

	if (UMaterialInstanceConstant* BarkMIC = CreateOrLoadAsset<UMaterialInstanceConstant>(MatFolder, FString::Printf(TEXT("MI_%s_Bark"), *BaseAssetName)))
	{
		BarkMIC->SetParentEditorOnly(BarkMaster);
		const PFT::Vec3 RefCol = PFT::FBotanicalTextureSynthesizer::GetBarkStyleReferenceColor(Params.Trunk.BarkStyle);
		const float TintMin = Params.Mythic.bEnableMythicWonder ? 0.22f : 0.45f;
		const float TintMax = Params.Mythic.bEnableMythicWonder ? 2.60f : 1.75f;
		const FLinearColor NormalizedBarkTint(
			FMath::Clamp(Params.Trunk.BarkBaseColor.X / FMath::Max(0.02f, RefCol.X), TintMin, TintMax),
			FMath::Clamp(Params.Trunk.BarkBaseColor.Y / FMath::Max(0.02f, RefCol.Y), TintMin, TintMax),
			FMath::Clamp(Params.Trunk.BarkBaseColor.Z / FMath::Max(0.02f, RefCol.Z), TintMin, TintMax),
			1.0f);
		BarkMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseAlbedoColor")), NormalizedBarkTint);
		FLinearColor YoungTwigCol;
		float YoungTwigRgh = 0.58f;
		float YoungTwigStr = 0.45f;
		FTreeAssetFactory::GetYoungTwigBarkParams(Params.Trunk.BarkStyle, YoungTwigCol, YoungTwigRgh, YoungTwigStr);
		if (Params.Mythic.bEnableMythicWonder)
		{
			YoungTwigStr = 0.0f; // Keep gilded/silver/jade mythic bark unified across colossal boughs
		}
		BarkMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("YoungTwigColor")), YoungTwigCol);
		BarkMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("YoungTwigRoughness")), YoungTwigRgh);
		BarkMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("YoungTwigStrength")), YoungTwigStr);
		BarkMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BarkEmissiveColor")),
			FLinearColor(Params.Mythic.BarkEmissiveColor.X, Params.Mythic.BarkEmissiveColor.Y, Params.Mythic.BarkEmissiveColor.Z, 1.0f));
		BarkMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BarkEmissiveStrength")),
			Params.Mythic.bEnableMythicWonder ? Params.Mythic.BarkEmissiveStrength : 0.0f);
		BarkMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BarkMetallic")),
			Params.Mythic.bEnableMythicWonder ? Params.Mythic.BarkMetallic : 0.0f);
		BarkMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritVeinScale")), Params.Mythic.SpiritVeinScale);
		BarkMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritPulseSpeed")), Params.Mythic.SpiritPulseSpeed);
		if (BarkTexSet.Albedo) BarkMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BarkAlbedoTex")), BarkTexSet.Albedo);
		if (BarkTexSet.Normal) BarkMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BarkNormalTex")), BarkTexSet.Normal);
		if (BarkTexSet.ORM)    BarkMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BarkORMTex")), BarkTexSet.ORM);
		ApplySpeciesPhenologyParamsToMIC(BarkMIC, Params);
		BarkMIC->PostEditChange();
		SavePackageToDisk(BarkMIC);
		MatSet.BarkMaterial = BarkMIC;
	}

	if (UMaterialInstanceConstant* LeafMIC = CreateOrLoadAsset<UMaterialInstanceConstant>(MatFolder, FString::Printf(TEXT("MI_%s_Foliage"), *BaseAssetName)))
	{
		const bool bUsesSprigAtlas = (Params.Foliage.GeometryMode != PFT::ELeafGeometryMode::OpaqueSolidLeaf);
		LeafMIC->SetParentEditorOnly(FoliageMaster);
		LeafMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseAlbedoColor")),
			FLinearColor(Params.Foliage.SummerLeafColor.X, Params.Foliage.SummerLeafColor.Y, Params.Foliage.SummerLeafColor.Z, 1.0f));
		LeafMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("UseAlphaTexture")), bUsesSprigAtlas ? 1.0f : 0.0f);
		LeafMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("IsPreTintedCard")), bUsesSprigAtlas ? PhotoMode : 0.0f);
		LeafMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("UseSprigNormalMap")), bUsesSprigAtlas ? 1.0f : 0.0f);
		LeafMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("MythicAlbedoColor")),
			FLinearColor(Params.Mythic.FoliageMythicAlbedoColor.X, Params.Mythic.FoliageMythicAlbedoColor.Y, Params.Mythic.FoliageMythicAlbedoColor.Z, 1.0f));
		LeafMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("MythicColorMix")),
			Params.Mythic.bEnableMythicWonder ? Params.Mythic.FoliageMythicColorMix : 0.0f);
		LeafMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageEmissiveColor")),
			FLinearColor(Params.Mythic.FoliageEmissiveColor.X, Params.Mythic.FoliageEmissiveColor.Y, Params.Mythic.FoliageEmissiveColor.Z, 1.0f));
		LeafMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageEmissiveStrength")),
			Params.Mythic.bEnableMythicWonder ? Params.Mythic.FoliageEmissiveStrength : 0.0f);
		LeafMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritPulseSpeed")), Params.Mythic.SpiritPulseSpeed);
		if (FoliageTexSet.BaseColorAlpha) LeafMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageBaseColorAlphaTex")), FoliageTexSet.BaseColorAlpha);
		if (FoliageTexSet.NormalSSS)      LeafMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageNormalSSSTex")), FoliageTexSet.NormalSSS);
		if (FoliageTexSet.RoughAO)        LeafMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageRoughAOTex")), FoliageTexSet.RoughAO);
		ApplySpeciesPhenologyParamsToMIC(LeafMIC, Params);
		LeafMIC->PostEditChange();
		SavePackageToDisk(LeafMIC);
		MatSet.FoliageMaterial = LeafMIC;
	}

	if (UMaterialInstanceConstant* TwigMIC = CreateOrLoadAsset<UMaterialInstanceConstant>(MatFolder, FString::Printf(TEXT("MI_%s_TwigCard"), *BaseAssetName)))
	{
		TwigMIC->SetParentEditorOnly(FoliageMaster);
		TwigMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("UseAlphaTexture")), 1.0f);
		// Baked TwigCard atlas is pre-tinted: always use IsPreTintedCard=1.0 so it never reads the mismatched default Oak Sprig RoughAO/Normal!
		TwigMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("IsPreTintedCard")), 1.0f);
		TwigMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("UseSprigNormalMap")), 0.0f);
		if (Result.TwigCardBaseColorTex)
		{
			TwigMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageBaseColorAlphaTex")), Result.TwigCardBaseColorTex);
		}
		ApplySpeciesPhenologyParamsToMIC(TwigMIC, Params);
		TwigMIC->PostEditChange();
		SavePackageToDisk(TwigMIC);
		MatSet.TwigCardMaterial = TwigMIC;
	}

	if (BlossomMaster)
	{
		if (UMaterialInstanceConstant* BlossomMIC = CreateOrLoadAsset<UMaterialInstanceConstant>(MatFolder, FString::Printf(TEXT("MI_%s_Blossom"), *BaseAssetName)))
		{
			const bool bMythicAuraSlot = Params.Mythic.bEnableMythicWonder && PFT::IsMythicWonderArchitecture(Params.Architecture);
			const bool bUseSingleBlossomTex = !bMythicAuraSlot && bIsSakura3D && BlossomTexSet.BaseColorAlpha && BlossomTexSet.NormalSSS && BlossomTexSet.RoughAO;
			BlossomMIC->SetParentEditorOnly(BlossomMaster);
			const FLinearColor Slot2Base = bMythicAuraSlot
				? FLinearColor(Params.Mythic.SpiritAuraColor.X, Params.Mythic.SpiritAuraColor.Y, Params.Mythic.SpiritAuraColor.Z, 1.0f)
				: FLinearColor(Params.Foliage.BlossomFruitColor.X, Params.Foliage.BlossomFruitColor.Y, Params.Foliage.BlossomFruitColor.Z, 1.0f);
			BlossomMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("BaseAlbedoColor")), Slot2Base);
			BlossomMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("UseAlphaTexture")), bUseSingleBlossomTex ? 1.0f : 0.0f);
			BlossomMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("IsPreTintedCard")), bUseSingleBlossomTex ? 4.0f : 1.0f);
			BlossomMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("UseSprigNormalMap")), bUseSingleBlossomTex ? 1.0f : 0.0f);
			BlossomMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("MythicAlbedoColor")), Slot2Base);
			BlossomMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("MythicColorMix")), bMythicAuraSlot ? 1.0f : 0.0f);
			BlossomMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageEmissiveColor")),
				FLinearColor(Params.Mythic.SpiritAuraEmissiveColor.X, Params.Mythic.SpiritAuraEmissiveColor.Y, Params.Mythic.SpiritAuraEmissiveColor.Z, 1.0f));
			BlossomMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageEmissiveStrength")),
				bMythicAuraSlot ? Params.Mythic.SpiritAuraEmissiveStrength : 0.0f);
			BlossomMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritPulseSpeed")), Params.Mythic.SpiritPulseSpeed);
			if (bUseSingleBlossomTex)
			{
				BlossomMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageBaseColorAlphaTex")), BlossomTexSet.BaseColorAlpha);
				BlossomMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageNormalSSSTex")), BlossomTexSet.NormalSSS);
				BlossomMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("FoliageRoughAOTex")), BlossomTexSet.RoughAO);
			}
			ApplySpeciesPhenologyParamsToMIC(BlossomMIC, Params);
			BlossomMIC->PostEditChange();
			SavePackageToDisk(BlossomMIC);
			MatSet.BlossomFruitMaterial = BlossomMIC;
		}
	}

	if (!bUseNanitePipeline)
	{
		if (UMaterialInstanceConstant* ImpMIC = CreateOrLoadAsset<UMaterialInstanceConstant>(MatFolder, FString::Printf(TEXT("MI_%s_Impostor"), *BaseAssetName)))
		{
			ImpMIC->SetParentEditorOnly(ImpostorMaster);
			ImpMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ImpostorBaseColorOpacity")), Result.ImpostorBaseColorTex);
			ImpMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ImpostorNormalDepth")), Result.ImpostorNormalDepthTex);
			ImpMIC->SetTextureParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ImpostorMaskSSS")), Result.ImpostorMaskSSSTex);
			ImpMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ImpostorGridSize")), static_cast<float>(ImpGridSize));
			ImpMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("IsHemisphereOctahedron")), bImpHemi ? 1.0f : 0.0f);
			ImpMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("IsPreTintedCard")), bUsingPhotoFoliage ? PhotoMode : 1.0f);
			ImpMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("LOD4CastShadow")), Params.LOD.bLOD4CastShadow ? 1.0f : 0.0f);
			ApplySpeciesPhenologyParamsToMIC(ImpMIC, Params);
			ImpMIC->PostEditChange();
			SavePackageToDisk(ImpMIC);
			MatSet.ImpostorMaterial = ImpMIC;
		}
	}

	// 5. Create & populate UStaticMesh (LOD0..LOD4 or UE 5.9 Nanite + Simple Capsule Collision)
	UStaticMesh* StaticMesh = CreateOrLoadAsset<UStaticMesh>(OutputPackageFolder, FString::Printf(TEXT("SM_%s"), *BaseAssetName));
	if (!StaticMesh)
	{
		return Result;
	}

	TArray<PFT::FTreeMeshData> LODs;
	LODs.Reserve(5);
	LODs.Add(LOD0);
	LODs.Add(LOD1);
	LODs.Add(LOD2);
	LODs.Add(LOD3);
	LODs.Add(LOD4);

	if (FTreeStaticMeshBuilder::PopulateStaticMeshFromLODs(StaticMesh, LODs, Skeleton, Params, MatSet, true))
	{
		SavePackageToDisk(StaticMesh);
		Result.bSuccess = true;
		Result.BakedStaticMesh = StaticMesh;
		Result.CanopyRadiusCm = Skeleton.CanopyRadiusCm;
		Result.TreeHeightCm = Skeleton.Bounds.Max.Z;
		Result.LOD0Triangles = LOD0.GetTotalTriangleCount();
		Result.LOD1Triangles = LOD1.GetTotalTriangleCount();
		Result.LOD2Triangles = LOD2.GetTotalTriangleCount();
		Result.LOD3Triangles = LOD3.GetTotalTriangleCount();
		Result.LOD4Triangles = LOD4.GetTotalTriangleCount();
	}

	Result.BakeDurationMs = (FPlatformTime::Seconds() - StartSec) * 1000.0;
	UE_LOG(LogProceduralTreeEditor, Log,
		TEXT("Baked '%s' in %.1f ms | LOD0=%d, LOD1=%d, LOD2=%d, LOD3=%d, LOD4=%d tris."),
		*BaseAssetName, Result.BakeDurationMs,
		Result.LOD0Triangles, Result.LOD1Triangles, Result.LOD2Triangles, Result.LOD3Triangles, Result.LOD4Triangles);
	return Result;
}

UTreeVariantPoolAsset* FTreeStaticMeshExporter::BakeVariantPoolAsset(
	UTreeSpeciesDataAsset* SpeciesAsset,
	int32 VariantCount,
	int32 BaseSeed,
	const FString& OutputPackageFolder,
	const FString& PoolAssetName)
{
	if (!SpeciesAsset)
	{
		UE_LOG(LogProceduralTreeEditor, Warning, TEXT("BakeVariantPoolAsset called with null SpeciesAsset."));
		return nullptr;
	}

	const int32 ClampedCount = FMath::Clamp(VariantCount, 1, 32);
	UTreeVariantPoolAsset* Pool = CreateOrLoadAsset<UTreeVariantPoolAsset>(OutputPackageFolder, PoolAssetName);
	if (!Pool)
	{
		return nullptr;
	}

	Pool->Species = SpeciesAsset;
	Pool->Variants.Reset();
	Pool->SharedBarkMaterial = SpeciesAsset->BarkMasterMaterial;
	Pool->SharedFoliageMaterial = SpeciesAsset->FoliageMasterMaterial;
	Pool->SharedBlossomFruitMaterial = SpeciesAsset->BlossomFruitMasterMaterial;
	Pool->SharedImpostorMaterial = SpeciesAsset->ImpostorMasterMaterial;
	Pool->ClimateMPC = SpeciesAsset->ClimateMPC;
	Pool->WPODisableDistanceCm = SpeciesAsset->Wind.WPODisableDistanceCm;

	const bool bUseNanite = (SpeciesAsset->LODPipeline.PipelineMode == ETreeRenderPipelineModeBP::NaniteFoliage);

	for (int32 i = 0; i < ClampedCount; ++i)
	{
		const float AgeFrac = (ClampedCount == 1)
			? SpeciesAsset->DefaultAgeNormalized
			: FMath::Lerp(0.32f, 0.96f, static_cast<float>(i) / static_cast<float>(ClampedCount - 1));
		const int32 VariantSeed = BaseSeed + i * 197;
		PFT::FTreeCoreParams Core = SpeciesAsset->ToCoreParams(AgeFrac, /*bFastPreview=*/false);

		// Macro silhouette diversification across variants so distant multi-thousand-tree forests never look copy-pasted!
		if (ClampedCount > 1)
		{
			PFT::Rng VarRng(static_cast<uint64>(static_cast<uint32>(VariantSeed)) ^ 0xA511E9B3ULL);
			Core.Crown.CrownRadiusCm *= VarRng.NextRange(0.84f, 1.18f);
			Core.Crown.CrownHeightCm *= VarRng.NextRange(0.88f, 1.14f);
			Core.Trunk.CrownBaseRatio = PFT::Clamp(Core.Trunk.CrownBaseRatio * VarRng.NextRange(0.82f, 1.22f), 0.08f, 0.52f);
			Core.Crown.SubCrownLobeCount = PFT::Clamp(Core.Crown.SubCrownLobeCount + static_cast<int32_t>(VarRng.NextRange(-2.0f, 3.0f)), 3, 12);
			Core.EnvironmentalBias.X += VarRng.NextRange(-0.18f, 0.18f);
			Core.EnvironmentalBias.Y += VarRng.NextRange(-0.18f, 0.18f);
			Core.Foliage.CrownAiriness = PFT::Clamp(Core.Foliage.CrownAiriness + VarRng.NextRange(-0.03f, 0.10f), 0.05f, 0.45f);
			if (Core.Crown.WhorlTierCount > 0)
			{
				Core.Crown.WhorlTierCount = PFT::Clamp(Core.Crown.WhorlTierCount + static_cast<int32_t>(VarRng.NextRange(-3.0f, 4.0f)), 8, 32);
				Core.Levels[1].GravitropismDroop = PFT::Clamp(Core.Levels[1].GravitropismDroop * VarRng.NextRange(0.75f, 1.32f), 0.05f, 0.70f);
			}
		}

		const FString VariantName = FString::Printf(TEXT("%s_Var%02d_S%d"), *PoolAssetName, i, VariantSeed);

		const FTreeBakeResult BakeRes = BakeSingleTreeAsset(SpeciesAsset, Core, VariantSeed, OutputPackageFolder, VariantName);
		if (BakeRes.bSuccess && BakeRes.BakedStaticMesh)
		{
			FTreeVariantEntry Entry;
			Entry.StaticMesh = BakeRes.BakedStaticMesh;
			Entry.Seed = VariantSeed;
			Entry.AgeNormalized = AgeFrac;
			Entry.SelectionWeight = FMath::Lerp(0.75f, 1.35f, FMath::Sin(AgeFrac * UE_PI));
			Entry.CanopyRadiusCm = BakeRes.CanopyRadiusCm;
			Entry.TreeHeightCm = BakeRes.TreeHeightCm;
			Entry.bUsesNanite = bUseNanite;
			Pool->Variants.Add(Entry);
		}
	}

	SavePackageToDisk(Pool);
	UE_LOG(LogProceduralTreeEditor, Log, TEXT("Baked Variant Pool '%s' with %d variants."), *PoolAssetName, Pool->Variants.Num());
	return Pool;
}
