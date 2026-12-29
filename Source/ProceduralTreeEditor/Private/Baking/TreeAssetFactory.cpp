#include "Baking/TreeAssetFactory.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Climate/ClimateSeasonSubsystem.h"
#include "Core/BotanicalTextureSynthesizer.h"
#include "Data/TreeSpeciesDataAsset.h"
#include "Engine/Texture2D.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Interfaces/IPluginManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionObjectPositionWS.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionTwoSidedSign.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/EngineVersionComparison.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ProceduralTreeEditorModule.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace
{
	template <typename TAsset>
	TAsset* FindOrCreateAsset(const FString& PackagePath, const FString& AssetName)
	{
		const FString FullPkgName = PackagePath / AssetName;
		UPackage* Pkg = CreatePackage(*FullPkgName);
		if (!Pkg)
		{
			return nullptr;
		}
		Pkg->FullyLoad();

		if (TAsset* Existing = FindObject<TAsset>(Pkg, *AssetName))
		{
			return Existing;
		}

		TAsset* Created = NewObject<TAsset>(Pkg, *AssetName, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Created);
		return Created;
	}

	bool SaveAssetPackage(UObject* Asset)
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

	UTexture2D* SaveSynthesizedTexture2D(
		const FString& Folder,
		const FString& Name,
		int32 Width,
		int32 Height,
		const std::vector<uint8_t>& RGBA8Data,
		bool bSRGB,
		TextureCompressionSettings Compression,
		TextureAddress AddressMode)
	{
		if (Width <= 0 || Height <= 0 || RGBA8Data.size() != static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4u)
		{
			return nullptr;
		}

		UTexture2D* Tex = FindOrCreateAsset<UTexture2D>(Folder, Name);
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
		Tex->CompressionSettings = Compression;
		Tex->AddressX = AddressMode;
		Tex->AddressY = AddressMode;
		Tex->MipGenSettings = TMGS_FromTextureGroup;
		Tex->Source.Init(Width, Height, 1, 1, TSF_BGRA8, BGRA.GetData());
		Tex->UpdateResource();
		Tex->PostEditChange();

		SaveAssetPackage(Tex);
		return Tex;
	}

	bool LoadPluginPNGToRGBA8(const FString& RelativePathFromResources, int32& OutW, int32& OutH, std::vector<uint8_t>& OutRGBA8)
	{
		TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("ProceduralFoliageTree"));
		if (!Plugin.IsValid())
		{
			return false;
		}
		const FString FullPath = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources"), RelativePathFromResources);
		TArray<uint8> FileBytes;
		if (!FFileHelper::LoadFileToArray(FileBytes, *FullPath) || FileBytes.IsEmpty())
		{
			return false;
		}
		IImageWrapperModule& ImgMod = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		const EImageFormat Format = ImgMod.DetectImageFormat(FileBytes.GetData(), FileBytes.Num());
		if (Format == EImageFormat::Invalid)
		{
			return false;
		}
		TSharedPtr<IImageWrapper> Wrapper = ImgMod.CreateImageWrapper(Format);
		if (!Wrapper.IsValid() || !Wrapper->SetCompressed(FileBytes.GetData(), FileBytes.Num()))
		{
			return false;
		}
		TArray<uint8> RawRGBA;
		if (!Wrapper->GetRaw(ERGBFormat::RGBA, 8, RawRGBA) || RawRGBA.IsEmpty())
		{
			return false;
		}
		OutW = Wrapper->GetWidth();
		OutH = Wrapper->GetHeight();
		OutRGBA8.assign(RawRGBA.GetData(), RawRGBA.GetData() + RawRGBA.Num());
		return (OutW > 0 && OutH > 0 && OutRGBA8.size() == static_cast<size_t>(OutW) * static_cast<size_t>(OutH) * 4u);
	}

	const TCHAR* GetBarkStyleName(PFT::EBarkTextureStyle Style)
	{
		switch (Style)
		{
			case PFT::EBarkTextureStyle::FissuredBroadleaf: return TEXT("FissuredBroadleaf");
			case PFT::EBarkTextureStyle::PlatedConifer:     return TEXT("PlatedConifer");
			case PFT::EBarkTextureStyle::PeelingBirch:      return TEXT("PeelingBirch");
			case PFT::EBarkTextureStyle::FibrousAncient:    return TEXT("FibrousAncient");
			case PFT::EBarkTextureStyle::CherryLenticel:    return TEXT("CherryLenticel");
			case PFT::EBarkTextureStyle::SmoothMaple:       return TEXT("SmoothMaple");
			case PFT::EBarkTextureStyle::ScalySpruce:       return TEXT("ScalySpruce");
			case PFT::EBarkTextureStyle::RopeyWillow:        return TEXT("RopeyWillow");
			case PFT::EBarkTextureStyle::WeatheredDeadwood:  return TEXT("WeatheredDeadwood");
			case PFT::EBarkTextureStyle::GinkgoRidged:       return TEXT("GinkgoRidged");
			case PFT::EBarkTextureStyle::CypressShreddy:     return TEXT("CypressShreddy");
			case PFT::EBarkTextureStyle::AcaciaCracked:      return TEXT("AcaciaCracked");
			case PFT::EBarkTextureStyle::PalmRinged:         return TEXT("PalmRinged");
			case PFT::EBarkTextureStyle::BaobabSmoothBottle: return TEXT("BaobabSmoothBottle");
			case PFT::EBarkTextureStyle::RedwoodCinnamon:    return TEXT("RedwoodCinnamon");
			default:                                         return TEXT("FissuredBroadleaf");
		}
	}

	const TCHAR* GetSprigStyleName(PFT::EFoliageSprigStyle Style)
	{
		switch (Style)
		{
			case PFT::EFoliageSprigStyle::OakLobedSprig:      return TEXT("OakLobed");
			case PFT::EFoliageSprigStyle::MaplePalmateSprig:  return TEXT("MaplePalmate");
			case PFT::EFoliageSprigStyle::PineNeedleFan:      return TEXT("PineNeedleFan");
			case PFT::EFoliageSprigStyle::SpruceNeedleSpray:  return TEXT("SpruceNeedleSpray");
			case PFT::EFoliageSprigStyle::WillowHangingFrond: return TEXT("WillowHangingFrond");
			case PFT::EFoliageSprigStyle::BirchSerratedSprig: return TEXT("BirchSerrated");
			case PFT::EFoliageSprigStyle::BanyanLaurelSprig:    return TEXT("BanyanLaurel");
			case PFT::EFoliageSprigStyle::SakuraBlossomSprig:   return TEXT("SakuraBlossom");
			case PFT::EFoliageSprigStyle::GinkgoFanSprig:       return TEXT("GinkgoFan");
			case PFT::EFoliageSprigStyle::CypressScaleSpray:   return TEXT("CypressScale");
			case PFT::EFoliageSprigStyle::AcaciaBipinnateSpray:return TEXT("AcaciaBipinnate");
			case PFT::EFoliageSprigStyle::PalmFrond:           return TEXT("PalmFrond");
			case PFT::EFoliageSprigStyle::BaobabCompoundSprig: return TEXT("BaobabCompound");
			case PFT::EFoliageSprigStyle::RedwoodFlatSpray:    return TEXT("RedwoodFlat");
			default:                                            return TEXT("OakLobed");
		}
	}

	template <typename TExpr>
	TExpr* AddExpr(UMaterial* Mat, int32 X, int32 Y)
	{
		TExpr* Expr = NewObject<TExpr>(Mat);
		Expr->MaterialExpressionEditorX = X;
		Expr->MaterialExpressionEditorY = Y;
		Mat->GetExpressionCollection().AddExpression(Expr);
		return Expr;
	}

	int32 FindMPCScalarIndex(const UMaterialParameterCollection* MPC, FName Name)
	{
		if (!MPC) return INDEX_NONE;
		for (int32 i = 0; i < MPC->ScalarParameters.Num(); ++i)
		{
			if (MPC->ScalarParameters[i].ParameterName == Name)
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	int32 FindMPCVectorIndex(const UMaterialParameterCollection* MPC, FName Name)
	{
		if (!MPC) return INDEX_NONE;
		for (int32 i = 0; i < MPC->VectorParameters.Num(); ++i)
		{
			if (MPC->VectorParameters[i].ParameterName == Name)
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	UMaterialExpressionCollectionParameter* AddMPCParam(UMaterial* Mat, UMaterialParameterCollection* MPC, FName Name, int32 X, int32 Y)
	{
		UMaterialExpressionCollectionParameter* Node = AddExpr<UMaterialExpressionCollectionParameter>(Mat, X, Y);
		Node->Collection = MPC;
		Node->ParameterName = Name;
		if (MPC)
		{
			const int32 ScalarIdx = FindMPCScalarIndex(MPC, Name);
			if (ScalarIdx != INDEX_NONE)
			{
				Node->ParameterId = MPC->ScalarParameters[ScalarIdx].Id;
			}
			else
			{
				const int32 VecIdx = FindMPCVectorIndex(MPC, Name);
				if (VecIdx != INDEX_NONE)
				{
					Node->ParameterId = MPC->VectorParameters[VecIdx].Id;
				}
			}
		}
		return Node;
	}

	UMaterialExpressionPerInstanceCustomData* AddPID(UMaterial* Mat, uint32 DataIdx, float DefaultVal, int32 X, int32 Y)
	{
		UMaterialExpressionPerInstanceCustomData* Node = AddExpr<UMaterialExpressionPerInstanceCustomData>(Mat, X, Y);
		Node->DataIndex = DataIdx;
		Node->ConstDefaultValue = DefaultVal;
		return Node;
	}

	UMaterialExpressionScalarParameter* AddScalarParam(UMaterial* Mat, FName Name, float DefaultVal, int32 X, int32 Y)
	{
		UMaterialExpressionScalarParameter* Node = AddExpr<UMaterialExpressionScalarParameter>(Mat, X, Y);
		Node->ParameterName = Name;
		Node->DefaultValue = DefaultVal;
		return Node;
	}

	UMaterialExpressionVectorParameter* AddVectorParam(UMaterial* Mat, FName Name, const FLinearColor& DefaultVal, int32 X, int32 Y)
	{
		UMaterialExpressionVectorParameter* Node = AddExpr<UMaterialExpressionVectorParameter>(Mat, X, Y);
		Node->ParameterName = Name;
		Node->DefaultValue = DefaultVal;
		return Node;
	}

	UMaterialExpressionTextureSampleParameter2D* AddTexSampleParam(
		UMaterial* Mat,
		FName Name,
		UTexture2D* DefaultTex,
		EMaterialSamplerType SamplerType,
		UMaterialExpressionTextureCoordinate* UVNode,
		int32 X,
		int32 Y)
	{
		UMaterialExpressionTextureSampleParameter2D* Node = AddExpr<UMaterialExpressionTextureSampleParameter2D>(Mat, X, Y);
		Node->ParameterName = Name;
		Node->Texture = DefaultTex;
		Node->SamplerType = SamplerType;
		if (UVNode)
		{
			Node->Coordinates.Connect(0, UVNode);
		}
		return Node;
	}

	void AddCustomInput(UMaterialExpressionCustom* Custom, FName Name, UMaterialExpression* SourceExpr, int32 OutputIndex = 0)
	{
		FCustomInput& Input = Custom->Inputs.AddDefaulted_GetRef();
		Input.InputName = Name;
		Input.Input.Connect(OutputIndex, SourceExpr);
	}

	/** Helper that wires the Wind WPO Custom HLSL node (calling TreeWind.ush) onto any tree material */
	void WireWindWPOGraph(
		UMaterial* Mat,
		UMaterialParameterCollection* MPC,
		float bIsFoliageFlag,
		UMaterialExpressionWorldPosition* WorldPosNode,
		UMaterialExpressionCameraPositionWS* CamPosNode,
		UMaterialExpressionVertexNormalWS* VertexNormalNode,
		UMaterialExpressionVertexColor* VertColNode,
		UMaterialExpressionPerInstanceCustomData* PID1_WindPhase,
		UMaterialExpressionPerInstanceCustomData* PID6_Age)
	{
		UMaterialExpressionTextureCoordinate* UV2 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -900, 760);
		UV2->CoordinateIndex = 2;

		UMaterialExpressionCollectionParameter* MPC_WindTime = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WindTimeAccumulated, -900, 860);
		UMaterialExpressionCollectionParameter* MPC_WindDir = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WindDirAndPrecip, -900, 940);
		UMaterialExpressionCollectionParameter* MPC_WindSpeed = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WindSpeedMps, -900, 1020);
		UMaterialExpressionCollectionParameter* MPC_WindGust = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WindGustStrength, -900, 1100);
		UMaterialExpressionCollectionParameter* MPC_WPOFade = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WPOFadeStartCm, -900, 1180);
		UMaterialExpressionCollectionParameter* MPC_WPODisable = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WPODisableDistanceCm, -900, 1260);
		UMaterialExpressionCollectionParameter* MPC_FreezeVSM = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_FreezeFarWindForVSM, -900, 1340);

		UMaterialExpressionCustom* WindCustom = AddExpr<UMaterialExpressionCustom>(Mat, -420, 900);
		WindCustom->Description = TEXT("PFT_HierarchicalWindWPO_VSMProtected");
		WindCustom->OutputType = CMOT_Float3;
		WindCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/TreeWind.ush"));
		WindCustom->Inputs.Empty();

		AddCustomInput(WindCustom, TEXT("WorldPos"), WorldPosNode);
		AddCustomInput(WindCustom, TEXT("CameraPos"), CamPosNode);
		AddCustomInput(WindCustom, TEXT("VertNormal"), VertexNormalNode);
		AddCustomInput(WindCustom, TEXT("VertColor"), VertColNode, 0);
		AddCustomInput(WindCustom, TEXT("VertColorA"), VertColNode, 4);
		AddCustomInput(WindCustom, TEXT("UV2"), UV2);
		AddCustomInput(WindCustom, TEXT("WindTime"), MPC_WindTime);
		AddCustomInput(WindCustom, TEXT("WindDirVec"), MPC_WindDir);
		AddCustomInput(WindCustom, TEXT("WindSpeed"), MPC_WindSpeed);
		AddCustomInput(WindCustom, TEXT("WindGust"), MPC_WindGust);
		AddCustomInput(WindCustom, TEXT("InstWindPhase"), PID1_WindPhase);
		AddCustomInput(WindCustom, TEXT("InstAge"), PID6_Age);
		AddCustomInput(WindCustom, TEXT("WPOFadeStart"), MPC_WPOFade);
		AddCustomInput(WindCustom, TEXT("WPODisableDist"), MPC_WPODisable);
		AddCustomInput(WindCustom, TEXT("FreezeVSM"), MPC_FreezeVSM);

		WindCustom->Code = FString::Printf(TEXT(
			"return PFT_EvaluateTreeWindWPO(\n"
			"    WorldPos, CameraPos, VertNormal, float4(VertColor.rgb, VertColorA), UV2,\n"
			"    %.1ff, WindTime, WindDirVec.xy, WindSpeed, WindGust,\n"
			"    InstWindPhase, InstAge, WPOFadeStart, WPODisableDist, FreezeVSM);\n"),
			bIsFoliageFlag);
		WindCustom->RebuildOutputs();

		Mat->GetEditorOnlyData()->WorldPositionOffset.Connect(0, WindCustom);
		Mat->MaxWorldPositionOffsetDisplacement = 70.0f;
	}

	void ClearMaterialPins(UMaterial* Mat)
	{
		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Expression = nullptr;
		Ed->Metallic.Expression = nullptr;
		Ed->Specular.Expression = nullptr;
		Ed->Roughness.Expression = nullptr;
		Ed->EmissiveColor.Expression = nullptr;
		Ed->OpacityMask.Expression = nullptr;
		Ed->SubsurfaceColor.Expression = nullptr;
		Ed->Normal.Expression = nullptr;
		Ed->AmbientOcclusion.Expression = nullptr;
		Ed->WorldPositionOffset.Expression = nullptr;
		Mat->GetExpressionCollection().Empty();
	}
} // namespace

