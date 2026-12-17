#include "Baking/TreeAssetFactory.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Climate/ClimateSeasonSubsystem.h"
#include "Data/TreeSpeciesDataAsset.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAppendVector.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionObjectPositionWS.h"
#include "Materials/MaterialExpressionPerInstanceCustomData.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/PackageName.h"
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
		UMaterialExpressionTextureCoordinate* UV2 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -900, 720);
		UV2->CoordinateIndex = 2;

		UMaterialExpressionCollectionParameter* MPC_WindTime = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WindTimeAccumulated, -900, 820);
		UMaterialExpressionCollectionParameter* MPC_WindDir = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WindDirAndPrecip, -900, 900);
		UMaterialExpressionCollectionParameter* MPC_WindSpeed = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WindSpeedMps, -900, 980);
		UMaterialExpressionCollectionParameter* MPC_WindGust = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WindGustStrength, -900, 1060);
		UMaterialExpressionCollectionParameter* MPC_WPOFade = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WPOFadeStartCm, -900, 1140);
		UMaterialExpressionCollectionParameter* MPC_WPODisable = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_WPODisableDistanceCm, -900, 1220);
		UMaterialExpressionCollectionParameter* MPC_FreezeVSM = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_FreezeFarWindForVSM, -900, 1300);

		UMaterialExpressionCustom* WindCustom = AddExpr<UMaterialExpressionCustom>(Mat, -420, 860);
		WindCustom->Description = TEXT("PFT_HierarchicalWindWPO_VSMProtected");
		WindCustom->OutputType = CMOT_Float3;
		WindCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/TreeWind.ush"));
		WindCustom->Inputs.Empty();

		AddCustomInput(WindCustom, TEXT("WorldPos"), WorldPosNode);
		AddCustomInput(WindCustom, TEXT("CameraPos"), CamPosNode);
		AddCustomInput(WindCustom, TEXT("VertNormal"), VertexNormalNode);
		AddCustomInput(WindCustom, TEXT("VertColor"), VertColNode);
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
			"    WorldPos, CameraPos, VertNormal, float4(VertColor.rgb, 1.0f), UV2,\n"
			"    %.1ff, WindTime, WindDirVec.xy, WindSpeed, WindGust,\n"
			"    InstWindPhase, InstAge, WPOFadeStart, WPODisableDist, FreezeVSM);\n"),
			bIsFoliageFlag);
		WindCustom->RebuildOutputs();

		Mat->GetEditorOnlyData()->WorldPositionOffset.Connect(0, WindCustom);
		Mat->MaxWorldPositionOffsetDisplacement = 45.0f;
	}

	/** Helper that wires TreePhenologyClimate.ush onto Bark, Foliage, or Blossom master material */
	void BuildStandardTreeMaterial(
		UMaterial* Mat,
		UMaterialParameterCollection* MPC,
		float MaterialMaskType,
		const FLinearColor& DefaultBaseAlbedo,
		bool bMaskedTwoSidedFoliage)
	{
		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Expression = nullptr;
		Ed->Roughness.Expression = nullptr;
		Ed->OpacityMask.Expression = nullptr;
		Ed->SubsurfaceColor.Expression = nullptr;
		Ed->Normal.Expression = nullptr;
		Ed->WorldPositionOffset.Expression = nullptr;
		Mat->GetExpressionCollection().Empty();
		Mat->DitheredLODTransition = true;

		if (bMaskedTwoSidedFoliage)
		{
			Mat->BlendMode = BLEND_Masked;
			Mat->SetShadingModel(MSM_TwoSidedFoliage);
			Mat->TwoSided = true;
			Mat->OpacityMaskClipValue = 0.35f;
		}
		else
		{
			Mat->BlendMode = BLEND_Opaque;
			Mat->SetShadingModel(MSM_DefaultLit);
			Mat->TwoSided = false;
		}

		// Core geometric & instance inputs (VertexNormalWS is valid in both VS & PS!)
		UMaterialExpressionWorldPosition* WorldPos = AddExpr<UMaterialExpressionWorldPosition>(Mat, -1200, -400);
		UMaterialExpressionCameraPositionWS* CamPos = AddExpr<UMaterialExpressionCameraPositionWS>(Mat, -1200, -300);
		UMaterialExpressionVertexNormalWS* VertNorm = AddExpr<UMaterialExpressionVertexNormalWS>(Mat, -1200, -140);
		UMaterialExpressionVertexColor* VertCol = AddExpr<UMaterialExpressionVertexColor>(Mat, -1200, -80);
		UMaterialExpressionTextureCoordinate* UV0 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1200, -20);
		UV0->CoordinateIndex = 0;

		// Unpack PID[0..7] with sensible defaults for preview meshes
		UMaterialExpressionPerInstanceCustomData* PID0 = AddPID(Mat, 0, 0.5f, -1200, 60);
		UMaterialExpressionPerInstanceCustomData* PID1 = AddPID(Mat, 1, 0.0f, -1200, 120);
		UMaterialExpressionPerInstanceCustomData* PID2 = AddPID(Mat, 2, 0.0f, -1200, 180);
		UMaterialExpressionPerInstanceCustomData* PID3 = AddPID(Mat, 3, 0.0f, -1200, 240);
		UMaterialExpressionPerInstanceCustomData* PID4 = AddPID(Mat, 4, 1.0f, -1200, 300);
		UMaterialExpressionPerInstanceCustomData* PID5 = AddPID(Mat, 5, 0.8f, -1200, 360);
		UMaterialExpressionPerInstanceCustomData* PID6 = AddPID(Mat, 6, 0.7f, -1200, 420);
		UMaterialExpressionPerInstanceCustomData* PID7 = AddPID(Mat, 7, 0.6f, -1200, 480);

		// Global MPC climate parameters
		UMaterialExpressionCollectionParameter* MPC_Day = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeasonDayNormalized, -950, -520);
		UMaterialExpressionCollectionParameter* MPC_Temp = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -950, -450);
		UMaterialExpressionCollectionParameter* MPC_Lapse = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_AltitudeLapseRate, -950, -380);
		UMaterialExpressionCollectionParameter* MPC_SeaZ = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeaLevelWorldZCm, -950, -310);
		UMaterialExpressionCollectionParameter* MPC_Snow = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -950, -240);
		UMaterialExpressionCollectionParameter* MPC_SSSDist = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SSSDisableDistanceCm, -950, -170);
		UMaterialExpressionCollectionParameter* MPC_NormDist = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_DetailNormalDisableDistanceCm, -950, -100);

		// Species Material Instance overrides
		UMaterialExpressionVectorParameter* P_BaseColor = AddVectorParam(Mat, TEXT("BaseAlbedoColor"), DefaultBaseAlbedo, -950, 0);
		UMaterialExpressionVectorParameter* P_SpringCol = AddVectorParam(Mat, TEXT("SpringLeafColor"), FLinearColor(0.28f, 0.46f, 0.08f, 1.0f), -950, 100);
		UMaterialExpressionVectorParameter* P_SummerCol = AddVectorParam(Mat, TEXT("SummerLeafColor"), FLinearColor(0.10f, 0.26f, 0.06f, 1.0f), -950, 200);
		UMaterialExpressionVectorParameter* P_AutumnCol = AddVectorParam(Mat, TEXT("AutumnLeafColor"), FLinearColor(0.64f, 0.24f, 0.03f, 1.0f), -950, 300);
		UMaterialExpressionVectorParameter* P_MossCol = AddVectorParam(Mat, TEXT("MossColor"), FLinearColor(0.11f, 0.22f, 0.08f, 1.0f), -950, 400);

		UMaterialExpressionScalarParameter* P_Evergreen = AddScalarParam(Mat, TEXT("IsEvergreen"), 0.0f, -720, -420);
		UMaterialExpressionScalarParameter* P_BudTemp = AddScalarParam(Mat, TEXT("BudburstTempC"), 11.0f, -720, -350);
		UMaterialExpressionScalarParameter* P_AutumnTemp = AddScalarParam(Mat, TEXT("AutumnStartTempC"), 14.5f, -720, -280);
		UMaterialExpressionScalarParameter* P_DropTemp = AddScalarParam(Mat, TEXT("LeafDropTempC"), 3.0f, -720, -210);
		UMaterialExpressionScalarParameter* P_SnowRet = AddScalarParam(Mat, TEXT("SnowRetentionFactor"), 0.9f, -720, -140);
		UMaterialExpressionScalarParameter* P_UseAlphaTex = AddScalarParam(Mat, TEXT("UseAlphaTexture"), 0.0f, -720, -70);
		UMaterialExpressionTextureObjectParameter* P_AlphaCardTex = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -720, 0);
		P_AlphaCardTex->ParameterName = TEXT("AlphaCardTexture");

		// Phenology Custom HLSL node with multiple outputs
		UMaterialExpressionCustom* PhenoCustom = AddExpr<UMaterialExpressionCustom>(Mat, -360, -100);
		PhenoCustom->Description = TEXT("PFT_ClimatePhenologyShading");
		PhenoCustom->OutputType = CMOT_Float3; // Main output = Final Albedo
		PhenoCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/TreePhenologyClimate.ush"));
		PhenoCustom->Inputs.Empty();
		PhenoCustom->AdditionalOutputs.Empty();

		FCustomOutput& OutRough = PhenoCustom->AdditionalOutputs.AddDefaulted_GetRef();
		OutRough.OutputName = TEXT("OutRoughness");
		OutRough.OutputType = CMOT_Float1;

		FCustomOutput& OutMask = PhenoCustom->AdditionalOutputs.AddDefaulted_GetRef();
		OutMask.OutputName = TEXT("OutOpacityMask");
		OutMask.OutputType = CMOT_Float1;

		FCustomOutput& OutSSS = PhenoCustom->AdditionalOutputs.AddDefaulted_GetRef();
		OutSSS.OutputName = TEXT("OutSSS");
		OutSSS.OutputType = CMOT_Float3;

		AddCustomInput(PhenoCustom, TEXT("BaseAlbedo"), P_BaseColor);
		AddCustomInput(PhenoCustom, TEXT("WorldPos"), WorldPos);
		AddCustomInput(PhenoCustom, TEXT("CamPos"), CamPos);
		AddCustomInput(PhenoCustom, TEXT("WorldNorm"), VertNorm);
		AddCustomInput(PhenoCustom, TEXT("VertColRGB"), VertCol, 0);
		AddCustomInput(PhenoCustom, TEXT("VertColA"), VertCol, 4);
		AddCustomInput(PhenoCustom, TEXT("UV0"), UV0);
		AddCustomInput(PhenoCustom, TEXT("UseAlphaTex"), P_UseAlphaTex);
		AddCustomInput(PhenoCustom, TEXT("AlphaCardTex"), P_AlphaCardTex);
		AddCustomInput(PhenoCustom, TEXT("PID0"), PID0);
		AddCustomInput(PhenoCustom, TEXT("PID1"), PID1);
		AddCustomInput(PhenoCustom, TEXT("PID2"), PID2);
		AddCustomInput(PhenoCustom, TEXT("PID3"), PID3);
		AddCustomInput(PhenoCustom, TEXT("PID4"), PID4);
		AddCustomInput(PhenoCustom, TEXT("PID5"), PID5);
		AddCustomInput(PhenoCustom, TEXT("PID6"), PID6);
		AddCustomInput(PhenoCustom, TEXT("PID7"), PID7);
		AddCustomInput(PhenoCustom, TEXT("SeasonDay"), MPC_Day);
		AddCustomInput(PhenoCustom, TEXT("BaseTempC"), MPC_Temp);
		AddCustomInput(PhenoCustom, TEXT("LapseRate"), MPC_Lapse);
		AddCustomInput(PhenoCustom, TEXT("SeaLevelZ"), MPC_SeaZ);
		AddCustomInput(PhenoCustom, TEXT("GlobalSnow"), MPC_Snow);
		AddCustomInput(PhenoCustom, TEXT("SSSDist"), MPC_SSSDist);
		AddCustomInput(PhenoCustom, TEXT("DetailNormDist"), MPC_NormDist);
		AddCustomInput(PhenoCustom, TEXT("IsEvergreen"), P_Evergreen);
		AddCustomInput(PhenoCustom, TEXT("BudTemp"), P_BudTemp);
		AddCustomInput(PhenoCustom, TEXT("AutumnTemp"), P_AutumnTemp);
		AddCustomInput(PhenoCustom, TEXT("DropTemp"), P_DropTemp);
		AddCustomInput(PhenoCustom, TEXT("SnowRet"), P_SnowRet);
		AddCustomInput(PhenoCustom, TEXT("SpringCol"), P_SpringCol);
		AddCustomInput(PhenoCustom, TEXT("SummerCol"), P_SummerCol);
		AddCustomInput(PhenoCustom, TEXT("AutumnCol"), P_AutumnCol);
		AddCustomInput(PhenoCustom, TEXT("MossCol"), P_MossCol);

		PhenoCustom->Code = FString::Printf(TEXT(
			"float3 AlbedoIn = BaseAlbedo.rgb;\n"
			"float  OpacityIn = 1.0f;\n"
			"if (UseAlphaTex > 0.5f)\n"
			"{\n"
			"    float4 CardSample = AlphaCardTex.Sample(AlphaCardTexSampler, UV0);\n"
			"    AlbedoIn = CardSample.rgb;\n"
			"    OpacityIn = CardSample.a;\n"
			"}\n"
			"else\n"
			"{\n"
			"    float Furrow1 = sin(UV0.x * 62.8318f + sin(UV0.y * 4.5f) * 1.4f);\n"
			"    float Furrow2 = sin(UV0.x * 138.23f - UV0.y * 11.0f);\n"
			"    float BarkRidge = 0.65f + 0.35f * saturate(0.55f + 0.30f * Furrow1 + 0.18f * Furrow2);\n"
			"    float LeafVar = lerp(0.76f, 1.24f, VertColA) * (0.88f + 0.18f * sin(UV0.y * 3.14159f));\n"
			"    AlbedoIn *= lerp(BarkRidge, LeafVar, step(0.25f, %.2ff));\n"
			"}\n"
			"FPFTInstanceData Inst = PFT_UnpackInstanceData(float4(PID0, PID1, PID2, PID3), float4(PID4, PID5, PID6, PID7));\n"
			"FPFTPhenologyResult R = PFT_EvaluateTreePhenology(\n"
			"    AlbedoIn, OpacityIn, WorldPos, CamPos, WorldNorm,\n"
			"    VertColA, VertColRGB.b, %.2ff, Inst,\n"
			"    SeasonDay, BaseTempC, LapseRate, SeaLevelZ, GlobalSnow, SSSDist, DetailNormDist,\n"
			"    IsEvergreen, BudTemp, AutumnTemp, DropTemp, SnowRet,\n"
			"    SpringCol.rgb, SummerCol.rgb, AutumnCol.rgb, MossCol.rgb);\n"
			"OutRoughness = R.Roughness;\n"
			"OutOpacityMask = R.OpacityMask;\n"
			"OutSSS = R.SubsurfaceColor;\n"
			"return R.Albedo;\n"),
			MaterialMaskType, MaterialMaskType);
		PhenoCustom->RebuildOutputs();

		Ed->BaseColor.Connect(0, PhenoCustom);
		Ed->Roughness.Connect(1, PhenoCustom);
		if (bMaskedTwoSidedFoliage)
		{
			Ed->OpacityMask.Connect(2, PhenoCustom);
			Ed->SubsurfaceColor.Connect(3, PhenoCustom);
		}

		// Wire hierarchical wind WPO with VSM cutoff (uses VertexNormalWS for vertex shader!)
		WireWindWPOGraph(Mat, MPC, bMaskedTwoSidedFoliage ? 1.0f : 0.0f, WorldPos, CamPos, VertNorm, VertCol, PID1, PID6);

		Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
		Mat->SetMaterialUsage(MATUSAGE_Nanite);
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
	}
} // namespace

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
	UpsertScalar(UClimateSeasonSubsystem::Param_WindSpeedMps, 4.5f);
	UpsertScalar(UClimateSeasonSubsystem::Param_WindGustStrength, 0.45f);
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

