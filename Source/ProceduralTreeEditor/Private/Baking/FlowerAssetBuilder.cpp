#include "Baking/FlowerAssetBuilder.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Baking/TreeAssetFactory.h"
#include "Climate/ClimateSeasonSubsystem.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/FlowerMeshBuilder.h"
#include "Data/FlowerSpeciesDataAsset.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPerInstanceRandom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionTwoSidedSign.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialParameterCollection.h"
#include "MeshDescription.h"
#include "Misc/EngineVersionComparison.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralTreeEditorModule.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace
{
	template <typename TAsset>
	TAsset* FindOrCreateFlowerAsset(const FString& Folder, const FString& Name)
	{
		const FString FullPkg = Folder / Name;
		UPackage* Pkg = CreatePackage(*FullPkg);
		if (!Pkg) return nullptr;
		Pkg->FullyLoad();
		if (TAsset* Existing = FindObject<TAsset>(Pkg, *Name))
		{
			return Existing;
		}
		TAsset* Created = NewObject<TAsset>(Pkg, *Name, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Created);
		return Created;
	}

	bool SaveFlowerAsset(UObject* Asset)
	{
		if (!Asset) return false;
		UPackage* Pkg = Asset->GetOutermost();
		if (!Pkg) return false;
		Asset->MarkPackageDirty();
		const FString Filename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.SaveFlags = SAVE_NoError;
		return UPackage::SavePackage(Pkg, Asset, *Filename, Args);
	}

	template <typename TExpr>
	TExpr* AddFExpr(UMaterial* Mat, int32 X, int32 Y)
	{
		TExpr* E = NewObject<TExpr>(Mat);
		E->MaterialExpressionEditorX = X;
		E->MaterialExpressionEditorY = Y;
		Mat->GetExpressionCollection().AddExpression(E);
		return E;
	}

	void AddFInput(UMaterialExpressionCustom* C, const TCHAR* Name, UMaterialExpression* Src, int32 OutIdx = 0)
	{
		FCustomInput& In = C->Inputs.AddDefaulted_GetRef();
		In.InputName = Name;
		In.Input.Connect(OutIdx, Src);
	}

	void AddFOut(UMaterialExpressionCustom* C, const TCHAR* Name, ECustomMaterialOutputType Type)
	{
		FCustomOutput& O = C->AdditionalOutputs.AddDefaulted_GetRef();
		O.OutputName = Name;
		O.OutputType = Type;
	}

	UMaterialExpressionCollectionParameter* AddFMPC(UMaterial* Mat, UMaterialParameterCollection* MPC, FName Name, int32 X, int32 Y)
	{
		auto* Node = AddFExpr<UMaterialExpressionCollectionParameter>(Mat, X, Y);
		Node->Collection = MPC;
		Node->ParameterName = Name;
		if (MPC)
		{
			for (const auto& P : MPC->ScalarParameters)
			{
				if (P.ParameterName == Name) { Node->ParameterId = P.Id; return Node; }
			}
			for (const auto& P : MPC->VectorParameters)
			{
				if (P.ParameterName == Name) { Node->ParameterId = P.Id; return Node; }
			}
		}
		return Node;
	}

	UMaterialExpressionScalarParameter* AddFScalar(UMaterial* Mat, FName Name, float Val, int32 X, int32 Y)
	{
		auto* P = AddFExpr<UMaterialExpressionScalarParameter>(Mat, X, Y);
		P->ParameterName = Name;
		P->DefaultValue = Val;
		return P;
	}

	UMaterialExpressionVectorParameter* AddFVector(UMaterial* Mat, FName Name, const FLinearColor& Val, int32 X, int32 Y)
	{
		auto* P = AddFExpr<UMaterialExpressionVectorParameter>(Mat, X, Y);
		P->ParameterName = Name;
		P->DefaultValue = Val;
		return P;
	}

	void ClearFlowerMatPins(UMaterial* Mat)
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

	void WireFlowerWindWPO(
		UMaterial* Mat,
		UMaterialParameterCollection* MPC,
		UMaterialExpressionWorldPosition* WorldPos,
		UMaterialExpressionCameraPositionWS* CamPos,
		UMaterialExpressionVertexNormalWS* VertNorm,
		UMaterialExpressionVertexColor* VertCol,
		UMaterialExpressionTextureCoordinate* UV2)
	{
		auto* MPC_WindTime = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WindTimeAccumulated, -950, 760);
		auto* MPC_WindDir  = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WindDirAndPrecip, -950, 830);
		auto* MPC_WindSpd  = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WindSpeedMps, -950, 900);
		auto* MPC_WindGust = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WindGustStrength, -950, 970);
		auto* MPC_Fade     = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WPOFadeStartCm, -950, 1040);
		auto* MPC_Disable  = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WPODisableDistanceCm, -950, 1110);

		auto* WindC = AddFExpr<UMaterialExpressionCustom>(Mat, -360, 880);
		WindC->Description = TEXT("PFT_FlowerWindWPO");
		WindC->OutputType = CMOT_Float3;
		WindC->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/FlowerShading.ush"));
		WindC->Inputs.Empty();

		AddFInput(WindC, TEXT("WorldPos"), WorldPos);
		AddFInput(WindC, TEXT("CamPos"), CamPos);
		AddFInput(WindC, TEXT("VertNorm"), VertNorm);
		AddFInput(WindC, TEXT("VertColRGB"), VertCol, 0);
		AddFInput(WindC, TEXT("VertColA"), VertCol, 4);
		AddFInput(WindC, TEXT("UV2"), UV2);
		AddFInput(WindC, TEXT("WindTime"), MPC_WindTime);
		AddFInput(WindC, TEXT("WindDir"), MPC_WindDir);
		AddFInput(WindC, TEXT("WindSpd"), MPC_WindSpd);
		AddFInput(WindC, TEXT("WindGust"), MPC_WindGust);
		AddFInput(WindC, TEXT("FadeStart"), MPC_Fade);
		AddFInput(WindC, TEXT("DisableDist"), MPC_Disable);

		WindC->Code = TEXT(
			"return PFT_EvaluateFlowerWindWPO(\n"
			"    WorldPos, CamPos, VertNorm, float4(VertColRGB, VertColA), UV2,\n"
			"    WindTime, WindDir.xy, WindSpd, WindGust, FadeStart, DisableDist);\n");
		WindC->RebuildOutputs();
		Mat->GetEditorOnlyData()->WorldPositionOffset.Connect(0, WindC);
		Mat->MaxWorldPositionOffsetDisplacement = 25.0f;
	}

	/** Convert PFT::FTreeMeshData into UE FMeshDescription with 3 clean Flower slot names (StemLeaf, Petal, StamenAura) */
	FName GetFlowerSlotName(int32 Slot)
	{
		switch (Slot)
		{
		case 0:  return FName(TEXT("StemLeaf"));
		case 1:  return FName(TEXT("Petal"));
		default: return FName(TEXT("StamenAura"));
		}
	}

	void ConvertFlowerMeshToDescription(const PFT::FTreeMeshData& SrcMesh, FMeshDescription& OutDesc)
	{
		OutDesc.Empty();
		FStaticMeshAttributes Attrs(OutDesc);
		Attrs.Register();

		auto VertexPositions = Attrs.GetVertexPositions();
		auto Normals         = Attrs.GetVertexInstanceNormals();
		auto Tangents        = Attrs.GetVertexInstanceTangents();
		auto BinormalSigns   = Attrs.GetVertexInstanceBinormalSigns();
		auto Colors          = Attrs.GetVertexInstanceColors();
		auto UVs             = Attrs.GetVertexInstanceUVs();
		auto PolyGroupNames  = Attrs.GetPolygonGroupMaterialSlotNames();

		UVs.SetNumChannels(4);

		int32 TotalV = 0, TotalT = 0;
		for (const PFT::FTreeMeshSection& S : SrcMesh.Sections)
		{
			TotalV += S.GetVertexCount();
			TotalT += S.GetTriangleCount();
		}
		OutDesc.ReserveNewVertices(TotalV);
		OutDesc.ReserveNewVertexInstances(TotalT * 3);
		OutDesc.ReserveNewPolygons(TotalT);

		for (const PFT::FTreeMeshSection& Sec : SrcMesh.Sections)
		{
			if (Sec.Vertices.empty() || Sec.Indices.size() < 3) continue;
			const FPolygonGroupID GroupID = OutDesc.CreatePolygonGroup();
			PolyGroupNames[GroupID] = GetFlowerSlotName(Sec.MaterialSlot);

			TArray<FVertexID> VIDs;
			VIDs.SetNumUninitialized(static_cast<int32>(Sec.Vertices.size()));
			for (size_t v = 0; v < Sec.Vertices.size(); ++v)
			{
				const FVertexID VID = OutDesc.CreateVertex();
				VertexPositions[VID] = PFT::ToFVector3f(Sec.Vertices[v].Position);
				VIDs[static_cast<int32>(v)] = VID;
			}

			TArray<FVertexInstanceID> TriCornerIDs;
			TriCornerIDs.SetNum(3);
			for (size_t i = 0; i + 2 < Sec.Indices.size(); i += 3)
			{
				uint32 I0 = Sec.Indices[i], I1 = Sec.Indices[i + 1], I2 = Sec.Indices[i + 2];
				if (I0 == I1 || I1 == I2 || I2 == I0 || I0 >= Sec.Vertices.size() || I1 >= Sec.Vertices.size() || I2 >= Sec.Vertices.size())
				{
					continue;
				}
				// Align triangle winding to UE left-handed CW front-face convention so Vertex.Normal matches UE front-face (TwoSidedSign=+1)!
				const FVector3f P0 = PFT::ToFVector3f(Sec.Vertices[I0].Position);
				const FVector3f P1 = PFT::ToFVector3f(Sec.Vertices[I1].Position);
				const FVector3f P2 = PFT::ToFVector3f(Sec.Vertices[I2].Position);
				const FVector3f AvgN = (PFT::ToFVector3f(Sec.Vertices[I0].Normal)
					+ PFT::ToFVector3f(Sec.Vertices[I1].Normal)
					+ PFT::ToFVector3f(Sec.Vertices[I2].Normal)).GetSafeNormal(1e-4f, FVector3f(0.f, 0.f, 1.f));
				if (FVector3f::DotProduct(FVector3f::CrossProduct(P1 - P0, P2 - P0), AvgN) > 0.0f)
				{
					Swap(I1, I2);
				}
				const uint32 TriIdx[3] = {I0, I1, I2};
				for (int32 c = 0; c < 3; ++c)
				{
					const PFT::FTreeVertex& V = Sec.Vertices[TriIdx[c]];
					const FVertexInstanceID InstID = OutDesc.CreateVertexInstance(VIDs[static_cast<int32>(TriIdx[c])]);
					Normals[InstID] = PFT::ToFVector3f(V.Normal.Normalized());
					Tangents[InstID] = PFT::ToFVector3f(V.Tangent.Normalized(PFT::Vec3(1.0f, 0.0f, 0.0f)));
					BinormalSigns[InstID] = 1.0f;
					Colors[InstID] = PFT::ToFVector4f(V.Color);
					UVs.Set(InstID, 0, PFT::ToFVector2f(V.UV0));
					UVs.Set(InstID, 1, PFT::ToFVector2f(V.UV1));
					UVs.Set(InstID, 2, PFT::ToFVector2f(V.UV2));
					UVs.Set(InstID, 3, PFT::ToFVector2f(V.UV3));
					TriCornerIDs[c] = InstID;
				}
				OutDesc.CreatePolygon(GroupID, TriCornerIDs);
			}
		}
	}

	/** Build a simple clean procedural garden prop StaticMesh (terrace lawn, stone walkway, planter bed, pond basin, backdrop arch) */
	UStaticMesh* BuildSimpleGardenMesh(
		const FString& Folder,
		const FString& Name,
		const TArray<FVector3f>& Pos,
		const TArray<FVector3f>& Norm,
		const TArray<FVector2f>& UV0,
		const TArray<uint32>& Idx,
		UMaterialInterface* Mat)
	{
		UStaticMesh* SM = FindOrCreateFlowerAsset<UStaticMesh>(Folder, Name);
		if (!SM || Pos.IsEmpty() || Idx.Num() < 3) return nullptr;

		TArray<FStaticMaterial> Mats;
		Mats.Add(FStaticMaterial(Mat, FName(TEXT("Surface")), FName(TEXT("Surface"))));
		SM->SetStaticMaterials(Mats);
		SM->SetNumSourceModels(1);

		FMeshDescription Desc;
		FStaticMeshAttributes Attrs(Desc);
		Attrs.Register();
		auto VPos = Attrs.GetVertexPositions();
		auto VNorm = Attrs.GetVertexInstanceNormals();
		auto VTan = Attrs.GetVertexInstanceTangents();
		auto VBin = Attrs.GetVertexInstanceBinormalSigns();
		auto VCol = Attrs.GetVertexInstanceColors();
		auto VUV = Attrs.GetVertexInstanceUVs();
		auto PG = Attrs.GetPolygonGroupMaterialSlotNames();
		VUV.SetNumChannels(1);

		const FPolygonGroupID GID = Desc.CreatePolygonGroup();
		PG[GID] = FName(TEXT("Surface"));

		TArray<FVertexID> VIDs;
		VIDs.SetNumUninitialized(Pos.Num());
		for (int32 i = 0; i < Pos.Num(); ++i)
		{
			VIDs[i] = Desc.CreateVertex();
			VPos[VIDs[i]] = Pos[i];
		}

		TArray<FVertexInstanceID> Tri;
		Tri.SetNum(3);
		for (int32 i = 0; i + 2 < Idx.Num(); i += 3)
		{
			uint32 K0 = Idx[i], K1 = Idx[i + 1], K2 = Idx[i + 2];
			const FVector3f AvgN = (Norm[K0] + Norm[K1] + Norm[K2]).GetSafeNormal(1e-4f, FVector3f(0.f, 0.f, 1.f));
			// UE FMeshDescription front faces wind CW when viewed from +AvgN => right-handed Cross(P1-P0, P2-P0) · AvgN < 0!
			if (FVector3f::DotProduct(FVector3f::CrossProduct(Pos[K1] - Pos[K0], Pos[K2] - Pos[K0]), AvgN) > 0.0f)
			{
				Swap(K1, K2);
			}
			const uint32 TriK[3] = {K0, K1, K2};
			for (int32 c = 0; c < 3; ++c)
			{
				const uint32 k = TriK[c];
				const FVertexInstanceID ID = Desc.CreateVertexInstance(VIDs[k]);
				VNorm[ID] = Norm[k].GetSafeNormal(1e-4f, FVector3f(0.f, 0.f, 1.f));
				VTan[ID] = FVector3f(1.f, 0.f, 0.f);
				VBin[ID] = 1.f;
				VCol[ID] = FVector4f(1.f, 1.f, 1.f, 1.f);
				VUV.Set(ID, 0, UV0[k]);
				Tri[c] = ID;
			}
			Desc.CreatePolygon(GID, Tri);
		}

		FStaticMeshSourceModel& Src = SM->GetSourceModel(0);
		Src.BuildSettings.bRecomputeNormals = false;
		Src.BuildSettings.bRecomputeTangents = true;
		Src.BuildSettings.bUseMikkTSpace = true;
		Src.BuildSettings.bGenerateLightmapUVs = false;

		TArray<const FMeshDescription*> Ptrs{&Desc};
		UStaticMesh::FBuildMeshDescriptionsParams BP;
		BP.bBuildSimpleCollision = true;
		BP.bFastBuild = false;
		BP.bCommitMeshDescription = true;
		SM->BuildFromMeshDescriptions(Ptrs, BP);
		if (UBodySetup* BS = SM->GetBodySetup())
		{
			BS->CollisionTraceFlag = CTF_UseComplexAsSimple;
		}
		SaveFlowerAsset(SM);
		return SM;
	}

	/** Procedural architectural surface material (lawn turf, warm garden soil, travertine stone, dark basalt sanctuary, mirror pond water) */
	UMaterial* CreateOrUpdateGardenSurfaceMaterial(
		const FString& MatFolder,
		const FString& Name,
		const FLinearColor& ColorA,
		const FLinearColor& ColorB,
		float RoughA,
		float RoughB,
		float SpecularVal,
		float ScaleFreq,
		bool bIsWater = false)
	{
		UMaterial* Mat = FindOrCreateFlowerAsset<UMaterial>(MatFolder, Name);
		if (!Mat) return nullptr;

		ClearFlowerMatPins(Mat);
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_DefaultLit);
		Mat->TwoSided = false;

		auto* WorldPos = AddFExpr<UMaterialExpressionWorldPosition>(Mat, -720, -120);
		auto* TimeE    = AddFExpr<UMaterialExpressionTime>(Mat, -720, -20);
		auto* P_ColA   = AddFVector(Mat, TEXT("ColorA"), ColorA, -720, 80);
		auto* P_ColB   = AddFVector(Mat, TEXT("ColorB"), ColorB, -720, 180);
		auto* P_Spec   = AddFScalar(Mat, TEXT("Specular"), SpecularVal, -720, 280);

		auto* SurfC = AddFExpr<UMaterialExpressionCustom>(Mat, -320, 0);
		SurfC->Description = *Name;
		SurfC->OutputType = CMOT_Float3;
		SurfC->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/FlowerShading.ush"));
		SurfC->Inputs.Empty();
		SurfC->AdditionalOutputs.Empty();
		AddFOut(SurfC, TEXT("OutRough"), CMOT_Float1);
		AddFOut(SurfC, TEXT("OutNormal"), CMOT_Float3);
		AddFInput(SurfC, TEXT("WorldPos"), WorldPos);
		AddFInput(SurfC, TEXT("TimeSec"), TimeE);
		AddFInput(SurfC, TEXT("ColA"), P_ColA);
		AddFInput(SurfC, TEXT("ColB"), P_ColB);

		if (bIsWater)
		{
			SurfC->Code = TEXT(
				"float2 P = WorldPos.xy * 0.018f;\n"
				"float R1 = sin(P.x * 2.4f + TimeSec * 0.9f) * cos(P.y * 2.1f - TimeSec * 0.7f);\n"
				"float R2 = PFT_FlowerNoise2D(P * 2.8f + float2(TimeSec * 0.18f, -TimeSec * 0.14f)) - 0.5f;\n"
				"OutRough = 0.045f;\n"
				"OutNormal = normalize(float3((R1 * 0.014f + R2 * 0.022f), (R1 * 0.012f - R2 * 0.020f), 1.0f));\n"
				"return lerp(ColA.rgb, ColB.rgb, saturate(0.5f + R2 * 0.45f));\n");
		}
		else
		{
			SurfC->Code = FString::Printf(TEXT(
				"float2 P = WorldPos.xy * %.5ff;\n"
				"float N1 = PFT_FlowerNoise2D(P);\n"
				"float N2 = PFT_FlowerNoise2D(P * 3.7f + float2(7.3f, 2.9f));\n"
				"float N3 = PFT_FlowerNoise2D(P * 11.4f + float2(19.1f, 11.4f));\n"
				"float Mix = saturate(N1 * 0.55f + N2 * 0.30f + N3 * 0.15f);\n"
				"OutRough = lerp(%.3ff, %.3ff, Mix);\n"
				"float Nx = (PFT_FlowerNoise2D(P * 9.0f + float2(0.15f, 0.0f)) - N3) * 0.45f;\n"
				"float Ny = (PFT_FlowerNoise2D(P * 9.0f + float2(0.0f, 0.15f)) - N3) * 0.45f;\n"
				"OutNormal = normalize(float3(Nx, Ny, 1.0f));\n"
				"return lerp(ColA.rgb, ColB.rgb, Mix);\n"),
				ScaleFreq, RoughA, RoughB);
		}
		SurfC->RebuildOutputs();

		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Connect(0, SurfC);
		Ed->Roughness.Connect(1, SurfC);
		Ed->Normal.Connect(2, SurfC);
		Ed->Specular.Connect(0, P_Spec);

		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveFlowerAsset(Mat);
		return Mat;
	}

	/** Helper to build a clean beveled rectangular box / planter pedestal / wall mesh */
	void AppendBoxGeometry(
		TArray<FVector3f>& Pos, TArray<FVector3f>& Norm, TArray<FVector2f>& UV0, TArray<uint32>& Idx,
		const FVector3f& MinPt, const FVector3f& MaxPt)
	{
		auto AddFace = [&](const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& D, const FVector3f& N)
		{
			const uint32 Base = static_cast<uint32>(Pos.Num());
			Pos.Add(A); Pos.Add(B); Pos.Add(C); Pos.Add(D);
			Norm.Add(N); Norm.Add(N); Norm.Add(N); Norm.Add(N);
			UV0.Add(FVector2f(0.f, 0.f)); UV0.Add(FVector2f(1.f, 0.f));
			UV0.Add(FVector2f(1.f, 1.f)); UV0.Add(FVector2f(0.f, 1.f));
			Idx.Add(Base + 0); Idx.Add(Base + 1); Idx.Add(Base + 2);
			Idx.Add(Base + 0); Idx.Add(Base + 2); Idx.Add(Base + 3);
		};
		const float x0 = MinPt.X, y0 = MinPt.Y, z0 = MinPt.Z;
		const float x1 = MaxPt.X, y1 = MaxPt.Y, z1 = MaxPt.Z;
		// Top (+Z)
		AddFace({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0, 0, 1});
		// Front (-X) & Back (+X)
		AddFace({x0, y1, z0}, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {-1, 0, 0});
		AddFace({x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x1, y0, z1}, {1, 0, 0});
		// Left (-Y) & Right (+Y)
		AddFace({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, {0, -1, 0});
		AddFace({x1, y1, z0}, {x0, y1, z0}, {x0, y1, z1}, {x1, y1, z1}, {0, 1, 0});
	}

	/** Build a smooth circular disc / water surface / circular stone rim */
	void AppendDiscGeometry(
		TArray<FVector3f>& Pos, TArray<FVector3f>& Norm, TArray<FVector2f>& UV0, TArray<uint32>& Idx,
		float InnerR, float OuterR, float ZBottom, float ZTop, int32 Segs)
	{
		const uint32 Base = static_cast<uint32>(Pos.Num());
		if (InnerR <= 0.1f)
		{
			Pos.Add(FVector3f(0.f, 0.f, ZTop));
			Norm.Add(FVector3f(0.f, 0.f, 1.f));
			UV0.Add(FVector2f(0.5f, 0.5f));
			for (int32 i = 0; i <= Segs; ++i)
			{
				const float A = (static_cast<float>(i) / static_cast<float>(Segs)) * UE_TWO_PI;
				Pos.Add(FVector3f(FMath::Cos(A) * OuterR, FMath::Sin(A) * OuterR, ZTop));
				Norm.Add(FVector3f(0.f, 0.f, 1.f));
				UV0.Add(FVector2f(0.5f + 0.5f * FMath::Cos(A), 0.5f + 0.5f * FMath::Sin(A)));
			}
			for (int32 i = 0; i < Segs; ++i)
			{
				Idx.Add(Base);
				Idx.Add(Base + 1 + i);
				Idx.Add(Base + 2 + i);
			}
		}
		else
		{
			// Annular stone coping ring (top + outer wall + inner wall)
			for (int32 i = 0; i < Segs; ++i)
			{
				const float A0 = (static_cast<float>(i) / static_cast<float>(Segs)) * UE_TWO_PI;
				const float A1 = (static_cast<float>(i + 1) / static_cast<float>(Segs)) * UE_TWO_PI;
				const FVector3f I0(FMath::Cos(A0) * InnerR, FMath::Sin(A0) * InnerR, ZTop);
				const FVector3f I1(FMath::Cos(A1) * InnerR, FMath::Sin(A1) * InnerR, ZTop);
				const FVector3f O0(FMath::Cos(A0) * OuterR, FMath::Sin(A0) * OuterR, ZTop);
				const FVector3f O1(FMath::Cos(A1) * OuterR, FMath::Sin(A1) * OuterR, ZTop);
				const FVector3f O0B(O0.X, O0.Y, ZBottom);
				const FVector3f O1B(O1.X, O1.Y, ZBottom);
				const FVector3f I0B(I0.X, I0.Y, ZBottom);
				const FVector3f I1B(I1.X, I1.Y, ZBottom);

				auto Quad = [&](const FVector3f& P0, const FVector3f& P1, const FVector3f& P2, const FVector3f& P3, const FVector3f& N)
				{
					const uint32 B = static_cast<uint32>(Pos.Num());
					Pos.Add(P0); Pos.Add(P1); Pos.Add(P2); Pos.Add(P3);
					Norm.Add(N); Norm.Add(N); Norm.Add(N); Norm.Add(N);
					UV0.Add({0, 0}); UV0.Add({1, 0}); UV0.Add({1, 1}); UV0.Add({0, 1});
					Idx.Add(B); Idx.Add(B + 1); Idx.Add(B + 2);
					Idx.Add(B); Idx.Add(B + 2); Idx.Add(B + 3);
				};
				const FVector3f OutN(FMath::Cos((A0 + A1) * 0.5f), FMath::Sin((A0 + A1) * 0.5f), 0.f);
				Quad(I0, O0, O1, I1, {0, 0, 1});
				Quad(O0B, O1B, O1, O0, OutN);
				Quad(I1B, I0B, I0, I1, -OutN);
			}
		}
	}
} // namespace