bool FTreeAssetFactory::LoadBundledBarkTextureSet(PFT::EBarkTextureStyle Style, PFT::FPBRBarkTextureSet& OutSet)
{
	const FString StyleTag = GetBarkStyleName(Style);
	int32 W1 = 0, H1 = 0, W2 = 0, H2 = 0, W3 = 0, H3 = 0;
	const bool b1 = LoadPluginPNGToRGBA8(FString::Printf(TEXT("Textures/Bark/T_Bark_%s_Albedo.png"), *StyleTag), W1, H1, OutSet.AlbedoRGBA8);
	const bool b2 = LoadPluginPNGToRGBA8(FString::Printf(TEXT("Textures/Bark/T_Bark_%s_Normal.png"), *StyleTag), W2, H2, OutSet.NormalRGBA8);
	const bool b3 = LoadPluginPNGToRGBA8(FString::Printf(TEXT("Textures/Bark/T_Bark_%s_ORM.png"), *StyleTag), W3, H3, OutSet.ORMRGBA8);
	if (b1 && b2 && b3 && W1 == W2 && W2 == W3 && H1 == H2 && H2 == H3)
	{
		OutSet.Width = W1;
		OutSet.Height = H1;
		return OutSet.IsValid();
	}
	return false;
}

bool FTreeAssetFactory::LoadBundledFoliageTextureSet(PFT::EFoliageSprigStyle Style, PFT::FPBRFoliageSprigSet& OutSet)
{
	const FString StyleTag = GetSprigStyleName(Style);
	int32 W1 = 0, H1 = 0, W2 = 0, H2 = 0, W3 = 0, H3 = 0;
	const bool b1 = LoadPluginPNGToRGBA8(FString::Printf(TEXT("Textures/Foliage/T_Sprig_%s_BC_A.png"), *StyleTag), W1, H1, OutSet.BaseColorOpacityRGBA8);
	const bool b2 = LoadPluginPNGToRGBA8(FString::Printf(TEXT("Textures/Foliage/T_Sprig_%s_NormalSSS.png"), *StyleTag), W2, H2, OutSet.NormalSSSRGBA8);
	const bool b3 = LoadPluginPNGToRGBA8(FString::Printf(TEXT("Textures/Foliage/T_Sprig_%s_RoughAO.png"), *StyleTag), W3, H3, OutSet.RoughAORGBA8);
	if (b1 && b2 && b3 && W1 == W2 && W2 == W3 && H1 == H2 && H2 == H3)
	{
		OutSet.Width = W1;
		OutSet.Height = H1;
		return OutSet.IsValid();
	}
	return false;
}

bool FTreeAssetFactory::LoadBundledSingleLeafTextureSet(const FString& NameTag, PFT::FPBRFoliageSprigSet& OutSet)
{
	int32 W1 = 0, H1 = 0, W2 = 0, H2 = 0, W3 = 0, H3 = 0;
	const bool b1 = LoadPluginPNGToRGBA8(FString::Printf(TEXT("Textures/Foliage/T_Single_%s_BC_A.png"), *NameTag), W1, H1, OutSet.BaseColorOpacityRGBA8);
	const bool b2 = LoadPluginPNGToRGBA8(FString::Printf(TEXT("Textures/Foliage/T_Single_%s_NormalSSS.png"), *NameTag), W2, H2, OutSet.NormalSSSRGBA8);
	const bool b3 = LoadPluginPNGToRGBA8(FString::Printf(TEXT("Textures/Foliage/T_Single_%s_RoughAO.png"), *NameTag), W3, H3, OutSet.RoughAORGBA8);
	if (b1 && b2 && b3 && W1 == W2 && W2 == W3 && H1 == H2 && H2 == H3)
	{
		OutSet.Width = W1;
		OutSet.Height = H1;
		return OutSet.IsValid();
	}
	return false;
}

float FTreeAssetFactory::GetSprigPhotoColorMode(PFT::EFoliageSprigStyle Style)
{
	switch (Style)
	{
		case PFT::EFoliageSprigStyle::MaplePalmateSprig:  return 3.0f; // Naturally burgundy/crimson ornamental maple
		case PFT::EFoliageSprigStyle::SakuraBlossomSprig: return 4.0f; // Spring blossoms -> Summer green -> Autumn amber
		default:                                          return 2.0f; // Naturally full-color green botanical foliage
	}
}

const TCHAR* FTreeAssetFactory::GetSingleLeafTextureTag(PFT::EFoliageSprigStyle Style)
{
	switch (Style)
	{
		case PFT::EFoliageSprigStyle::OakLobedSprig:       return TEXT("OakLeaf");
		case PFT::EFoliageSprigStyle::MaplePalmateSprig:   return TEXT("MapleLeaf");
		case PFT::EFoliageSprigStyle::PineNeedleFan:       return TEXT("PineFascicle");
		case PFT::EFoliageSprigStyle::SpruceNeedleSpray:   return TEXT("SpruceSpray");
		case PFT::EFoliageSprigStyle::WillowHangingFrond:  return TEXT("WillowLeaf");
		case PFT::EFoliageSprigStyle::BirchSerratedSprig:  return TEXT("BirchLeaf");
		case PFT::EFoliageSprigStyle::BanyanLaurelSprig:   return TEXT("BanyanLeaf");
		case PFT::EFoliageSprigStyle::SakuraBlossomSprig:  return TEXT("CherryLeaf");
		case PFT::EFoliageSprigStyle::GinkgoFanSprig:        return TEXT("GinkgoLeaf");
		case PFT::EFoliageSprigStyle::CypressScaleSpray:     return TEXT("CypressSpray");
		case PFT::EFoliageSprigStyle::AcaciaBipinnateSpray: return TEXT("AcaciaSpray");
		case PFT::EFoliageSprigStyle::PalmFrond:             return TEXT("PalmFrond");
		case PFT::EFoliageSprigStyle::BaobabCompoundSprig:  return TEXT("BaobabLeaf");
		case PFT::EFoliageSprigStyle::RedwoodFlatSpray:      return TEXT("RedwoodSpray");
		default:                                             return nullptr;
	}
}

void FTreeAssetFactory::GetYoungTwigBarkParams(
	PFT::EBarkTextureStyle Style,
	FLinearColor& OutColor,
	float& OutRoughness,
	float& OutStrength)
{
	switch (Style)
	{
		case PFT::EBarkTextureStyle::PeelingBirch:
			// Authentic Silver Birch: chalk-white trunk -> glossy dark reddish-chocolate fine twigs!
			OutColor = FLinearColor(0.068f, 0.036f, 0.028f, 1.0f);
			OutRoughness = 0.42f;
			OutStrength = 0.92f;
			break;
		case PFT::EBarkTextureStyle::CherryLenticel:
			OutColor = FLinearColor(0.095f, 0.044f, 0.032f, 1.0f);
			OutRoughness = 0.46f;
			OutStrength = 0.62f;
			break;
		case PFT::EBarkTextureStyle::FissuredBroadleaf:
			OutColor = FLinearColor(0.112f, 0.088f, 0.062f, 1.0f);
			OutRoughness = 0.62f;
			OutStrength = 0.50f;
			break;
		case PFT::EBarkTextureStyle::SmoothMaple:
			OutColor = FLinearColor(0.118f, 0.068f, 0.050f, 1.0f);
			OutRoughness = 0.48f;
			OutStrength = 0.58f;
			break;
		case PFT::EBarkTextureStyle::RopeyWillow:
			OutColor = FLinearColor(0.132f, 0.118f, 0.058f, 1.0f);
			OutRoughness = 0.54f;
			OutStrength = 0.58f;
			break;
		case PFT::EBarkTextureStyle::RedwoodCinnamon:
			OutColor = FLinearColor(0.098f, 0.058f, 0.036f, 1.0f);
			OutRoughness = 0.64f;
			OutStrength = 0.45f;
			break;
		case PFT::EBarkTextureStyle::GinkgoRidged:
			OutColor = FLinearColor(0.135f, 0.112f, 0.082f, 1.0f);
			OutRoughness = 0.60f;
			OutStrength = 0.48f;
			break;
		case PFT::EBarkTextureStyle::PlatedConifer:
		case PFT::EBarkTextureStyle::ScalySpruce:
			OutColor = FLinearColor(0.115f, 0.072f, 0.048f, 1.0f);
			OutRoughness = 0.62f;
			OutStrength = 0.44f;
			break;
		case PFT::EBarkTextureStyle::WeatheredDeadwood:
			OutColor = FLinearColor(0.240f, 0.215f, 0.188f, 1.0f);
			OutRoughness = 0.84f;
			OutStrength = 0.25f;
			break;
		default:
			OutColor = FLinearColor(0.115f, 0.088f, 0.062f, 1.0f);
			OutRoughness = 0.58f;
			OutStrength = 0.42f;
			break;
	}
}

FTreeBarkTextureAssetSet FTreeAssetFactory::GetOrSynthesizeBarkTextureSet(
	PFT::EBarkTextureStyle Style,
	const FString& RootPackageFolder,
	int32 Resolution,
	bool bForceRegenerate)
{
	const FString BarkTexFolder = RootPackageFolder / TEXT("Textures") / TEXT("Bark");
	const FString StyleTag = GetBarkStyleName(Style);

	const FString AlbedoName = FString::Printf(TEXT("T_Bark_%s_Albedo"), *StyleTag);
	const FString NormalName = FString::Printf(TEXT("T_Bark_%s_Normal"), *StyleTag);
	const FString ORMName    = FString::Printf(TEXT("T_Bark_%s_ORM"), *StyleTag);

	FTreeBarkTextureAssetSet Out;
	if (!bForceRegenerate)
	{
		const FString P1 = BarkTexFolder / AlbedoName + TEXT(".") + AlbedoName;
		const FString P2 = BarkTexFolder / NormalName + TEXT(".") + NormalName;
		const FString P3 = BarkTexFolder / ORMName    + TEXT(".") + ORMName;
		UTexture2D* E1 = LoadObject<UTexture2D>(nullptr, *P1);
		UTexture2D* E2 = LoadObject<UTexture2D>(nullptr, *P2);
		UTexture2D* E3 = LoadObject<UTexture2D>(nullptr, *P3);
		if (E1 && E2 && E3 && E1->Source.GetSizeX() == Resolution)
		{
			Out.Albedo = E1;
			Out.Normal = E2;
			Out.ORM = E3;
			return Out;
		}
	}

	PFT::FPBRBarkTextureSet Synth;
	if (LoadBundledBarkTextureSet(Style, Synth))
	{
		UE_LOG(LogProceduralTreeEditor, Log, TEXT("Loaded bundled photographic Bark set '%s' (%dx%d)."), *StyleTag, Synth.Width, Synth.Height);
	}
	else
	{
		const uint32 Seed = 101u + static_cast<uint32>(Style) * 919u;
		Synth = PFT::FBotanicalTextureSynthesizer::SynthesizeBarkTextures(Style, Resolution, Seed);
	}

	Out.Albedo = SaveSynthesizedTexture2D(BarkTexFolder, AlbedoName, Synth.Width, Synth.Height, Synth.AlbedoRGBA8, true, TC_Default, TA_Wrap);
	Out.Normal = SaveSynthesizedTexture2D(BarkTexFolder, NormalName, Synth.Width, Synth.Height, Synth.NormalRGBA8, false, TC_Normalmap, TA_Wrap);
	Out.ORM    = SaveSynthesizedTexture2D(BarkTexFolder, ORMName,    Synth.Width, Synth.Height, Synth.ORMRGBA8,    false, TC_Masks, TA_Wrap);
	return Out;
}

FTreeFoliageTextureAssetSet FTreeAssetFactory::GetOrSynthesizeFoliageTextureSet(
	PFT::EFoliageSprigStyle Style,
	const FString& RootPackageFolder,
	int32 Resolution,
	bool bForceRegenerate)
{
	const FString FoliageTexFolder = RootPackageFolder / TEXT("Textures") / TEXT("Foliage");
	const FString StyleTag = GetSprigStyleName(Style);

	const FString BCName   = FString::Printf(TEXT("T_Sprig_%s_BC_A"), *StyleTag);
	const FString NormName = FString::Printf(TEXT("T_Sprig_%s_NormalSSS"), *StyleTag);
	const FString RAOName  = FString::Printf(TEXT("T_Sprig_%s_RoughAO"), *StyleTag);

	FTreeFoliageTextureAssetSet Out;
	if (!bForceRegenerate)
	{
		const FString P1 = FoliageTexFolder / BCName   + TEXT(".") + BCName;
		const FString P2 = FoliageTexFolder / NormName + TEXT(".") + NormName;
		const FString P3 = FoliageTexFolder / RAOName  + TEXT(".") + RAOName;
		UTexture2D* E1 = LoadObject<UTexture2D>(nullptr, *P1);
		UTexture2D* E2 = LoadObject<UTexture2D>(nullptr, *P2);
		UTexture2D* E3 = LoadObject<UTexture2D>(nullptr, *P3);
		if (E1 && E2 && E3 && E1->Source.GetSizeX() == Resolution)
		{
			Out.BaseColorAlpha = E1;
			Out.NormalSSS = E2;
			Out.RoughAO = E3;
			return Out;
		}
	}

	PFT::FPBRFoliageSprigSet Synth;
	if (LoadBundledFoliageTextureSet(Style, Synth))
	{
		UE_LOG(LogProceduralTreeEditor, Log, TEXT("Loaded bundled photographic Foliage Sprig set '%s' (%dx%d)."), *StyleTag, Synth.Width, Synth.Height);
	}
	else
	{
		const uint32 Seed = 202u + static_cast<uint32>(Style) * 1237u;
		PFT::FFoliageCoreParams DefaultFoliage;
		Synth = PFT::FBotanicalTextureSynthesizer::SynthesizeFoliageSprigTextures(Style, DefaultFoliage, Resolution, Seed);
	}

	// Note: NormalSSS & RoughAO store 4 linear channels (including Alpha=SSSThickness), so use TC_Default + SRGB=false (not BC5 TC_Normalmap!)
	Out.BaseColorAlpha = SaveSynthesizedTexture2D(FoliageTexFolder, BCName,   Synth.Width, Synth.Height, Synth.BaseColorOpacityRGBA8, true,  TC_Default, TA_Clamp);
	Out.NormalSSS      = SaveSynthesizedTexture2D(FoliageTexFolder, NormName, Synth.Width, Synth.Height, Synth.NormalSSSRGBA8,        false, TC_Default, TA_Clamp);
	Out.RoughAO        = SaveSynthesizedTexture2D(FoliageTexFolder, RAOName,  Synth.Width, Synth.Height, Synth.RoughAORGBA8,          false, TC_Default, TA_Clamp);
	return Out;
}