UMaterial* FTreeAssetFactory::CreateOrUpdateBarkMasterMaterial(const FString& PackagePath, UMaterialParameterCollection* MPC)
{
	UMaterial* Mat = FindOrCreateAsset<UMaterial>(PackagePath, TEXT("M_TreeBark_Master"));
	if (!Mat)
	{
		return nullptr;
	}
	BuildStandardTreeMaterial(Mat, MPC, 0.0f, FLinearColor(0.20f, 0.15f, 0.11f, 1.0f), /*bMaskedTwoSidedFoliage=*/false);
	SaveAssetPackage(Mat);
	return Mat;
}

UMaterial* FTreeAssetFactory::CreateOrUpdateFoliageMasterMaterial(const FString& PackagePath, UMaterialParameterCollection* MPC, bool bIsBlossomVariant)
{
	const FString AssetName = bIsBlossomVariant ? TEXT("M_TreeBlossomFruit_Master") : TEXT("M_TreeFoliage_Master");
	UMaterial* Mat = FindOrCreateAsset<UMaterial>(PackagePath, AssetName);
	if (!Mat)
	{
		return nullptr;
	}
	BuildStandardTreeMaterial(
		Mat,
		MPC,
		bIsBlossomVariant ? 1.0f : 0.5f,
		bIsBlossomVariant ? FLinearColor(0.85f, 0.62f, 0.68f, 1.0f) : FLinearColor(0.11f, 0.27f, 0.07f, 1.0f),
		/*bMaskedTwoSidedFoliage=*/true);
	SaveAssetPackage(Mat);
	return Mat;
}