FFlowerMasterMaterialSet FFlowerAssetBuilder::InitializeOrRebuildFlowerMaterials(const FString& RootPackageFolder)
{
	FFlowerMasterMaterialSet Set;
	const FString CoreFolder = RootPackageFolder / TEXT("Core");
	const FString MatFolder  = RootPackageFolder / TEXT("Flowers") / TEXT("Materials");

	Set.ClimateMPC = FTreeAssetFactory::CreateOrUpdateClimateMPC(CoreFolder);
	UMaterialParameterCollection* MPC = Set.ClimateMPC;

	// 1. M_PFT_FlowerPetal_Master (100% Opaque pure-geometry 3D petals, MSM_TwoSidedFoliage, 0 alpha overdraw!)
	if (UMaterial* Mat = FindOrCreateFlowerAsset<UMaterial>(MatFolder, TEXT("M_PFT_FlowerPetal_Master")))
	{
		ClearFlowerMatPins(Mat);
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_TwoSidedFoliage);
		Mat->TwoSided = true;
		Mat->bNormalCurvatureToRoughness = true;

		auto* UV0 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, -420); UV0->CoordinateIndex = 0;
		auto* UV1 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, -360); UV1->CoordinateIndex = 1;
		auto* UV2 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, -300); UV2->CoordinateIndex = 2;
		auto* UV3 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, -240); UV3->CoordinateIndex = 3;
		auto* VertCol  = AddFExpr<UMaterialExpressionVertexColor>(Mat, -1250, -160);
		auto* WorldPos = AddFExpr<UMaterialExpressionWorldPosition>(Mat, -1250, -60);
		auto* CamPos   = AddFExpr<UMaterialExpressionCameraPositionWS>(Mat, -1250, 20);
		auto* VertNorm = AddFExpr<UMaterialExpressionVertexNormalWS>(Mat, -1250, 100);
		auto* TwoSide  = AddFExpr<UMaterialExpressionTwoSidedSign>(Mat, -1250, 165);
		auto* InstRand = AddFExpr<UMaterialExpressionPerInstanceRandom>(Mat, -1250, 230);
		auto* TimeE    = AddFExpr<UMaterialExpressionTime>(Mat, -1250, 290);

		auto* MPC_Temp = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -950, -420);
		auto* MPC_Snow = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -950, -350);

		auto* P_BaseCol   = AddFVector(Mat, TEXT("PetalBaseColor"), FLinearColor(0.26f, 0.008f, 0.022f, 1.f), -950, -260);
		auto* P_MidCol    = AddFVector(Mat, TEXT("PetalMidColor"), FLinearColor(0.58f, 0.022f, 0.055f, 1.f), -950, -160);
		auto* P_EdgeCol   = AddFVector(Mat, TEXT("PetalEdgeColor"), FLinearColor(0.74f, 0.075f, 0.115f, 1.f), -950, -60);
		auto* P_LipCol    = AddFVector(Mat, TEXT("LabellumColor"), FLinearColor(0.58f, 0.06f, 0.24f, 1.f), -950, 40);
		auto* P_AltCol    = AddFVector(Mat, TEXT("AltHueColor"), FLinearColor(0.72f, 0.14f, 0.22f, 1.f), -950, 140);
		auto* P_HueVar    = AddFScalar(Mat, TEXT("HueVariationStrength"), 0.14f, -700, -360);
		auto* P_Rough     = AddFScalar(Mat, TEXT("PetalRoughness"), 0.50f, -700, -290);
		auto* P_Velvet    = AddFScalar(Mat, TEXT("VelvetSheen"), 0.45f, -700, -220);
		auto* P_Trans     = AddFScalar(Mat, TEXT("Translucency"), 0.72f, -700, -150);
		auto* P_Vein      = AddFScalar(Mat, TEXT("VeinStrength"), 0.48f, -700, -80);
		auto* P_Speckle   = AddFScalar(Mat, TEXT("SpeckleStrength"), 0.0f, -700, -10);
		auto* P_Blotch    = AddFScalar(Mat, TEXT("ThroatBlotchStrength"), 0.0f, -700, 60);
		auto* P_Spec      = AddFScalar(Mat, TEXT("SpecularScale"), 1.0f, -700, 130);
		auto* P_EmissCol  = AddFVector(Mat, TEXT("SpiritEmissiveColor"), FLinearColor(1.35f, 0.82f, 0.08f, 1.f), -700, 220);
		auto* P_EmissStr  = AddFScalar(Mat, TEXT("SpiritEmissiveStrength"), 0.0f, -700, 320);
		auto* P_PulseSpd  = AddFScalar(Mat, TEXT("SpiritPulseSpeed"), 0.85f, -700, 390);

		auto* PetalC = AddFExpr<UMaterialExpressionCustom>(Mat, -320, -80);
		PetalC->Description = TEXT("PFT_FlowerPetal_ProceduralPBR");
		PetalC->OutputType = CMOT_Float3;
		PetalC->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/FlowerShading.ush"));
		PetalC->Inputs.Empty();
		PetalC->AdditionalOutputs.Empty();
		AddFOut(PetalC, TEXT("OutNormalTS"), CMOT_Float3);
		AddFOut(PetalC, TEXT("OutRoughness"), CMOT_Float1);
		AddFOut(PetalC, TEXT("OutSSS"), CMOT_Float3);
		AddFOut(PetalC, TEXT("OutEmissive"), CMOT_Float3);
		AddFOut(PetalC, TEXT("OutSpecular"), CMOT_Float1);
		AddFOut(PetalC, TEXT("OutAO"), CMOT_Float1);

		AddFInput(PetalC, TEXT("UV0"), UV0);
		AddFInput(PetalC, TEXT("UV1"), UV1);
		AddFInput(PetalC, TEXT("UV3"), UV3);
		AddFInput(PetalC, TEXT("VertColRGB"), VertCol, 0);
		AddFInput(PetalC, TEXT("VertColA"), VertCol, 4);
		AddFInput(PetalC, TEXT("WorldPos"), WorldPos);
		AddFInput(PetalC, TEXT("CamPos"), CamPos);
		AddFInput(PetalC, TEXT("WorldNorm"), VertNorm);
		AddFInput(PetalC, TEXT("TwoSide"), TwoSide);
		AddFInput(PetalC, TEXT("InstRand"), InstRand);
		AddFInput(PetalC, TEXT("TimeSec"), TimeE);
		AddFInput(PetalC, TEXT("BaseTempC"), MPC_Temp);
		AddFInput(PetalC, TEXT("GlobalSnow"), MPC_Snow);
		AddFInput(PetalC, TEXT("BaseCol"), P_BaseCol);
		AddFInput(PetalC, TEXT("MidCol"), P_MidCol);
		AddFInput(PetalC, TEXT("EdgeCol"), P_EdgeCol);
		AddFInput(PetalC, TEXT("LipCol"), P_LipCol);
		AddFInput(PetalC, TEXT("AltCol"), P_AltCol);
		AddFInput(PetalC, TEXT("HueVar"), P_HueVar);
		AddFInput(PetalC, TEXT("RoughIn"), P_Rough);
		AddFInput(PetalC, TEXT("Velvet"), P_Velvet);
		AddFInput(PetalC, TEXT("Trans"), P_Trans);
		AddFInput(PetalC, TEXT("Vein"), P_Vein);
		AddFInput(PetalC, TEXT("Speckle"), P_Speckle);
		AddFInput(PetalC, TEXT("Blotch"), P_Blotch);
		AddFInput(PetalC, TEXT("SpecScale"), P_Spec);
		AddFInput(PetalC, TEXT("EmissCol"), P_EmissCol);
		AddFInput(PetalC, TEXT("EmissStr"), P_EmissStr);
		AddFInput(PetalC, TEXT("PulseSpd"), P_PulseSpd);

		PetalC->Code = TEXT(
			"FPFTFlowerPetalResult R = PFT_EvaluateFlowerPetalShading(\n"
			"    UV0, UV1, UV3, float4(VertColRGB, VertColA),\n"
			"    WorldPos, CamPos, WorldNorm, TwoSide, InstRand, TimeSec,\n"
			"    BaseTempC, GlobalSnow,\n"
			"    BaseCol.rgb, MidCol.rgb, EdgeCol.rgb, LipCol.rgb, AltCol.rgb,\n"
			"    HueVar, RoughIn, Velvet, Trans, Vein, Speckle, Blotch,\n"
			"    EmissCol.rgb, EmissStr, PulseSpd);\n"
			"OutNormalTS = R.TangentNormal;\n"
			"OutRoughness = R.Roughness;\n"
			"OutSSS = R.SubsurfaceColor;\n"
			"OutEmissive = R.Emissive;\n"
			"OutSpecular = saturate(R.Specular * SpecScale);\n"
			"OutAO = R.AO;\n"
			"return R.Albedo;\n");
		PetalC->RebuildOutputs();

		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Connect(0, PetalC);
		Ed->Normal.Connect(1, PetalC);
		Ed->Roughness.Connect(2, PetalC);
		Ed->SubsurfaceColor.Connect(3, PetalC);
		Ed->EmissiveColor.Connect(4, PetalC);
		Ed->Specular.Connect(5, PetalC);
		Ed->AmbientOcclusion.Connect(6, PetalC);

		WireFlowerWindWPO(Mat, MPC, WorldPos, CamPos, VertNorm, VertCol, UV2);

		Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
		Mat->SetMaterialUsage(MATUSAGE_Nanite);
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveFlowerAsset(Mat);
		Set.PetalMaster = Mat;
	}

	// 2. M_PFT_FlowerStemLeaf_Master (Stems, calyx sepals & 3D botanical leaves)
	if (UMaterial* Mat = FindOrCreateFlowerAsset<UMaterial>(MatFolder, TEXT("M_PFT_FlowerStemLeaf_Master")))
	{
		ClearFlowerMatPins(Mat);
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_TwoSidedFoliage);
		Mat->TwoSided = true;
		Mat->bNormalCurvatureToRoughness = true;

		auto* UV0 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1100, -320); UV0->CoordinateIndex = 0;
		auto* UV2 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1100, -260); UV2->CoordinateIndex = 2;
		auto* UV3 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1100, -200); UV3->CoordinateIndex = 3;
		auto* VertCol  = AddFExpr<UMaterialExpressionVertexColor>(Mat, -1100, -120);
		auto* WorldPos = AddFExpr<UMaterialExpressionWorldPosition>(Mat, -1100, -20);
		auto* CamPos   = AddFExpr<UMaterialExpressionCameraPositionWS>(Mat, -1100, 60);
		auto* VertNorm = AddFExpr<UMaterialExpressionVertexNormalWS>(Mat, -1100, 140);
		auto* TwoSide  = AddFExpr<UMaterialExpressionTwoSidedSign>(Mat, -1100, 200);
		auto* InstRand = AddFExpr<UMaterialExpressionPerInstanceRandom>(Mat, -1100, 260);
		auto* TimeE    = AddFExpr<UMaterialExpressionTime>(Mat, -1100, 320);

		auto* MPC_Temp = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -800, -320);
		auto* MPC_Snow = AddFMPC(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -800, -250);

		auto* P_LeafCol  = AddFVector(Mat, TEXT("StemLeafColor"), FLinearColor(0.045f, 0.135f, 0.032f, 1.f), -800, -160);
		auto* P_LeafRgh  = AddFScalar(Mat, TEXT("LeafRoughness"), 0.60f, -800, -90);
		auto* P_LeafSpec = AddFScalar(Mat, TEXT("LeafSpecular"), 0.15f, -800, -30);
		auto* P_EmissCol = AddFVector(Mat, TEXT("SpiritEmissiveColor"), FLinearColor(0.0f, 0.0f, 0.0f, 1.f), -800, 40);
		auto* P_EmissStr = AddFScalar(Mat, TEXT("SpiritEmissiveStrength"), 0.0f, -800, 140);
		auto* P_PulseSpd = AddFScalar(Mat, TEXT("SpiritPulseSpeed"), 0.85f, -800, 210);

		auto* StemC = AddFExpr<UMaterialExpressionCustom>(Mat, -320, -40);
		StemC->Description = TEXT("PFT_FlowerStemLeaf_PBR");
		StemC->OutputType = CMOT_Float3;
		StemC->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/FlowerShading.ush"));
		StemC->Inputs.Empty();
		StemC->AdditionalOutputs.Empty();
		AddFOut(StemC, TEXT("OutNormalTS"), CMOT_Float3);
		AddFOut(StemC, TEXT("OutRoughness"), CMOT_Float1);
		AddFOut(StemC, TEXT("OutSSS"), CMOT_Float3);
		AddFOut(StemC, TEXT("OutEmissive"), CMOT_Float3);
		AddFOut(StemC, TEXT("OutSpecular"), CMOT_Float1);
		AddFOut(StemC, TEXT("OutAO"), CMOT_Float1);

		AddFInput(StemC, TEXT("UV0"), UV0);
		AddFInput(StemC, TEXT("UV3"), UV3);
		AddFInput(StemC, TEXT("WorldPos"), WorldPos);
		AddFInput(StemC, TEXT("WorldNorm"), VertNorm);
		AddFInput(StemC, TEXT("TwoSide"), TwoSide);
		AddFInput(StemC, TEXT("InstRand"), InstRand);
		AddFInput(StemC, TEXT("BaseTempC"), MPC_Temp);
		AddFInput(StemC, TEXT("GlobalSnow"), MPC_Snow);
		AddFInput(StemC, TEXT("LeafCol"), P_LeafCol);
		AddFInput(StemC, TEXT("LeafRough"), P_LeafRgh);
		AddFInput(StemC, TEXT("LeafSpec"), P_LeafSpec);
		AddFInput(StemC, TEXT("EmissCol"), P_EmissCol);
		AddFInput(StemC, TEXT("EmissStr"), P_EmissStr);
		AddFInput(StemC, TEXT("TimeSec"), TimeE);
		AddFInput(StemC, TEXT("PulseSpd"), P_PulseSpd);

		StemC->Code = TEXT(
			"FPFTFlowerPetalResult R = PFT_EvaluateFlowerStemLeafShading(\n"
			"    UV0, UV3, WorldPos, WorldNorm, TwoSide, InstRand, BaseTempC, GlobalSnow,\n"
			"    LeafCol.rgb, LeafRough, LeafSpec, EmissCol.rgb, EmissStr, TimeSec, PulseSpd);\n"
			"OutNormalTS = R.TangentNormal;\n"
			"OutRoughness = R.Roughness;\n"
			"OutSSS = R.SubsurfaceColor;\n"
			"OutEmissive = R.Emissive;\n"
			"OutSpecular = R.Specular;\n"
			"OutAO = R.AO;\n"
			"return R.Albedo;\n");
		StemC->RebuildOutputs();

		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Connect(0, StemC);
		Ed->Normal.Connect(1, StemC);
		Ed->Roughness.Connect(2, StemC);
		Ed->SubsurfaceColor.Connect(3, StemC);
		Ed->EmissiveColor.Connect(4, StemC);
		Ed->Specular.Connect(5, StemC);
		Ed->AmbientOcclusion.Connect(6, StemC);

		WireFlowerWindWPO(Mat, MPC, WorldPos, CamPos, VertNorm, VertCol, UV2);

		Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
		Mat->SetMaterialUsage(MATUSAGE_Nanite);
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveFlowerAsset(Mat);
		Set.StemLeafMaster = Mat;
	}

	// 3. M_PFT_FlowerStamenAura_Master (Vogel Fibonacci discs, stamens, anthers & hovering Spirit Orbs)
	if (UMaterial* Mat = FindOrCreateFlowerAsset<UMaterial>(MatFolder, TEXT("M_PFT_FlowerStamenAura_Master")))
	{
		ClearFlowerMatPins(Mat);
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_TwoSidedFoliage);
		Mat->TwoSided = true;
		Mat->bNormalCurvatureToRoughness = true;

		auto* UV0 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1100, -260); UV0->CoordinateIndex = 0;
		auto* UV2 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1100, -200); UV2->CoordinateIndex = 2;
		auto* UV3 = AddFExpr<UMaterialExpressionTextureCoordinate>(Mat, -1100, -140); UV3->CoordinateIndex = 3;
		auto* VertCol  = AddFExpr<UMaterialExpressionVertexColor>(Mat, -1100, -60);
		auto* WorldPos = AddFExpr<UMaterialExpressionWorldPosition>(Mat, -1100, 20);
		auto* CamPos   = AddFExpr<UMaterialExpressionCameraPositionWS>(Mat, -1100, 100);
		auto* VertNorm = AddFExpr<UMaterialExpressionVertexNormalWS>(Mat, -1100, 180);
		auto* InstRand = AddFExpr<UMaterialExpressionPerInstanceRandom>(Mat, -1100, 250);
		auto* TimeE    = AddFExpr<UMaterialExpressionTime>(Mat, -1100, 310);

		auto* P_StamenCol = AddFVector(Mat, TEXT("StamenColor"), FLinearColor(0.72f, 0.50f, 0.04f, 1.f), -800, -200);
		auto* P_OrbCol    = AddFVector(Mat, TEXT("SpiritOrbColor"), FLinearColor(1.0f, 0.88f, 0.42f, 1.f), -800, -100);
		auto* P_EmissCol  = AddFVector(Mat, TEXT("SpiritEmissiveColor"), FLinearColor(2.8f, 1.85f, 0.28f, 1.f), -800, 0);
		auto* P_EmissStr  = AddFScalar(Mat, TEXT("SpiritEmissiveStrength"), 0.0f, -800, 100);
		auto* P_PulseSpd  = AddFScalar(Mat, TEXT("SpiritPulseSpeed"), 0.85f, -800, 170);
		auto* P_Spec      = AddFScalar(Mat, TEXT("SpecularAmount"), 0.26f, -800, 240);

		auto* StamenC = AddFExpr<UMaterialExpressionCustom>(Mat, -320, -20);
		StamenC->Description = TEXT("PFT_FlowerStamenAura_PBR");
		StamenC->OutputType = CMOT_Float3;
		StamenC->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/FlowerShading.ush"));
		StamenC->Inputs.Empty();
		StamenC->AdditionalOutputs.Empty();
		AddFOut(StamenC, TEXT("OutRoughness"), CMOT_Float1);
		AddFOut(StamenC, TEXT("OutSSS"), CMOT_Float3);
		AddFOut(StamenC, TEXT("OutEmissive"), CMOT_Float3);
		AddFOut(StamenC, TEXT("OutSpecular"), CMOT_Float1);
		AddFOut(StamenC, TEXT("OutAO"), CMOT_Float1);

		AddFInput(StamenC, TEXT("UV0"), UV0);
		AddFInput(StamenC, TEXT("UV3"), UV3);
		AddFInput(StamenC, TEXT("WorldPos"), WorldPos);
		AddFInput(StamenC, TEXT("InstRand"), InstRand);
		AddFInput(StamenC, TEXT("TimeSec"), TimeE);
		AddFInput(StamenC, TEXT("StamenCol"), P_StamenCol);
		AddFInput(StamenC, TEXT("OrbCol"), P_OrbCol);
		AddFInput(StamenC, TEXT("EmissCol"), P_EmissCol);
		AddFInput(StamenC, TEXT("EmissStr"), P_EmissStr);
		AddFInput(StamenC, TEXT("PulseSpd"), P_PulseSpd);

		StamenC->Code = TEXT(
			"FPFTFlowerPetalResult R = PFT_EvaluateFlowerStamenAuraShading(\n"
			"    UV0, UV3, WorldPos, InstRand, TimeSec,\n"
			"    StamenCol.rgb, OrbCol.rgb, EmissCol.rgb, EmissStr, PulseSpd);\n"
			"OutRoughness = R.Roughness;\n"
			"OutSSS = R.SubsurfaceColor;\n"
			"OutEmissive = R.Emissive;\n"
			"OutSpecular = R.Specular;\n"
			"OutAO = R.AO;\n"
			"return R.Albedo;\n");
		StamenC->RebuildOutputs();

		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Connect(0, StamenC);
		Ed->Roughness.Connect(1, StamenC);
		Ed->SubsurfaceColor.Connect(2, StamenC);
		Ed->EmissiveColor.Connect(3, StamenC);
		Ed->Specular.Connect(4, StamenC);
		Ed->AmbientOcclusion.Connect(5, StamenC);

		WireFlowerWindWPO(Mat, MPC, WorldPos, CamPos, VertNorm, VertCol, UV2);

		Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
		Mat->SetMaterialUsage(MATUSAGE_Nanite);
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveFlowerAsset(Mat);
		Set.StamenAuraMaster = Mat;
	}

	return Set;
}