FTreeFoliageTextureAssetSet FTreeAssetFactory::GetOrLoadSingleLeafTextureSet(
	const FString& NameTag,
	const FString& RootPackageFolder,
	bool bForceRegenerate)
{
	const FString FoliageTexFolder = RootPackageFolder / TEXT("Textures") / TEXT("Foliage");
	const FString BCName   = FString::Printf(TEXT("T_Single_%s_BC_A"), *NameTag);
	const FString NormName = FString::Printf(TEXT("T_Single_%s_NormalSSS"), *NameTag);
	const FString RAOName  = FString::Printf(TEXT("T_Single_%s_RoughAO"), *NameTag);

	FTreeFoliageTextureAssetSet Out;
	if (!bForceRegenerate)
	{
		const FString P1 = FoliageTexFolder / BCName   + TEXT(".") + BCName;
		const FString P2 = FoliageTexFolder / NormName + TEXT(".") + NormName;
		const FString P3 = FoliageTexFolder / RAOName  + TEXT(".") + RAOName;
		UTexture2D* E1 = LoadObject<UTexture2D>(nullptr, *P1);
		UTexture2D* E2 = LoadObject<UTexture2D>(nullptr, *P2);
		UTexture2D* E3 = LoadObject<UTexture2D>(nullptr, *P3);
		if (E1 && E2 && E3)
		{
			Out.BaseColorAlpha = E1;
			Out.NormalSSS = E2;
			Out.RoughAO = E3;
			return Out;
		}
	}

	PFT::FPBRFoliageSprigSet Synth;
	if (LoadBundledSingleLeafTextureSet(NameTag, Synth))
	{
		UE_LOG(LogProceduralTreeEditor, Log, TEXT("Loaded bundled studio macro Single-Leaf/Blossom set '%s' (%dx%d)."), *NameTag, Synth.Width, Synth.Height);
		Out.BaseColorAlpha = SaveSynthesizedTexture2D(FoliageTexFolder, BCName,   Synth.Width, Synth.Height, Synth.BaseColorOpacityRGBA8, true,  TC_Default, TA_Clamp);
		Out.NormalSSS      = SaveSynthesizedTexture2D(FoliageTexFolder, NormName, Synth.Width, Synth.Height, Synth.NormalSSSRGBA8,        false, TC_Default, TA_Clamp);
		Out.RoughAO        = SaveSynthesizedTexture2D(FoliageTexFolder, RAOName,  Synth.Width, Synth.Height, Synth.RoughAORGBA8,          false, TC_Default, TA_Clamp);
	}
	else
	{
		UE_LOG(LogProceduralTreeEditor, Warning, TEXT("Missing bundled Single-Leaf/Blossom PNG set '%s' under Resources/Textures/Foliage/!"), *NameTag);
	}
	return Out;
}

UMaterialParameterCollection* FTreeAssetFactory::CreateOrUpdateClimateMPC(const FString& PackagePath)
{
	UMaterialParameterCollection* MPC = FindOrCreateAsset<UMaterialParameterCollection>(PackagePath, TEXT("MPC_ClimateSeason"));
	if (!MPC)
	{
		return nullptr;
	}

	auto UpsertScalar = [MPC](FName Name, float DefaultValue)
	{
		const int32 Idx = FindMPCScalarIndex(MPC, Name);
		if (Idx != INDEX_NONE)
		{
			MPC->ScalarParameters[Idx].DefaultValue = DefaultValue;
		}
		else
		{
			FCollectionScalarParameter P;
			P.ParameterName = Name;
			P.DefaultValue = DefaultValue;
			P.Id = FGuid::NewGuid();
			MPC->ScalarParameters.Add(P);
		}
	};

	auto UpsertVector = [MPC](FName Name, const FLinearColor& DefaultValue)
	{
		const int32 Idx = FindMPCVectorIndex(MPC, Name);
		if (Idx != INDEX_NONE)
		{
			MPC->VectorParameters[Idx].DefaultValue = DefaultValue;
		}
		else
		{
			FCollectionVectorParameter P;
			P.ParameterName = Name;
			P.DefaultValue = DefaultValue;
			P.Id = FGuid::NewGuid();
			MPC->VectorParameters.Add(P);
		}
	};

	UpsertScalar(UClimateSeasonSubsystem::Param_SeasonDayNormalized, 172.0f / 365.0f);
	UpsertScalar(UClimateSeasonSubsystem::Param_GlobalBaseTempC, 22.0f);
	UpsertScalar(UClimateSeasonSubsystem::Param_AltitudeLapseRate, -0.65f);
	UpsertScalar(UClimateSeasonSubsystem::Param_SeaLevelWorldZCm, 0.0f);
	UpsertScalar(UClimateSeasonSubsystem::Param_SnowAccumulation, 0.0f);
	UpsertScalar(UClimateSeasonSubsystem::Param_WindSpeedMps, 5.5f);
	UpsertScalar(UClimateSeasonSubsystem::Param_WindGustStrength, 0.55f);
	UpsertScalar(UClimateSeasonSubsystem::Param_WindTimeAccumulated, 0.0f);
	UpsertScalar(UClimateSeasonSubsystem::Param_WPODisableDistanceCm, 4000.0f);
	UpsertScalar(UClimateSeasonSubsystem::Param_WPOFadeStartCm, 2880.0f);
	UpsertScalar(UClimateSeasonSubsystem::Param_SSSDisableDistanceCm, 6000.0f);
	UpsertScalar(UClimateSeasonSubsystem::Param_DetailNormalDisableDistanceCm, 3500.0f);
	UpsertScalar(UClimateSeasonSubsystem::Param_FreezeFarWindForVSM, 1.0f);

	UpsertVector(UClimateSeasonSubsystem::Param_WindDirAndPrecip, FLinearColor(0.97f, 0.24f, 1.05f, 0.2f));

	MPC->StateId = FGuid::NewGuid();
	MPC->PostEditChange();
	SaveAssetPackage(MPC);
	return MPC;
}