UMaterial* FTreeAssetFactory::CreateOrUpdateImpostorMasterMaterial(const FString& PackagePath, UMaterialParameterCollection* MPC)
{
	UMaterial* Mat = FindOrCreateAsset<UMaterial>(PackagePath, TEXT("M_TreeImpostor_Master"));
	if (!Mat)
	{
		return nullptr;
	}

	Mat->GetExpressionCollection().Empty();
	Mat->DitheredLODTransition = true;
	Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
	Mat->BlendMode = BLEND_Masked;
	Mat->SetShadingModel(MSM_TwoSidedFoliage);
	Mat->TwoSided = true;
	Mat->OpacityMaskClipValue = 0.38f;
	Mat->bTangentSpaceNormal = false; // Impostor outputs reconstructed World-Space normal directly!

	UMaterialExpressionTextureObjectParameter* TexBase = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -1250, -520);
	TexBase->ParameterName = TEXT("ImpostorBaseColorOpacity");
	UMaterialExpressionTextureObjectParameter* TexNorm = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -1250, -360);
	TexNorm->ParameterName = TEXT("ImpostorNormalDepth");
	UMaterialExpressionTextureObjectParameter* TexMask = AddExpr<UMaterialExpressionTextureObjectParameter>(Mat, -1250, -200);
	TexMask->ParameterName = TEXT("ImpostorMaskSSS");

	UMaterialExpressionTextureCoordinate* UV0 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, -40);
	UV0->CoordinateIndex = 0;

	UMaterialExpressionWorldPosition* WorldPos = AddExpr<UMaterialExpressionWorldPosition>(Mat, -1250, 60);
	UMaterialExpressionObjectPositionWS* ObjPos = AddExpr<UMaterialExpressionObjectPositionWS>(Mat, -1250, 140);
	UMaterialExpressionCameraPositionWS* CamPos = AddExpr<UMaterialExpressionCameraPositionWS>(Mat, -1250, 220);

	UMaterialExpressionScalarParameter* P_GridSize = AddScalarParam(Mat, TEXT("ImpostorGridSize"), 8.0f, -950, -520);
	UMaterialExpressionScalarParameter* P_Hemi = AddScalarParam(Mat, TEXT("IsHemisphereOctahedron"), 1.0f, -950, -450);

	// PID[0..7]
	UMaterialExpressionPerInstanceCustomData* PID0 = AddPID(Mat, 0, 0.5f, -1250, 320);
	UMaterialExpressionPerInstanceCustomData* PID1 = AddPID(Mat, 1, 0.0f, -1250, 380);
	UMaterialExpressionPerInstanceCustomData* PID2 = AddPID(Mat, 2, 0.0f, -1250, 440);
	UMaterialExpressionPerInstanceCustomData* PID3 = AddPID(Mat, 3, 0.0f, -1250, 500);
	UMaterialExpressionPerInstanceCustomData* PID4 = AddPID(Mat, 4, 1.0f, -1250, 560);
	UMaterialExpressionPerInstanceCustomData* PID5 = AddPID(Mat, 5, 0.8f, -1250, 620);
	UMaterialExpressionPerInstanceCustomData* PID6 = AddPID(Mat, 6, 0.7f, -1250, 680);
	UMaterialExpressionPerInstanceCustomData* PID7 = AddPID(Mat, 7, 0.6f, -1250, 740);

	// Global climate MPC
	UMaterialExpressionCollectionParameter* MPC_Day = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeasonDayNormalized, -950, -360);
	UMaterialExpressionCollectionParameter* MPC_Temp = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -950, -290);
	UMaterialExpressionCollectionParameter* MPC_Lapse = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_AltitudeLapseRate, -950, -220);
	UMaterialExpressionCollectionParameter* MPC_SeaZ = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SeaLevelWorldZCm, -950, -150);
	UMaterialExpressionCollectionParameter* MPC_Snow = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -950, -80);
	UMaterialExpressionCollectionParameter* MPC_SSSDist = AddMPCParam(Mat, MPC, UClimateSeasonSubsystem::Param_SSSDisableDistanceCm, -950, -10);

	// Species phenology colors & thresholds
	UMaterialExpressionVectorParameter* P_SpringCol = AddVectorParam(Mat, TEXT("SpringLeafColor"), FLinearColor(0.28f, 0.46f, 0.08f, 1.0f), -950, 100);
	UMaterialExpressionVectorParameter* P_SummerCol = AddVectorParam(Mat, TEXT("SummerLeafColor"), FLinearColor(0.10f, 0.26f, 0.06f, 1.0f), -950, 200);
	UMaterialExpressionVectorParameter* P_AutumnCol = AddVectorParam(Mat, TEXT("AutumnLeafColor"), FLinearColor(0.64f, 0.24f, 0.03f, 1.0f), -950, 300);
	UMaterialExpressionVectorParameter* P_MossCol = AddVectorParam(Mat, TEXT("MossColor"), FLinearColor(0.11f, 0.22f, 0.08f, 1.0f), -950, 400);
	UMaterialExpressionScalarParameter* P_Evergreen = AddScalarParam(Mat, TEXT("IsEvergreen"), 0.0f, -720, -340);
	UMaterialExpressionScalarParameter* P_BudTemp = AddScalarParam(Mat, TEXT("BudburstTempC"), 11.0f, -720, -270);
	UMaterialExpressionScalarParameter* P_AutumnTemp = AddScalarParam(Mat, TEXT("AutumnStartTempC"), 14.5f, -720, -200);
	UMaterialExpressionScalarParameter* P_DropTemp = AddScalarParam(Mat, TEXT("LeafDropTempC"), 3.0f, -720, -130);
	UMaterialExpressionScalarParameter* P_SnowRet = AddScalarParam(Mat, TEXT("SnowRetentionFactor"), 0.9f, -720, -60);

	UMaterialExpressionCustom* ImpCustom = AddExpr<UMaterialExpressionCustom>(Mat, -320, -80);
	ImpCustom->Description = TEXT("PFT_OctahedralImpostor_SeasonalSync");
	ImpCustom->OutputType = CMOT_Float3; // Main output = Albedo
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

	AddCustomInput(ImpCustom, TEXT("BaseTex"), TexBase);
	AddCustomInput(ImpCustom, TEXT("NormTex"), TexNorm);
	AddCustomInput(ImpCustom, TEXT("MaskTex"), TexMask);
	AddCustomInput(ImpCustom, TEXT("CardUV"), UV0);
	AddCustomInput(ImpCustom, TEXT("WorldPos"), WorldPos);
	AddCustomInput(ImpCustom, TEXT("ObjPos"), ObjPos);
	AddCustomInput(ImpCustom, TEXT("CamPos"), CamPos);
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
	AddCustomInput(ImpCustom, TEXT("SpringCol"), P_SpringCol);
	AddCustomInput(ImpCustom, TEXT("SummerCol"), P_SummerCol);
	AddCustomInput(ImpCustom, TEXT("AutumnCol"), P_AutumnCol);
	AddCustomInput(ImpCustom, TEXT("MossCol"), P_MossCol);

	ImpCustom->Code = TEXT(
		"float3x3 L2W = GetLocalToWorld3x3(Parameters);\n"
		"float3 CamDirWS = normalize(CamPos - ObjPos);\n"
		"float3 CamDirOS = normalize(float3(dot(CamDirWS, L2W[0]), dot(CamDirWS, L2W[1]), dot(CamDirWS, L2W[2])));\n"
		"FPFTOctahedralSample S = PFT_SampleOctahedralImpostor(\n"
		"    BaseTex, BaseTexSampler, NormTex, NormTexSampler, MaskTex, MaskTexSampler,\n"
		"    CamDirOS, CardUV, GridSize, IsHemi);\n"
		"float3 WorldN = normalize(mul(S.ObjectNormal, L2W));\n"
		"FPFTInstanceData Inst = PFT_UnpackInstanceData(float4(PID0, PID1, PID2, PID3), float4(PID4, PID5, PID6, PID7));\n"
		"FPFTPhenologyResult R = PFT_EvaluateTreePhenology(\n"
		"    S.BaseColor, S.Opacity, WorldPos, CamPos, WorldN,\n"
		"    S.PhenologyOrder, 0.0f, S.MaterialMask, Inst,\n"
		"    SeasonDay, BaseTempC, LapseRate, SeaLevelZ, GlobalSnow, SSSDist, 1000.0f,\n"
		"    IsEvergreen, BudTemp, AutumnTemp, DropTemp, SnowRet,\n"
		"    SpringCol.rgb, SummerCol.rgb, AutumnCol.rgb, MossCol.rgb);\n"
		"OutNormalWS = WorldN;\n"
		"OutRoughness = R.Roughness;\n"
		"OutOpacityMask = R.OpacityMask;\n"
		"OutSSS = R.SubsurfaceColor;\n"
		"return R.Albedo;\n");
	ImpCustom->RebuildOutputs();

	UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
	Ed->BaseColor.Connect(0, ImpCustom);
	Ed->Normal.Connect(1, ImpCustom);
	Ed->Roughness.Connect(2, ImpCustom);
	Ed->OpacityMask.Connect(3, ImpCustom);
	Ed->SubsurfaceColor.Connect(4, ImpCustom);

	// Camera-facing billboard WPO strictly aligned to LOD0 bounding sphere (UV1=R,CenterZ; UV2=CenterXY; UV3=CornerSign)
	UMaterialExpressionTextureCoordinate* UV1 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -950, 500);
	UV1->CoordinateIndex = 1;
	UMaterialExpressionTextureCoordinate* UV2 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -950, 580);
	UV2->CoordinateIndex = 2;
	UMaterialExpressionTextureCoordinate* UV3 = AddExpr<UMaterialExpressionTextureCoordinate>(Mat, -950, 660);
	UV3->CoordinateIndex = 3;

	UMaterialExpressionCustom* BillboardWPO = AddExpr<UMaterialExpressionCustom>(Mat, -320, 520);
	BillboardWPO->Description = TEXT("PFT_OctahedralBillboardWPO");
	BillboardWPO->OutputType = CMOT_Float3;
	BillboardWPO->Inputs.Empty();
	AddCustomInput(BillboardWPO, TEXT("WorldPos"), WorldPos);
	AddCustomInput(BillboardWPO, TEXT("ObjPos"), ObjPos);
	AddCustomInput(BillboardWPO, TEXT("CamPos"), CamPos);
	AddCustomInput(BillboardWPO, TEXT("UV1"), UV1);
	AddCustomInput(BillboardWPO, TEXT("UV2"), UV2);
	AddCustomInput(BillboardWPO, TEXT("UV3"), UV3);
	BillboardWPO->Code = TEXT(
		"float3x3 L2W = GetLocalToWorld3x3(Parameters);\n"
		"float InstScale = max(1e-4f, length(L2W[0]));\n"
		"float3 CenterWS = ObjPos + mul(float3(UV2.x, UV2.y, UV1.y), L2W);\n"
		"float3 ViewDirWS = normalize(CamPos - CenterWS);\n"
		"float3 WorldUp = (abs(ViewDirWS.z) < 0.995f) ? float3(0.0f, 0.0f, 1.0f) : float3(0.0f, 1.0f, 0.0f);\n"
		"float3 CamRight = normalize(cross(WorldUp, ViewDirWS));\n"
		"float3 CamUp = normalize(cross(ViewDirWS, CamRight));\n"
		"float3 TargetWS = CenterWS + (CamRight * UV3.x + CamUp * UV3.y) * (UV1.x * InstScale);\n"
		"return TargetWS - WorldPos;\n");
	BillboardWPO->RebuildOutputs();
	Ed->WorldPositionOffset.Connect(0, BillboardWPO);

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

	Bundle.ClimateMPC = CreateOrUpdateClimateMPC(CoreFolder);
	Bundle.BarkMasterMaterial = CreateOrUpdateBarkMasterMaterial(MatFolder, Bundle.ClimateMPC);
	Bundle.FoliageMasterMaterial = CreateOrUpdateFoliageMasterMaterial(MatFolder, Bundle.ClimateMPC, false);
	Bundle.BlossomFruitMasterMaterial = CreateOrUpdateFoliageMasterMaterial(MatFolder, Bundle.ClimateMPC, true);
	Bundle.ImpostorMasterMaterial = CreateOrUpdateImpostorMasterMaterial(MatFolder, Bundle.ClimateMPC);

	struct FPresetSpec
	{
		const TCHAR* AssetName;
		ETreeSpeciesPresetBP Preset;
	};
	const FPresetSpec Specs[4] = {
		{TEXT("DA_Tree_BroadleafOak"),    ETreeSpeciesPresetBP::BroadleafOak},
		{TEXT("DA_Tree_AncientPine"),     ETreeSpeciesPresetBP::AncientPine},
		{TEXT("DA_Tree_AncientBanyan"),   ETreeSpeciesPresetBP::AncientBanyan},
		{TEXT("DA_Tree_DeadwoodSapling"), ETreeSpeciesPresetBP::DeadwoodSapling}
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
			SaveAssetPackage(Species);
			Bundle.PresetSpeciesAssets.Add(Species);
		}
	}

	UE_LOG(LogProceduralTreeEditor, Log, TEXT("Initialized ProceduralFoliageTree Core Assets under '%s' (MPC + 4 Master Materials + 4 Species Presets)."), *RootPackageFolder);
	return Bundle;
}