FFlowerBakeResult FFlowerAssetBuilder::BakeFlowerStaticMesh(
	const PFT::FFlowerCoreParams& Params,
	int32 Seed,
	bool bBuildClump,
	int32 ClumpPlantCount,
	float ClumpRadiusCm,
	const FString& OutputPackageFolder,
	const FString& AssetBaseName,
	const FFlowerMasterMaterialSet* InMasterSet)
{
	FFlowerBakeResult Result;
	FFlowerMasterMaterialSet MasterSet = InMasterSet ? *InMasterSet : InitializeOrRebuildFlowerMaterials();
	if (!MasterSet.PetalMaster || !MasterSet.StemLeafMaster || !MasterSet.StamenAuraMaster)
	{
		return Result;
	}

	const uint64 Seed64 = static_cast<uint64>(static_cast<uint32>(Seed));
	TArray<PFT::FTreeMeshData> LODs;
	LODs.SetNum(3);
	for (int32 l = 0; l < 3; ++l)
	{
		LODs[l] = bBuildClump
			? PFT::FFlowerMeshBuilder::BuildFlowerClumpLOD(Params, Seed64, l, ClumpPlantCount, ClumpRadiusCm)
			: ((l == 0) ? PFT::FFlowerMeshBuilder::BuildFlowerLOD0(Params, Seed64)
				: ((l == 1) ? PFT::FFlowerMeshBuilder::BuildFlowerLOD1(Params, Seed64)
					: PFT::FFlowerMeshBuilder::BuildFlowerLOD2(Params, Seed64)));
	}

	const FString MatFolder = OutputPackageFolder / TEXT("Materials");
	const FString SpeciesName = ANSI_TO_TCHAR(PFT::GetFlowerPresetName(Params.Species));

	// Create/update species-shared MICs so Hero, Bud & Clump variants share minimal material state!
	auto ToLin = [](const PFT::Vec3& C) { return FLinearColor(C.X, C.Y, C.Z, 1.0f); };

	UMaterialInstanceConstant* StemMIC = FindOrCreateFlowerAsset<UMaterialInstanceConstant>(MatFolder, FString::Printf(TEXT("MI_Flower_%s_StemLeaf"), *SpeciesName));
	if (StemMIC)
	{
		StemMIC->SetParentEditorOnly(MasterSet.StemLeafMaster);
		StemMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("StemLeafColor")), ToLin(Params.StemLeafColor));
		StemMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("LeafRoughness")), Params.LeafRoughness);
		StemMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("LeafSpecular")), Params.LeafSpecular);
		StemMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritEmissiveColor")), ToLin(Params.SpiritEmissiveColor));
		StemMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritEmissiveStrength")), Params.bIsSpiritFlower ? Params.SpiritEmissiveStrength : 0.0f);
		StemMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritPulseSpeed")), Params.SpiritPulseSpeed);
		StemMIC->PostEditChange();
		SaveFlowerAsset(StemMIC);
	}

	UMaterialInstanceConstant* PetalMIC = FindOrCreateFlowerAsset<UMaterialInstanceConstant>(MatFolder, FString::Printf(TEXT("MI_Flower_%s_Petal"), *SpeciesName));
	if (PetalMIC)
	{
		PetalMIC->SetParentEditorOnly(MasterSet.PetalMaster);
		PetalMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("PetalBaseColor")), ToLin(Params.PetalBaseColor));
		PetalMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("PetalMidColor")), ToLin(Params.PetalMidColor));
		PetalMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("PetalEdgeColor")), ToLin(Params.PetalEdgeColor));
		PetalMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("LabellumColor")), ToLin(Params.LabellumColor));
		PetalMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("AltHueColor")), ToLin(Params.AltHueColor));
		PetalMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("HueVariationStrength")), Params.HueVariationStrength);
		PetalMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("PetalRoughness")), Params.PetalRoughness);
		PetalMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("VelvetSheen")), Params.VelvetSheen);
		PetalMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("Translucency")), Params.Translucency);
		PetalMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("VeinStrength")), Params.VeinStrength);
		PetalMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpeckleStrength")), Params.SpeckleStrength);
		PetalMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("ThroatBlotchStrength")), Params.ThroatBlotchStrength);
		PetalMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritEmissiveColor")), ToLin(Params.SpiritEmissiveColor));
		PetalMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritEmissiveStrength")), Params.bIsSpiritFlower ? Params.SpiritEmissiveStrength : 0.0f);
		PetalMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritPulseSpeed")), Params.SpiritPulseSpeed);
		PetalMIC->PostEditChange();
		SaveFlowerAsset(PetalMIC);
	}

	UMaterialInstanceConstant* StamenMIC = FindOrCreateFlowerAsset<UMaterialInstanceConstant>(MatFolder, FString::Printf(TEXT("MI_Flower_%s_StamenAura"), *SpeciesName));
	if (StamenMIC)
	{
		StamenMIC->SetParentEditorOnly(MasterSet.StamenAuraMaster);
		StamenMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("StamenColor")), ToLin(Params.StamenColor));
		StamenMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritOrbColor")), ToLin(Params.SpiritOrbColor));
		StamenMIC->SetVectorParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritEmissiveColor")), ToLin(Params.SpiritEmissiveColor));
		StamenMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritEmissiveStrength")), Params.bIsSpiritFlower ? Params.SpiritEmissiveStrength : 0.0f);
		StamenMIC->SetScalarParameterValueEditorOnly(FMaterialParameterInfo(TEXT("SpiritPulseSpeed")), Params.SpiritPulseSpeed);
		StamenMIC->PostEditChange();
		SaveFlowerAsset(StamenMIC);
	}

	UStaticMesh* SM = FindOrCreateFlowerAsset<UStaticMesh>(OutputPackageFolder, FString::Printf(TEXT("SM_%s"), *AssetBaseName));
	if (!SM) return Result;

	TArray<FStaticMaterial> StaticMats;
	StaticMats.Add(FStaticMaterial(StemMIC,   FName(TEXT("StemLeaf")),   FName(TEXT("StemLeaf"))));
	StaticMats.Add(FStaticMaterial(PetalMIC,  FName(TEXT("Petal")),      FName(TEXT("Petal"))));
	StaticMats.Add(FStaticMaterial(StamenMIC, FName(TEXT("StamenAura")), FName(TEXT("StamenAura"))));
	SM->SetStaticMaterials(StaticMats);
	SM->SetNumSourceModels(3);
	SM->SetAutoComputeLODScreenSize(false);

	TArray<FMeshDescription> Descs;
	Descs.SetNum(3);
	TArray<const FMeshDescription*> DescPtrs;
	for (int32 l = 0; l < 3; ++l)
	{
		ConvertFlowerMeshToDescription(LODs[l], Descs[l]);
		DescPtrs.Add(&Descs[l]);

		FStaticMeshSourceModel& Src = SM->GetSourceModel(l);
		Src.ReductionSettings = FMeshReductionSettings();
		Src.ReductionSettings.PercentTriangles = 1.0f;
		Src.ReductionSettings.PercentVertices = 1.0f;
		Src.ReductionSettings.MaxDeviation = 0.0f;
		Src.ReductionSettings.BaseLODModel = l;
		Src.BuildSettings.bRecomputeNormals = false;
		Src.BuildSettings.bRecomputeTangents = true;
		Src.BuildSettings.bUseMikkTSpace = true;
		Src.BuildSettings.bGenerateLightmapUVs = false;
		Src.BuildSettings.bRemoveDegenerates = true;
		Src.BuildSettings.bUseFullPrecisionUVs = true;
		Src.ScreenSize.Default = Params.LODScreenSizes[static_cast<size_t>(l)];
	}

	// Ensure Nanite is off so semantic LOD0/LOD1/LOD2 work cleanly on both close-up actors & meadow HISM/LandscapeGrass!
	FMeshNaniteSettings NaniteS = SM->GetNaniteSettings();
	NaniteS.bEnabled = false;
	SM->SetNaniteSettings(NaniteS);

	SM->GetSectionInfoMap().Clear();
	SM->GetOriginalSectionInfoMap().Clear();
	for (int32 l = 0; l < 3; ++l)
	{
		int32 SecIdx = 0;
		for (const PFT::FTreeMeshSection& Sec : LODs[l].Sections)
		{
			if (Sec.Vertices.empty() || Sec.Indices.size() < 3) continue;
			FMeshSectionInfo Info(FMath::Clamp(Sec.MaterialSlot, 0, 2));
			Info.bCastShadow = (l < 2); // Ultra-far LOD2 meadow flowers skip shadow casters for high FPS!
			Info.bEnableCollision = false;
			SM->GetSectionInfoMap().Set(l, SecIdx, Info);
			SM->GetOriginalSectionInfoMap().Set(l, SecIdx, Info);
			++SecIdx;
		}
	}

	UStaticMesh::FBuildMeshDescriptionsParams BP;
	BP.bBuildSimpleCollision = false;
	BP.bFastBuild = false;
	BP.bCommitMeshDescription = true;
	SM->BuildFromMeshDescriptions(DescPtrs, BP);
	SaveFlowerAsset(SM);

	Result.bSuccess = true;
	Result.StaticMesh = SM;
	Result.LOD0Tris = LODs[0].GetTotalTriangleCount();
	Result.LOD1Tris = LODs[1].GetTotalTriangleCount();
	Result.LOD2Tris = LODs[2].GetTotalTriangleCount();

	UE_LOG(LogProceduralTreeEditor, Log, TEXT("Baked Flower '%s': LOD0=%d, LOD1=%d, LOD2=%d tris."),
		*AssetBaseName, Result.LOD0Tris, Result.LOD1Tris, Result.LOD2Tris);
	return Result;
}