UMaterial* FTreeAssetFactory::CreateOrUpdateBarkMasterMaterial(
	const FString& PackagePath,
	UMaterialParameterCollection* MPC,
	const FTreeBarkTextureAssetSet& DefaultBarkTextures)
{
	UMaterial* Mat = FindOrCreateAsset<UMaterial>(PackagePath, TEXT("M_TreeBark_Master"));
	if (!Mat)
	{
		return nullptr;
	}

	ClearMaterialPins(Mat);
	Mat->DitheredLODTransition = true;
	Mat->BlendMode = BLEND_Opaque;
	Mat->SetShadingModel(MSM_DefaultLit);
	Mat->TwoSided = false;
	Mat->bTangentSpaceNormal = true;

	UMaterialExpressionWorldPosition* WorldPos = AddExpr<UMaterialExpressionWorldPosition>(Mat, -1450, -440);
	UMaterialExpressionObjectPositionWS* ObjPos = AddExpr<UMaterialExpressionObjectPositionWS>(Mat, -1450, -370);
	UMaterialExpressionCameraPositionWS* CamPos = AddExpr<UMaterialExpressionCameraPositionWS>(Mat, -1450, -300);
	UMaterialExpressionVertexNormalWS* VertNorm = AddExpr<UMaterialExpressionVertexNormalWS>(Mat, -1450, -200);
	UMaterialExpressionVertexColor* VertCol = AddExpr<UMaterialExpressionVertexColor>(Mat, -1450, -100);
	UMaterialExpressionTextureCoordinate* UV0 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1450, 0);
	UV0->CoordinateIndex = 0;
	UMaterialExpressionTextureCoordinate* UV2 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1450, 50);
	UV2->CoordinateIndex = 2;
	UMaterialExpressionTextureCoordinate* UV3 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1450, 100);
	UV3->CoordinateIndex = 3;

	// Dual-scale seamless micro-UV breaks tiling & adds razor-sharp 0.5-2m close-up bark relief!
	UMaterialExpressionCustom* UVMicro = AddExpr<UMaterialExpressionCustom>(Mat, -1240, 20);
	UVMicro->Description = TEXT("PFT_BarkMicroUV");
	UVMicro->OutputType = CMOT_Float2;
	UVMicro->Inputs.Empty();
	AddCustomInput(UVMicro, TEXT("UV0"), UV0);
	UVMicro->Code = TEXT("return float2(UV0.x * 3.80f + 0.37f, UV0.y * 2.15f + 0.61f);\n");
	UVMicro->RebuildOutputs();

	// Shared TextureObjectParameters sampled at BOTH base UV0 and micro UVMicro (zero extra VRAM/textures!)
	UMaterialExpressionTextureObjectParameter* ObjBarkAlbedo = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -1240, -760);
	ObjBarkAlbedo->ParameterName = TEXT("BarkAlbedoTex");
	ObjBarkAlbedo->SamplerType = SAMPLERTYPE_Color;
	ObjBarkAlbedo->Texture = DefaultBarkTextures.Albedo;

	UMaterialExpressionTextureObjectParameter* ObjBarkNormal = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -1240, -560);
	ObjBarkNormal->ParameterName = TEXT("BarkNormalTex");
	ObjBarkNormal->SamplerType = SAMPLERTYPE_Normal;
	ObjBarkNormal->Texture = DefaultBarkTextures.Normal;

	UMaterialExpressionTextureObjectParameter* ObjBarkORM = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -1240, -360);
	ObjBarkORM->ParameterName = TEXT("BarkORMTex");
	ObjBarkORM->SamplerType = SAMPLERTYPE_Masks;
	ObjBarkORM->Texture = DefaultBarkTextures.ORM;

	auto MakeTexSample = [&](UMaterialExpressionTextureObjectParameter* Obj, UMaterialExpression* UVExpr, EMaterialSamplerType SType, int32 X, int32 Y)
	{
		UMaterialExpressionTextureSample* S = AddExpr<UMaterialExpressionTextureSample>(Mat, X, Y);
		S->Texture = Obj->Texture;
		S->SamplerType = SType;
		S->TextureObject.Connect(0, Obj);
		S->Coordinates.Connect(0, UVExpr);
		return S;
	};
	UMaterialExpressionTextureSample* SampBarkAlbedo      = MakeTexSample(ObjBarkAlbedo, UV0,     SAMPLERTYPE_Color,  -980, -780);
	UMaterialExpressionTextureSample* SampBarkNormalBase  = MakeTexSample(ObjBarkNormal, UV0,     SAMPLERTYPE_Normal, -980, -600);
	UMaterialExpressionTextureSample* SampBarkNormalMicro = MakeTexSample(ObjBarkNormal, UVMicro, SAMPLERTYPE_Normal, -980, -450);
	UMaterialExpressionTextureSample* SampBarkORMBase     = MakeTexSample(ObjBarkORM,    UV0,     SAMPLERTYPE_Masks,  -980, -300);
	UMaterialExpressionTextureSample* SampBarkORMMicro    = MakeTexSample(ObjBarkORM,    UVMicro, SAMPLERTYPE_Masks,  -980, -160);

	UMaterialExpressionPerInstanceCustomData* PID0 = AddPID(Mat, 0, 0.5f, -1350, 160);
	UMaterialExpressionPerInstanceCustomData* PID1 = AddPID(Mat, 1, 0.0f, -1350, 220);
	UMaterialExpressionPerInstanceCustomData* PID2 = AddPID(Mat, 2, 0.0f, -1350, 280);
	UMaterialExpressionPerInstanceCustomData* PID3 = AddPID(Mat, 3, 0.0f, -1350, 340);
	UMaterialExpressionPerInstanceCustomData* PID4 = AddPID(Mat, 4, 1.0f, -1350, 400);
	UMaterialExpressionPerInstanceCustomData* PID5 = AddPID(Mat, 5, 0.8f, -1350, 460);
	UMaterialExpressionPerInstanceCustomData* PID6 = AddPID(Mat, 6, 0.7f, -1350, 520);
	UMaterialExpressionPerInstanceCustomData* PID7 = AddPID(Mat, 7, 0.6f, -1350, 580);

	UMaterialExpressionCollectionParameter* MPC_Day      = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeasonDayNormalized, -1050, -40);
	UMaterialExpressionCollectionParameter* MPC_Temp     = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -1050, 30);
	UMaterialExpressionCollectionParameter* MPC_Lapse    = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_AltitudeLapseRate, -1050, 100);
	UMaterialExpressionCollectionParameter* MPC_SeaZ     = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeaLevelWorldZCm, -1050, 170);
	UMaterialExpressionCollectionParameter* MPC_Snow     = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -1050, 240);
	UMaterialExpressionCollectionParameter* MPC_SSSDist  = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SSSDisableDistanceCm, -1050, 310);
	UMaterialExpressionCollectionParameter* MPC_NormDist = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_DetailNormalDisableDistanceCm, -1050, 380);

	// Species Material Instance overrides (BaseAlbedoColor acts as normalized artistic tint around 1.0!)
	UMaterialExpressionVectorParameter* P_BarkTint     = AddVectorParam(Mat, TEXT("BaseAlbedoColor"), FLinearColor(1.0f, 1.0f, 1.0f, 1.0f), -740, -380);
	UMaterialExpressionVectorParameter* P_MossCol      = AddVectorParam(Mat, TEXT("MossColor"), FLinearColor(0.045f, 0.085f, 0.025f, 1.0f), -740, -270);
	UMaterialExpressionVectorParameter* P_YoungTwigCol = AddVectorParam(Mat, TEXT("YoungTwigColor"), FLinearColor(0.112f, 0.088f, 0.062f, 1.0f), -740, -160);
	UMaterialExpressionScalarParameter* P_YoungTwigRgh = AddScalarParam(Mat, TEXT("YoungTwigRoughness"), 0.58f, -740, -50);
	UMaterialExpressionScalarParameter* P_YoungTwigStr = AddScalarParam(Mat, TEXT("YoungTwigStrength"), 0.45f, -740, 20);
	UMaterialExpressionScalarParameter* P_SnowRet      = AddScalarParam(Mat, TEXT("SnowRetentionFactor"), 0.90f, -740, 90);
	UMaterialExpressionScalarParameter* P_NormStr      = AddScalarParam(Mat, TEXT("NormalStrength"), 1.18f, -740, 160);
	UMaterialExpressionScalarParameter* P_Spec         = AddScalarParam(Mat, TEXT("SpecularAmount"), 0.34f, -740, 230);
	// Optional Mythic Wonder glowing spirit-vein & gilded metallic ridge parameters (0.0 on all realistic botanical trees!)
	UMaterialExpressionVectorParameter* P_BarkEmissCol = AddVectorParam(Mat, TEXT("BarkEmissiveColor"), FLinearColor(0.0f, 0.0f, 0.0f, 1.0f), -740, 310);
	UMaterialExpressionScalarParameter* P_BarkEmissStr = AddScalarParam(Mat, TEXT("BarkEmissiveStrength"), 0.0f, -740, 410);
	UMaterialExpressionScalarParameter* P_BarkMetal    = AddScalarParam(Mat, TEXT("BarkMetallic"), 0.0f, -740, 470);
	UMaterialExpressionScalarParameter* P_VeinScale    = AddScalarParam(Mat, TEXT("SpiritVeinScale"), 1.0f, -740, 530);
	UMaterialExpressionScalarParameter* P_PulseSpeed   = AddScalarParam(Mat, TEXT("SpiritPulseSpeed"), 0.65f, -740, 590);
	UMaterialExpressionTime* TimeExpr                  = AddExpr<UMaterialExpressionTime>(Mat, -740, 660);

	UMaterialExpressionCustom* BarkCustom = AddExpr<UMaterialExpressionCustom>(Mat, -360, -160);
	BarkCustom->Description = TEXT("PFT_PBRBark_DualMicro_Twig_ContactAO_MythicVeins");
	BarkCustom->OutputType = CMOT_Float3;
	BarkCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/TreePhenologyClimate.ush"));
	BarkCustom->Inputs.Empty();
	BarkCustom->AdditionalOutputs.Empty();

	auto AddOut = [&](FName Name, ECustomMaterialOutputType Type)
	{
		FCustomOutput& O = BarkCustom->AdditionalOutputs.AddDefaulted_GetRef();
		O.OutputName = Name;
		O.OutputType = Type;
	};
	AddOut(TEXT("OutRoughness"), CMOT_Float1);
	AddOut(TEXT("OutTangentNormal"), CMOT_Float3);
	AddOut(TEXT("OutAO"), CMOT_Float1);
	AddOut(TEXT("OutEmissive"), CMOT_Float3);
	AddOut(TEXT("OutMetallic"), CMOT_Float1);

	AddCustomInput(BarkCustom, TEXT("BarkAlbedoSample"), SampBarkAlbedo, 0);
	AddCustomInput(BarkCustom, TEXT("BarkNormalBase"), SampBarkNormalBase, 0);
	AddCustomInput(BarkCustom, TEXT("BarkNormalMicro"), SampBarkNormalMicro, 0);
	AddCustomInput(BarkCustom, TEXT("BarkORMBase"), SampBarkORMBase, 0);
	AddCustomInput(BarkCustom, TEXT("BarkORMMicro"), SampBarkORMMicro, 0);
	AddCustomInput(BarkCustom, TEXT("BarkTint"), P_BarkTint);
	AddCustomInput(BarkCustom, TEXT("YoungTwigCol"), P_YoungTwigCol);
	AddCustomInput(BarkCustom, TEXT("YoungTwigRgh"), P_YoungTwigRgh);
	AddCustomInput(BarkCustom, TEXT("YoungTwigStr"), P_YoungTwigStr);
	AddCustomInput(BarkCustom, TEXT("WorldPos"), WorldPos);
	AddCustomInput(BarkCustom, TEXT("ObjPos"), ObjPos);
	AddCustomInput(BarkCustom, TEXT("CamPos"), CamPos);
	AddCustomInput(BarkCustom, TEXT("WorldNorm"), VertNorm);
	AddCustomInput(BarkCustom, TEXT("UV2"), UV2);
	AddCustomInput(BarkCustom, TEXT("UV3"), UV3);
	AddCustomInput(BarkCustom, TEXT("VertColRGB"), VertCol, 0);
	AddCustomInput(BarkCustom, TEXT("VertColA"), VertCol, 4);
	AddCustomInput(BarkCustom, TEXT("PID0"), PID0);
	AddCustomInput(BarkCustom, TEXT("PID1"), PID1);
	AddCustomInput(BarkCustom, TEXT("PID2"), PID2);
	AddCustomInput(BarkCustom, TEXT("PID3"), PID3);
	AddCustomInput(BarkCustom, TEXT("PID4"), PID4);
	AddCustomInput(BarkCustom, TEXT("PID5"), PID5);
	AddCustomInput(BarkCustom, TEXT("PID6"), PID6);
	AddCustomInput(BarkCustom, TEXT("PID7"), PID7);
	AddCustomInput(BarkCustom, TEXT("SeasonDay"), MPC_Day);
	AddCustomInput(BarkCustom, TEXT("BaseTempC"), MPC_Temp);
	AddCustomInput(BarkCustom, TEXT("LapseRate"), MPC_Lapse);
	AddCustomInput(BarkCustom, TEXT("SeaLevelZ"), MPC_SeaZ);
	AddCustomInput(BarkCustom, TEXT("GlobalSnow"), MPC_Snow);
	AddCustomInput(BarkCustom, TEXT("SSSDist"), MPC_SSSDist);
	AddCustomInput(BarkCustom, TEXT("DetailNormDist"), MPC_NormDist);
	AddCustomInput(BarkCustom, TEXT("SnowRet"), P_SnowRet);
	AddCustomInput(BarkCustom, TEXT("MossCol"), P_MossCol);
	AddCustomInput(BarkCustom, TEXT("NormStr"), P_NormStr);
	AddCustomInput(BarkCustom, TEXT("BarkEmissCol"), P_BarkEmissCol);
	AddCustomInput(BarkCustom, TEXT("BarkEmissStr"), P_BarkEmissStr);
	AddCustomInput(BarkCustom, TEXT("BarkMetal"), P_BarkMetal);
	AddCustomInput(BarkCustom, TEXT("VeinScale"), P_VeinScale);
	AddCustomInput(BarkCustom, TEXT("PulseSpeed"), P_PulseSpeed);
	AddCustomInput(BarkCustom, TEXT("TimeSec"), TimeExpr);

	BarkCustom->Code = TEXT(
		"float HeightBase  = BarkORMBase.b;\n"
		"float HeightMicro = BarkORMMicro.b;\n"
		"float HeightComb  = saturate(HeightBase * 0.72f + HeightMicro * 0.28f);\n"
		"float MicroLumaMod = lerp(0.82f, 1.15f, HeightMicro);\n"
		"float3 AlbedoIn = BarkAlbedoSample * BarkTint.rgb * MicroLumaMod;\n"
		"float BaseAO    = pow(saturate(BarkORMBase.r * lerp(0.84f, 1.08f, BarkORMMicro.r)), 1.08f);\n"
		"float CavityAO  = lerp(0.56f, 1.06f, BaseAO * lerp(0.70f, 1.0f, VertColA));\n"
		"// Strong physically grounded ridge-vs-furrow roughness contrast (worn ridges vs dead-matte deep fissures)\n"
		"float RoughIn   = clamp(lerp(0.96f, 0.56f, smoothstep(0.26f, 0.86f, HeightComb)) * lerp(0.90f, 1.10f, BarkORMBase.g), 0.48f, 0.97f);\n"
		"// Noise-broken damp soil contact darkening grounding roots & trunk flare seamlessly into terrain\n"
		"float SoilNoise = PFT_Fbm3D(WorldPos * 0.032f + float3(5.3f, 1.9f, 7.7f));\n"
		"float GroundContact = 1.0f - smoothstep(0.0f, 40.0f, max(0.0f, (WorldPos.z - ObjPos.z) + (SoilNoise - 0.5f) * 24.0f));\n"
		"AlbedoIn *= lerp(float3(1.0f, 1.0f, 1.0f), float3(0.58f, 0.54f, 0.48f), GroundContact * 0.46f);\n"
		"CavityAO *= lerp(1.0f, 0.78f, GroundContact * 0.48f);\n"
		"RoughIn   = lerp(RoughIn, 0.72f, GroundContact * 0.40f);\n"
		"// Branch-level young-twig bark transition (keeps mature trunk & thick L1 white on Birch, darkens ONLY slender L2/L3 twigs!)\n"
		"float TwigFactor = smoothstep(0.58f, 0.94f, UV2.x * 0.68f + UV3.y * 0.34f) * saturate(YoungTwigStr);\n"
		"AlbedoIn = lerp(AlbedoIn, YoungTwigCol.rgb * lerp(0.84f, 1.16f, HeightMicro), TwigFactor);\n"
		"RoughIn  = lerp(RoughIn, YoungTwigRgh, TwigFactor);\n"
		"float ActiveNormStr = NormStr * lerp(1.0f, 0.36f, TwigFactor);\n"
		"FPFTInstanceData Inst = PFT_UnpackInstanceData(float4(PID0, PID1, PID2, PID3), float4(PID4, PID5, PID6, PID7));\n"
		"FPFTPhenologyResult R = PFT_EvaluateTreePhenology(\n"
		"    AlbedoIn, 1.0f, RoughIn, CavityAO, HeightComb, 0.0f, 0.0f,\n"
		"    WorldPos, CamPos, WorldNorm, 0.5f, VertColRGB.b, 0.0f, Inst,\n"
		"    SeasonDay, BaseTempC, LapseRate, SeaLevelZ, GlobalSnow, SSSDist, DetailNormDist,\n"
		"    1.0f, 10.0f, 14.0f, 2.0f, SnowRet,\n"
		"    float3(0.05f, 0.1f, 0.03f), float3(0.05f, 0.1f, 0.03f), float3(0.2f, 0.1f, 0.03f), MossCol.rgb, 1.0f);\n"
		"float MicroFade = PFT_DistanceFadeFactor(length(WorldPos - CamPos), 450.0f, 1600.0f);\n"
		"float3 NBase  = float3(BarkNormalBase.xy * ActiveNormStr, max(0.20f, BarkNormalBase.z));\n"
		"float3 NMicro = float3(BarkNormalMicro.xy * (ActiveNormStr * 0.40f * MicroFade), 1.0f);\n"
		"float3 DetailN = normalize(float3(NBase.xy + NMicro.xy, NBase.z));\n"
		"// Optional Mythic Wonder glowing bark-crevice spirit meridians + gilded metallic ridge sheen (exact 0 when disabled!)\n"
		"float3 EmissOut = float3(0.0f, 0.0f, 0.0f);\n"
		"float  MetalOut = 0.0f;\n"
		"if (BarkEmissStr > 0.001f || BarkMetal > 0.001f)\n"
		"{\n"
		"    float RelZ = max(0.0f, WorldPos.z - ObjPos.z);\n"
		"    float3 VeinCoord = (WorldPos - ObjPos) * (0.0026f * max(0.2f, VeinScale));\n"
		"    float VeinN1 = PFT_Fbm3D(float3(VeinCoord.x * 1.65f, VeinCoord.y * 1.65f, VeinCoord.z * 0.48f));\n"
		"    float VeinN2 = PFT_Fbm3D(float3(VeinCoord.x * 3.8f + 7.1f, VeinCoord.y * 3.8f - 3.7f, VeinCoord.z * 0.95f));\n"
		"    // Crisp, narrow glowing spirit-meridian veins concentrated ONLY in deep fissures so 80%+ of ancient bark stays rich & 3D!\n"
		"    float NarrowVein = pow(1.0f - smoothstep(0.015f, 0.135f, abs(VeinN1 - 0.50f)), 2.2f);\n"
		"    float FineFilament = pow(1.0f - smoothstep(0.015f, 0.11f, abs(VeinN2 - 0.50f)), 2.4f);\n"
		"    float DeepCrevice = pow(1.0f - smoothstep(0.06f, 0.36f, HeightComb), 1.85f);\n"
		"    float RisingWave = 0.65f + 0.35f * sin(RelZ * 0.0016f * max(0.2f, VeinScale) - TimeSec * PulseSpeed * 2.1f + VeinN2 * 6.28318f);\n"
		"    float VeinIntensity = saturate(DeepCrevice * 0.14f + NarrowVein * (0.38f + 0.62f * DeepCrevice) + FineFilament * DeepCrevice * 0.55f) * RisingWave;\n"
		"    EmissOut = BarkEmissCol.rgb * (BarkEmissStr * VeinIntensity * (1.0f - R.SnowAmount * 0.75f));\n"
		"    MetalOut = saturate(BarkMetal * smoothstep(0.36f, 0.84f, HeightComb) * (1.0f - R.SnowAmount));\n"
		"}\n"
		"OutRoughness = lerp(R.Roughness, clamp(R.Roughness * 0.62f, 0.26f, 0.72f), MetalOut);\n"
		"OutTangentNormal = normalize(lerp(float3(0.0f, 0.0f, 1.0f), DetailN, R.DetailNormalWeight * (1.0f - R.SnowAmount * 0.65f)));\n"
		"OutAO = CavityAO;\n"
		"OutEmissive = EmissOut;\n"
		"OutMetallic = MetalOut;\n"
		"return R.Albedo;\n");
	BarkCustom->RebuildOutputs();

	UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
	Ed->BaseColor.Connect(0, BarkCustom);
	Ed->Specular.Connect(0, P_Spec);
	Ed->Roughness.Connect(1, BarkCustom);
	Ed->Normal.Connect(2, BarkCustom);
	Ed->AmbientOcclusion.Connect(3, BarkCustom);
	Ed->EmissiveColor.Connect(4, BarkCustom);
	Ed->Metallic.Connect(5, BarkCustom);

	WireWindWPOGraph(Mat, MPC, 0.0f, WorldPos, CamPos, VertNorm, VertCol, PID1, PID6);

	Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
	Mat->SetMaterialUsage(MATUSAGE_Nanite);
	Mat->bNormalCurvatureToRoughness = true;
#if !UE_VERSION_OLDER_THAN(5, 9, 0)
	Mat->SetMaterialUsage(MATUSAGE_Voxels);
#endif
	Mat->PreEditChange(nullptr);
	Mat->PostEditChange();
	SaveAssetPackage(Mat);
	return Mat;
}

UMaterial* FTreeAssetFactory::CreateOrUpdateFoliageMasterMaterial(
	const FString& PackagePath,
	UMaterialParameterCollection* MPC,
	const FTreeFoliageTextureAssetSet& DefaultFoliageTextures,
	bool bIsBlossomVariant)
{
	const FString AssetName = bIsBlossomVariant ? TEXT("M_TreeBlossomFruit_Master") : TEXT("M_TreeFoliage_Master");
	UMaterial* Mat = FindOrCreateAsset<UMaterial>(PackagePath, AssetName);
	if (!Mat)
	{
		return nullptr;
	}

	ClearMaterialPins(Mat);
	Mat->DitheredLODTransition = true;
	Mat->BlendMode = BLEND_Masked;
	Mat->SetShadingModel(MSM_TwoSidedFoliage);
	Mat->TwoSided = true;
	Mat->bNormalCurvatureToRoughness = true;
	Mat->OpacityMaskClipValue = 0.35f;
	Mat->bTangentSpaceNormal = true;

	UMaterialExpressionWorldPosition* WorldPos = AddExpr<UMaterialExpressionWorldPosition>(Mat, -1350, -480);
	UMaterialExpressionCameraPositionWS* CamPos = AddExpr<UMaterialExpressionCameraPositionWS>(Mat, -1350, -380);
	UMaterialExpressionVertexNormalWS* VertNorm = AddExpr<UMaterialExpressionVertexNormalWS>(Mat, -1350, -240);
	UMaterialExpressionTwoSidedSign* TwoSide = AddExpr<UMaterialExpressionTwoSidedSign>(Mat, -1350, -190);
	UMaterialExpressionVertexColor* VertCol = AddExpr<UMaterialExpressionVertexColor>(Mat, -1350, -140);
	UMaterialExpressionTextureCoordinate* UV0 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1350, -40);
	UV0->CoordinateIndex = 0;
	UMaterialExpressionTextureCoordinate* UV1 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1350, 20);
	UV1->CoordinateIndex = 1;
	UMaterialExpressionTextureCoordinate* UV3 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1350, 80);
	UV3->CoordinateIndex = 3;

	// PBR Botanical Leaf-Sprig Atlas Parameters
	UMaterialExpressionTextureSampleParameter2D* TexSprigBC = AddTexSampleParam(
		Mat, TEXT("FoliageBaseColorAlphaTex"), DefaultFoliageTextures.BaseColorAlpha, SAMPLERTYPE_Color, UV0, -1050, -720);
	UMaterialExpressionTextureSampleParameter2D* TexSprigNormSSS = AddTexSampleParam(
		Mat, TEXT("FoliageNormalSSSTex"), DefaultFoliageTextures.NormalSSS, SAMPLERTYPE_LinearColor, UV0, -1050, -520);
	UMaterialExpressionTextureSampleParameter2D* TexSprigRoughAO = AddTexSampleParam(
		Mat, TEXT("FoliageRoughAOTex"), DefaultFoliageTextures.RoughAO, SAMPLERTYPE_LinearColor, UV0, -1050, -320);

	UMaterialExpressionPerInstanceCustomData* PID0 = AddPID(Mat, 0, 0.5f, -1350, 160);
	UMaterialExpressionPerInstanceCustomData* PID1 = AddPID(Mat, 1, 0.0f, -1350, 220);
	UMaterialExpressionPerInstanceCustomData* PID2 = AddPID(Mat, 2, 0.0f, -1350, 280);
	UMaterialExpressionPerInstanceCustomData* PID3 = AddPID(Mat, 3, 0.0f, -1350, 340);
	UMaterialExpressionPerInstanceCustomData* PID4 = AddPID(Mat, 4, 1.0f, -1350, 400);
	UMaterialExpressionPerInstanceCustomData* PID5 = AddPID(Mat, 5, 0.8f, -1350, 460);
	UMaterialExpressionPerInstanceCustomData* PID6 = AddPID(Mat, 6, 0.7f, -1350, 520);
	UMaterialExpressionPerInstanceCustomData* PID7 = AddPID(Mat, 7, 0.6f, -1350, 580);

	UMaterialExpressionCollectionParameter* MPC_Day      = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeasonDayNormalized, -1050, -100);
	UMaterialExpressionCollectionParameter* MPC_Temp     = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -1050, -30);
	UMaterialExpressionCollectionParameter* MPC_Lapse    = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_AltitudeLapseRate, -1050, 40);
	UMaterialExpressionCollectionParameter* MPC_SeaZ     = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeaLevelWorldZCm, -1050, 110);
	UMaterialExpressionCollectionParameter* MPC_Snow     = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -1050, 180);
	UMaterialExpressionCollectionParameter* MPC_SSSDist  = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SSSDisableDistanceCm, -1050, 250);
	UMaterialExpressionCollectionParameter* MPC_NormDist = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_DetailNormalDisableDistanceCm, -1050, 320);

	const FLinearColor DefaultBase = bIsBlossomVariant
		? FLinearColor(0.76f, 0.44f, 0.50f, 1.0f)
		: FLinearColor(0.048f, 0.105f, 0.024f, 1.0f);

	UMaterialExpressionVectorParameter* P_BaseColor = AddVectorParam(Mat, TEXT("BaseAlbedoColor"), DefaultBase, -780, -480);
	UMaterialExpressionVectorParameter* P_SpringCol = AddVectorParam(Mat, TEXT("SpringLeafColor"), FLinearColor(0.105f, 0.195f, 0.032f, 1.0f), -780, -370);
	UMaterialExpressionVectorParameter* P_SummerCol = AddVectorParam(Mat, TEXT("SummerLeafColor"), FLinearColor(0.048f, 0.105f, 0.024f, 1.0f), -780, -260);
	UMaterialExpressionVectorParameter* P_AutumnCol = AddVectorParam(Mat, TEXT("AutumnLeafColor"), FLinearColor(0.340f, 0.095f, 0.012f, 1.0f), -780, -150);
	UMaterialExpressionVectorParameter* P_MossCol   = AddVectorParam(Mat, TEXT("MossColor"), FLinearColor(0.045f, 0.085f, 0.025f, 1.0f), -780, -40);

	UMaterialExpressionScalarParameter* P_Evergreen      = AddScalarParam(Mat, TEXT("IsEvergreen"), 0.0f, -780, 70);
	UMaterialExpressionScalarParameter* P_BudTemp        = AddScalarParam(Mat, TEXT("BudburstTempC"), 11.0f, -780, 130);
	UMaterialExpressionScalarParameter* P_AutumnTemp     = AddScalarParam(Mat, TEXT("AutumnStartTempC"), 14.5f, -780, 190);
	UMaterialExpressionScalarParameter* P_DropTemp       = AddScalarParam(Mat, TEXT("LeafDropTempC"), 3.0f, -780, 250);
	UMaterialExpressionScalarParameter* P_SnowRet        = AddScalarParam(Mat, TEXT("SnowRetentionFactor"), 0.90f, -780, 310);
	UMaterialExpressionScalarParameter* P_UseAlphaTex    = AddScalarParam(Mat, TEXT("UseAlphaTexture"), bIsBlossomVariant ? 0.0f : 1.0f, -780, 370);
	UMaterialExpressionScalarParameter* P_IsPreTinted    = AddScalarParam(Mat, TEXT("IsPreTintedCard"), 0.0f, -780, 430);
	UMaterialExpressionScalarParameter* P_UseSprigNormal = AddScalarParam(Mat, TEXT("UseSprigNormalMap"), bIsBlossomVariant ? 0.0f : 1.0f, -780, 490);
	UMaterialExpressionScalarParameter* P_Spec           = AddScalarParam(Mat, TEXT("SpecularAmount"), 0.36f, -780, 550);
	// Optional Mythic Wonder foliage recolor & HDR emissive aura parameters (exact 0.0 on all realistic botanical trees!)
	UMaterialExpressionVectorParameter* P_MythicAlbedo   = AddVectorParam(Mat, TEXT("MythicAlbedoColor"), FLinearColor(1.0f, 1.0f, 1.0f, 1.0f), -780, 620);
	UMaterialExpressionScalarParameter* P_MythicMix      = AddScalarParam(Mat, TEXT("MythicColorMix"), 0.0f, -780, 720);
	UMaterialExpressionVectorParameter* P_FolEmissCol    = AddVectorParam(Mat, TEXT("FoliageEmissiveColor"), FLinearColor(0.0f, 0.0f, 0.0f, 1.0f), -780, 790);
	UMaterialExpressionScalarParameter* P_FolEmissStr    = AddScalarParam(Mat, TEXT("FoliageEmissiveStrength"), 0.0f, -780, 890);
	UMaterialExpressionScalarParameter* P_FolPulseSpeed  = AddScalarParam(Mat, TEXT("SpiritPulseSpeed"), 0.65f, -780, 950);
	UMaterialExpressionTime* FolTimeExpr                 = AddExpr<UMaterialExpressionTime>(Mat, -780, 1020);

	const float DefaultRole = bIsBlossomVariant ? 1.0f : 0.5f;

	// 1. Dedicated lightweight OpacityMask Custom Node (fast Depth/ShadowDepth pass, drops full deciduous sprig cards in winter!)
	UMaterialExpressionCustom* OpacityCustom = AddExpr<UMaterialExpressionCustom>(Mat, -360, -500);
	OpacityCustom->Description = TEXT("PFT_FoliageOpacityMask_Abscission");
	OpacityCustom->OutputType = CMOT_Float1;
	OpacityCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/TreePhenologyClimate.ush"));
	OpacityCustom->Inputs.Empty();
	AddCustomInput(OpacityCustom, TEXT("SprigBCA"), TexSprigBC, 4);
	AddCustomInput(OpacityCustom, TEXT("UseAlphaTex"), P_UseAlphaTex);
	AddCustomInput(OpacityCustom, TEXT("WorldPos"), WorldPos);
	AddCustomInput(OpacityCustom, TEXT("VertColA"), VertCol, 4);
	AddCustomInput(OpacityCustom, TEXT("PID2"), PID2);
	AddCustomInput(OpacityCustom, TEXT("PID3"), PID3);
	AddCustomInput(OpacityCustom, TEXT("PID4"), PID4);
	AddCustomInput(OpacityCustom, TEXT("SeasonDay"), MPC_Day);
	AddCustomInput(OpacityCustom, TEXT("BaseTempC"), MPC_Temp);
	AddCustomInput(OpacityCustom, TEXT("LapseRate"), MPC_Lapse);
	AddCustomInput(OpacityCustom, TEXT("SeaLevelZ"), MPC_SeaZ);
	AddCustomInput(OpacityCustom, TEXT("IsEvergreen"), P_Evergreen);
	AddCustomInput(OpacityCustom, TEXT("BudTemp"), P_BudTemp);
	AddCustomInput(OpacityCustom, TEXT("DropTemp"), P_DropTemp);
	OpacityCustom->Code = FString::Printf(TEXT(
		"float OpIn = (UseAlphaTex > 0.5f) ? SprigBCA : 1.0f;\n"
		"return PFT_EvaluateFoliageOpacityMask(\n"
		"    OpIn, WorldPos, VertColA, %.2ff,\n"
		"    PID2, PID3, PID4,\n"
		"    SeasonDay, BaseTempC, LapseRate, SeaLevelZ,\n"
		"    IsEvergreen, BudTemp, DropTemp);\n"),
		DefaultRole);
	OpacityCustom->RebuildOutputs();

	// 2. Dedicated Tangent-Space Detail Normal Custom Node (veined leaf relief faded cleanly at far distance!)
	UMaterialExpressionCustom* NormalCustom = AddExpr<UMaterialExpressionCustom>(Mat, -360, -320);
	NormalCustom->Description = TEXT("PFT_FoliageDetailNormal");
	NormalCustom->OutputType = CMOT_Float3;
	NormalCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/ProceduralFoliageTreeCommon.ush"));
	NormalCustom->Inputs.Empty();
	AddCustomInput(NormalCustom, TEXT("SprigNormRGB"), TexSprigNormSSS, 0);
	AddCustomInput(NormalCustom, TEXT("WorldPos"), WorldPos);
	AddCustomInput(NormalCustom, TEXT("CamPos"), CamPos);
	AddCustomInput(NormalCustom, TEXT("DetailNormDist"), MPC_NormDist);
	AddCustomInput(NormalCustom, TEXT("UseAlphaTex"), P_UseAlphaTex);
	AddCustomInput(NormalCustom, TEXT("IsPreTinted"), P_IsPreTinted);
	AddCustomInput(NormalCustom, TEXT("UseSprigNormal"), P_UseSprigNormal);
	NormalCustom->Code = TEXT(
		"float3 N = float3(0.0f, 0.0f, 1.0f);\n"
		"if (UseAlphaTex > 0.5f && UseSprigNormal > 0.5f)\n"
		"{\n"
		"    float DistFade = PFT_DistanceFadeFactor(length(WorldPos - CamPos), DetailNormDist * 0.60f, DetailNormDist);\n"
		"    float3 MapN = normalize(SprigNormRGB * 2.0f - 1.0f);\n"
		"    MapN = normalize(float3(MapN.xy * 0.72f, max(0.25f, MapN.z)));\n"
		"    N = normalize(lerp(float3(0.0f, 0.0f, 1.0f), MapN, DistFade));\n"
		"}\n"
		"return N;\n");
	NormalCustom->RebuildOutputs();

	// 3. PBR Seasonal BaseColor + Roughness + Backlit Subsurface Scattering Custom Node
	UMaterialExpressionCustom* FoliageCustom = AddExpr<UMaterialExpressionCustom>(Mat, -360, -80);
	FoliageCustom->Description = TEXT("PFT_BotanicalSprig_PBR_Phenology");
	FoliageCustom->OutputType = CMOT_Float3;
	FoliageCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/TreePhenologyClimate.ush"));
	FoliageCustom->Inputs.Empty();
	FoliageCustom->AdditionalOutputs.Empty();

	auto AddOut = [&](FName Name, ECustomMaterialOutputType Type)
	{
		FCustomOutput& O = FoliageCustom->AdditionalOutputs.AddDefaulted_GetRef();
		O.OutputName = Name;
		O.OutputType = Type;
	};
	AddOut(TEXT("OutRoughness"), CMOT_Float1);
	AddOut(TEXT("OutSSS"), CMOT_Float3);
	AddOut(TEXT("OutEmissive"), CMOT_Float3);
	AddOut(TEXT("OutSpecular"), CMOT_Float1);
	AddOut(TEXT("OutAO"), CMOT_Float1);

	AddCustomInput(FoliageCustom, TEXT("SprigBCRGB"), TexSprigBC, 0);
	AddCustomInput(FoliageCustom, TEXT("SprigSSSA"), TexSprigNormSSS, 4);
	AddCustomInput(FoliageCustom, TEXT("SprigRoughAORGB"), TexSprigRoughAO, 0);
	AddCustomInput(FoliageCustom, TEXT("BaseAlbedo"), P_BaseColor);
	AddCustomInput(FoliageCustom, TEXT("WorldPos"), WorldPos);
	AddCustomInput(FoliageCustom, TEXT("CamPos"), CamPos);
	AddCustomInput(FoliageCustom, TEXT("WorldNorm"), VertNorm);
	AddCustomInput(FoliageCustom, TEXT("TwoSide"), TwoSide);
	AddCustomInput(FoliageCustom, TEXT("SpecParam"), P_Spec);
	AddCustomInput(FoliageCustom, TEXT("VertColA"), VertCol, 4);
	AddCustomInput(FoliageCustom, TEXT("UV1"), UV1);
	AddCustomInput(FoliageCustom, TEXT("UV3"), UV3);
	AddCustomInput(FoliageCustom, TEXT("UseAlphaTex"), P_UseAlphaTex);
	AddCustomInput(FoliageCustom, TEXT("IsPreTinted"), P_IsPreTinted);
	AddCustomInput(FoliageCustom, TEXT("PID0"), PID0);
	AddCustomInput(FoliageCustom, TEXT("PID1"), PID1);
	AddCustomInput(FoliageCustom, TEXT("PID2"), PID2);
	AddCustomInput(FoliageCustom, TEXT("PID3"), PID3);
	AddCustomInput(FoliageCustom, TEXT("PID4"), PID4);
	AddCustomInput(FoliageCustom, TEXT("PID5"), PID5);
	AddCustomInput(FoliageCustom, TEXT("PID6"), PID6);
	AddCustomInput(FoliageCustom, TEXT("PID7"), PID7);
	AddCustomInput(FoliageCustom, TEXT("SeasonDay"), MPC_Day);
	AddCustomInput(FoliageCustom, TEXT("BaseTempC"), MPC_Temp);
	AddCustomInput(FoliageCustom, TEXT("LapseRate"), MPC_Lapse);
	AddCustomInput(FoliageCustom, TEXT("SeaLevelZ"), MPC_SeaZ);
	AddCustomInput(FoliageCustom, TEXT("GlobalSnow"), MPC_Snow);
	AddCustomInput(FoliageCustom, TEXT("SSSDist"), MPC_SSSDist);
	AddCustomInput(FoliageCustom, TEXT("DetailNormDist"), MPC_NormDist);
	AddCustomInput(FoliageCustom, TEXT("IsEvergreen"), P_Evergreen);
	AddCustomInput(FoliageCustom, TEXT("BudTemp"), P_BudTemp);
	AddCustomInput(FoliageCustom, TEXT("AutumnTemp"), P_AutumnTemp);
	AddCustomInput(FoliageCustom, TEXT("DropTemp"), P_DropTemp);
	AddCustomInput(FoliageCustom, TEXT("SnowRet"), P_SnowRet);
	AddCustomInput(FoliageCustom, TEXT("SpringCol"), P_SpringCol);
	AddCustomInput(FoliageCustom, TEXT("SummerCol"), P_SummerCol);
	AddCustomInput(FoliageCustom, TEXT("AutumnCol"), P_AutumnCol);
	AddCustomInput(FoliageCustom, TEXT("MossCol"), P_MossCol);
	AddCustomInput(FoliageCustom, TEXT("MythicAlbedo"), P_MythicAlbedo);
	AddCustomInput(FoliageCustom, TEXT("MythicMix"), P_MythicMix);
	AddCustomInput(FoliageCustom, TEXT("FolEmissCol"), P_FolEmissCol);
	AddCustomInput(FoliageCustom, TEXT("FolEmissStr"), P_FolEmissStr);
	AddCustomInput(FoliageCustom, TEXT("PulseSpeed"), P_FolPulseSpeed);
	AddCustomInput(FoliageCustom, TEXT("TimeSec"), FolTimeExpr);

	FoliageCustom->Code = FString::Printf(TEXT(
		"float CanopyExposure = saturate(UV3.y * 0.62f + UV1.x * 0.22f + UV1.y * 0.20f);\n"
		"float InteriorCanopyAO = lerp(0.66f, 1.06f, CanopyExposure);\n"
		"float3 AlbedoIn = BaseAlbedo.rgb;\n"
		"float  RoughIn = 0.54f;\n"
		"float  LeafSelfAO = 1.0f;\n"
		"float  SSSThick = 0.72f;\n"
		"float  EffectiveRole = %.2ff;\n"
		"float  PreTintFlag = IsPreTinted;\n"
		"if (UseAlphaTex > 0.5f)\n"
		"{\n"
		"    AlbedoIn = SprigBCRGB;\n"
		"    if (IsPreTinted < 0.5f || IsPreTinted > 1.5f)\n"
		"    {\n"
		"        LeafSelfAO = lerp(0.72f, 1.0f, SprigRoughAORGB.r);\n"
		"        RoughIn = clamp(SprigRoughAORGB.g, 0.48f, 0.86f);\n"
		"        float LeafVsStem = SprigRoughAORGB.b;\n"
		"        EffectiveRole = lerp(0.0f, %.2ff, smoothstep(0.35f, 0.65f, LeafVsStem));\n"
		"        SSSThick = SprigSSSA;\n"
		"    }\n"
		"    else\n"
		"    {\n"
		"        RoughIn = 0.72f;\n"
		"    }\n"
		"}\n"
		"else\n"
		"{\n"
		"    PreTintFlag = 1.0f;\n"
		"}\n"
		"float SurfaceAO = LeafSelfAO * InteriorCanopyAO;\n"
		"FPFTInstanceData Inst = PFT_UnpackInstanceData(float4(PID0, PID1, PID2, PID3), float4(PID4, PID5, PID6, PID7));\n"
		"FPFTPhenologyResult R = PFT_EvaluateTreePhenology(\n"
		"    AlbedoIn, 1.0f, RoughIn, SurfaceAO, 0.5f, SSSThick, PreTintFlag,\n"
		"    WorldPos, CamPos, WorldNorm,\n"
		"    VertColA, 0.0f, EffectiveRole, Inst,\n"
		"    SeasonDay, BaseTempC, LapseRate, SeaLevelZ, GlobalSnow, SSSDist, DetailNormDist,\n"
		"    IsEvergreen, BudTemp, AutumnTemp, DropTemp, SnowRet,\n"
		"    SpringCol.rgb, SummerCol.rgb, AutumnCol.rgb, MossCol.rgb, TwoSide);\n"
		"float3 FinalAlbedo = R.Albedo;\n"
		"float3 FinalSSS    = R.SubsurfaceColor;\n"
		"float3 EmissOut    = float3(0.0f, 0.0f, 0.0f);\n"
		"float LeafOnlyMask = (UseAlphaTex > 0.5f) ? smoothstep(0.22f, 0.62f, EffectiveRole) : 1.0f;\n"
		"if (MythicMix > 0.001f)\n"
		"{\n"
		"    float BakedLuma = dot(FinalAlbedo, float3(0.299f, 0.587f, 0.114f));\n"
		"    float LumaRelief = (UseAlphaTex > 0.5f) ? clamp(BakedLuma / 0.16f, 0.36f, 1.48f) : lerp(0.84f, 1.24f, saturate(UV3.x));\n"
		"    float LeafSparkle = lerp(0.76f, 1.24f, VertColA) * lerp(0.42f, 1.18f, pow(CanopyExposure, 1.35f));\n"
		"    float3 MythicLit = MythicAlbedo.rgb * (LumaRelief * LeafSparkle);\n"
		"    float ApplyMix = saturate(MythicMix) * LeafOnlyMask;\n"
		"    FinalAlbedo = lerp(FinalAlbedo, MythicLit, ApplyMix);\n"
		"    FinalSSS = lerp(FinalSSS, MythicAlbedo.rgb * (0.95f * lerp(0.45f, 1.25f, CanopyExposure)), ApplyMix);\n"
		"}\n"
		"if (FolEmissStr > 0.001f)\n"
		"{\n"
		"    float EtherealPulse = 0.80f + 0.20f * sin(TimeSec * PulseSpeed * 2.0f + VertColA * 6.28318f + WorldPos.z * 0.0007f);\n"
		"    float OuterRimGlow = pow(saturate(CanopyExposure), 2.1f) * lerp(0.55f, 1.40f, VertColA);\n"
		"    float GlowWeight = (UseAlphaTex > 0.5f)\n"
		"        ? (LeafOnlyMask * (0.08f + 0.92f * OuterRimGlow))\n"
		"        : lerp(0.72f, 1.38f, saturate(UV3.x));\n"
		"    EmissOut = FolEmissCol.rgb * (FolEmissStr * GlowWeight * EtherealPulse);\n"
		"}\n"
		"OutRoughness = R.Roughness;\n"
		"OutSSS = FinalSSS;\n"
		"OutEmissive = EmissOut;\n"
		"OutSpecular = clamp(R.Specular * clamp(SpecParam / 0.36f, 0.25f, 1.35f), 0.03f, 0.30f);\n"
		"OutAO = R.AO;\n"
		"return FinalAlbedo;\n"),
		DefaultRole, DefaultRole);
	FoliageCustom->RebuildOutputs();

	UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
	Ed->BaseColor.Connect(0, FoliageCustom);
	Ed->Specular.Connect(4, FoliageCustom);
	Ed->Roughness.Connect(1, FoliageCustom);
	Ed->SubsurfaceColor.Connect(2, FoliageCustom);
	Ed->EmissiveColor.Connect(3, FoliageCustom);
	Ed->AmbientOcclusion.Connect(5, FoliageCustom);
	Ed->OpacityMask.Connect(0, OpacityCustom);
	Ed->Normal.Connect(0, NormalCustom);

	WireWindWPOGraph(Mat, MPC, 1.0f, WorldPos, CamPos, VertNorm, VertCol, PID1, PID6);

	Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
	Mat->SetMaterialUsage(MATUSAGE_Nanite);
	Mat->bNormalCurvatureToRoughness = true;