bool FFlowerAssetBuilder::BuildFlowersShowcaseLevel(UWorld* World, const FString& RootPackageFolder)
{
	if (!World) return false;

	const FString FlowerFolder = RootPackageFolder / TEXT("Flowers");
	const FString PropFolder   = FlowerFolder / TEXT("GardenProps");
	const FString MatFolder    = FlowerFolder / TEXT("Materials");
	const FString PresetFolder = FlowerFolder / TEXT("Presets");

	// 1. Initialize 3 procedural flower master materials + warm spring climate
	const FFlowerMasterMaterialSet Masters = InitializeOrRebuildFlowerMaterials(RootPackageFolder);
	if (UClimateSeasonSubsystem* ClimateSub = World->GetSubsystem<UClimateSeasonSubsystem>())
	{
		ClimateSub->SetClimateMPC(Masters.ClimateMPC);
		// Warm sunlit late-spring botanical garden (21.5C, zero snow, gentle 2.6 m/s breeze!)
		ClimateSub->SetSeasonAndTemperature(/*DayOfYear=*/128.0f, /*BaseTempC=*/21.5f, /*Snow=*/0.0f);
		ClimateSub->SetWindParameters(FVector2D(0.86f, 0.51f), 2.6f, 0.28f);
	}

	// 2. Bake all 17 flower species (Hero specimen + Multi-plant patch clump + editable UFlowerSpeciesDataAsset!)
	struct FBakedSpeciesEntry
	{
		PFT::EFlowerSpeciesPreset Preset;
		PFT::FFlowerCoreParams Params;
		UStaticMesh* HeroMesh = nullptr;
		UStaticMesh* BudMesh = nullptr;
		UStaticMesh* ClumpMesh = nullptr;
	};
	TArray<FBakedSpeciesEntry> AllSpecies;
	AllSpecies.SetNum(static_cast<int32>(PFT::EFlowerSpeciesPreset::Count));

	for (int32 i = 0; i < static_cast<int32>(PFT::EFlowerSpeciesPreset::Count); ++i)
	{
		const PFT::EFlowerSpeciesPreset Preset = static_cast<PFT::EFlowerSpeciesPreset>(i);
		const FString Name = ANSI_TO_TCHAR(PFT::GetFlowerPresetName(Preset));
		const PFT::FFlowerCoreParams Params = PFT::MakeFlowerPresetParams(Preset);

		if (UFlowerSpeciesDataAsset* DA = FindOrCreateFlowerAsset<UFlowerSpeciesDataAsset>(PresetFolder, FString::Printf(TEXT("DA_Flower_%s"), *Name)))
		{
			DA->ApplyPreset(static_cast<EFlowerSpeciesPresetBP>(i));
			SaveFlowerAsset(DA);
		}

		// Hero specimen (single rich specimen or compact 3-stem hero display)
		const bool bHeroClump = (Params.Inflorescence == PFT::EInflorescenceType::Solitary
			&& Preset != PFT::EFlowerSpeciesPreset::Sunflower
			&& Preset != PFT::EFlowerSpeciesPreset::Lotus
			&& Preset != PFT::EFlowerSpeciesPreset::NinePetalSpiritLotus);
		const FFlowerBakeResult HeroRes = BakeFlowerStaticMesh(
			Params, 5001 + i * 173, bHeroClump, 3, 12.0f, FlowerFolder, FString::Printf(TEXT("Flower_%s_Hero"), *Name), &Masters);

		// Bud/Opening stage showcase specimen (BloomOpenness = 0.32) for single-head hero flowers
		PFT::FFlowerCoreParams BudP = Params;
		BudP.BloomOpenness = 0.34f;
		const FFlowerBakeResult BudRes = BakeFlowerStaticMesh(
			BudP, 6101 + i * 197, false, 1, 8.0f, FlowerFolder, FString::Printf(TEXT("Flower_%s_Bud"), *Name), &Masters);

		// Garden patch clump (3-4 stems packed for dense, natural flower beds & meadow HISM!)
		const int32 PatchPlants = (Preset == PFT::EFlowerSpeciesPreset::Sunflower || Preset == PFT::EFlowerSpeciesPreset::Hydrangea || Preset == PFT::EFlowerSpeciesPreset::Lavender) ? 2 : 4;
		const float PatchRadius = (Preset == PFT::EFlowerSpeciesPreset::Sunflower) ? 24.0f : 18.0f;
		const FFlowerBakeResult ClumpRes = BakeFlowerStaticMesh(
			Params, 7201 + i * 223, true, PatchPlants, PatchRadius, FlowerFolder, FString::Printf(TEXT("Flower_%s_Clump"), *Name), &Masters);

		AllSpecies[i] = {Preset, Params, HeroRes.StaticMesh, BudRes.StaticMesh, ClumpRes.StaticMesh};
	}

	// 3. Clean any existing actors in the showcase world so MAP CHECK is strictly 0 Error(s), 0 Warning(s)
	TArray<AActor*> ToDestroy;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (!A || A->IsA<AWorldSettings>() || A->GetClass()->GetName().Contains(TEXT("Brush")) || A->GetClass()->GetName().Contains(TEXT("WorldDataLayers")))
		{
			continue;
		}
		ToDestroy.Add(A);
	}
	for (AActor* A : ToDestroy)
	{
		World->DestroyActor(A);
	}

	// 4. Single clean golden-afternoon lighting & sky setup (1 DirectionalLight + 1 SkyAtmosphere + 1 SkyLight + 1 Fog + 1 Unbound PostProcess)
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 800), FRotator(-38.f, -35.f, 0.f)))
	{
		Sun->SetActorLabel(TEXT("Sun_BotanicalGarden"));
		Sun->GetLightComponent()->SetIntensity(6.8f);
		Sun->GetLightComponent()->SetLightColor(FLinearColor(1.0f, 0.94f, 0.85f));
		if (UDirectionalLightComponent* DLC = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			DLC->SetAtmosphereSunLight(true);
		}
	}
	if (AActor* SkyAtm = World->SpawnActor<AActor>(ASkyAtmosphere::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator))
	{
		SkyAtm->SetActorLabel(TEXT("SkyAtmosphere_Garden"));
	}
	if (ASkyLight* SL = World->SpawnActor<ASkyLight>(FVector(0, 0, 600), FRotator::ZeroRotator))
	{
		SL->SetActorLabel(TEXT("SkyLight_Garden"));
		if (USkyLightComponent* SLC = SL->GetLightComponent())
		{
			SLC->bRealTimeCapture = true;
			SLC->SetIntensity(1.15f);
		}
	}
	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector(0, 0, 200), FRotator::ZeroRotator))
	{
		Fog->SetActorLabel(TEXT("HeightFog_Garden"));
		if (UExponentialHeightFogComponent* FC = Fog->GetComponent())
		{
			FC->SetFogDensity(0.0022f);
			FC->SetFogHeightFalloff(0.45f);
		}
	}
	if (AActor* PPActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity))
	{
		PPActor->SetActorLabel(TEXT("PostProcess_BotanicalGarden"));
		USceneComponent* PPRoot = NewObject<USceneComponent>(PPActor, TEXT("Root"));
		PPRoot->SetMobility(EComponentMobility::Static);
		PPActor->SetRootComponent(PPRoot);
		PPActor->AddInstanceComponent(PPRoot);
		PPRoot->RegisterComponent();

		UPostProcessComponent* PPC = NewObject<UPostProcessComponent>(PPActor, TEXT("UnboundPostProcess"));
		PPC->bUnbound = true;
		PPC->Settings.bOverride_AutoExposureMethod = true;
		PPC->Settings.AutoExposureMethod = AEM_Histogram;
		PPC->Settings.bOverride_AutoExposureBias = true;
		PPC->Settings.AutoExposureBias = 0.0f;
		PPC->Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		PPC->Settings.AutoExposureApplyPhysicalCameraExposure = false;
		PPC->Settings.bOverride_BloomIntensity = true;
		PPC->Settings.BloomIntensity = 0.45f;
		PPActor->AddInstanceComponent(PPC);
		PPC->SetupAttachment(PPRoot);
		PPC->RegisterComponent();
	}
	if (APlayerStart* PS = World->SpawnActor<APlayerStart>(FVector(-980.f, 0.f, 110.f), FRotator(0.f, 0.f, 0.f)))
	{
		PS->SetActorLabel(TEXT("PlayerStart_FlowerGarden"));
	}

	// 5. Build clean botanical garden architectural materials & StaticMeshes
	UMaterial* LawnMat    = CreateOrUpdateGardenSurfaceMaterial(MatFolder, TEXT("M_PFT_GardenLawn"),    FLinearColor(0.048f, 0.125f, 0.026f), FLinearColor(0.088f, 0.175f, 0.038f), 0.78f, 0.90f, 0.18f, 0.0045f, false);
	UMaterial* StoneMat   = CreateOrUpdateGardenSurfaceMaterial(MatFolder, TEXT("M_PFT_GardenStone"),   FLinearColor(0.38f, 0.35f, 0.30f),    FLinearColor(0.49f, 0.45f, 0.39f),    0.72f, 0.86f, 0.28f, 0.012f,  false);
	UMaterial* SoilMat    = CreateOrUpdateGardenSurfaceMaterial(MatFolder, TEXT("M_PFT_GardenSoil"),    FLinearColor(0.055f, 0.036f, 0.022f), FLinearColor(0.088f, 0.058f, 0.034f), 0.86f, 0.95f, 0.16f, 0.025f,  false);
	UMaterial* BasaltMat  = CreateOrUpdateGardenSurfaceMaterial(MatFolder, TEXT("M_PFT_SpiritBasalt"),  FLinearColor(0.038f, 0.044f, 0.054f), FLinearColor(0.068f, 0.082f, 0.098f), 0.34f, 0.52f, 0.52f, 0.010f,  false);
	UMaterial* WaterMat   = CreateOrUpdateGardenSurfaceMaterial(MatFolder, TEXT("M_PFT_LotusPondWater"),FLinearColor(0.012f, 0.046f, 0.044f), FLinearColor(0.022f, 0.074f, 0.070f), 0.04f, 0.06f, 0.76f, 0.018f,  true);

	auto SpawnProp = [&](const FString& Label, UStaticMesh* SM, const FVector& Loc, const FRotator& Rot = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector, bool bEnableCollision = true)
	{
		if (!SM) return;
		if (AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(Loc, Rot))
		{
			A->SetActorLabel(Label);
			A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Static);
			A->GetStaticMeshComponent()->SetStaticMesh(SM);
			if (!bEnableCollision)
			{
				A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			A->SetActorScale3D(Scale);
		}
	};

	// Rolling 80m x 80m botanical meadow lawn (flat courtyard |X|<15m, |Y|<10m, gently rising lush hills outside!)
	UStaticMesh* LawnMesh = nullptr;
	{
		TArray<FVector3f> P, N;
		TArray<FVector2f> UV;
		TArray<uint32> Idx;
		constexpr int32 Grid = 48;
		constexpr float Half = 4000.f;
		auto SampleLawnZ = [](float X, float Y) -> float
		{
			const float Dist = FMath::Max(FMath::Abs(X) - 1450.f, FMath::Abs(Y) - 950.f);
			const float HillT = FMath::SmoothStep(0.f, 2200.f, Dist);
			const float Wave = 0.5f + 0.5f * FMath::Sin(X * 0.0014f) * FMath::Cos(Y * 0.0016f);
			return HillT * (140.f + 220.f * Wave);
		};
		for (int32 iy = 0; iy <= Grid; ++iy)
		{
			for (int32 ix = 0; ix <= Grid; ++ix)
			{
				const float fx = static_cast<float>(ix) / static_cast<float>(Grid);
				const float fy = static_cast<float>(iy) / static_cast<float>(Grid);
				const float X = FMath::Lerp(-Half, Half, fx);
				const float Y = FMath::Lerp(-Half, Half, fy);
				const float Z = SampleLawnZ(X, Y);
				const float dX = (SampleLawnZ(X + 20.f, Y) - SampleLawnZ(X - 20.f, Y)) / 40.f;
				const float dY = (SampleLawnZ(X, Y + 20.f) - SampleLawnZ(X, Y - 20.f)) / 40.f;
				P.Add({X, Y, Z});
				N.Add(FVector3f(-dX, -dY, 1.f).GetSafeNormal());
				UV.Add({fx * 20.f, fy * 20.f});
			}
		}
		const int32 Stride = Grid + 1;
		for (int32 iy = 0; iy < Grid; ++iy)
		{
			for (int32 ix = 0; ix < Grid; ++ix)
			{
				const uint32 A = iy * Stride + ix;
				Idx.Add(A); Idx.Add(A + 1); Idx.Add(A + Stride);
				Idx.Add(A + 1); Idx.Add(A + Stride + 1); Idx.Add(A + Stride);
			}
		}
		LawnMesh = BuildSimpleGardenMesh(PropFolder, TEXT("SM_GardenLawn"), P, N, UV, Idx, LawnMat);
		SpawnProp(TEXT("Garden_MeadowLawn"), LawnMesh, FVector::ZeroVector);
	}

	// Central stone promenade walkway
	{
		TArray<FVector3f> P, N; TArray<FVector2f> UV; TArray<uint32> Idx;
		AppendBoxGeometry(P, N, UV, Idx, {-1150.f, -135.f, -5.f}, {920.f, 135.f, 3.f});
		UStaticMesh* WalkSM = BuildSimpleGardenMesh(PropFolder, TEXT("SM_GardenWalkway"), P, N, UV, Idx, StoneMat);
		SpawnProp(TEXT("Garden_PromenadeWalkway"), WalkSM, FVector::ZeroVector);
	}

	// Planter Bed Stone Frame & Dark Soil Cushion (reused across all 13 terrestrial beds!)
	UStaticMesh* BedStoneSM = nullptr;
	UStaticMesh* BedSoilSM = nullptr;
	{
		TArray<FVector3f> P, N; TArray<FVector2f> UV; TArray<uint32> Idx;
		AppendBoxGeometry(P, N, UV, Idx, {-86.f, -86.f, -4.f}, {86.f, 86.f, 18.f});
		BedStoneSM = BuildSimpleGardenMesh(PropFolder, TEXT("SM_FlowerBedStoneFrame"), P, N, UV, Idx, StoneMat);

		P.Reset(); N.Reset(); UV.Reset(); Idx.Reset();
		AppendBoxGeometry(P, N, UV, Idx, {-76.f, -76.f, 15.f}, {76.f, 76.f, 22.f});
		BedSoilSM = BuildSimpleGardenMesh(PropFolder, TEXT("SM_FlowerBedSoil"), P, N, UV, Idx, SoilMat);
	}

	// Tranquil Reflective Lotus Pond at (-120, 0)
	{
		TArray<FVector3f> P, N; TArray<FVector2f> UV; TArray<uint32> Idx;
		AppendDiscGeometry(P, N, UV, Idx, 185.f, 212.f, -6.f, 20.f, 40);
		UStaticMesh* RimSM = BuildSimpleGardenMesh(PropFolder, TEXT("SM_LotusPondRim"), P, N, UV, Idx, StoneMat);
		SpawnProp(TEXT("Garden_LotusPondRim"), RimSM, FVector(-120.f, 0.f, 0.f));

		P.Reset(); N.Reset(); UV.Reset(); Idx.Reset();
		AppendDiscGeometry(P, N, UV, Idx, 0.f, 188.f, 0.f, 11.f, 40);
		UStaticMesh* WaterSM = BuildSimpleGardenMesh(PropFolder, TEXT("SM_LotusPondWater"), P, N, UV, Idx, WaterMat);
		SpawnProp(TEXT("Garden_LotusPondWater"), WaterSM, FVector(-120.f, 0.f, 0.f));
	}

	// Elevated Dark Basalt Xianxia Spirit Flower Sanctuary Alcove at (X = +1120, Y = 0)
	{
		TArray<FVector3f> P, N; TArray<FVector2f> UV; TArray<uint32> Idx;
		// Two-step dark obsidian sanctuary terrace + carved backdrop shrine screen (frames glowing Spirit Flowers!)
		AppendBoxGeometry(P, N, UV, Idx, {-260.f, -430.f, -6.f}, {260.f, 430.f, 26.f});
		AppendBoxGeometry(P, N, UV, Idx, {-185.f, -380.f, 26.f}, {225.f, 380.f, 52.f});
		// Carved dark backdrop wall & flanking pillars behind the 3 Spirit Flowers for dramatic luminous contrast!
		AppendBoxGeometry(P, N, UV, Idx, {185.f, -365.f, 52.f}, {220.f, 365.f, 310.f});
		AppendBoxGeometry(P, N, UV, Idx, {155.f, -380.f, 52.f}, {225.f, -330.f, 335.f});
		AppendBoxGeometry(P, N, UV, Idx, {155.f,  330.f, 52.f}, {225.f,  380.f, 335.f});
		AppendBoxGeometry(P, N, UV, Idx, {160.f, -125.f, 52.f}, {222.f, -95.f,  325.f});
		AppendBoxGeometry(P, N, UV, Idx, {160.f,   95.f, 52.f}, {222.f,  125.f, 325.f});
		UStaticMesh* SanctSM = BuildSimpleGardenMesh(PropFolder, TEXT("SM_SpiritSanctuaryDais"), P, N, UV, Idx, BasaltMat);
		SpawnProp(TEXT("Garden_SpiritSanctuaryDais"), SanctSM, FVector(1120.f, 0.f, 0.f));

		// Upper jade reflection basin for NinePetalSpiritLotus!
		P.Reset(); N.Reset(); UV.Reset(); Idx.Reset();
		AppendDiscGeometry(P, N, UV, Idx, 92.f, 108.f, 52.f, 66.f, 32);
		UStaticMesh* BasinRim = BuildSimpleGardenMesh(PropFolder, TEXT("SM_SpiritBasinRim"), P, N, UV, Idx, BasaltMat);
		SpawnProp(TEXT("Garden_SpiritBasinRim"), BasinRim, FVector(1120.f, 0.f, 0.f));

		P.Reset(); N.Reset(); UV.Reset(); Idx.Reset();
		AppendDiscGeometry(P, N, UV, Idx, 0.f, 94.f, 52.f, 61.f, 32);
		UStaticMesh* BasinWater = BuildSimpleGardenMesh(PropFolder, TEXT("SM_SpiritBasinWater"), P, N, UV, Idx, WaterMat);
		SpawnProp(TEXT("Garden_SpiritBasinWater"), BasinWater, FVector(1120.f, 0.f, 0.f));
	}

	// 6. Spawn a single clean HISM container actor for all garden bed patches + outer wildflower meadow!
	AActor* FlowerBedContainer = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
	FlowerBedContainer->SetActorLabel(TEXT("ShowcaseFlowers_GardenHISM"));
	USceneComponent* HISMRoot = NewObject<USceneComponent>(FlowerBedContainer, TEXT("Root"));
	HISMRoot->SetMobility(EComponentMobility::Static);
	FlowerBedContainer->SetRootComponent(HISMRoot);
	FlowerBedContainer->AddInstanceComponent(HISMRoot);
	HISMRoot->RegisterComponent();

	auto MakeFlowerHISM = [&](const FString& CompName, UStaticMesh* SM) -> UHierarchicalInstancedStaticMeshComponent*
	{
		if (!SM) return nullptr;
		auto* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(FlowerBedContainer, *CompName);
		H->SetStaticMesh(SM);
		H->SetMobility(EComponentMobility::Static);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetCastShadow(true);
		H->WorldPositionOffsetDisableDistance = 3800;
		H->InstanceStartCullDistance = 6500;
		H->InstanceEndCullDistance = 8500;
		FlowerBedContainer->AddInstanceComponent(H);
		H->SetupAttachment(HISMRoot);
		H->RegisterComponent();
		return H;
	};

	// Populate Lotus Pond (Lotus: Hero + 8 floating pond clumps!)
	{
		const FBakedSpeciesEntry& LotusE = AllSpecies[static_cast<int32>(PFT::EFlowerSpeciesPreset::Lotus)];
		SpawnProp(TEXT("Hero_Lotus"), LotusE.HeroMesh, FVector(-120.f, 0.f, 2.f), FRotator(0.f, 18.f, 0.f), FVector(1.32f), false);
		SpawnProp(TEXT("Bud_Lotus"),  LotusE.BudMesh,  FVector(-165.f, -52.f, 2.f), FRotator(0.f, 110.f, 0.f), FVector(1.12f), false);
		if (auto* H = MakeFlowerHISM(TEXT("HISM_PondLotus"), LotusE.ClumpMesh))
		{
			PFT::Rng R(10101ULL);
			for (int32 k = 0; k < 7; ++k)
			{
				const float Ang = static_cast<float>(k) * (UE_TWO_PI / 7.f) + R.NextRange(-0.25f, 0.25f);
				const float Dist = R.NextRange(68.f, 136.f);
				const FVector Pos(-120.f + FMath::Cos(Ang) * Dist, FMath::Sin(Ang) * Dist, 1.f);
				H->AddInstance(FTransform(FRotator(0.f, R.NextRange(0.f, 360.f), 0.f), Pos, FVector(R.NextRange(0.85f, 1.18f))), true);
			}
		}
	}

	// Populate 13 Terrestrial Botanical Garden Beds (South Row = 7 beds, North Row = 6 beds -> all remaining 13 realistic/Eastern flowers!)
	struct FBedPlacement
	{
		PFT::EFlowerSpeciesPreset Preset;
		FVector BedCenter;
		float FacingYaw;
		float HeroScale;
	};
	const TArray<FBedPlacement> Beds = {
		// South Row (Y = -360, facing +Y toward central walkway)
		{PFT::EFlowerSpeciesPreset::Tulip,           {-570.f, -360.f, 0.f},  90.f, 1.35f},
		{PFT::EFlowerSpeciesPreset::Rose,            {-380.f, -360.f, 0.f},  90.f, 1.35f},
		{PFT::EFlowerSpeciesPreset::Peony,           {-190.f, -360.f, 0.f},  90.f, 1.30f},
		{PFT::EFlowerSpeciesPreset::Poppy,           {   0.f, -360.f, 0.f},  90.f, 1.30f},
		{PFT::EFlowerSpeciesPreset::Daisy,           { 190.f, -360.f, 0.f},  90.f, 1.30f},
		{PFT::EFlowerSpeciesPreset::MorningGlory,    { 380.f, -360.f, 0.f},  90.f, 1.30f},
		{PFT::EFlowerSpeciesPreset::SpiderLily,      { 570.f, -360.f, 0.f},  90.f, 1.32f},
		// North Row (Y = +360, facing -Y toward central walkway)
		{PFT::EFlowerSpeciesPreset::LilyOfTheValley, {-475.f,  360.f, 0.f}, -90.f, 1.45f},
		{PFT::EFlowerSpeciesPreset::Orchid,          {-285.f,  360.f, 0.f}, -90.f, 1.30f},
		{PFT::EFlowerSpeciesPreset::Lily,            { -95.f,  360.f, 0.f}, -90.f, 1.25f},
		{PFT::EFlowerSpeciesPreset::Lavender,        {  95.f,  360.f, 0.f}, -90.f, 1.25f},
		{PFT::EFlowerSpeciesPreset::Hydrangea,       { 285.f,  360.f, 0.f}, -90.f, 1.25f},
		{PFT::EFlowerSpeciesPreset::Sunflower,       { 475.f,  360.f, 0.f}, -90.f, 1.05f},
	};

	PFT::Rng BedRng(20261229ULL);
	for (const FBedPlacement& B : Beds)
	{
		const FBakedSpeciesEntry& E = AllSpecies[static_cast<int32>(B.Preset)];
		const FString SName = ANSI_TO_TCHAR(PFT::GetFlowerPresetName(B.Preset));

		SpawnProp(FString::Printf(TEXT("BedFrame_%s"), *SName), BedStoneSM, B.BedCenter);
		SpawnProp(FString::Printf(TEXT("BedSoil_%s"),  *SName), BedSoilSM,  B.BedCenter);

		const float FrontDirY = (B.BedCenter.Y < 0.f) ? 1.f : -1.f;
		const FVector SoilBase(B.BedCenter.X, B.BedCenter.Y, 21.f);

		// Hero specimen front-center + Bud specimen slightly off-side (NoCollision -> zero MapCheck warnings!)
		SpawnProp(FString::Printf(TEXT("Hero_%s"), *SName), E.HeroMesh,
			SoilBase + FVector(-14.f, FrontDirY * 26.f, 0.f), FRotator(0.f, B.FacingYaw, 0.f), FVector(B.HeroScale), false);
		SpawnProp(FString::Printf(TEXT("Bud_%s"), *SName), E.BudMesh,
			SoilBase + FVector(34.f, FrontDirY * 32.f, 0.f), FRotator(0.f, B.FacingYaw + 32.f, 0.f), FVector(B.HeroScale * 0.92f), false);

		// Lush garden-bed patch behind hero specimen via HISM!
		if (auto* H = MakeFlowerHISM(FString::Printf(TEXT("HISM_Bed_%s"), *SName), E.ClumpMesh))
		{
			const int32 PatchCount = (B.Preset == PFT::EFlowerSpeciesPreset::Sunflower) ? 5 : 9;
			for (int32 k = 0; k < PatchCount; ++k)
			{
				const float XOff = BedRng.NextRange(-56.f, 56.f);
				const float YOff = -FrontDirY * BedRng.NextRange(0.f, 52.f) + BedRng.NextRange(-12.f, 12.f);
				const float Sc = BedRng.NextRange(0.76f, 1.12f) * ((B.Preset == PFT::EFlowerSpeciesPreset::Sunflower) ? 0.92f : 1.0f);
				H->AddInstance(FTransform(
					FRotator(BedRng.NextRange(-4.f, 4.f), BedRng.NextRange(0.f, 360.f), BedRng.NextRange(-4.f, 4.f)),
					SoilBase + FVector(XOff, YOff, 0.f),
					FVector(Sc)), true);
			}
		}
	}

	// 7. Populate the 3 Xianxia Luminous Spirit Flowers on the Dark Basalt Sanctuary Dais (X = 1120)
	struct FSpiritPlacement
	{
		PFT::EFlowerSpeciesPreset Preset;
		FVector CenterPos;
		FLinearColor AccentLightColor;
		float HeroScale;
	};
	const TArray<FSpiritPlacement> SpiritSpots = {
		{PFT::EFlowerSpeciesPreset::StarlightSpiritOrchid, {1115.f, -235.f, 52.f}, FLinearColor(0.32f, 0.78f, 1.00f), 1.48f},
		{PFT::EFlowerSpeciesPreset::NinePetalSpiritLotus,  {1120.f,    0.f, 54.f}, FLinearColor(1.00f, 0.78f, 0.28f), 1.55f},
		{PFT::EFlowerSpeciesPreset::NetherworldSpiritLily, {1115.f,  235.f, 52.f}, FLinearColor(1.00f, 0.26f, 0.56f), 1.48f},
	};
	for (const FSpiritPlacement& SP : SpiritSpots)
	{
		const FBakedSpeciesEntry& E = AllSpecies[static_cast<int32>(SP.Preset)];
		const FString SName = ANSI_TO_TCHAR(PFT::GetFlowerPresetName(SP.Preset));

		SpawnProp(FString::Printf(TEXT("SpiritHero_%s"), *SName), E.HeroMesh, SP.CenterPos, FRotator(0.f, 180.f, 0.f), FVector(SP.HeroScale), false);
		if (auto* H = MakeFlowerHISM(FString::Printf(TEXT("HISM_Spirit_%s"), *SName), E.ClumpMesh))
		{
			for (int32 k = 0; k < 5; ++k)
			{
				const float Ang = static_cast<float>(k) * (UE_TWO_PI / 5.f) + 0.35f;
				const float Rad = (SP.Preset == PFT::EFlowerSpeciesPreset::NinePetalSpiritLotus) ? 58.f : 62.f;
				const FVector Pos = SP.CenterPos + FVector(FMath::Cos(Ang) * Rad, FMath::Sin(Ang) * Rad, 0.f);
				H->AddInstance(FTransform(FRotator(0.f, BedRng.NextRange(0.f, 360.f), 0.f), Pos, FVector(BedRng.NextRange(0.88f, 1.18f))), true);
			}
		}

		// Subtle soft sanctuary accent light to kiss the basalt alcove & water with ethereal spirit glow!
		if (APointLight* PL = World->SpawnActor<APointLight>(SP.CenterPos + FVector(-25.f, 0.f, 105.f), FRotator::ZeroRotator))
		{
			PL->SetActorLabel(FString::Printf(TEXT("SpiritGlow_%s"), *SName));
			if (UPointLightComponent* PLC = Cast<UPointLightComponent>(PL->GetLightComponent()))
			{
				PLC->SetIntensity(1200.f);
				PLC->SetAttenuationRadius(360.f);
				PLC->SetLightColor(SP.AccentLightColor);
				PLC->SetCastShadows(false);
			}
		}
	}

	// 8. Scatter lush outer meadow wildflower sea (Daisy, Poppy, Lavender, Tulip clumps via zero-tick HISM!)
	const PFT::EFlowerSpeciesPreset MeadowPresets[4] = {
		PFT::EFlowerSpeciesPreset::Daisy,
		PFT::EFlowerSpeciesPreset::Poppy,
		PFT::EFlowerSpeciesPreset::Lavender,
		PFT::EFlowerSpeciesPreset::Tulip
	};
	for (int32 m = 0; m < 4; ++m)
	{
		const FBakedSpeciesEntry& E = AllSpecies[static_cast<int32>(MeadowPresets[m])];
		const FString SName = ANSI_TO_TCHAR(PFT::GetFlowerPresetName(MeadowPresets[m]));
		if (auto* H = MakeFlowerHISM(FString::Printf(TEXT("HISM_MeadowSea_%s"), *SName), E.ClumpMesh))
		{
			PFT::Rng MRng(90001ULL + static_cast<uint64>(m) * 7717ULL);
			for (int32 k = 0; k < 140; ++k)
			{
				const float Ang = MRng.NextRange(0.f, UE_TWO_PI);
				const float RDist = MRng.NextRange(860.f, 2200.f);
				const float X = FMath::Cos(Ang) * RDist;
				const float Y = FMath::Sin(Ang) * RDist;
				// Keep clear of central walkway, lotus pond & basalt sanctuary!
				if (FMath::Abs(Y) < 540.f && X > -1150.f && X < 1450.f) continue;

				const float DistH = FMath::Max(FMath::Abs(X) - 1450.f, FMath::Abs(Y) - 950.f);
				const float HillT = FMath::SmoothStep(0.f, 2200.f, DistH);
				const float Wave = 0.5f + 0.5f * FMath::Sin(X * 0.0014f) * FMath::Cos(Y * 0.0016f);
				const float Z = HillT * (140.f + 220.f * Wave);

				const float Sc = MRng.NextRange(0.85f, 1.35f);
				H->AddInstance(FTransform(FRotator(0.f, MRng.NextRange(0.f, 360.f), 0.f), FVector(X, Y, Z - 1.f), FVector(Sc)), true);
			}
		}
	}

	UE_LOG(LogProceduralTreeEditor, Log,
		TEXT("Built Botanical & Spirit Flower Showcase Garden: 14 Realistic/Eastern species + 3 Xianxia Spirit Flowers (17 presets, 0 alpha overdraw!)."));
	return true;
}