#if !UE_VERSION_OLDER_THAN(5, 9, 0)
	Mat->SetMaterialUsage(MATUSAGE_Voxels);
#endif
	Mat->PreEditChange(nullptr);
	Mat->PostEditChange();
	SaveAssetPackage(Mat);
	return Mat;
}

UMaterial* FTreeAssetFactory::CreateOrUpdateImpostorMasterMaterial(
	const FString& PackagePath,
	UMaterialParameterCollection* MPC,
	const FTreeFoliageTextureAssetSet& DefaultPlaceholderTextures)
{
	UMaterial* Mat = FindOrCreateAsset<UMaterial>(PackagePath, TEXT("M_TreeImpostor_Master"));
	if (!Mat)
	{
		return nullptr;
	}

	ClearMaterialPins(Mat);
	Mat->DitheredLODTransition = true;
	Mat->BlendMode = BLEND_Masked;
	Mat->SetShadingModel(MSM_TwoSidedFoliage);
	Mat->TwoSided = true;
	Mat->bNormalCurvatureToRoughness = true;
	Mat->OpacityMaskClipValue = 0.42f;
	Mat->bTangentSpaceNormal = false; // Outputs reconstructed World-Space normal directly!

	UMaterialExpressionTextureObjectParameter* TexBase = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -1250, -520);
	TexBase->ParameterName = TEXT("ImpostorBaseColorOpacity");
	TexBase->SamplerType = SAMPLERTYPE_Color;
	if (DefaultPlaceholderTextures.BaseColorAlpha) TexBase->Texture = DefaultPlaceholderTextures.BaseColorAlpha;

	UMaterialExpressionTextureObjectParameter* TexNorm = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -1250, -360);
	TexNorm->ParameterName = TEXT("ImpostorNormalDepth");
	TexNorm->SamplerType = SAMPLERTYPE_LinearColor;
	if (DefaultPlaceholderTextures.NormalSSS) TexNorm->Texture = DefaultPlaceholderTextures.NormalSSS;

	UMaterialExpressionTextureObjectParameter* TexMask = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -1250, -200);
	TexMask->ParameterName = TEXT("ImpostorMaskSSS");
	TexMask->SamplerType = SAMPLERTYPE_LinearColor;
	if (DefaultPlaceholderTextures.RoughAO) TexMask->Texture = DefaultPlaceholderTextures.RoughAO;

	UMaterialExpressionTextureCoordinate* UV0 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, -40);
	UV0->CoordinateIndex = 0;
	UMaterialExpressionTextureCoordinate* UV1 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, 0);
	UV1->CoordinateIndex = 1;
	UMaterialExpressionTextureCoordinate* UV2 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, 30);
	UV2->CoordinateIndex = 2;
	UMaterialExpressionTextureCoordinate* UV3 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, 50);
	UV3->CoordinateIndex = 3;

	UMaterialExpressionWorldPosition* WorldPos = AddExpr<UMaterialExpressionWorldPosition>(Mat, -1250, 60);
	UMaterialExpressionObjectPositionWS* ObjPos = AddExpr<UMaterialExpressionObjectPositionWS>(Mat, -1250, 100);
	UMaterialExpressionCameraPositionWS* CamPos = AddExpr<UMaterialExpressionCameraPositionWS>(Mat, -1250, 140);
	UMaterialExpressionVertexNormalWS* VertNorm = AddExpr<UMaterialExpressionVertexNormalWS>(Mat, -1250, 220);
	UMaterialExpressionVertexColor* VertCol = AddExpr<UMaterialExpressionVertexColor>(Mat, -1250, 270);

	UMaterialExpressionScalarParameter* P_GridSize = AddScalarParam(Mat, TEXT("ImpostorGridSize"), 8.0f, -950, -520);
	UMaterialExpressionScalarParameter* P_Hemi     = AddScalarParam(Mat, TEXT("IsHemisphereOctahedron"), 1.0f, -950, -450);

	UMaterialExpressionPerInstanceCustomData* PID0 = AddPID(Mat, 0, 0.5f, -1250, 320);
	UMaterialExpressionPerInstanceCustomData* PID1 = AddPID(Mat, 1, 0.0f, -1250, 380);
	UMaterialExpressionPerInstanceCustomData* PID2 = AddPID(Mat, 2, 0.0f, -1250, 440);
	UMaterialExpressionPerInstanceCustomData* PID3 = AddPID(Mat, 3, 0.0f, -1250, 500);
	UMaterialExpressionPerInstanceCustomData* PID4 = AddPID(Mat, 4, 1.0f, -1250, 560);
	UMaterialExpressionPerInstanceCustomData* PID5 = AddPID(Mat, 5, 0.8f, -1250, 620);
	UMaterialExpressionPerInstanceCustomData* PID6 = AddPID(Mat, 6, 0.7f, -1250, 680);
	UMaterialExpressionPerInstanceCustomData* PID7 = AddPID(Mat, 7, 0.6f, -1250, 740);

	UMaterialExpressionCollectionParameter* MPC_Day     = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeasonDayNormalized, -950, -360);
	UMaterialExpressionCollectionParameter* MPC_Temp    = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -950, -290);
	UMaterialExpressionCollectionParameter* MPC_Lapse   = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_AltitudeLapseRate, -950, -220);
	UMaterialExpressionCollectionParameter* MPC_SeaZ    = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeaLevelWorldZCm, -950, -150);
	UMaterialExpressionCollectionParameter* MPC_Snow    = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -950, -80);
	UMaterialExpressionCollectionParameter* MPC_SSSDist = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SSSDisableDistanceCm, -950, -10);

	UMaterialExpressionVectorParameter* P_SpringCol = AddVectorParam(Mat, TEXT("SpringLeafColor"), FLinearColor(0.105f, 0.195f, 0.032f, 1.0f), -950, 100);
	UMaterialExpressionVectorParameter* P_SummerCol = AddVectorParam(Mat, TEXT("SummerLeafColor"), FLinearColor(0.048f, 0.105f, 0.024f, 1.0f), -950, 200);
	UMaterialExpressionVectorParameter* P_AutumnCol = AddVectorParam(Mat, TEXT("AutumnLeafColor"), FLinearColor(0.340f, 0.095f, 0.012f, 1.0f), -950, 300);
	UMaterialExpressionVectorParameter* P_MossCol   = AddVectorParam(Mat, TEXT("MossColor"), FLinearColor(0.045f, 0.085f, 0.025f, 1.0f), -950, 400);
	UMaterialExpressionScalarParameter* P_Evergreen  = AddScalarParam(Mat, TEXT("IsEvergreen"), 0.0f, -720, -340);
	UMaterialExpressionScalarParameter* P_BudTemp    = AddScalarParam(Mat, TEXT("BudburstTempC"), 11.0f, -720, -270);
	UMaterialExpressionScalarParameter* P_AutumnTemp = AddScalarParam(Mat, TEXT("AutumnStartTempC"), 14.5f, -720, -200);
	UMaterialExpressionScalarParameter* P_DropTemp   = AddScalarParam(Mat, TEXT("LeafDropTempC"), 3.0f, -720, -130);
	UMaterialExpressionScalarParameter* P_SnowRet    = AddScalarParam(Mat, TEXT("SnowRetentionFactor"), 0.90f, -720, -60);
	UMaterialExpressionScalarParameter* P_ImpPhoto   = AddScalarParam(Mat, TEXT("IsPreTintedCard"), 1.0f, -720, 10);
	UMaterialExpressionScalarParameter* P_ImpSpec    = AddScalarParam(Mat, TEXT("SpecularAmount"), 0.12f, -720, 80);
	UMaterialExpressionScalarParameter* P_LOD4Shadow = AddScalarParam(Mat, TEXT("LOD4CastShadow"), 0.0f, -720, 150);

	// Explicit TRANSFORMSOURCE_Instance -> TRANSFORM_World basis vectors force UE 5.9 to enable NEEDS_INSTANCE_LOCAL_TO_WORLD_PS
	// so every HISM/ISM instance gets its exact per-instance Yaw/Pitch/Roll and non-uniform (ScaleXY, ScaleZ) in the Pixel Shader!
	auto MakeInstAxisExpr = [&](const FLinearColor& AxisVec, int32 YPos) -> UMaterialExpressionTransform*
	{
		UMaterialExpressionConstant3Vector* C = AddExpr<UMaterialExpressionConstant3Vector>(Mat, -950, YPos);
		C->Constant = AxisVec;
		UMaterialExpressionTransform* Xf = AddExpr<UMaterialExpressionTransform>(Mat, -720, YPos);
		Xf->TransformSourceType = TRANSFORMSOURCE_Instance;
		Xf->TransformType = TRANSFORM_World;
		Xf->Input.Connect(0, C);
		return Xf;
	};
	UMaterialExpressionTransform* InstAxisXExpr = MakeInstAxisExpr(FLinearColor(1.0f, 0.0f, 0.0f, 0.0f), 520);
	UMaterialExpressionTransform* InstAxisYExpr = MakeInstAxisExpr(FLinearColor(0.0f, 1.0f, 0.0f, 0.0f), 600);
	UMaterialExpressionTransform* InstAxisZExpr = MakeInstAxisExpr(FLinearColor(0.0f, 0.0f, 1.0f, 0.0f), 680);

	UMaterialExpressionCustom* ImpCustom = AddExpr<UMaterialExpressionCustom>(Mat, -320, -80);
	ImpCustom->Description = TEXT("PFT_OctahedralImpostor_SeasonalSync");
	ImpCustom->OutputType = CMOT_Float3;
	ImpCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/TreeOctahedralImpostor.ush"));
	ImpCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/TreePhenologyClimate.ush"));
	ImpCustom->Inputs.Empty();
	ImpCustom->AdditionalOutputs.Empty();

	auto AddOut = [&](FName Name, ECustomMaterialOutputType Type)
	{
		FCustomOutput& O = ImpCustom->AdditionalOutputs.AddDefaulted_GetRef();
		O.OutputName = Name;
		O.OutputType = Type;
	};
	AddOut(TEXT("OutNormalWS"), CMOT_Float3);
	AddOut(TEXT("OutRoughness"), CMOT_Float1);
	AddOut(TEXT("OutOpacityMask"), CMOT_Float1);
	AddOut(TEXT("OutSSS"), CMOT_Float3);
	AddOut(TEXT("OutShadowOpacityMask"), CMOT_Float1);
	AddOut(TEXT("OutSpecular"), CMOT_Float1);
	AddOut(TEXT("OutAO"), CMOT_Float1);

	AddCustomInput(ImpCustom, TEXT("BaseTex"), TexBase);
	AddCustomInput(ImpCustom, TEXT("NormTex"), TexNorm);
	AddCustomInput(ImpCustom, TEXT("MaskTex"), TexMask);
	AddCustomInput(ImpCustom, TEXT("CardUV"), UV0);
	AddCustomInput(ImpCustom, TEXT("UV1"), UV1);
	AddCustomInput(ImpCustom, TEXT("UV2"), UV2);
	AddCustomInput(ImpCustom, TEXT("UV3"), UV3);
	AddCustomInput(ImpCustom, TEXT("WorldPos"), WorldPos);
	AddCustomInput(ImpCustom, TEXT("ObjPos"), ObjPos);
	AddCustomInput(ImpCustom, TEXT("CamPos"), CamPos);
	AddCustomInput(ImpCustom, TEXT("VertNorm"), VertNorm);
	AddCustomInput(ImpCustom, TEXT("VertCol"), VertCol);
	AddCustomInput(ImpCustom, TEXT("GridSize"), P_GridSize);
	AddCustomInput(ImpCustom, TEXT("IsHemi"), P_Hemi);
	AddCustomInput(ImpCustom, TEXT("PID0"), PID0);
	AddCustomInput(ImpCustom, TEXT("PID1"), PID1);
	AddCustomInput(ImpCustom, TEXT("PID2"), PID2);
	AddCustomInput(ImpCustom, TEXT("PID3"), PID3);
	AddCustomInput(ImpCustom, TEXT("PID4"), PID4);
	AddCustomInput(ImpCustom, TEXT("PID5"), PID5);
	AddCustomInput(ImpCustom, TEXT("PID6"), PID6);
	AddCustomInput(ImpCustom, TEXT("PID7"), PID7);
	AddCustomInput(ImpCustom, TEXT("SeasonDay"), MPC_Day);
	AddCustomInput(ImpCustom, TEXT("BaseTempC"), MPC_Temp);
	AddCustomInput(ImpCustom, TEXT("LapseRate"), MPC_Lapse);
	AddCustomInput(ImpCustom, TEXT("SeaLevelZ"), MPC_SeaZ);
	AddCustomInput(ImpCustom, TEXT("GlobalSnow"), MPC_Snow);
	AddCustomInput(ImpCustom, TEXT("SSSDist"), MPC_SSSDist);
	AddCustomInput(ImpCustom, TEXT("IsEvergreen"), P_Evergreen);
	AddCustomInput(ImpCustom, TEXT("BudTemp"), P_BudTemp);
	AddCustomInput(ImpCustom, TEXT("AutumnTemp"), P_AutumnTemp);
	AddCustomInput(ImpCustom, TEXT("DropTemp"), P_DropTemp);
	AddCustomInput(ImpCustom, TEXT("SnowRet"), P_SnowRet);
	AddCustomInput(ImpCustom, TEXT("PhotoMode"), P_ImpPhoto);
	AddCustomInput(ImpCustom, TEXT("LOD4CastShadow"), P_LOD4Shadow);
	AddCustomInput(ImpCustom, TEXT("SpringCol"), P_SpringCol);
	AddCustomInput(ImpCustom, TEXT("SummerCol"), P_SummerCol);
	AddCustomInput(ImpCustom, TEXT("AutumnCol"), P_AutumnCol);
	AddCustomInput(ImpCustom, TEXT("MossCol"), P_MossCol);
	AddCustomInput(ImpCustom, TEXT("InstL2WX"), InstAxisXExpr);
	AddCustomInput(ImpCustom, TEXT("InstL2WY"), InstAxisYExpr);
	AddCustomInput(ImpCustom, TEXT("InstL2WZ"), InstAxisZExpr);

	ImpCustom->Code = TEXT(
		"// Per-instance World-Space basis vectors from TRANSFORMSOURCE_Instance -> TRANSFORM_World (exact on HISM, ISM & StaticMeshActor!)\n"
		"float ScaleX = max(1e-4f, length(InstL2WX));\n"
		"float ScaleY = max(1e-4f, length(InstL2WY));\n"
		"float ScaleZ = max(1e-4f, length(InstL2WZ));\n"
		"float3 AxisX = InstL2WX / ScaleX;\n"
		"float3 AxisY = InstL2WY / ScaleY;\n"
		"float3 AxisZ = InstL2WZ / ScaleZ;\n"
		"// Exact world-space bounding-sphere center (constant across all 4 planes of an instance!)\n"
		"float3 SphereCenterWS = ObjPos + InstL2WZ * UV1.y;\n"
		"float3 CamDirWS = normalize(CamPos - SphereCenterWS);\n"
		"float3 CamDirOS = normalize(float3(dot(CamDirWS, AxisX) / ScaleX, dot(CamDirWS, AxisY) / ScaleY, dot(CamDirWS, AxisZ) / ScaleZ));\n"
		"float3 LightDirWS = normalize(Parameters.CameraVector);\n"
		"float3 LightDirOS = normalize(float3(dot(LightDirWS, AxisX) / ScaleX, dot(LightDirWS, AxisY) / ScaleY, dot(LightDirWS, AxisZ) / ScaleZ));\n"
		"// Static ray-plane orthographic projection onto exact baking camera frame: ZERO WPO, ZERO oblique squashing across 0-90°!\n"
		"float3 RelNormOS = float3(UV2.x, UV2.y, UV3.x);\n"
		"float3 BakeUpRef = (abs(CamDirOS.z) < 0.995f) ? float3(0.0f, 0.0f, 1.0f) : float3(0.0f, 1.0f, 0.0f);\n"
		"float3 BakeRight = normalize(cross(BakeUpRef, CamDirOS));\n"
		"float3 BakeUp    = normalize(cross(CamDirOS, BakeRight));\n"
		"float2 ProjUV = float2(dot(RelNormOS, BakeRight) * 0.5f + 0.5f, 0.5f - dot(RelNormOS, BakeUp) * 0.5f);\n"
		"float InBounds = step(0.004f, ProjUV.x) * step(ProjUV.x, 0.996f) * step(0.004f, ProjUV.y) * step(ProjUV.y, 0.996f);\n"
		"// Winner-take-all plane selection: horizontal top-crown cap above 45° elevation (CamDirOS.z > 0.707), best vertical star plane below!\n"
		"float IsHorzCap = step(0.5f, VertCol.g);\n"
		"float UseHorzCap = step(0.707f, CamDirOS.z);\n"
		"float UseHorzCapShadow = step(0.707f, abs(LightDirOS.z));\n"
		"float CardFacingWeight = 0.0f;\n"
		"float ShadowPlaneWeight = 0.0f;\n"
		"if (IsHorzCap > 0.5f)\n"
		"{\n"
		"    CardFacingWeight = UseHorzCap;\n"
		"    ShadowPlaneWeight = UseHorzCapShadow;\n"
		"}\n"
		"else\n"
		"{\n"
		"    float2 HorzN = normalize(float2(dot(VertNorm, AxisX), dot(VertNorm, AxisY)) + float2(1e-5f, 0.0f));\n"
		"    float2 HorzV = normalize(CamDirOS.xy + float2(1e-5f, 0.0f));\n"
		"    float2 HorzL = normalize(LightDirOS.xy + float2(1e-5f, 0.0f));\n"
		"    float VertWin = 0.0f;\n"
		"    float ShadowVertWin = 0.0f;\n"
		"    if (VertCol.r > 0.5f)\n"
		"    {\n"
		"        float2 N0 = HorzN;\n"
		"        float2 N1 = float2(HorzN.x * 0.5f - HorzN.y * 0.8660254f, HorzN.x * 0.8660254f + HorzN.y * 0.5f);\n"
		"        float2 N2 = float2(HorzN.x * 0.5f + HorzN.y * 0.8660254f, -HorzN.x * 0.8660254f + HorzN.y * 0.5f);\n"
		"        float2 C0 = (N0.y < -1e-4f || (abs(N0.y) <= 1e-4f && N0.x < 0.0f)) ? -N0 : N0;\n"
		"        float2 C1 = (N1.y < -1e-4f || (abs(N1.y) <= 1e-4f && N1.x < 0.0f)) ? -N1 : N1;\n"
		"        float2 C2 = (N2.y < -1e-4f || (abs(N2.y) <= 1e-4f && N2.x < 0.0f)) ? -N2 : N2;\n"
		"        float T0 = 1e-4f * (C0.x * 1.13f + C0.y * 0.41f);\n"
		"        float T1 = 1e-4f * (C1.x * 1.13f + C1.y * 0.41f);\n"
		"        float T2 = 1e-4f * (C2.x * 1.13f + C2.y * 0.41f);\n"
		"        float V0 = abs(dot(N0, HorzV)) + T0;\n"
		"        float V1 = abs(dot(N1, HorzV)) + T1;\n"
		"        float V2 = abs(dot(N2, HorzV)) + T2;\n"
		"        VertWin = (V0 > V1 && V0 > V2) ? 1.0f : 0.0f;\n"
		"        float L0 = abs(dot(N0, HorzL)) + T0;\n"
		"        float L1 = abs(dot(N1, HorzL)) + T1;\n"
		"        float L2 = abs(dot(N2, HorzL)) + T2;\n"
		"        ShadowVertWin = (L0 > L1 && L0 > L2) ? 1.0f : 0.0f;\n"
		"    }\n"
		"    else\n"
		"    {\n"
		"        float2 N0 = HorzN;\n"
		"        float2 N1 = float2(-HorzN.y, HorzN.x);\n"
		"        float2 C0 = (N0.y < -1e-4f || (abs(N0.y) <= 1e-4f && N0.x < 0.0f)) ? -N0 : N0;\n"
		"        float2 C1 = (N1.y < -1e-4f || (abs(N1.y) <= 1e-4f && N1.x < 0.0f)) ? -N1 : N1;\n"
		"        float T0 = 1e-4f * (C0.x * 1.13f + C0.y * 0.41f);\n"
		"        float T1 = 1e-4f * (C1.x * 1.13f + C1.y * 0.41f);\n"
		"        VertWin = ((abs(dot(N0, HorzV)) + T0) > (abs(dot(N1, HorzV)) + T1)) ? 1.0f : 0.0f;\n"
		"        ShadowVertWin = ((abs(dot(N0, HorzL)) + T0) > (abs(dot(N1, HorzL)) + T1)) ? 1.0f : 0.0f;\n"
		"    }\n"
		"    CardFacingWeight = (1.0f - UseHorzCap) * VertWin;\n"
		"    ShadowPlaneWeight = (1.0f - UseHorzCapShadow) * ShadowVertWin;\n"
		"}\n"
		"FPFTOctahedralSample S = PFT_SampleOctahedralImpostor(\n"
		"    BaseTex, BaseTexSampler, NormTex, NormTexSampler, MaskTex, MaskTexSampler,\n"
		"    CamDirOS, ProjUV, GridSize, IsHemi);\n"
		"// Per-instance 3D object-space leaf-clump breakup (PID0/PID1 keyed): kills smooth cotton-ball shading & makes every tree silhouette unique!\n"
		"float IsLeafMask = smoothstep(0.22f, 0.45f, S.MaterialMask);\n"
		"float3 InstSeedOff = float3(PID0 * 37.3f + PID1 * 5.7f, PID0 * 19.1f - PID1 * 11.3f, PID0 * 53.7f);\n"
		"float ClumpMacro = PFT_ValueNoise3D(RelNormOS * 4.2f + InstSeedOff);\n"
		"float ClumpFine  = PFT_ValueNoise3D(RelNormOS * 10.5f + InstSeedOff * 1.73f);\n"
		"float ClumpCombo = ClumpMacro * 0.58f + ClumpFine * 0.42f;\n"
		"// Per-instance unique jagged outer silhouette & interior sky-gap carving on foliage margins (never erodes trunk or empty sky!)\n"
		"float EdgeBand = smoothstep(0.06f, 0.28f, S.Opacity) * (1.0f - smoothstep(0.76f, 0.99f, S.Opacity));\n"
		"float SilhouetteCarve = (ClumpCombo - 0.49f) * 0.54f * IsLeafMask * EdgeBand;\n"
		"float ModOpacity = saturate(S.Opacity + SilhouetteCarve) * InBounds;\n"
		"// High-frequency 3D leaf-tuft normal perturbation breaks up smooth spherical lighting into sunlit lobes & crisp shadowed pockets!\n"
		"float ClumpNx = PFT_ValueNoise3D(RelNormOS * 7.8f + InstSeedOff + float3(1.9f, 0.0f, 0.0f)) * 2.0f - 1.0f;\n"
		"float ClumpNy = PFT_ValueNoise3D(RelNormOS * 7.8f + InstSeedOff + float3(0.0f, 2.3f, 0.0f)) * 2.0f - 1.0f;\n"
		"float ClumpNz = PFT_ValueNoise3D(RelNormOS * 7.8f + InstSeedOff + float3(0.0f, 0.0f, 2.7f)) * 2.0f - 1.0f;\n"
		"float3 PerturbedObjN = normalize(S.ObjectNormal + float3(ClumpNx, ClumpNy, ClumpNz * 0.65f) * (0.46f * IsLeafMask));\n"
		"float3 WorldN = normalize(AxisX * (PerturbedObjN.x / ScaleX) + AxisY * (PerturbedObjN.y / ScaleY) + AxisZ * (PerturbedObjN.z / ScaleZ));\n"
		"FPFTInstanceData Inst = PFT_UnpackInstanceData(float4(PID0, PID1, PID2, PID3), float4(PID4, PID5, PID6, PID7));\n"
		"float BaseRough = lerp(0.88f, 0.78f, IsLeafMask);\n"
		"// Use true baked interior CanopyAO modulated by 3D sub-lobe crevices & lower-crown shadow to match foreground LOD0/LOD1 depth & value!\n"
		"float BakedAO = lerp(0.22f, 0.96f, pow(saturate(S.BakedCanopyAO), 1.15f));\n"
		"float ClumpCreviceAO = lerp(0.46f, 1.12f, smoothstep(0.18f, 0.82f, ClumpCombo));\n"
		"float CrownVertAO = lerp(0.68f, 1.06f, saturate(RelNormOS.z * 0.58f + 0.55f));\n"
		"float LeafDepthAO = clamp(BakedAO * ClumpCreviceAO * CrownVertAO * 0.78f, 0.14f, 0.94f);\n"
		"float ImpCanopyAO = lerp(0.84f, LeafDepthAO, IsLeafMask);\n"
		"// Subtle per-instance variation in phenology & forest mosaic color so adjacent trees never look copy-pasted!\n"
		"float InstPhenoOrder = saturate(S.PhenologyOrder * 0.70f + ClumpMacro * 0.30f);\n"
		"FPFTPhenologyResult R = PFT_EvaluateTreePhenology(\n"
		"    S.BaseColor, ModOpacity, BaseRough, ImpCanopyAO, 0.5f, S.SSSWeight * 0.45f, PhotoMode,\n"
		"    WorldPos, CamPos, WorldN,\n"
		"    InstPhenoOrder, 0.0f, S.MaterialMask, Inst,\n"
		"    SeasonDay, BaseTempC, LapseRate, SeaLevelZ, GlobalSnow, SSSDist, 1000.0f,\n"
		"    IsEvergreen, BudTemp, AutumnTemp, DropTemp, SnowRet,\n"
		"    SpringCol.rgb, SummerCol.rgb, AutumnCol.rgb, MossCol.rgb, 1.0f);\n"
		"// Extra forest-scale per-instance value & hue mosaic (prevents uniform wallpaper across 20k trees!)\n"
		"float3 ForestHueMosaic = lerp(float3(0.84f, 1.08f, 0.86f), float3(1.14f, 0.90f, 0.80f), frac(PID0 * 2.37f + PID1 * 0.31f));\n"
		"float3 FinalImpAlbedo = R.Albedo * lerp(float3(1.0f, 1.0f, 1.0f), ForestHueMosaic * lerp(0.84f, 1.12f, PID0), IsLeafMask * 0.58f);\n"
		"OutNormalWS = WorldN;\n"
		"OutRoughness = R.Roughness;\n"
		"OutOpacityMask = R.OpacityMask * CardFacingWeight;\n"
		"float AllowShadow = (VertCol.b > 0.5f) ? LOD4CastShadow : 1.0f;\n"
		"OutShadowOpacityMask = R.OpacityMask * ShadowPlaneWeight * AllowShadow;\n"
		"OutSSS = R.SubsurfaceColor;\n"
		"OutSpecular = clamp(R.Specular * 0.60f, 0.02f, 0.16f);\n"
		"OutAO = R.AO;\n"
		"return FinalImpAlbedo;\n");
	ImpCustom->RebuildOutputs();

	UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
	Ed->BaseColor.Connect(0, ImpCustom);
	Ed->Specular.Connect(6, ImpCustom);
	Ed->Normal.Connect(1, ImpCustom);
	Ed->Roughness.Connect(2, ImpCustom);
	Ed->AmbientOcclusion.Connect(7, ImpCustom);
	if (UClass* ShadowReplaceCls = StaticLoadClass(UMaterialExpression::StaticClass(), nullptr, TEXT("/Script/Engine.MaterialExpressionShadowReplace")))
	{
		UMaterialExpression* ShadowSwitch = NewObject<UMaterialExpression>(Mat, ShadowReplaceCls);
		ShadowSwitch->MaterialExpressionEditorX = 40;
		ShadowSwitch->MaterialExpressionEditorY = 120;
		Mat->GetExpressionCollection().AddExpression(ShadowSwitch);

		FStructProperty* DefaultProp = FindFProperty<FStructProperty>(ShadowReplaceCls, TEXT("Default"));
		FStructProperty* ShadowProp  = FindFProperty<FStructProperty>(ShadowReplaceCls, TEXT("Shadow"));
		if (DefaultProp && ShadowProp)
		{
			DefaultProp->ContainerPtrToValuePtr<FExpressionInput>(ShadowSwitch)->Connect(3, ImpCustom);
			ShadowProp->ContainerPtrToValuePtr<FExpressionInput>(ShadowSwitch)->Connect(5, ImpCustom);
			Ed->OpacityMask.Connect(0, ShadowSwitch);
		}
		else
		{
			Ed->OpacityMask.Connect(3, ImpCustom);
		}
	}
	else
	{
		Ed->OpacityMask.Connect(3, ImpCustom);
	}
	Ed->SubsurfaceColor.Connect(4, ImpCustom);

	// Zero-WPO static crossed octahedral Impostors: 100% VSM shadow-cache static + exact per-instance HISM ground alignment!
	Mat->MaxWorldPositionOffsetDisplacement = 0.0f;

	Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
	Mat->PreEditChange(nullptr);
	Mat->PostEditChange();
	SaveAssetPackage(Mat);
	return Mat;
}

FTreeCoreAssetBundle FTreeAssetFactory::InitializeOrRebuildCoreAssets(const FString& RootPackageFolder)
{
	FTreeCoreAssetBundle Bundle;
	const FString CoreFolder = RootPackageFolder / TEXT("Core");
	const FString MatFolder = RootPackageFolder / TEXT("Materials");
	const FString PresetFolder = RootPackageFolder / TEXT("Presets");

	// 1. Load/synthesize all 15 dedicated seamless 1024x1024 PBR Bark sets & 14 botanical 1024x1024 Leaf-Sprig sets
	TMap<PFT::EBarkTextureStyle, FTreeBarkTextureAssetSet> BarkLibrary;
	for (uint8 b = 0; b < 15; ++b)
	{
		const PFT::EBarkTextureStyle Style = static_cast<PFT::EBarkTextureStyle>(b);
		BarkLibrary.Add(Style, GetOrSynthesizeBarkTextureSet(Style, RootPackageFolder, 1024, /*bForceRegenerate=*/true));
	}

	TMap<PFT::EFoliageSprigStyle, FTreeFoliageTextureAssetSet> SprigLibrary;
	for (uint8 s = 0; s < 14; ++s)
	{
		const PFT::EFoliageSprigStyle Style = static_cast<PFT::EFoliageSprigStyle>(s);
		SprigLibrary.Add(Style, GetOrSynthesizeFoliageTextureSet(Style, RootPackageFolder, 1024, /*bForceRegenerate=*/true));
	}
	// Preload all studio macro single-leaf / single-blossom / single-spray sets for UE 5.9 Nanite3DMicroCluster heroes
	const TCHAR* SingleTags[] = {
		TEXT("OakLeaf"), TEXT("SakuraBlossom"), TEXT("CherryLeaf"),
		TEXT("MapleLeaf"), TEXT("GinkgoLeaf"), TEXT("BanyanLeaf"),
		TEXT("BaobabLeaf"), TEXT("SpruceSpray"), TEXT("BirchLeaf"),
		TEXT("WillowLeaf"), TEXT("PineFascicle"), TEXT("CypressSpray"),
		TEXT("AcaciaSpray"), TEXT("RedwoodSpray"), TEXT("PalmFrond")
	};
	for (const TCHAR* Tag : SingleTags)
	{
		GetOrLoadSingleLeafTextureSet(Tag, RootPackageFolder, /*bForceRegenerate=*/true);
	}

	// 2. Build MPC & Master Materials (wired with default Oak PBR textures so Master Materials compile cleanly!)
	Bundle.ClimateMPC = CreateOrUpdateClimateMPC(CoreFolder);
	Bundle.BarkMasterMaterial = CreateOrUpdateBarkMasterMaterial(
		MatFolder, Bundle.ClimateMPC, BarkLibrary[PFT::EBarkTextureStyle::FissuredBroadleaf]);
	Bundle.FoliageMasterMaterial = CreateOrUpdateFoliageMasterMaterial(
		MatFolder, Bundle.ClimateMPC, SprigLibrary[PFT::EFoliageSprigStyle::OakLobedSprig], false);
	Bundle.BlossomFruitMasterMaterial = CreateOrUpdateFoliageMasterMaterial(
		MatFolder, Bundle.ClimateMPC, SprigLibrary[PFT::EFoliageSprigStyle::SakuraBlossomSprig], true);
	Bundle.ImpostorMasterMaterial = CreateOrUpdateImpostorMasterMaterial(
		MatFolder, Bundle.ClimateMPC, SprigLibrary[PFT::EFoliageSprigStyle::OakLobedSprig]);

	// 3. Build all 15 Real-World Botanical Species Presets + 4 Mythic / Xianxia Colossal Wonder Presets
	struct FPresetSpec
	{
		const TCHAR* AssetName;
		ETreeSpeciesPresetBP Preset;
	};
	const FPresetSpec Specs[19] = {
		{TEXT("DA_Tree_BroadleafOak"),         ETreeSpeciesPresetBP::BroadleafOak},
		{TEXT("DA_Tree_AncientPine"),          ETreeSpeciesPresetBP::AncientPine},
		{TEXT("DA_Tree_AncientBanyan"),        ETreeSpeciesPresetBP::AncientBanyan},
		{TEXT("DA_Tree_DeadwoodSapling"),      ETreeSpeciesPresetBP::DeadwoodSapling},
		{TEXT("DA_Tree_JapaneseMaple"),        ETreeSpeciesPresetBP::JapaneseMaple},
		{TEXT("DA_Tree_AlpineSpruce"),         ETreeSpeciesPresetBP::AlpineSpruce},
		{TEXT("DA_Tree_WeepingWillow"),        ETreeSpeciesPresetBP::WeepingWillow},
		{TEXT("DA_Tree_SilverBirch"),          ETreeSpeciesPresetBP::SilverBirch},
		{TEXT("DA_Tree_SakuraCherry"),         ETreeSpeciesPresetBP::SakuraCherry},
		{TEXT("DA_Tree_GinkgoBiloba"),         ETreeSpeciesPresetBP::GinkgoBiloba},
		{TEXT("DA_Tree_MediterraneanCypress"), ETreeSpeciesPresetBP::MediterraneanCypress},
		{TEXT("DA_Tree_SavannaAcacia"),        ETreeSpeciesPresetBP::SavannaAcacia},
		{TEXT("DA_Tree_TropicalCoconutPalm"),  ETreeSpeciesPresetBP::TropicalCoconutPalm},
		{TEXT("DA_Tree_AncientBaobab"),        ETreeSpeciesPresetBP::AncientBaobab},
		{TEXT("DA_Tree_CoastRedwood"),         ETreeSpeciesPresetBP::CoastRedwood},
		{TEXT("DA_Tree_GoldenSacredErdtree"),  ETreeSpeciesPresetBP::GoldenSacredErdtree},
		{TEXT("DA_Tree_XianxiaJianmu"),        ETreeSpeciesPresetBP::XianxiaJianmuWorldTree},
		{TEXT("DA_Tree_ImmortalSpiritPeach"),  ETreeSpeciesPresetBP::ImmortalSpiritPeachTree},
		{TEXT("DA_Tree_AstralSpiritWorldTree"),ETreeSpeciesPresetBP::AstralSpiritWorldTree}
	};

	for (const FPresetSpec& Spec : Specs)
	{
		if (UTreeSpeciesDataAsset* Species = FindOrCreateAsset<UTreeSpeciesDataAsset>(PresetFolder, Spec.AssetName))
		{
			Species->ApplyPreset(Spec.Preset);
			Species->BarkMasterMaterial = Bundle.BarkMasterMaterial;
			Species->FoliageMasterMaterial = Bundle.FoliageMasterMaterial;
			Species->BlossomFruitMasterMaterial = Bundle.BlossomFruitMasterMaterial;
			Species->ImpostorMasterMaterial = Bundle.ImpostorMasterMaterial;
			Species->ClimateMPC = Bundle.ClimateMPC;

			const PFT::EBarkTextureStyle BarkStyle = static_cast<PFT::EBarkTextureStyle>(Species->Trunk.BarkStyle);
			const PFT::EFoliageSprigStyle SprigStyle = static_cast<PFT::EFoliageSprigStyle>(Species->Foliage.SprigStyle);
			if (const FTreeBarkTextureAssetSet* BSet = BarkLibrary.Find(BarkStyle))
			{
				Species->BarkAlbedoTex = BSet->Albedo;
				Species->BarkNormalTex = BSet->Normal;
				Species->BarkORMTex = BSet->ORM;
			}
			if (const FTreeFoliageTextureAssetSet* FSet = SprigLibrary.Find(SprigStyle))
			{
				Species->FoliageBaseColorAlphaTex = FSet->BaseColorAlpha;
				Species->FoliageNormalSSSTex = FSet->NormalSSS;
				Species->FoliageRoughAOTex = FSet->RoughAO;
			}

			SaveAssetPackage(Species);
			Bundle.PresetSpeciesAssets.Add(Species);
		}
	}

	UE_LOG(LogProceduralTreeEditor, Log,
		TEXT("Initialized ProceduralFoliageTree v5.0 Core Assets under '%s' (MPC + 15 PBR Bark Sets + 14 Botanical Sprig Sets + 4 Master Materials + 15 Botanical Presets + 4 Mythic Colossal Wonder Presets)."),
		*RootPackageFolder);
	return Bundle;
}
