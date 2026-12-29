#include "Benchmark/GroundEcologyBuilder.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Baking/TreeAssetFactory.h"
#include "Climate/ClimateSeasonSubsystem.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformFileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Interfaces/IPluginManager.h"
#include "Landscape.h"
#include "LandscapeGrassType.h"
#include "LandscapeInfo.h"
#include "Materials/MaterialExpressionLandscapeGrassOutput.h"
#include "ProceduralMeshComponent.h"
#include "VT/RuntimeVirtualTexture.h"
#include "Materials/MaterialExpressionRuntimeVirtualTextureSample.h"
#include "Materials/MaterialExpressionRuntimeVirtualTextureOutput.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPerInstanceRandom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTwoSidedSign.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialParameterCollection.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ProceduralTreeEditorModule.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace
{
	template <typename TAsset>
	TAsset* FindOrCreateGroundAsset(const FString& Folder, const FString& Name)
	{
		const FString FullPkg = Folder / Name;
		UPackage* Pkg = CreatePackage(*FullPkg);
		if (!Pkg) return nullptr;
		Pkg->FullyLoad();
		if (TAsset* Existing = FindObject<TAsset>(Pkg, *Name))
		{
			return Existing;
		}
		TAsset* Obj = NewObject<TAsset>(Pkg, *Name, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Obj);
		return Obj;
	}

	bool SaveGroundAsset(UObject* Asset)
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

	bool LoadPluginGroundPNG(const FString& RelPath, int32& OutW, int32& OutH, TArray<uint8>& OutRGBA)
	{
		TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("ProceduralFoliageTree"));
		if (!Plugin.IsValid()) return false;
		const FString FullPath = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources"), RelPath);
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *FullPath) || Bytes.IsEmpty()) return false;
		IImageWrapperModule& ImgMod = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		const EImageFormat Fmt = ImgMod.DetectImageFormat(Bytes.GetData(), Bytes.Num());
		if (Fmt == EImageFormat::Invalid) return false;
		TSharedPtr<IImageWrapper> Wrap = ImgMod.CreateImageWrapper(Fmt);
		if (!Wrap.IsValid() || !Wrap->SetCompressed(Bytes.GetData(), Bytes.Num())) return false;
		if (!Wrap->GetRaw(ERGBFormat::RGBA, 8, OutRGBA) || OutRGBA.IsEmpty()) return false;
		OutW = Wrap->GetWidth();
		OutH = Wrap->GetHeight();
		return (OutW > 0 && OutH > 0 && OutRGBA.Num() == OutW * OutH * 4);
	}

	UTexture2D* SaveBGRA8Texture(
		const FString& Folder,
		const FString& Name,
		int32 W,
		int32 H,
		const TArray<uint8>& RGBA,
		bool bSRGB,
		TextureCompressionSettings Compression,
		TextureAddress Addr)
	{
		if (W <= 0 || H <= 0 || RGBA.Num() != W * H * 4) return nullptr;
		UTexture2D* Tex = FindOrCreateGroundAsset<UTexture2D>(Folder, Name);
		if (!Tex) return nullptr;
		TArray<uint8> BGRA;
		BGRA.SetNumUninitialized(W * H * 4);
		for (int32 i = 0; i < W * H; ++i)
		{
			const int32 B = i * 4;
			BGRA[B + 0] = RGBA[B + 2];
			BGRA[B + 1] = RGBA[B + 1];
			BGRA[B + 2] = RGBA[B + 0];
			BGRA[B + 3] = RGBA[B + 3];
		}
		Tex->PreEditChange(nullptr);
		Tex->SRGB = bSRGB;
		Tex->CompressionSettings = Compression;
		Tex->AddressX = Addr;
		Tex->AddressY = Addr;
		Tex->MipGenSettings = TMGS_FromTextureGroup;
		Tex->Source.Init(W, H, 1, 1, TSF_BGRA8, BGRA.GetData());
		Tex->UpdateResource();
		Tex->PostEditChange();
		SaveGroundAsset(Tex);
		return Tex;
	}

	UTexture2D* LoadAndSaveGroundTex(
		const FString& TexFolder,
		const FString& AssetName,
		const FString& RelPng,
		bool bSRGB,
		TextureCompressionSettings Compression,
		TextureAddress Addr)
	{
		int32 W = 0, H = 0;
		TArray<uint8> RGBA;
		if (!LoadPluginGroundPNG(RelPng, W, H, RGBA))
		{
			UE_LOG(LogProceduralTreeEditor, Warning, TEXT("GroundEcology: missing PNG '%s'"), *RelPng);
			return nullptr;
		}
		return SaveBGRA8Texture(TexFolder, AssetName, W, H, RGBA, bSRGB, Compression, Addr);
	}

	template <typename TExpr>
	TExpr* AddMExpr(UMaterial* Mat, int32 X, int32 Y)
	{
		TExpr* E = NewObject<TExpr>(Mat);
		E->MaterialExpressionEditorX = X;
		E->MaterialExpressionEditorY = Y;
		Mat->GetExpressionCollection().AddExpression(E);
		return E;
	}

	void AddCIn(UMaterialExpressionCustom* C, const TCHAR* Name, UMaterialExpression* Src, int32 OutIdx = 0)
	{
		FCustomInput& In = C->Inputs.AddDefaulted_GetRef();
		In.InputName = Name;
		In.Input.Connect(OutIdx, Src);
	}

	UMaterialExpressionCollectionParameter* AddMPC(UMaterial* Mat, UMaterialParameterCollection* MPC, FName Name, int32 X, int32 Y)
	{
		auto* Node = AddMExpr<UMaterialExpressionCollectionParameter>(Mat, X, Y);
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

	UMaterialExpressionScalarParameter* AddScalarP(UMaterial* Mat, FName Name, float DefaultVal, int32 X, int32 Y)
	{
		auto* P = AddMExpr<UMaterialExpressionScalarParameter>(Mat, X, Y);
		P->ParameterName = Name;
		P->DefaultValue = DefaultVal;
		return P;
	}

	UMaterialExpressionVectorParameter* AddVectorP(UMaterial* Mat, FName Name, FLinearColor DefaultVal, int32 X, int32 Y)
	{
		auto* P = AddMExpr<UMaterialExpressionVectorParameter>(Mat, X, Y);
		P->ParameterName = Name;
		P->DefaultValue = DefaultVal;
		return P;
	}

	UMaterialExpressionTextureObjectParameter* AddTexObjP(UMaterial* Mat, FName Name, UTexture2D* DefaultTex, EMaterialSamplerType Type, int32 X, int32 Y)
	{
		auto* T = AddMExpr<UMaterialExpressionTextureObjectParameter>(Mat, X, Y);
		T->ParameterName = Name;
		T->SamplerType = Type;
		if (DefaultTex) T->Texture = DefaultTex;
		return T;
	}

	void ClearMatPins(UMaterial* Mat)
	{
		UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Expression = nullptr;
		Ed->Specular.Expression = nullptr;
		Ed->Roughness.Expression = nullptr;
		Ed->OpacityMask.Expression = nullptr;
		Ed->SubsurfaceColor.Expression = nullptr;
		Ed->Normal.Expression = nullptr;
		Ed->AmbientOcclusion.Expression = nullptr;
		Ed->WorldPositionOffset.Expression = nullptr;
		Mat->GetExpressionCollection().Empty();
	}

	struct FSimpleMeshBuilder
	{
		TArray<FVector3f> Pos;
		TArray<FVector3f> Norm;
		TArray<FVector3f> Tan;
		TArray<FVector2f> UV0;
		TArray<FVector4f> Col;
		TArray<uint32> Idx;

		int32 AddVert(const FVector3f& P, const FVector3f& N, const FVector3f& T, const FVector2f& UV, const FVector4f& C)
		{
			const int32 Id = Pos.Num();
			Pos.Add(P);
			Norm.Add(N.GetSafeNormal(1e-4f, FVector3f(0.f, 0.f, 1.f)));
			Tan.Add(T.GetSafeNormal(1e-4f, FVector3f(1.f, 0.f, 0.f)));
			UV0.Add(UV);
			Col.Add(C);
			return Id;
		}
		void AddTri(int32 A, int32 B, int32 C)
		{
			Idx.Add(A); Idx.Add(B); Idx.Add(C);
		}
		void AddQuad(int32 A, int32 B, int32 C, int32 D)
		{
			AddTri(A, B, C);
			AddTri(C, B, D);
		}
	};

	UStaticMesh* BuildStaticMeshFromSimple(
		const FString& Folder,
		const FString& Name,
		const FSimpleMeshBuilder& B,
		UMaterialInterface* Mat)
	{
		if (B.Pos.IsEmpty() || B.Idx.IsEmpty() || (B.Idx.Num() % 3) != 0) return nullptr;
		UStaticMesh* SM = FindOrCreateGroundAsset<UStaticMesh>(Folder, Name);
		if (!SM) return nullptr;

		FMeshDescription Desc;
		FStaticMeshAttributes Attr(Desc);
		Attr.Register();
		auto VPos = Attr.GetVertexPositions();
		auto VINorm = Attr.GetVertexInstanceNormals();
		auto VITan = Attr.GetVertexInstanceTangents();
		auto VIBin = Attr.GetVertexInstanceBinormalSigns();
		auto VICol = Attr.GetVertexInstanceColors();
		auto VIUV = Attr.GetVertexInstanceUVs();
		VIUV.SetNumChannels(1);

		const FPolygonGroupID PG = Desc.CreatePolygonGroup();
		Attr.GetPolygonGroupMaterialSlotNames()[PG] = TEXT("GroundMat");

		TArray<FVertexID> VIds;
		VIds.SetNumUninitialized(B.Pos.Num());
		for (int32 i = 0; i < B.Pos.Num(); ++i)
		{
			const FVertexID Vid = Desc.CreateVertex();
			VPos[Vid] = B.Pos[i];
			VIds[i] = Vid;
		}
		for (int32 t = 0; t < B.Idx.Num(); t += 3)
		{
			const int32 I0 = B.Idx[t], I1 = B.Idx[t + 1], I2 = B.Idx[t + 2];
			if (I0 == I1 || I1 == I2 || I0 == I2) continue;
			TArray<FVertexInstanceID> TriVI;
			TriVI.SetNumUninitialized(3);
			const int32 Arr[3] = {I0, I1, I2};
			for (int32 k = 0; k < 3; ++k)
			{
				const int32 vi = Arr[k];
				const FVertexInstanceID Inst = Desc.CreateVertexInstance(VIds[vi]);
				VINorm[Inst] = B.Norm[vi];
				VITan[Inst] = B.Tan[vi];
				VIBin[Inst] = 1.0f;
				VICol[Inst] = B.Col[vi];
				VIUV.Set(Inst, 0, B.UV0[vi]);
				TriVI[k] = Inst;
			}
			Desc.CreatePolygon(PG, TriVI);
		}

		SM->PreEditChange(nullptr);
		SM->GetStaticMaterials().Reset();
		SM->GetStaticMaterials().Add(FStaticMaterial(Mat, TEXT("GroundMat")));
		FMeshNaniteSettings NaniteSettings = SM->GetNaniteSettings();
		NaniteSettings.bEnabled = false;
		SM->SetNaniteSettings(NaniteSettings);
		SM->SetNumSourceModels(1);
		FStaticMeshSourceModel& Src = SM->GetSourceModel(0);
		Src.BuildSettings.bRecomputeNormals = false;
		Src.BuildSettings.bRecomputeTangents = false;
		Src.BuildSettings.bRemoveDegenerates = true;
		Src.BuildSettings.bGenerateLightmapUVs = false;
		FMeshSectionInfo Info(0);
		Info.bCastShadow = true;
		Info.bEnableCollision = false;
		SM->GetSectionInfoMap().Set(0, 0, Info);

		UStaticMesh::FBuildMeshDescriptionsParams P;
		P.bBuildSimpleCollision = false;
		P.bFastBuild = true;
		P.bMarkPackageDirty = true;
		SM->BuildFromMeshDescriptions(TArray<const FMeshDescription*>{&Desc}, P);
		SM->PostEditChange();
		SaveGroundAsset(SM);
		return SM;
	}

	/** Curved crossed grass/wildflower tuft mesh (Z=0 anchored, upward-biased normals for velvet-smooth turf blend!) */
	UStaticMesh* BuildCrossedTuftMesh(
		const FString& Folder,
		const FString& Name,
		int32 NumCards,
		float WidthCm,
		float HeightCm,
		float ArchBendCm,
		float UpNormalBias,
		UMaterialInterface* Mat)
	{
		FSimpleMeshBuilder B;
		for (int32 c = 0; c < NumCards; ++c)
		{
			const float Yaw = (static_cast<float>(c) / static_cast<float>(NumCards)) * PI + (c * 0.27f);
			const float Hash = static_cast<float>(c) / static_cast<float>(FMath::Max(1, NumCards));
			const FVector3f Side(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.0f);
			const FVector3f Fwd(-FMath::Sin(Yaw), FMath::Cos(Yaw), 0.0f);
			const float CardW = WidthCm * (0.90f + 0.20f * FMath::Abs(FMath::Sin(c * 2.13f)));
			const float CardH = HeightCm * (0.86f + 0.28f * FMath::Abs(FMath::Cos(c * 1.77f)));
			const float BendSign = (c % 2 == 0) ? 1.0f : -1.0f;
			const FVector3f CenterOff = Fwd * (BendSign * WidthCm * 0.06f);

			const int32 Base = B.Pos.Num();
			constexpr int32 Rows = 3;
			for (int32 r = 0; r <= Rows; ++r)
			{
				const float t = static_cast<float>(r) / static_cast<float>(Rows);
				const float z = t * CardH - 1.5f; // Sink base 1.5cm below soil so slopes never float
				const float Arch = t * t * ArchBendCm * BendSign;
				const float Taper = (t < 0.5f) ? 1.0f : FMath::Lerp(1.0f, 0.25f, (t - 0.5f) * 2.0f); // Tight hull cuts overdraw!
				const FVector3f RowC = CenterOff + Fwd * Arch + FVector3f(0.0f, 0.0f, z);
				const FVector3f CardN = FMath::Lerp(Fwd * BendSign, FVector3f(0.0f, 0.0f, 1.0f), UpNormalBias).GetSafeNormal();
				const float VCoord = 1.0f - t * 0.98f; // V=1 base -> V=0.02 tip
				B.AddVert(RowC - Side * (CardW * 0.5f * Taper), CardN, Side, FVector2f(0.02f, VCoord), FVector4f(t, Hash, 0.0f, 1.0f));
				B.AddVert(RowC,                                 (CardN + FVector3f(0,0,0.2f)).GetSafeNormal(), Side, FVector2f(0.50f, VCoord), FVector4f(t, Hash, 0.0f, 1.0f));
				B.AddVert(RowC + Side * (CardW * 0.5f * Taper), CardN, Side, FVector2f(0.98f, VCoord), FVector4f(t, Hash, 0.0f, 1.0f));
			}
			for (int32 r = 0; r < Rows; ++r)
			{
				const int32 R0 = Base + r * 3;
				const int32 R1 = Base + (r + 1) * 3;
				B.AddQuad(R0, R0 + 1, R1, R1 + 1);
				B.AddQuad(R0 + 1, R0 + 2, R1 + 1, R1 + 2);
			}
		}
		return BuildStaticMeshFromSimple(Folder, Name, B, Mat);
	}

	/** Lush arched rosette of real-photo woodland sword fern fronds */
	UStaticMesh* BuildFernRosetteMesh(const FString& Folder, const FString& Name, UMaterialInterface* Mat)
	{
		FSimpleMeshBuilder B;
		auto AddFrond = [&](float Yaw, float Len, float Wid, float StartPitchDeg, float DroopCm, float Hash)
		{
			const FVector3f Rad(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.0f);
			const FVector3f Side(-FMath::Sin(Yaw), FMath::Cos(Yaw), 0.0f);
			const float SP = FMath::DegreesToRadians(StartPitchDeg);
			const int32 Base = B.Pos.Num();
			constexpr int32 Segs = 4;
			for (int32 s = 0; s <= Segs; ++s)
			{
				const float t = static_cast<float>(s) / static_cast<float>(Segs);
				const float RDist = FMath::Cos(SP) * t * Len;
				const float ZPos = FMath::Sin(SP) * t * Len - t * t * DroopCm - 1.0f;
				const FVector3f Spine = Rad * RDist + FVector3f(0.0f, 0.0f, ZPos);
				const float CupZ = Wid * 0.09f * FMath::Sin(t * PI);
				const float VCoord = 0.98f - t * 0.96f;
				const FVector3f UpN = FVector3f(0.0f, 0.0f, 1.0f);
				// Diamond taper to cut transparent overdraw
				const float ShapeTaper = (t < 0.25f) ? FMath::Lerp(0.3f, 1.0f, t / 0.25f) : ((t > 0.65f) ? FMath::Lerp(1.0f, 0.15f, (t - 0.65f) / 0.35f) : 1.0f);
				const float FinalW = Wid * 0.5f * ShapeTaper;
				const float UVOffset = (1.0f - ShapeTaper) * 0.48f; // Pinch UVs to match mesh taper
				B.AddVert(Spine - Side * FinalW + FVector3f(0,0,CupZ), (UpN - Side * 0.35f).GetSafeNormal(), Side, FVector2f(0.02f + UVOffset, VCoord), FVector4f(t, Hash, 0.0f, 1.0f));
				B.AddVert(Spine,                                       UpN,                                   Side, FVector2f(0.50f, VCoord), FVector4f(t, Hash, 0.0f, 1.0f));
				B.AddVert(Spine + Side * FinalW + FVector3f(0,0,CupZ), (UpN + Side * 0.35f).GetSafeNormal(), Side, FVector2f(0.98f - UVOffset, VCoord), FVector4f(t, Hash, 0.0f, 1.0f));
			}
			for (int32 s = 0; s < Segs; ++s)
			{
				const int32 R0 = Base + s * 3;
				const int32 R1 = Base + (s + 1) * 3;
				B.AddQuad(R0, R0 + 1, R1, R1 + 1);
				B.AddQuad(R0 + 1, R0 + 2, R1 + 1, R1 + 2);
			}
		};

		// Outer spreading mature whorl (7 fronds) + inner upright young whorl (4 fronds)
		for (int32 i = 0; i < 7; ++i)
		{
			const float Yaw = (i / 7.0f) * 2.0f * PI + 0.18f * FMath::Sin(i * 3.1f);
			const float Len = 58.0f + 12.0f * FMath::Sin(i * 2.3f);
			AddFrond(Yaw, Len, Len * 0.44f, 44.0f + 5.0f * FMath::Cos(i * 1.9f), 28.0f, i / 7.0f);
		}
		for (int32 i = 0; i < 4; ++i)
		{
			const float Yaw = (i / 4.0f) * 2.0f * PI + 0.42f;
			const float Len = 40.0f + 6.0f * FMath::Cos(i * 2.7f);
			AddFrond(Yaw, Len, Len * 0.44f, 68.0f, 14.0f, 0.3f + i * 0.17f);
		}
		return BuildStaticMeshFromSimple(Folder, Name, B, Mat);
	}

	/** Gently curled single fallen leaf / petal resting just above turf */
	UStaticMesh* BuildFallenLeafMesh(const FString& Folder, const FString& Name, float LenCm, float WidCm, float UMin, float UMax, UMaterialInterface* Mat)
	{
		FSimpleMeshBuilder B;
		const float HalfW = WidCm * 0.5f;
		const float HalfL = LenCm * 0.5f;
		const FVector3f NUp(0.0f, 0.0f, 1.0f);
		const FVector3f TSide(1.0f, 0.0f, 0.0f);
		const float YF[3] = {-HalfL, 0.0f, HalfL};
		const float VF[3] = {0.98f, 0.50f, 0.02f};
		const float XF[3] = {-HalfW, 0.0f, HalfW};
		const float UF[3] = {UMin, 0.5f * (UMin + UMax), UMax};
		for (int32 ry = 0; ry < 3; ++ry)
		{
			for (int32 rx = 0; rx < 3; ++rx)
			{
				const float EdgeLift = (rx != 1 ? 1.15f : 0.0f) + (ry != 1 ? 0.65f : 0.0f);
				B.AddVert(FVector3f(XF[rx], YF[ry], 1.6f + EdgeLift), NUp, TSide, FVector2f(UF[rx], VF[ry]), FVector4f(0.0f, 0.5f, 0.0f, 1.0f));
			}
		}
		for (int32 ry = 0; ry < 2; ++ry)
		{
			for (int32 rx = 0; rx < 2; ++rx)
			{
				const int32 I00 = ry * 3 + rx;
				B.AddQuad(I00, I00 + 1, I00 + 3, I00 + 4);
			}
		}
		return BuildStaticMeshFromSimple(Folder, Name, B, Mat);
	}

	/** Organic displaced mossy granite boulder or flat stepping stone slab */
	UStaticMesh* BuildBoulderMesh(const FString& Folder, const FString& Name, FVector3f ScaleCm, uint32 Seed, bool bFlatSlab, UMaterialInterface* Mat)
	{
		FSimpleMeshBuilder B;
		constexpr int32 Lat = 10;
		constexpr int32 Lon = 16;
		auto Noise3 = [&](const FVector3f& P) -> float
		{
			const float n1 = FMath::Sin(P.X * 2.1f + Seed * 0.17f) * FMath::Cos(P.Y * 2.3f - Seed * 0.11f) * FMath::Sin(P.Z * 1.9f + 1.4f);
			const float n2 = FMath::Sin(P.X * 4.7f - P.Z * 3.9f + Seed * 0.31f) * FMath::Cos(P.Y * 4.2f + 0.7f);
			return 0.65f * n1 + 0.35f * n2;
		};
		for (int32 il = 0; il <= Lat; ++il)
		{
			const float v = static_cast<float>(il) / static_cast<float>(Lat);
			const float phi = v * PI;
			for (int32 io = 0; io <= Lon; ++io)
			{
				const float u = static_cast<float>(io) / static_cast<float>(Lon);
				const float theta = u * 2.0f * PI;
				FVector3f Dir(FMath::Sin(phi) * FMath::Cos(theta), FMath::Sin(phi) * FMath::Sin(theta), FMath::Cos(phi));
				const float Disp = bFlatSlab ? (0.94f + 0.10f * Noise3(Dir)) : (0.88f + 0.22f * Noise3(Dir));
				FVector3f P(Dir.X * ScaleCm.X * Disp, Dir.Y * ScaleCm.Y * Disp, Dir.Z * ScaleCm.Z * Disp);
				if (bFlatSlab)
				{
					P.Z = FMath::Clamp(P.Z, -4.0f, 5.5f);
					if (P.Z > 3.5f) P.Z = 4.5f + 0.8f * Noise3(Dir * 2.0f);
				}
				else
				{
					P.Z = (P.Z < 0.0f) ? (P.Z * 0.45f) : P.Z; // Broad seated bottom
				}
				B.AddVert(P, Dir, FVector3f(-FMath::Sin(theta), FMath::Cos(theta), 0.0f), FVector2f(u * 2.0f, v * 2.0f), FVector4f(0.0f, 0.0f, 0.0f, 1.0f));
			}
		}
		for (int32 il = 0; il < Lat; ++il)
		{
			for (int32 io = 0; io < Lon; ++io)
			{
				const int32 I00 = il * (Lon + 1) + io;
				const int32 I10 = I00 + 1;
				const int32 I01 = I00 + (Lon + 1);
				const int32 I11 = I01 + 1;
				B.AddQuad(I00, I01, I10, I11);
			}
		}
		// Recompute smooth vertex normals from displaced triangles
		TArray<FVector3f> NAcc;
		NAcc.Init(FVector3f::ZeroVector, B.Pos.Num());
		for (int32 t = 0; t < B.Idx.Num(); t += 3)
		{
			const int32 A = B.Idx[t], C1 = B.Idx[t + 1], C2 = B.Idx[t + 2];
			const FVector3f FN = FVector3f::CrossProduct(B.Pos[C2] - B.Pos[A], B.Pos[C1] - B.Pos[A]);
			NAcc[A] += FN; NAcc[C1] += FN; NAcc[C2] += FN;
		}
		for (int32 i = 0; i < B.Norm.Num(); ++i)
		{
			B.Norm[i] = NAcc[i].GetSafeNormal(1e-4f, FVector3f(0.f, 0.f, 1.f));
		}
		return BuildStaticMeshFromSimple(Folder, Name, B, Mat);
	}

	float Hash2D(int32 X, int32 Y, uint32 Seed)
	{
		uint32 H = static_cast<uint32>(X) * 374761393u + static_cast<uint32>(Y) * 668265263u + Seed * 1442695041u;
		H = (H ^ (H >> 13)) * 1274126177u;
		H = H ^ (H >> 16);
		return static_cast<float>(H & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
	}

	float SmoothNoise2D(float X, float Y, uint32 Seed)
	{
		const int32 IX = FMath::FloorToInt(X), IY = FMath::FloorToInt(Y);
		const float FX = X - IX, FY = Y - IY;
		const float UX = FX * FX * (3.0f - 2.0f * FX);
		const float UY = FY * FY * (3.0f - 2.0f * FY);
		const float n00 = Hash2D(IX, IY, Seed);
		const float n10 = Hash2D(IX + 1, IY, Seed);
		const float n01 = Hash2D(IX, IY + 1, Seed);
		const float n11 = Hash2D(IX + 1, IY + 1, Seed);
		return FMath::Lerp(FMath::Lerp(n00, n10, UX), FMath::Lerp(n01, n11, UX), UY);
	}

	UMaterial* CreateMeadowMasterMaterial(
		const FString& MatFolder,
		UMaterialParameterCollection* MPC,
		UTexture2D* GrassAlb, UTexture2D* GrassNrm, UTexture2D* GrassORM,
		UTexture2D* MulchAlb, UTexture2D* MulchNrm, UTexture2D* MulchORM,
		UTexture2D* DefaultRootMask)
	{
		UMaterial* Mat = FindOrCreateGroundAsset<UMaterial>(MatFolder, TEXT("M_PFT_GroundMeadow_Master"));
		if (!Mat) return nullptr;
		ClearMatPins(Mat);
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_DefaultLit);
		Mat->bTangentSpaceNormal = true;

		auto* WP = AddMExpr<UMaterialExpressionWorldPosition>(Mat, -1300, -100);
		auto* TexGrassA = AddTexObjP(Mat, TEXT("MeadowGrassAlbedo"), GrassAlb, SAMPLERTYPE_Color, -1300, -520);
		auto* TexGrassN = AddTexObjP(Mat, TEXT("MeadowGrassNormal"), GrassNrm, SAMPLERTYPE_Normal, -1300, -380);
		auto* TexGrassO = AddTexObjP(Mat, TEXT("MeadowGrassORM"),    GrassORM, SAMPLERTYPE_Masks, -1300, -240);
		auto* TexMulchA = AddTexObjP(Mat, TEXT("ForestMulchAlbedo"), MulchAlb, SAMPLERTYPE_Color, -1300, 120);
		auto* TexMulchN = AddTexObjP(Mat, TEXT("ForestMulchNormal"), MulchNrm, SAMPLERTYPE_Normal, -1300, 260);
		auto* TexMulchO = AddTexObjP(Mat, TEXT("ForestMulchORM"),    MulchORM, SAMPLERTYPE_Masks, -1300, 400);
		auto* TexRootM  = AddTexObjP(Mat, TEXT("RootMulchMask"),     DefaultRootMask, SAMPLERTYPE_LinearColor, -1300, 560);

		auto* P_TileClose = AddScalarP(Mat, TEXT("CloseTileScale"), 0.0042f, -950, -520);
		auto* P_TileFar   = AddScalarP(Mat, TEXT("FarTileScale"),   0.00105f, -950, -450);
		auto* P_MaskMin   = AddVectorP(Mat, TEXT("RootMaskMinXY"),  FLinearColor(-18000.f, -24000.f, 0.f, 0.f), -950, 460);
		auto* P_MaskInvSz = AddVectorP(Mat, TEXT("RootMaskInvSizeXY"), FLinearColor(1.f/36000.f, 1.f/36000.f, 0.f, 0.f), -950, 560);
		auto* P_Spec      = AddScalarP(Mat, TEXT("SpecularAmount"), 0.16f, -350, -360);

		auto* MPC_Day  = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_SeasonDayNormalized, -950, -280);
		auto* MPC_Temp = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -950, -210);
		auto* MPC_Snow = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -950, -140);

		auto* C = AddMExpr<UMaterialExpressionCustom>(Mat, -360, -80);
		C->Description = TEXT("PFT_GroundMeadow_AntiTile_Seasonal");
		C->OutputType = CMOT_Float3;
		C->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/GroundEcology.ush"));
		C->Inputs.Empty();
		C->AdditionalOutputs.Empty();
		auto AddOut = [&](const TCHAR* Name, ECustomMaterialOutputType T)
		{
			auto& O = C->AdditionalOutputs.AddDefaulted_GetRef();
			O.OutputName = Name;
			O.OutputType = T;
		};
		AddOut(TEXT("OutRough"), CMOT_Float1);
		AddOut(TEXT("OutNorm"),  CMOT_Float3);

		AddCIn(C, TEXT("WorldPos"), WP);
		AddCIn(C, TEXT("GrassA"), TexGrassA);
		AddCIn(C, TEXT("GrassN"), TexGrassN);
		AddCIn(C, TEXT("GrassO"), TexGrassO);
		AddCIn(C, TEXT("MulchA"), TexMulchA);
		AddCIn(C, TEXT("MulchN"), TexMulchN);
		AddCIn(C, TEXT("MulchO"), TexMulchO);
		AddCIn(C, TEXT("RootTex"), TexRootM);
		AddCIn(C, TEXT("CloseScale"), P_TileClose);
		AddCIn(C, TEXT("FarScale"), P_TileFar);
		AddCIn(C, TEXT("MaskMin"), P_MaskMin);
		AddCIn(C, TEXT("MaskInvSz"), P_MaskInvSz);
		AddCIn(C, TEXT("SeasonDay"), MPC_Day);
		AddCIn(C, TEXT("BaseTempC"), MPC_Temp);
		AddCIn(C, TEXT("GlobalSnow"), MPC_Snow);

		C->Code = TEXT(
			"float2 UV1 = WorldPos.xy * CloseScale;\n"
			"float2 UV2 = PFT_RotateUV(WorldPos.xy * FarScale, 0.645f);\n"
			"float3 GA1 = Texture2DSample(GrassA, GrassASampler, UV1).rgb;\n"
			"float3 GA2 = Texture2DSample(GrassA, GrassASampler, UV2).rgb;\n"
			"float3 MA1 = Texture2DSample(MulchA, MulchASampler, UV1 * 1.15f).rgb;\n"
			"float3 MA2 = Texture2DSample(MulchA, MulchASampler, UV2 * 1.25f).rgb;\n"
			"// Reconstruct tangent-space Z cleanly for BC5 TC_Normalmap textures (raw .b is 0 in BC5!)\n"
			"float2 GN1xy = Texture2DSample(GrassN, GrassNSampler, UV1).rg * 2.0f - 1.0f;\n"
			"float2 GN2xy = Texture2DSample(GrassN, GrassNSampler, UV2).rg * 2.0f - 1.0f;\n"
			"float2 MN1xy = Texture2DSample(MulchN, MulchNSampler, UV1 * 1.15f).rg * 2.0f - 1.0f;\n"
			"float2 MN2xy = Texture2DSample(MulchN, MulchNSampler, UV2 * 1.25f).rg * 2.0f - 1.0f;\n"
			"float3 GN1 = float3(GN1xy, sqrt(saturate(1.0f - dot(GN1xy, GN1xy))));\n"
			"float3 GN2 = float3(GN2xy, sqrt(saturate(1.0f - dot(GN2xy, GN2xy))));\n"
			"float3 MN1 = float3(MN1xy, sqrt(saturate(1.0f - dot(MN1xy, MN1xy))));\n"
			"float3 MN2 = float3(MN2xy, sqrt(saturate(1.0f - dot(MN2xy, MN2xy))));\n"
			"float GR = Texture2DSample(GrassO, GrassOSampler, UV1).g;\n"
			"float MR = Texture2DSample(MulchO, MulchOSampler, UV1 * 1.15f).g;\n"
			"float2 MaskUV = saturate((WorldPos.xy - MaskMin.xy) * MaskInvSz.xy);\n"
			"float RootM = Texture2DSample(RootTex, RootTexSampler, MaskUV).r;\n"
			"FPFTGroundSurfaceResult R = PFT_EvaluateGroundMeadow(GA1, GA2, MA1, MA2, GN1, GN2, MN1, MN2, GR, MR, RootM, WorldPos, SeasonDay, BaseTempC, GlobalSnow);\n"
			"OutRough = R.Roughness;\n"
			"OutNorm = R.NormalTS;\n"
			"return R.Albedo;\n");
		C->RebuildOutputs();

		auto* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Connect(0, C);
		Ed->Specular.Connect(0, P_Spec);
		Ed->Roughness.Connect(1, C);
		Ed->Normal.Connect(2, C);
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveGroundAsset(Mat);
		return Mat;
	}

	UMaterial* CreateGroundFoliageMasterMaterial(
		const FString& MatFolder,
		UMaterialParameterCollection* MPC,
		UTexture2D* DefBC, UTexture2D* DefNS, UTexture2D* DefRA,
		const TCHAR* MatName,
		bool bEnableWind)
	{
		UMaterial* Mat = FindOrCreateGroundAsset<UMaterial>(MatFolder, MatName);
		if (!Mat) return nullptr;
		ClearMatPins(Mat);
		Mat->BlendMode = BLEND_Masked;
		Mat->SetShadingModel(MSM_TwoSidedFoliage);
		Mat->TwoSided = true;
		Mat->bNormalCurvatureToRoughness = true;
		Mat->OpacityMaskClipValue = 0.34f;
		// World-space upward-biased normals prevent UE TwoSidedSign from flipping grass/fern backfaces to -Z!
		Mat->bTangentSpaceNormal = false;

		auto* TexBC = AddTexObjP(Mat, TEXT("BaseColorAlphaTex"), DefBC, SAMPLERTYPE_Color, -1250, -480);
		auto* TexNS = AddTexObjP(Mat, TEXT("NormalSSSTex"),      DefNS, SAMPLERTYPE_LinearColor, -1250, -320);
		auto* TexRA = AddTexObjP(Mat, TEXT("RoughAOTex"),        DefRA, SAMPLERTYPE_LinearColor, -1250, -160);
		auto* UV0 = AddMExpr<UMaterialExpressionTextureCoordinate>(Mat, -1250, 20);
		UV0->CoordinateIndex = 0;
		auto* WP = AddMExpr<UMaterialExpressionWorldPosition>(Mat, -1250, 120);
		auto* Cam = AddMExpr<UMaterialExpressionCameraPositionWS>(Mat, -1250, 200);
		auto* VC = AddMExpr<UMaterialExpressionVertexColor>(Mat, -1250, 280);
		auto* PIR = AddMExpr<UMaterialExpressionPerInstanceRandom>(Mat, -1250, 380);
		auto* TwoSide = AddMExpr<UMaterialExpressionTwoSidedSign>(Mat, -1250, 460);

		auto* P_Spec      = AddScalarP(Mat, TEXT("SpecularAmount"), 0.16f, -350, -380);
		auto* P_KeepAut   = AddScalarP(Mat, TEXT("KeepColorInAutumn"), 0.0f, -950, 280);
		auto* P_MaxSway   = AddScalarP(Mat, TEXT("MaxSwayCm"), bEnableWind ? 9.5f : 0.0f, -950, 560);
		auto* P_FadeStart = AddScalarP(Mat, TEXT("WindFadeStartCm"), 4200.0f, -950, 640);
		auto* P_FadeEnd   = AddScalarP(Mat, TEXT("WindDisableDistCm"), 7200.0f, -950, 720);

		auto* MPC_Day   = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_SeasonDayNormalized, -950, -240);
		auto* MPC_Temp  = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -950, -170);
		auto* MPC_Snow  = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -950, -100);
		auto* MPC_WTime = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WindTimeAccumulated, -950, 380);
		auto* MPC_WDir  = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WindDirAndPrecip, -950, 440);
		auto* MPC_WSpd  = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WindSpeedMps, -950, 500);
		auto* MPC_WGust = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_WindGustStrength, -950, 560);

		auto* C = AddMExpr<UMaterialExpressionCustom>(Mat, -360, -80);
		C->Description = TEXT("PFT_GroundFoliage_Seasonal");
		C->OutputType = CMOT_Float3;
		C->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/GroundEcology.ush"));
		C->Inputs.Empty();
		C->AdditionalOutputs.Empty();
		auto AddOut = [&](const TCHAR* Name, ECustomMaterialOutputType T)
		{
			auto& O = C->AdditionalOutputs.AddDefaulted_GetRef();
			O.OutputName = Name;
			O.OutputType = T;
		};
		AddOut(TEXT("OutRough"), CMOT_Float1);
		AddOut(TEXT("OutSSS"), CMOT_Float3);
		AddOut(TEXT("OutOpacity"), CMOT_Float1);
		AddOut(TEXT("OutNorm"), CMOT_Float3);
		AddOut(TEXT("OutSpec"), CMOT_Float1);
		AddOut(TEXT("OutAO"), CMOT_Float1);

		AddCIn(C, TEXT("TexBC"), TexBC);
		AddCIn(C, TEXT("TexNS"), TexNS);
		AddCIn(C, TEXT("TexRA"), TexRA);
		AddCIn(C, TEXT("UV0"), UV0);
		AddCIn(C, TEXT("WorldPos"), WP);
		AddCIn(C, TEXT("VertCol"), VC, 0);
		AddCIn(C, TEXT("InstRand"), PIR);
		AddCIn(C, TEXT("TwoSide"), TwoSide);
		AddCIn(C, TEXT("BaseSpec"), P_Spec);
		AddCIn(C, TEXT("SeasonDay"), MPC_Day);
		AddCIn(C, TEXT("BaseTempC"), MPC_Temp);
		AddCIn(C, TEXT("GlobalSnow"), MPC_Snow);
		AddCIn(C, TEXT("KeepAut"), P_KeepAut);

		C->Code = TEXT(
			"float4 BC = Texture2DSample(TexBC, TexBCSampler, UV0);\n"
			"float4 NS = Texture2DSample(TexNS, TexNSSampler, UV0);\n"
			"float4 RA = Texture2DSample(TexRA, TexRASampler, UV0);\n"
			"float3 OutC, OutS;\n"
			"float OutR;\n"
			"PFT_EvaluateGroundFoliagePhenology(BC.rgb, NS.a, RA.g, VertCol.r, InstRand, WorldPos, SeasonDay, BaseTempC, GlobalSnow, KeepAut, OutC, OutR, OutS);\n"
			"float IsFront = step(0.0f, TwoSide);\n"
			"float BladeAO = clamp(lerp(0.40f, 1.0f, smoothstep(0.0f, 0.72f, VertCol.r)) * lerp(0.70f, 1.0f, RA.r), 0.28f, 1.0f);\n"
			"OutRough = clamp(OutR + (1.0f - IsFront) * 0.14f, 0.46f, 0.96f);\n"
			"OutSSS = OutS;\n"
			"OutOpacity = BC.a;\n"
			"// World-space upward-biased blade normal: stays skyward on BOTH front and back faces of crossed cards!\n"
			"float2 BladeMicroXY = (NS.rg * 2.0f - 1.0f) * 0.26f;\n"
			"OutNorm = normalize(float3(BladeMicroXY.x, BladeMicroXY.y, 1.0f));\n"
			"OutSpec = clamp(BaseSpec * lerp(0.48f, 1.0f, IsFront) * lerp(0.32f, 1.0f, BladeAO), 0.03f, 0.24f);\n"
			"OutAO = BladeAO;\n"
			"return OutC;\n");
		C->RebuildOutputs();

		auto* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Connect(0, C);
		Ed->Specular.Connect(5, C);
		Ed->Roughness.Connect(1, C);
		Ed->SubsurfaceColor.Connect(2, C);
		Ed->OpacityMask.Connect(3, C);
		Ed->Normal.Connect(4, C);
		Ed->AmbientOcclusion.Connect(6, C);

		if (bEnableWind)
		{
			auto* W = AddMExpr<UMaterialExpressionCustom>(Mat, -360, 480);
			W->Description = TEXT("PFT_GroundGrass_WindWPO");
			W->OutputType = CMOT_Float3;
			W->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/GroundEcology.ush"));
			W->Inputs.Empty();
			AddCIn(W, TEXT("WorldPos"), WP);
			AddCIn(W, TEXT("CamPos"), Cam);
			AddCIn(W, TEXT("VertCol"), VC, 0);
			AddCIn(W, TEXT("WindTime"), MPC_WTime);
			AddCIn(W, TEXT("WindDir"), MPC_WDir);
			AddCIn(W, TEXT("WindSpd"), MPC_WSpd);
			AddCIn(W, TEXT("WindGust"), MPC_WGust);
			AddCIn(W, TEXT("MaxSway"), P_MaxSway);
			AddCIn(W, TEXT("FadeStart"), P_FadeStart);
			AddCIn(W, TEXT("FadeEnd"), P_FadeEnd);
			W->Code = TEXT("return PFT_EvaluateGroundGrassWindWPO(WorldPos, CamPos, VertCol.r, VertCol.g, WindTime, WindDir.xy, WindSpd, WindGust, MaxSway, FadeStart, FadeEnd);\n");
			W->RebuildOutputs();
			Ed->WorldPositionOffset.Connect(0, W);
			Mat->MaxWorldPositionOffsetDisplacement = 24.0f;
		}
		else
		{
			Mat->MaxWorldPositionOffsetDisplacement = 0.0f;
		}

		Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveGroundAsset(Mat);
		return Mat;
	}

	UMaterial* CreateMossRockMasterMaterial(
		const FString& MatFolder,
		UMaterialParameterCollection* MPC,
		UTexture2D* RockAlb, UTexture2D* RockNrm, UTexture2D* RockORM)
	{
		UMaterial* Mat = FindOrCreateGroundAsset<UMaterial>(MatFolder, TEXT("M_PFT_MossRock_Master"));
		if (!Mat) return nullptr;
		ClearMatPins(Mat);
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_DefaultLit);
		Mat->bTangentSpaceNormal = true;

		auto* TexA = AddTexObjP(Mat, TEXT("RockAlbedo"), RockAlb, SAMPLERTYPE_Color, -1100, -320);
		auto* TexN = AddTexObjP(Mat, TEXT("RockNormal"), RockNrm, SAMPLERTYPE_Normal, -1100, -180);
		auto* TexO = AddTexObjP(Mat, TEXT("RockORM"),    RockORM, SAMPLERTYPE_Masks, -1100, -40);
		auto* WP = AddMExpr<UMaterialExpressionWorldPosition>(Mat, -1100, 120);
		auto* VN = AddMExpr<UMaterialExpressionVertexNormalWS>(Mat, -1100, 220);
		auto* P_Spec = AddScalarP(Mat, TEXT("SpecularAmount"), 0.34f, -350, -320);
		auto* MPC_Snow = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -900, 320);

		auto* C = AddMExpr<UMaterialExpressionCustom>(Mat, -360, -60);
		C->Description = TEXT("PFT_MossRock_Seasonal");
		C->OutputType = CMOT_Float3;
		C->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/GroundEcology.ush"));
		C->Inputs.Empty();
		C->AdditionalOutputs.Empty();
		auto& OutR = C->AdditionalOutputs.AddDefaulted_GetRef(); OutR.OutputName = TEXT("OutRough"); OutR.OutputType = CMOT_Float1;
		auto& OutN = C->AdditionalOutputs.AddDefaulted_GetRef(); OutN.OutputName = TEXT("OutNorm");  OutN.OutputType = CMOT_Float3;

		AddCIn(C, TEXT("TexA"), TexA);
		AddCIn(C, TEXT("TexN"), TexN);
		AddCIn(C, TEXT("TexO"), TexO);
		AddCIn(C, TEXT("WorldPos"), WP);
		AddCIn(C, TEXT("WorldNorm"), VN);
		AddCIn(C, TEXT("GlobalSnow"), MPC_Snow);

		C->Code = TEXT(
			"float2 UV = (WorldPos.xy + WorldPos.yz * 0.45f) * 0.0085f;\n"
			"float3 Col = Texture2DSample(TexA, TexASampler, UV).rgb;\n"
			"float2 Nxy = Texture2DSample(TexN, TexNSampler, UV).rg * 2.0f - 1.0f;\n"
			"float3 Nrm = float3(Nxy, sqrt(saturate(1.0f - dot(Nxy, Nxy))));\n"
			"float Rough = Texture2DSample(TexO, TexOSampler, UV).g;\n"
			"float MossN = PFT_Fbm3D(WorldPos * 0.025f);\n"
			"float TopMoss = saturate(smoothstep(0.42f, 0.85f, WorldNorm.z + (MossN - 0.5f) * 0.45f));\n"
			"Col = lerp(Col, float3(0.055f, 0.105f, 0.028f) * lerp(0.8f, 1.15f, MossN), TopMoss * 0.62f);\n"
			"Rough = lerp(Rough, 0.90f, TopMoss * 0.55f);\n"
			"float SnowCov = saturate(smoothstep(0.28f, 0.80f, WorldNorm.z * GlobalSnow * 1.45f + (MossN - 0.5f) * 0.3f) * smoothstep(0.03f, 0.14f, GlobalSnow));\n"
			"Col = lerp(Col, float3(0.64f, 0.70f, 0.78f), SnowCov);\n"
			"Rough = lerp(Rough, 0.60f, SnowCov);\n"
			"OutRough = Rough;\n"
			"OutNorm = normalize(Nrm);\n"
			"return Col;\n");
		C->RebuildOutputs();

		auto* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Connect(0, C);
		Ed->Specular.Connect(0, P_Spec);
		Ed->Roughness.Connect(1, C);
		Ed->Normal.Connect(2, C);
		Mat->SetMaterialUsage(MATUSAGE_InstancedStaticMeshes);
		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveGroundAsset(Mat);
		return Mat;
	}

	UMaterialInstanceConstant* CreateOrUpdateGroundMIC(const FString& Folder, const FString& Name, UMaterial* Parent)
	{
		UMaterialInstanceConstant* MIC = FindOrCreateGroundAsset<UMaterialInstanceConstant>(Folder, Name);
		if (!MIC || !Parent) return nullptr;
		MIC->SetParentEditorOnly(Parent);
		return MIC;
	}

	struct FDiscoveredTree
	{
		FVector2D XY;
		float TrunkRadiusCm;
		float CanopyRadiusCm;
		FString Label;
	};
} // namespace

bool FGroundEcologyBuilder::BuildAndPopulateGroundEcology(UWorld* World, const FString& RootPackageFolder)
{
	if (!World)
	{
		UE_LOG(LogProceduralTreeEditor, Error, TEXT("GroundEcology: null UWorld."));
		return false;
	}

	const FString GRoot = RootPackageFolder / TEXT("GroundEcology");
	const FString GTex  = GRoot / TEXT("Textures");
	const FString GMat  = GRoot / TEXT("Materials");
	const FString GMesh = GRoot / TEXT("Meshes");

	// 1. Load Climate MPC + all 6 studio-photo ground PBR texture sets
	UMaterialParameterCollection* MPC = LoadObject<UMaterialParameterCollection>(
		nullptr, *(RootPackageFolder / TEXT("Core/MPC_ClimateSeason.MPC_ClimateSeason")));
	if (!MPC)
	{
		MPC = FTreeAssetFactory::CreateOrUpdateClimateMPC(RootPackageFolder / TEXT("Core"));
	}

	UTexture2D* GrassAlb = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_MeadowGrass_Albedo"), TEXT("Textures/Ground/T_Ground_MeadowGrass_Albedo.png"), true,  TC_Default,   TA_Wrap);
	UTexture2D* GrassNrm = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_MeadowGrass_Normal"), TEXT("Textures/Ground/T_Ground_MeadowGrass_Normal.png"), false, TC_Normalmap, TA_Wrap);
	UTexture2D* GrassORM = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_MeadowGrass_ORM"),    TEXT("Textures/Ground/T_Ground_MeadowGrass_ORM.png"),    false, TC_Masks,     TA_Wrap);
	UTexture2D* MulchAlb = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_ForestMulch_Albedo"), TEXT("Textures/Ground/T_Ground_ForestMulch_Albedo.png"), true,  TC_Default,   TA_Wrap);
	UTexture2D* MulchNrm = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_ForestMulch_Normal"), TEXT("Textures/Ground/T_Ground_ForestMulch_Normal.png"), false, TC_Normalmap, TA_Wrap);
	UTexture2D* MulchORM = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_ForestMulch_ORM"),    TEXT("Textures/Ground/T_Ground_ForestMulch_ORM.png"),    false, TC_Masks,     TA_Wrap);
	UTexture2D* RockAlb  = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_MossGranite_Albedo"), TEXT("Textures/Ground/T_Ground_MossGranite_Albedo.png"), true,  TC_Default,   TA_Wrap);
	UTexture2D* RockNrm  = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_MossGranite_Normal"), TEXT("Textures/Ground/T_Ground_MossGranite_Normal.png"), false, TC_Normalmap, TA_Wrap);
	UTexture2D* RockORM  = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_MossGranite_ORM"),    TEXT("Textures/Ground/T_Ground_MossGranite_ORM.png"),    false, TC_Masks,     TA_Wrap);

	UTexture2D* TuftBC = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_GrassTuft_BC_A"),      TEXT("Textures/Ground/T_Ground_GrassTuft_BC_A.png"),      true,  TC_Default, TA_Clamp);
	UTexture2D* TuftNS = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_GrassTuft_NormalSSS"), TEXT("Textures/Ground/T_Ground_GrassTuft_NormalSSS.png"), false, TC_Default, TA_Clamp);
	UTexture2D* TuftRA = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_GrassTuft_RoughAO"),   TEXT("Textures/Ground/T_Ground_GrassTuft_RoughAO.png"),   false, TC_Default, TA_Clamp);
	UTexture2D* FernBC = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_FernFrond_BC_A"),      TEXT("Textures/Ground/T_Ground_FernFrond_BC_A.png"),      true,  TC_Default, TA_Clamp);
	UTexture2D* FernNS = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_FernFrond_NormalSSS"), TEXT("Textures/Ground/T_Ground_FernFrond_NormalSSS.png"), false, TC_Default, TA_Clamp);
	UTexture2D* FernRA = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_FernFrond_RoughAO"),   TEXT("Textures/Ground/T_Ground_FernFrond_RoughAO.png"),   false, TC_Default, TA_Clamp);
	UTexture2D* WFBC   = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_Wildflower_BC_A"),      TEXT("Textures/Ground/T_Ground_Wildflower_BC_A.png"),      true,  TC_Default, TA_Clamp);
	UTexture2D* WFNS   = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_Wildflower_NormalSSS"), TEXT("Textures/Ground/T_Ground_Wildflower_NormalSSS.png"), false, TC_Default, TA_Clamp);
	UTexture2D* WFRA   = LoadAndSaveGroundTex(GTex, TEXT("T_Ground_Wildflower_RoughAO"),   TEXT("Textures/Ground/T_Ground_Wildflower_RoughAO.png"),   false, TC_Default, TA_Clamp);

	if (!GrassAlb || !MulchAlb || !TuftBC || !FernBC)
	{
		UE_LOG(LogProceduralTreeEditor, Error, TEXT("GroundEcology: missing required ground textures."));
		return false;
	}

	// 2. Discover all trees in the level & paint a crisp 1024x1024 dynamic RootMulchMask!
	TArray<FDiscoveredTree> Trees;
	AStaticMeshActor* GroundActor = nullptr;
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		AStaticMeshActor* A = *It;
		const FString Lbl = A->GetActorLabel();
		if (Lbl.Contains(TEXT("Ground_SunlitMeadow")) || Lbl.Contains(TEXT("GroundFloor")))
		{
			GroundActor = A;
			continue;
		}
		if (Lbl.StartsWith(TEXT("Hero3D_")) || Lbl.StartsWith(TEXT("AB_")) || Lbl.StartsWith(TEXT("V2_")))
		{
			FVector Origin, Ext;
			A->GetActorBounds(false, Origin, Ext);
			const float CanopyR = FMath::Clamp(FMath::Max(Ext.X, Ext.Y) * 0.92f, 260.0f, 1150.0f);
			float TrunkR = 52.0f;
			if (Lbl.Contains(TEXT("Baobab"))) TrunkR = 135.0f;
			else if (Lbl.Contains(TEXT("Redwood"))) TrunkR = 88.0f;
			else if (Lbl.Contains(TEXT("Banyan"))) TrunkR = 110.0f;
			else if (Lbl.Contains(TEXT("Birch")) || Lbl.Contains(TEXT("Cypress")) || Lbl.Contains(TEXT("Palm"))) TrunkR = 32.0f;
			else if (Lbl.Contains(TEXT("Maple"))) TrunkR = 36.0f;
			Trees.Add({FVector2D(A->GetActorLocation().X, A->GetActorLocation().Y), TrunkR, CanopyR, Lbl});
		}
	}

	// Expand ground meadow massively to erase harsh sky-plane edge seam & soften horizon fog
	if (GroundActor)
	{
		FVector Sc = GroundActor->GetActorScale3D();
		GroundActor->SetActorScale3D(FVector(FMath::Max(Sc.X, 1800.0), FMath::Max(Sc.Y, 1800.0), Sc.Z));
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		if (UExponentialHeightFogComponent* FogC = It->GetComponent())
		{
			FogC->SetFogDensity(0.0085f);
			FogC->SetFogHeightFalloff(0.18f);
			FogC->SetStartDistance(5500.0f);
			FogC->MarkRenderStateDirty();
		}
	}

	// RootMulchMask world bounds covering all hero rows + classic rows generously
	const FVector2D MaskMin(-10000.0, -18000.0);
	const FVector2D MaskSize(20000.0, 26000.0);
	constexpr int32 MaskRes = 1024;
	TArray<uint8> MaskRGBA;
	MaskRGBA.SetNumUninitialized(MaskRes * MaskRes * 4);
	for (int32 py = 0; py < MaskRes; ++py)
	{
		const float V = (py + 0.5f) / MaskRes;
		const double WY = MaskMin.Y + V * MaskSize.Y;
		for (int32 px = 0; px < MaskRes; ++px)
		{
			const float U = (px + 0.5f) / MaskRes;
			const double WX = MaskMin.X + U * MaskSize.X;
			float M = 0.0f;
			for (const FDiscoveredTree& T : Trees)
			{
				const float Dist = FVector2D::Distance(FVector2D(WX, WY), T.XY);
				const float MulchR = FMath::Clamp(T.CanopyRadiusCm * 0.62f, 200.0f, 520.0f);
				if (Dist < MulchR)
				{
					const float t = FMath::Clamp(1.0f - Dist / MulchR, 0.0f, 1.0f);
					M = FMath::Max(M, t * t * (3.0f - 2.0f * t) * 1.15f);
				}
			}
			const uint8 Val = static_cast<uint8>(FMath::Clamp(M, 0.0f, 1.0f) * 255.0f);
			const int32 Base = (py * MaskRes + px) * 4;
			MaskRGBA[Base + 0] = Val;
			MaskRGBA[Base + 1] = Val;
			MaskRGBA[Base + 2] = Val;
			MaskRGBA[Base + 3] = 255;
		}
	}
	UTexture2D* RootMaskTex = SaveBGRA8Texture(GTex, TEXT("T_Ground_RootMask_Showcase"), MaskRes, MaskRes, MaskRGBA, false, TC_Default, TA_Clamp);

	// 3. Create seasonal Master Materials + Material Instances
	UMaterial* MeadowMaster   = CreateMeadowMasterMaterial(GMat, MPC, GrassAlb, GrassNrm, GrassORM, MulchAlb, MulchNrm, MulchORM, RootMaskTex);
	UMaterial* FoliageMaster  = CreateGroundFoliageMasterMaterial(GMat, MPC, TuftBC, TuftNS, TuftRA, TEXT("M_PFT_GroundFoliage_Master"), true);
	UMaterial* LitterMaster   = CreateGroundFoliageMasterMaterial(GMat, MPC, TuftBC, TuftNS, TuftRA, TEXT("M_PFT_GroundLitter_Master"), false);
	UMaterial* RockMaster     = CreateMossRockMasterMaterial(GMat, MPC, RockAlb, RockNrm, RockORM);

	UMaterialInstanceConstant* MeadowMIC = CreateOrUpdateGroundMIC(GMat, TEXT("MI_PFT_GroundMeadow_Showcase"), MeadowMaster);
	if (MeadowMIC)
	{
		MeadowMIC->SetTextureParameterValueEditorOnly(TEXT("RootMulchMask"), RootMaskTex);
		MeadowMIC->SetVectorParameterValueEditorOnly(TEXT("RootMaskMinXY"), FLinearColor(MaskMin.X, MaskMin.Y, 0.f, 0.f));
		MeadowMIC->SetVectorParameterValueEditorOnly(TEXT("RootMaskInvSizeXY"), FLinearColor(1.0 / MaskSize.X, 1.0 / MaskSize.Y, 0.f, 0.f));
		MeadowMIC->PostEditChange();
		SaveGroundAsset(MeadowMIC);
	}
	if (GroundActor && MeadowMIC)
	{
		GroundActor->GetStaticMeshComponent()->SetMaterial(0, MeadowMIC);
		GroundActor->GetStaticMeshComponent()->MarkRenderStateDirty();
	}

	auto MakeFoliageMIC = [&](const TCHAR* Name, UMaterial* Parent, UTexture2D* BC, UTexture2D* NS, UTexture2D* RA, float KeepAut, float SwayCm) -> UMaterialInstanceConstant*
	{
		UMaterialInstanceConstant* MIC = CreateOrUpdateGroundMIC(GMat, Name, Parent);
		if (!MIC) return nullptr;
		if (BC) MIC->SetTextureParameterValueEditorOnly(TEXT("BaseColorAlphaTex"), BC);
		if (NS) MIC->SetTextureParameterValueEditorOnly(TEXT("NormalSSSTex"), NS);
		if (RA) MIC->SetTextureParameterValueEditorOnly(TEXT("RoughAOTex"), RA);
		MIC->SetScalarParameterValueEditorOnly(TEXT("KeepColorInAutumn"), KeepAut);
		MIC->SetScalarParameterValueEditorOnly(TEXT("MaxSwayCm"), SwayCm);
		MIC->PostEditChange();
		SaveGroundAsset(MIC);
		return MIC;
	};

	UMaterialInstanceConstant* GrassMIC = MakeFoliageMIC(TEXT("MI_Ground_Grass"),      FoliageMaster, TuftBC, TuftNS, TuftRA, 0.0f, 10.5f);
	UMaterialInstanceConstant* SedgeMIC = MakeFoliageMIC(TEXT("MI_Ground_TallSedge"),  FoliageMaster, TuftBC, TuftNS, TuftRA, 0.05f, 16.0f);
	UMaterialInstanceConstant* FernMIC  = MakeFoliageMIC(TEXT("MI_Ground_Fern"),       FoliageMaster, FernBC, FernNS, FernRA, 0.45f, 7.0f);
	UMaterialInstanceConstant* WFMIC    = MakeFoliageMIC(TEXT("MI_Ground_Wildflower"), FoliageMaster, WFBC ? WFBC : TuftBC, WFNS ? WFNS : TuftNS, WFRA ? WFRA : TuftRA, 0.92f, 11.5f);

	// Species-matched fallen leaf / blossom litter reusing our verified T_Single_* scans!
	auto LoadSingle = [&](const TCHAR* Tag) -> TTuple<UTexture2D*, UTexture2D*, UTexture2D*>
	{
		const FString F = RootPackageFolder / TEXT("Textures/Foliage");
		return MakeTuple(
			LoadObject<UTexture2D>(nullptr, *(F / FString::Printf(TEXT("T_Single_%s_BC_A.T_Single_%s_BC_A"), Tag, Tag))),
			LoadObject<UTexture2D>(nullptr, *(F / FString::Printf(TEXT("T_Single_%s_NormalSSS.T_Single_%s_NormalSSS"), Tag, Tag))),
			LoadObject<UTexture2D>(nullptr, *(F / FString::Printf(TEXT("T_Single_%s_RoughAO.T_Single_%s_RoughAO"), Tag, Tag))));
	};
	auto OakT    = LoadSingle(TEXT("OakLeaf"));
	auto MapleT  = LoadSingle(TEXT("MapleLeaf"));
	auto GinkgoT = LoadSingle(TEXT("GinkgoLeaf"));
	auto BirchT  = LoadSingle(TEXT("BirchLeaf"));
	auto SakuraT = LoadSingle(TEXT("SakuraBlossom"));

	UMaterialInstanceConstant* LitOakMIC    = MakeFoliageMIC(TEXT("MI_Litter_Oak"),    LitterMaster, OakT.Get<0>(),    OakT.Get<1>(),    OakT.Get<2>(),    0.85f, 0.0f);
	UMaterialInstanceConstant* LitMapleMIC  = MakeFoliageMIC(TEXT("MI_Litter_Maple"),  LitterMaster, MapleT.Get<0>(),  MapleT.Get<1>(),  MapleT.Get<2>(),  1.0f,  0.0f);
	UMaterialInstanceConstant* LitGinkgoMIC = MakeFoliageMIC(TEXT("MI_Litter_Ginkgo"), LitterMaster, GinkgoT.Get<0>(), GinkgoT.Get<1>(), GinkgoT.Get<2>(), 1.0f,  0.0f);
	UMaterialInstanceConstant* LitBirchMIC  = MakeFoliageMIC(TEXT("MI_Litter_Birch"),  LitterMaster, BirchT.Get<0>(),  BirchT.Get<1>(),  BirchT.Get<2>(),  0.85f, 0.0f);
	UMaterialInstanceConstant* LitSakuraMIC = MakeFoliageMIC(TEXT("MI_Litter_Sakura"), LitterMaster, SakuraT.Get<0>(), SakuraT.Get<1>(), SakuraT.Get<2>(), 1.0f,  0.0f);

	// 4. Build ground ecology StaticMeshes
	UStaticMesh* SM_ShortGrass = BuildCrossedTuftMesh(GMesh, TEXT("SM_GrassClump_Short"),   3, 82.0f, 26.0f,  6.0f, 0.90f, GrassMIC);
	UStaticMesh* SM_LushGrass  = BuildCrossedTuftMesh(GMesh, TEXT("SM_GrassClump_Lush"),    4, 84.0f, 38.0f, 11.0f, 0.82f, GrassMIC);
	UStaticMesh* SM_TallSedge  = BuildCrossedTuftMesh(GMesh, TEXT("SM_GrassClump_Tall"),    5, 72.0f, 74.0f, 20.0f, 0.50f, SedgeMIC);
	UStaticMesh* SM_Fern       = BuildFernRosetteMesh(GMesh, TEXT("SM_WoodlandFern"),       FernMIC);
	UStaticMesh* SM_Wildflower = BuildCrossedTuftMesh(GMesh, TEXT("SM_Wildflower_Clump"),   3, 58.0f, 54.0f, 12.0f, 0.62f, WFMIC);
	UStaticMesh* SM_BoulderA   = BuildBoulderMesh(GMesh, TEXT("SM_GardenBoulder_A"), FVector3f(58.f, 44.f, 32.f), 101u, false, RockMaster);
	UStaticMesh* SM_BoulderB   = BuildBoulderMesh(GMesh, TEXT("SM_GardenBoulder_B"), FVector3f(42.f, 36.f, 24.f), 307u, false, RockMaster);
	UStaticMesh* SM_StepStone  = BuildBoulderMesh(GMesh, TEXT("SM_SteppingStone"),   FVector3f(50.f, 36.f,  6.f), 701u, true,  RockMaster);
	UStaticMesh* SM_LitOak     = BuildFallenLeafMesh(GMesh, TEXT("SM_Litter_Oak"),    20.f, 14.f, 0.02f, 0.48f, LitOakMIC);
	UStaticMesh* SM_LitMaple   = BuildFallenLeafMesh(GMesh, TEXT("SM_Litter_Maple"),  16.f, 16.f, 0.02f, 0.48f, LitMapleMIC);
	UStaticMesh* SM_LitGinkgo  = BuildFallenLeafMesh(GMesh, TEXT("SM_Litter_Ginkgo"), 15.f, 16.f, 0.02f, 0.98f, LitGinkgoMIC);
	UStaticMesh* SM_LitBirch   = BuildFallenLeafMesh(GMesh, TEXT("SM_Litter_Birch"),  14.f, 11.f, 0.02f, 0.48f, LitBirchMIC);
	UStaticMesh* SM_LitSakura  = BuildFallenLeafMesh(GMesh, TEXT("SM_Litter_Sakura"),  9.f,  9.f, 0.02f, 0.98f, LitSakuraMIC);

	// 5. Replace/spawn single clean HISM manager actor in level
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetActorLabel() == TEXT("PFT_GroundEcology_Showcase"))
		{
			World->DestroyActor(*It);
			break;
		}
	}
	FActorSpawnParameters SpawnP;
	SpawnP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* EcoActor = World->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SpawnP);
	EcoActor->SetActorLabel(TEXT("PFT_GroundEcology_Showcase"));
	USceneComponent* RootC = NewObject<USceneComponent>(EcoActor, TEXT("Root"));
	RootC->SetMobility(EComponentMobility::Static);
	EcoActor->SetRootComponent(RootC);
	EcoActor->AddInstanceComponent(RootC);
	RootC->RegisterComponent();

	auto MakeHISM = [&](const TCHAR* CompName, UStaticMesh* SM, bool bCastShadow, int32 CullStart, int32 CullEnd) -> UHierarchicalInstancedStaticMeshComponent*
	{
		if (!SM) return nullptr;
		auto* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(EcoActor, CompName);
		H->SetMobility(EComponentMobility::Static);
		H->SetStaticMesh(SM);
		H->SetCastShadow(bCastShadow);
		H->bAffectDynamicIndirectLighting = false;
		H->bAffectDistanceFieldLighting = false;
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->InstanceStartCullDistance = CullStart;
		H->InstanceEndCullDistance = CullEnd;
		H->SetWorldPositionOffsetDisableDistance(FMath::Max(250, CullStart)); // Protect VSM & WPO cost
		H->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Auto; // VSM cache safe
		H->bEnableDensityScaling = true; // Support scalability
		EcoActor->AddInstanceComponent(H);
		H->SetupAttachment(RootC);
		H->RegisterComponent();
		return H;
	};

	auto* H_ShortGrass = MakeHISM(TEXT("HISM_GrassShort"),   SM_ShortGrass, false, 6200, 10500);
	auto* H_LushGrass  = MakeHISM(TEXT("HISM_GrassLush"),    SM_LushGrass,  false, 6800, 12000);
	auto* H_TallSedge  = MakeHISM(TEXT("HISM_GrassTall"),    SM_TallSedge,  true,  4800, 9000);
	auto* H_Ferns      = MakeHISM(TEXT("HISM_Ferns"),        SM_Fern,       true,  5200, 9800);
	auto* H_Wildflower = MakeHISM(TEXT("HISM_Wildflowers"),  SM_Wildflower, false, 4200, 7600);
	auto* H_BldA       = MakeHISM(TEXT("HISM_BouldersA"),    SM_BoulderA,   true,  0,    0);
	auto* H_BldB       = MakeHISM(TEXT("HISM_BouldersB"),    SM_BoulderB,   true,  0,    0);
	auto* H_Steps      = MakeHISM(TEXT("HISM_SteppingStones"), SM_StepStone, true, 0,    0);
	auto* H_LitOak     = MakeHISM(TEXT("HISM_LitterOak"),    SM_LitOak,     false, 2600, 4800);
	auto* H_LitMaple   = MakeHISM(TEXT("HISM_LitterMaple"),  SM_LitMaple,   false, 2600, 4800);
	auto* H_LitGinkgo  = MakeHISM(TEXT("HISM_LitterGinkgo"), SM_LitGinkgo,  false, 2600, 4800);
	auto* H_LitBirch   = MakeHISM(TEXT("HISM_LitterBirch"),  SM_LitBirch,   false, 2600, 4800);
	auto* H_LitSakura  = MakeHISM(TEXT("HISM_LitterSakura"), SM_LitSakura,  false, 2600, 4800);

	FRandomStream Rng(20261227);
	TArray<FVector2D> StoneXY;

	// A. Gentle curved botanical stepping-stone walkways in front of both Hero rows
	auto LayPath = [&](double YCenter, double Amp, double Phase)
	{
		for (int32 i = 0; i < 16; ++i)
		{
			const double t = static_cast<double>(i) / 15.0;
			const double X = -5400.0 + t * 10800.0;
			const double Y = YCenter + FMath::Sin(t * 2.0 * PI + Phase) * Amp;
			StoneXY.Add(FVector2D(X, Y));
			const float Yaw = Rng.FRandRange(0.f, 360.f);
			const float S = Rng.FRandRange(0.90f, 1.25f);
			if (H_Steps) H_Steps->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, 0.f), FVector(S, S * Rng.FRandRange(0.85f, 1.15f), 1.0f)));
		}
	};
	LayPath(-5550.0, 260.0, 0.4);
	LayPath(-14650.0, 240.0, 1.9);

	auto NearStoneOrTrunk = [&](double X, double Y, float TrunkPad) -> bool
	{
		for (const FVector2D& S : StoneXY)
		{
			if (FVector2D::DistSquared(FVector2D(X, Y), S) < 62.0 * 62.0) return true;
		}
		for (const FDiscoveredTree& T : Trees)
		{
			const double R = T.TrunkRadiusCm + TrunkPad;
			if (FVector2D::DistSquared(FVector2D(X, Y), T.XY) < R * R) return true;
		}
		return false;
	};

	// B. Tree-anchored ecological rings (boulders, ferns, tall sedge, species-matched fallen leaves/petals)
	for (const FDiscoveredTree& T : Trees)
	{
		// 2-3 mossy boulders grounding hero trunks naturally
		const bool bIsHero = T.Label.StartsWith(TEXT("Hero3D_")) || T.Label.StartsWith(TEXT("AB_"));
		const int32 NumRocks = bIsHero ? Rng.RandRange(2, 3) : 1;
		for (int32 r = 0; r < NumRocks; ++r)
		{
			const float Ang = Rng.FRandRange(0.f, 2.f * PI);
			const float Dist = T.TrunkRadiusCm * Rng.FRandRange(1.4f, 2.6f) + Rng.FRandRange(30.f, 95.f);
			const FVector Pos(T.XY.X + FMath::Cos(Ang) * Dist, T.XY.Y + FMath::Sin(Ang) * Dist, -4.f);
			const float Sc = Rng.FRandRange(0.75f, 1.65f);
			auto* HB = (r % 2 == 0) ? H_BldA : H_BldB;
			if (HB) HB->AddInstance(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(-4.f, 4.f)), Pos, FVector(Sc, Sc * Rng.FRandRange(0.8f, 1.2f), Sc * Rng.FRandRange(0.7f, 1.1f))));
		}

		// Woodland ferns tucked around cool shaded root pockets
		const bool bShadeLoving = T.Label.Contains(TEXT("Banyan")) || T.Label.Contains(TEXT("Redwood"))
			|| T.Label.Contains(TEXT("Spruce")) || T.Label.Contains(TEXT("Oak"))
			|| T.Label.Contains(TEXT("Maple")) || T.Label.Contains(TEXT("Willow"))
			|| T.Label.Contains(TEXT("Pine")) || T.Label.Contains(TEXT("Ginkgo")) || T.Label.Contains(TEXT("Birch"));
		const int32 NumFerns = bShadeLoving ? (bIsHero ? 16 : 6) : 3;
		for (int32 f = 0; f < NumFerns; ++f)
		{
			const float Ang = Rng.FRandRange(0.f, 2.f * PI);
			const float Dist = T.TrunkRadiusCm + Rng.FRandRange(55.f, FMath::Min(380.f, T.CanopyRadiusCm * 0.62f));
			const double FX = T.XY.X + FMath::Cos(Ang) * Dist;
			const double FY = T.XY.Y + FMath::Sin(Ang) * Dist;
			if (NearStoneOrTrunk(FX, FY, 28.f)) continue;
			const float Sc = Rng.FRandRange(0.85f, 1.48f);
			if (H_Ferns) H_Ferns->AddInstance(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), FVector(FX, FY, 0.f), FVector(Sc, Sc, Sc * Rng.FRandRange(0.85f, 1.20f))));
		}

		// Tall sedge accent ring hugging the drip-line / mulch transition
		const int32 NumSedge = bIsHero ? 42 : 14;
		for (int32 s = 0; s < NumSedge; ++s)
		{
			const float Ang = Rng.FRandRange(0.f, 2.f * PI);
			const float Dist = T.TrunkRadiusCm + Rng.FRandRange(85.f, FMath::Max(260.f, T.CanopyRadiusCm * 0.85f));
			const double SX = T.XY.X + FMath::Cos(Ang) * Dist;
			const double SY = T.XY.Y + FMath::Sin(Ang) * Dist;
			if (NearStoneOrTrunk(SX, SY, 26.f)) continue;
			const float Sc = Rng.FRandRange(0.80f, 1.38f);
			if (H_TallSedge) H_TallSedge->AddInstance(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), FVector(SX, SY, 0.f), FVector(Sc, Sc, Sc * Rng.FRandRange(0.85f, 1.25f))));
		}

		// Species-matched real-photo fallen leaf / sakura petal drift under canopies!
		UHierarchicalInstancedStaticMeshComponent* LitH = nullptr;
		if (T.Label.Contains(TEXT("Oak"))) LitH = H_LitOak;
		else if (T.Label.Contains(TEXT("Maple"))) LitH = H_LitMaple;
		else if (T.Label.Contains(TEXT("Ginkgo"))) LitH = H_LitGinkgo;
		else if (T.Label.Contains(TEXT("Birch"))) LitH = H_LitBirch;
		else if (T.Label.Contains(TEXT("Sakura"))) LitH = H_LitSakura;
		if (LitH)
		{
			const int32 Count = bIsHero ? 260 : 90;
			for (int32 l = 0; l < Count; ++l)
			{
				const float Ang = Rng.FRandRange(0.f, 2.f * PI);
				const float Dist = T.TrunkRadiusCm + FMath::Sqrt(Rng.FRand()) * T.CanopyRadiusCm * 0.92f;
				const float Sc = Rng.FRandRange(0.75f, 1.45f);
				LitH->AddInstance(FTransform(
					FRotator(Rng.FRandRange(-4.f, 4.f), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(-4.f, 4.f)),
					FVector(T.XY.X + FMath::Cos(Ang) * Dist, T.XY.Y + FMath::Sin(Ang) * Dist, Rng.FRandRange(0.0f, 1.8f)),
					FVector(Sc, Sc, 1.0f)));
			}
		}
	}

	// C. Broad sunlit meadow grass carpet & clustered wildflower drifts (Biomes + Clumps!)
	auto ScatterZone = [&](double X0, double X1, double Y0, double Y1, int32 AreaMultiplier)
	{
		const int32 NumPoints = AreaMultiplier;
		for (int32 i = 0; i < NumPoints; ++i)
		{
			const double X = Rng.FRandRange(X0, X1);
			const double Y = Rng.FRandRange(Y0, Y1);
			
			// Macro biome noise (0..1)
			const float Biome = SmoothNoise2D(X * 0.0005f, Y * 0.0005f, 123u);
			// Micro clump noise (0..1)
			const float Micro = SmoothNoise2D(X * 0.002f, Y * 0.002f, 456u);
			
			if (NearStoneOrTrunk(X, Y, 18.f)) continue;
			
			if (Biome > 0.65f && Micro > 0.4f)
			{
				// Wildflower drift
				if (NearStoneOrTrunk(X, Y, 40.f)) continue;
				const float Sc = Rng.FRandRange(0.80f, 1.32f);
				if (H_Wildflower) H_Wildflower->AddInstance(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), FVector(X, Y, 0.f), FVector(Sc, Sc, Sc * Rng.FRandRange(0.85f, 1.25f))));
			}
			else if (Biome > 0.35f || Micro > 0.55f)
			{
				// Lush grass patch
				if (NearStoneOrTrunk(X, Y, 22.f)) continue;
				const float Sc = Rng.FRandRange(0.85f, 1.42f);
				if (H_LushGrass) H_LushGrass->AddInstance(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), FVector(X, Y, 0.f), FVector(Sc, Sc, Sc * Rng.FRandRange(0.80f, 1.32f))));
			}
			else if (Biome > 0.1f)
			{
				// Base short grass
				const float Sc = Rng.FRandRange(0.85f, 1.45f);
				if (H_ShortGrass) H_ShortGrass->AddInstance(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), FVector(X, Y, 0.f), FVector(Sc, Sc, Sc * Rng.FRandRange(0.80f, 1.25f))));
			}
			// Biome < 0.1 leaves open dirt/mulch patches!
		}
	};

	// Hero Row A + AB row + foreground sunlit meadow (plush fused carpet density!)
	ScatterZone(-6400.0, 6400.0, -9600.0, -1400.0, 65000);
	// Hero Row B (Conifers / Acacia / Redwood / Palm) + vantage meadow
	ScatterZone(-6400.0, 6400.0, -18200.0, -11000.0, 55000);
	// Classic showcase grove behind
	ScatterZone(-5800.0, 5800.0, -1400.0, 4600.0, 20000);

	
	// Phase C: Generate ULandscapeGrassType and RVT assets for Open World streaming!
	ULandscapeGrassType* GrassType = FindOrCreateGroundAsset<ULandscapeGrassType>(GRoot, TEXT("LG_PFT_MeadowEcology"));
	if (GrassType)
	{
		GrassType->GrassVarieties.Empty();
		auto AddVar = [&](UStaticMesh* InMesh, float Density, int32 StartC, int32 EndC, float MinS, float MaxS)
		{
			FGrassVariety V;
			V.GrassMesh = InMesh;
			V.GrassDensity.Default = Density;
			V.bUseGrid = true;
			V.StartCullDistance.Default = StartC;
			V.EndCullDistance.Default = EndC;
			V.Scaling = EGrassScaling::Uniform;
			V.ScaleX.Min = MinS;
			V.ScaleX.Max = MaxS;
			V.RandomRotation = true;
			V.AlignToSurface = true;
			GrassType->GrassVarieties.Add(V);
		};
		AddVar(SM_ShortGrass, 450.0f, 4800, 8200, 0.85f, 1.45f);
		AddVar(SM_LushGrass,  280.0f, 6200, 11500, 0.85f, 1.42f);
		AddVar(SM_TallSedge,  35.0f,  4800, 9000, 0.80f, 1.38f);
		AddVar(SM_Fern,       12.0f,  5200, 9800, 0.85f, 1.48f);
		AddVar(SM_Wildflower, 65.0f,  4200, 7600, 0.80f, 1.32f);
		GrassType->PostEditChange();
		SaveGroundAsset(GrassType);
	}

	URuntimeVirtualTexture* RVT = FindOrCreateGroundAsset<URuntimeVirtualTexture>(GRoot, TEXT("RVT_PFT_GroundColor"));
	if (RVT)
	{
		RVT->PostEditChange();
		SaveGroundAsset(RVT);
	}

EcoActor->MarkPackageDirty();
	UE_LOG(LogProceduralTreeEditor, Log, TEXT("GroundEcology populated: %d trees masked, ShortGrass=%d, LushGrass=%d, TallSedge=%d, Ferns=%d, Wildflowers=%d, Boulders=%d, Steps=%d"),
		Trees.Num(),
		H_ShortGrass ? H_ShortGrass->GetInstanceCount() : 0,
		H_LushGrass  ? H_LushGrass->GetInstanceCount() : 0,
		H_TallSedge  ? H_TallSedge->GetInstanceCount() : 0,
		H_Ferns      ? H_Ferns->GetInstanceCount() : 0,
		H_Wildflower ? H_Wildflower->GetInstanceCount() : 0,
		(H_BldA ? H_BldA->GetInstanceCount() : 0) + (H_BldB ? H_BldB->GetInstanceCount() : 0),
		H_Steps ? H_Steps->GetInstanceCount() : 0);
	return true;
}

namespace
{
	float SampleBenchmarkLandscapeHeightCm(double XCm, double YCm, double AreaHalfCm, double MaxElevCm)
	{
		const double NX = XCm / FMath::Max(1.0, AreaHalfCm);
		const double NY = YCm / FMath::Max(1.0, AreaHalfCm);
		const double Dist = FMath::Sqrt(NX * NX + NY * NY);
		const double T = FMath::Clamp(((NY * 0.65 + Dist * 0.45) - (-0.6)) / (0.95 - (-0.6)), 0.0, 1.0);
		const double Ridge = T * T * (3.0 - 2.0 * T);
		const double Hills = 0.5 + 0.5 * FMath::Sin(NX * 4.2) * FMath::Cos(NY * 3.8);
		const double SubHills = 0.5 + 0.5 * FMath::Sin(NX * 9.5 + 1.2) * FMath::Sin(NY * 8.7 - 0.8);
		return static_cast<float>(MaxElevCm * FMath::Clamp(Ridge * 0.78 + Hills * 0.16 + SubHills * 0.06, 0.0, 1.0));
	}

	UMaterial* CreateBenchmarkLandscapeGrassMaterial(
		const FString& MatFolder,
		UMaterialParameterCollection* MPC,
		UTexture2D* GrassAlb, UTexture2D* GrassNrm, UTexture2D* GrassORM,
		UTexture2D* MulchAlb, UTexture2D* MulchNrm, UTexture2D* MulchORM,
		UTexture2D* RockAlb,  UTexture2D* RockNrm,  UTexture2D* RockORM,
		ULandscapeGrassType* GrassType,
		float MaxElevCm)
	{
		UMaterial* Mat = FindOrCreateGroundAsset<UMaterial>(MatFolder, TEXT("M_PFT_BenchmarkLandscape_Grass"));
		if (!Mat) return nullptr;
		ClearMatPins(Mat);
		Mat->BlendMode = BLEND_Opaque;
		Mat->SetShadingModel(MSM_DefaultLit);
		Mat->bTangentSpaceNormal = true;

		auto* WP = AddMExpr<UMaterialExpressionWorldPosition>(Mat, -1450, -140);
		auto* VN = AddMExpr<UMaterialExpressionVertexNormalWS>(Mat, -1450, -40);

		auto* TexGrassA = AddTexObjP(Mat, TEXT("MeadowGrassAlbedo"), GrassAlb, SAMPLERTYPE_Color,  -1450, -680);
		auto* TexGrassN = AddTexObjP(Mat, TEXT("MeadowGrassNormal"), GrassNrm, SAMPLERTYPE_Normal, -1450, -540);
		auto* TexGrassO = AddTexObjP(Mat, TEXT("MeadowGrassORM"),    GrassORM, SAMPLERTYPE_Masks,  -1450, -400);
		auto* TexMulchA = AddTexObjP(Mat, TEXT("ForestMulchAlbedo"), MulchAlb, SAMPLERTYPE_Color,  -1450,  120);
		auto* TexMulchN = AddTexObjP(Mat, TEXT("ForestMulchNormal"), MulchNrm, SAMPLERTYPE_Normal, -1450,  260);
		auto* TexMulchO = AddTexObjP(Mat, TEXT("ForestMulchORM"),    MulchORM, SAMPLERTYPE_Masks,  -1450,  400);
		auto* TexRockA  = AddTexObjP(Mat, TEXT("MossRockAlbedo"),    RockAlb,  SAMPLERTYPE_Color,  -1450,  560);
		auto* TexRockN  = AddTexObjP(Mat, TEXT("MossRockNormal"),    RockNrm,  SAMPLERTYPE_Normal, -1450,  700);
		auto* TexRockO  = AddTexObjP(Mat, TEXT("MossRockORM"),       RockORM,  SAMPLERTYPE_Masks,  -1450,  840);

		auto* P_MaxElev = AddScalarP(Mat, TEXT("MaxElevationCm"), MaxElevCm, -1040, -340);
		auto* P_Spec    = AddScalarP(Mat, TEXT("SpecularAmount"), 0.18f, -380, -340);
		auto* MPC_Day   = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_SeasonDayNormalized, -1040, -240);
		auto* MPC_Temp  = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_GlobalBaseTempC, -1040, -170);
		auto* MPC_Snow  = AddMPC(Mat, MPC, UClimateSeasonSubsystem::Param_SnowAccumulation, -1040, -100);

		// 1. Main 4-Biome Photo-PBR Landscape Surface (Meadow Grass -> Woodland Mulch -> Mossy Granite -> Alpine Snow)
		auto* C = AddMExpr<UMaterialExpressionCustom>(Mat, -380, -80);
		C->Description = TEXT("PFT_BenchmarkLandscape_4BiomePBR");
		C->OutputType = CMOT_Float3;
		C->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/GroundEcology.ush"));
		C->Inputs.Empty();
		C->AdditionalOutputs.Empty();
		auto AddOut = [&](const TCHAR* Name, ECustomMaterialOutputType T)
		{
			auto& O = C->AdditionalOutputs.AddDefaulted_GetRef();
			O.OutputName = Name;
			O.OutputType = T;
		};
		AddOut(TEXT("OutRough"), CMOT_Float1);
		AddOut(TEXT("OutNorm"),  CMOT_Float3);

		AddCIn(C, TEXT("WorldPos"), WP);
		AddCIn(C, TEXT("WorldNorm"), VN);
		AddCIn(C, TEXT("GrassA"), TexGrassA);
		AddCIn(C, TEXT("GrassN"), TexGrassN);
		AddCIn(C, TEXT("GrassO"), TexGrassO);
		AddCIn(C, TEXT("MulchA"), TexMulchA);
		AddCIn(C, TEXT("MulchN"), TexMulchN);
		AddCIn(C, TEXT("MulchO"), TexMulchO);
		AddCIn(C, TEXT("RockA"),  TexRockA);
		AddCIn(C, TEXT("RockN"),  TexRockN);
		AddCIn(C, TEXT("RockO"),  TexRockO);
		AddCIn(C, TEXT("MaxElev"), P_MaxElev);
		AddCIn(C, TEXT("SeasonDay"), MPC_Day);
		AddCIn(C, TEXT("BaseTempC"), MPC_Temp);
		AddCIn(C, TEXT("GlobalSnow"), MPC_Snow);

		C->Code = TEXT(
			"float H01 = saturate(WorldPos.z / max(1000.0f, MaxElev));\n"
			"float Steep = saturate(1.0f - WorldNorm.z);\n"
			"float MacroN = PFT_Fbm3D(WorldPos * 0.00028f + float3(3.7f, 1.9f, 5.1f));\n"
			"float MidN   = PFT_Fbm3D(WorldPos * 0.0018f + float3(11.3f, 5.7f, 2.1f));\n"
			"float2 UVClose = WorldPos.xy * 0.0036f;\n"
			"float2 UVFar   = PFT_RotateUV(WorldPos.xy * 0.00085f, 0.645f);\n"
			"float3 GA1 = Texture2DSample(GrassA, GrassASampler, UVClose).rgb;\n"
			"float3 GA2 = Texture2DSample(GrassA, GrassASampler, UVFar).rgb;\n"
			"float3 MA1 = Texture2DSample(MulchA, MulchASampler, UVClose * 1.12f).rgb;\n"
			"float3 MA2 = Texture2DSample(MulchA, MulchASampler, UVFar * 1.20f).rgb;\n"
			"float3 RA1 = Texture2DSample(RockA,  RockASampler,  UVClose * 0.65f).rgb;\n"
			"float3 RA2 = Texture2DSample(RockA,  RockASampler,  UVFar * 0.72f).rgb;\n"
			"float2 GN1xy = Texture2DSample(GrassN, GrassNSampler, UVClose).rg * 2.0f - 1.0f;\n"
			"float2 GN2xy = Texture2DSample(GrassN, GrassNSampler, UVFar).rg * 2.0f - 1.0f;\n"
			"float2 MN1xy = Texture2DSample(MulchN, MulchNSampler, UVClose * 1.12f).rg * 2.0f - 1.0f;\n"
			"float2 MN2xy = Texture2DSample(MulchN, MulchNSampler, UVFar * 1.20f).rg * 2.0f - 1.0f;\n"
			"float2 RNxy  = Texture2DSample(RockN,  RockNSampler,  UVClose * 0.65f).rg * 2.0f - 1.0f;\n"
			"float3 GN1 = float3(GN1xy, sqrt(saturate(1.0f - dot(GN1xy, GN1xy))));\n"
			"float3 GN2 = float3(GN2xy, sqrt(saturate(1.0f - dot(GN2xy, GN2xy))));\n"
			"float3 MN1 = float3(MN1xy, sqrt(saturate(1.0f - dot(MN1xy, MN1xy))));\n"
			"float3 MN2 = float3(MN2xy, sqrt(saturate(1.0f - dot(MN2xy, MN2xy))));\n"
			"float3 RN  = float3(RNxy,  sqrt(saturate(1.0f - dot(RNxy,  RNxy))));\n"
			"float GR = Texture2DSample(GrassO, GrassOSampler, UVClose).g;\n"
			"float MR = Texture2DSample(MulchO, MulchOSampler, UVClose * 1.12f).g;\n"
			"float RR = Texture2DSample(RockO,  RockOSampler,  UVClose * 0.65f).g;\n"
			"// Lush meadow turf dominates valleys & sunlit clearings; warm mulch patches blend naturally in mid forest!\n"
			"float MulchMask = saturate(smoothstep(0.20f, 0.56f, H01 + (MacroN - 0.5f) * 0.34f) * (0.45f + 0.55f * MidN));\n"
			"FPFTGroundSurfaceResult MeadowR = PFT_EvaluateGroundMeadow(GA1, GA2, MA1, MA2, GN1, GN2, MN1, MN2, GR, MR, MulchMask * 0.68f, WorldPos, SeasonDay, BaseTempC, 0.0f);\n"
			"// Crisp mossy granite on steep mountain slopes\n"
			"float RockMask = smoothstep(0.11f, 0.28f, Steep + (MidN - 0.5f) * 0.08f);\n"
			"float3 RockCol = lerp(RA1, RA2, 0.42f) * lerp(0.84f, 1.14f, MidN);\n"
			"float3 SurfCol = lerp(MeadowR.Albedo, RockCol, RockMask);\n"
			"float  SurfRgh = lerp(MeadowR.Roughness, clamp(RR * 1.05f, 0.72f, 0.94f), RockMask);\n"
			"float3 SurfNrm = normalize(lerp(MeadowR.NormalTS, RN, RockMask));\n"
			"// Alpine snowline across upper spruce ridges (modulated cleanly by GlobalSnow!)\n"
			"float SnowEff = saturate(smoothstep(0.56f, 0.82f, H01 + (MacroN - 0.48f) * 0.22f) * (1.0f - smoothstep(0.18f, 0.38f, Steep)) * max(0.35f, GlobalSnow));\n"
			"float3 SnowCol = float3(0.64f, 0.70f, 0.78f) * lerp(0.88f, 1.04f, MidN);\n"
			"SurfCol = lerp(SurfCol, SnowCol, SnowEff);\n"
			"SurfRgh = lerp(SurfRgh, 0.48f, SnowEff);\n"
			"SurfNrm = normalize(lerp(SurfNrm, float3(0.0f, 0.0f, 1.0f), SnowEff * 0.75f));\n"
			"OutRough = SurfRgh;\n"
			"OutNorm  = SurfNrm;\n"
			"return SurfCol;\n");
		C->RebuildOutputs();

		auto* Ed = Mat->GetEditorOnlyData();
		Ed->BaseColor.Connect(0, C);
		Ed->Specular.Connect(0, P_Spec);
		Ed->Roughness.Connect(1, C);
		Ed->Normal.Connect(2, C);

		// 2. Native UE 5.9 LandscapeGrassOutput: GPU-streamed grass, ferns & wildflowers across the full 1.7km valley!
		if (GrassType)
		{
			auto* GrassMaskNode = AddMExpr<UMaterialExpressionCustom>(Mat, -380, 320);
			GrassMaskNode->Description = TEXT("PFT_BenchmarkLandscape_GrassWeight");
			GrassMaskNode->OutputType = CMOT_Float1;
			GrassMaskNode->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/GroundEcology.ush"));
			GrassMaskNode->Inputs.Empty();
			AddCIn(GrassMaskNode, TEXT("WorldPos"), WP);
			AddCIn(GrassMaskNode, TEXT("WorldNorm"), VN);
			AddCIn(GrassMaskNode, TEXT("MaxElev"), P_MaxElev);
			GrassMaskNode->Code = TEXT(
				"float H01 = saturate(WorldPos.z / max(1000.0f, MaxElev));\n"
				"float Steep = saturate(1.0f - WorldNorm.z);\n"
				"float MacroN = PFT_Fbm3D(WorldPos * 0.00032f + float3(2.1f, 7.3f, 4.5f));\n"
				"float ElevFade = 1.0f - smoothstep(0.46f, 0.66f, H01 + (MacroN - 0.5f) * 0.16f);\n"
				"float SlopeFade = 1.0f - smoothstep(0.10f, 0.24f, Steep);\n"
				"float PatchDensity = lerp(0.45f, 1.0f, smoothstep(0.22f, 0.78f, MacroN));\n"
				"return saturate(ElevFade * SlopeFade * PatchDensity);\n");
			GrassMaskNode->RebuildOutputs();

			auto* GrassOut = AddMExpr<UMaterialExpressionLandscapeGrassOutput>(Mat, -40, 320);
			GrassOut->GrassTypes.Empty();
			FGrassInput& GIn = GrassOut->GrassTypes.AddDefaulted_GetRef();
			GIn.Name = TEXT("MeadowGrass");
			GIn.GrassType = GrassType;
			GIn.Input.Connect(0, GrassMaskNode);
		}

		Mat->PreEditChange(nullptr);
		Mat->PostEditChange();
		SaveGroundAsset(Mat);
		return Mat;
	}
} // namespace

bool FGroundEcologyBuilder::BuildBenchmarkLandscapeAndGrass(
	UWorld* World,
	float AreaSizeMeters,
	float MaxElevationMeters,
	const FString& RootPackageFolder)
{
	if (!World)
	{
		UE_LOG(LogProceduralTreeEditor, Error, TEXT("BuildBenchmarkLandscapeAndGrass: null UWorld."));
		return false;
	}

	const FString GRoot = RootPackageFolder / TEXT("GroundEcology");
	const FString GTex  = GRoot / TEXT("Textures");
	const FString GMat  = GRoot / TEXT("Materials");
	const FString GMesh = GRoot / TEXT("Meshes");

	// 1. Load Climate MPC + studio-photo ground textures & grass meshes (generate if missing)
	UMaterialParameterCollection* MPC = LoadObject<UMaterialParameterCollection>(
		nullptr, *(RootPackageFolder / TEXT("Core/MPC_ClimateSeason.MPC_ClimateSeason")));
	if (!MPC)
	{
		MPC = FTreeAssetFactory::CreateOrUpdateClimateMPC(RootPackageFolder / TEXT("Core"));
	}

	auto LoadOrBakeTex = [&](const TCHAR* Name, const TCHAR* RelPng, bool bSRGB, TextureCompressionSettings Comp, TextureAddress Addr) -> UTexture2D*
	{
		const FString FullPath = GTex / Name + TEXT(".") + Name;
		if (UTexture2D* Existing = LoadObject<UTexture2D>(nullptr, *FullPath))
		{
			return Existing;
		}
		return LoadAndSaveGroundTex(GTex, Name, RelPng, bSRGB, Comp, Addr);
	};

	UTexture2D* GrassAlb = LoadOrBakeTex(TEXT("T_Ground_MeadowGrass_Albedo"), TEXT("Textures/Ground/T_Ground_MeadowGrass_Albedo.png"), true,  TC_Default,   TA_Wrap);
	UTexture2D* GrassNrm = LoadOrBakeTex(TEXT("T_Ground_MeadowGrass_Normal"), TEXT("Textures/Ground/T_Ground_MeadowGrass_Normal.png"), false, TC_Normalmap, TA_Wrap);
	UTexture2D* GrassORM = LoadOrBakeTex(TEXT("T_Ground_MeadowGrass_ORM"),    TEXT("Textures/Ground/T_Ground_MeadowGrass_ORM.png"),    false, TC_Masks,     TA_Wrap);
	UTexture2D* MulchAlb = LoadOrBakeTex(TEXT("T_Ground_ForestMulch_Albedo"), TEXT("Textures/Ground/T_Ground_ForestMulch_Albedo.png"), true,  TC_Default,   TA_Wrap);
	UTexture2D* MulchNrm = LoadOrBakeTex(TEXT("T_Ground_ForestMulch_Normal"), TEXT("Textures/Ground/T_Ground_ForestMulch_Normal.png"), false, TC_Normalmap, TA_Wrap);
	UTexture2D* MulchORM = LoadOrBakeTex(TEXT("T_Ground_ForestMulch_ORM"),    TEXT("Textures/Ground/T_Ground_ForestMulch_ORM.png"),    false, TC_Masks,     TA_Wrap);
	UTexture2D* RockAlb  = LoadOrBakeTex(TEXT("T_Ground_MossGranite_Albedo"), TEXT("Textures/Ground/T_Ground_MossGranite_Albedo.png"), true,  TC_Default,   TA_Wrap);
	UTexture2D* RockNrm  = LoadOrBakeTex(TEXT("T_Ground_MossGranite_Normal"), TEXT("Textures/Ground/T_Ground_MossGranite_Normal.png"), false, TC_Normalmap, TA_Wrap);
	UTexture2D* RockORM  = LoadOrBakeTex(TEXT("T_Ground_MossGranite_ORM"),    TEXT("Textures/Ground/T_Ground_MossGranite_ORM.png"),    false, TC_Masks,     TA_Wrap);

	auto LoadMesh = [&](const TCHAR* Name) -> UStaticMesh*
	{
		return LoadObject<UStaticMesh>(nullptr, *(GMesh / Name + TEXT(".") + Name));
	};
	UStaticMesh* SM_ShortGrass = LoadMesh(TEXT("SM_GrassClump_Short"));
	UStaticMesh* SM_LushGrass  = LoadMesh(TEXT("SM_GrassClump_Lush"));
	UStaticMesh* SM_TallSedge  = LoadMesh(TEXT("SM_GrassClump_Tall"));
	UStaticMesh* SM_Fern       = LoadMesh(TEXT("SM_WoodlandFern"));
	UStaticMesh* SM_Wildflower = LoadMesh(TEXT("SM_Wildflower_Clump"));

	if (!GrassAlb || !MulchAlb || !RockAlb || !SM_ShortGrass || !SM_LushGrass)
	{
		UE_LOG(LogProceduralTreeEditor, Error, TEXT("BuildBenchmarkLandscapeAndGrass: missing GroundEcology textures or grass meshes! Run BuildAndPopulateGroundEcology first."));
		return false;
	}

	// 2. Create/update open-world ULandscapeGrassType (smooth streaming & distance culling for 60+ FPS across 1.7km!)
	ULandscapeGrassType* GrassType = FindOrCreateGroundAsset<ULandscapeGrassType>(GRoot, TEXT("LG_PFT_BenchmarkMeadow"));
	if (GrassType)
	{
		GrassType->GrassVarieties.Empty();
		auto AddVar = [&](UStaticMesh* InMesh, float Density, int32 StartC, int32 EndC, float MinS, float MaxS, bool bShadow)
		{
			if (!InMesh) return;
			FGrassVariety V;
			V.GrassMesh = InMesh;
			V.GrassDensity.Default = Density;
			V.bUseGrid = true;
			V.PlacementJitter = 1.0f;
			V.StartCullDistance.Default = StartC;
			V.EndCullDistance.Default = EndC;
			V.Scaling = EGrassScaling::Uniform;
			V.ScaleX.Min = MinS;
			V.ScaleX.Max = MaxS;
			V.RandomRotation = true;
			V.AlignToSurface = true;
			V.bCastDynamicShadow = bShadow;
			V.bKeepInstanceBufferCPUCopy = false;
			GrassType->GrassVarieties.Add(V);
		};
		AddVar(SM_ShortGrass, 240.0f, 4800,  8600, 0.90f, 1.55f, false);
		AddVar(SM_LushGrass,  165.0f, 5400,  9800, 0.95f, 1.50f, false);
		AddVar(SM_TallSedge,   26.0f, 3800,  7200, 0.85f, 1.40f, true);
		AddVar(SM_Fern,        16.0f, 4200,  7800, 0.85f, 1.45f, true);
		AddVar(SM_Wildflower,  34.0f, 3600,  6800, 0.85f, 1.35f, false);
		GrassType->PostEditChange();
		SaveGroundAsset(GrassType);
	}

	// 3. Build 4-biome photo-PBR Landscape Material with LandscapeGrassOutput wired to LG_PFT_BenchmarkMeadow
	const double AreaHalfCm = static_cast<double>(AreaSizeMeters) * 50.0;
	const double MaxElevCm  = static_cast<double>(MaxElevationMeters) * 100.0;
	UMaterial* LandscapeMat = CreateBenchmarkLandscapeGrassMaterial(
		GMat, MPC,
		GrassAlb, GrassNrm, GrassORM,
		MulchAlb, MulchNrm, MulchORM,
		RockAlb,  RockNrm,  RockORM,
		GrassType,
		static_cast<float>(MaxElevCm));
	if (!LandscapeMat)
	{
		return false;
	}

	// 4. Remove old coarse ProceduralMeshComponent terrain on BenchmarkForest actor & any prior ALandscape
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (Cast<ALandscape>(A))
		{
			World->DestroyActor(A);
			continue;
		}
		TArray<UProceduralMeshComponent*> ProcComps;
		A->GetComponents<UProceduralMeshComponent>(ProcComps);
		for (UProceduralMeshComponent* PC : ProcComps)
		{
			if (PC && PC->GetName().Contains(TEXT("Terrain")))
			{
				PC->ClearAllMeshSections();
				PC->UnregisterComponent();
				PC->DestroyComponent();
				A->MarkPackageDirty();
				UE_LOG(LogProceduralTreeEditor, Log, TEXT("Removed legacy ProceduralMesh terrain '%s' from '%s'."), *PC->GetName(), *A->GetActorLabel());
			}
		}
	}

	// 5. Spawn crisp 505x505 ALandscape (8x8 components x 63 quads) matching the exact 20k-tree elevation formula!
	constexpr int32 ComponentsXY = 8;
	constexpr int32 SectionsPerComp = 1;
	constexpr int32 QuadsPerSection = 63;
	constexpr int32 QuadsTotal = ComponentsXY * SectionsPerComp * QuadsPerSection; // 504
	constexpr int32 VertsTotal = QuadsTotal + 1;                                   // 505

	const double SpanCm = AreaHalfCm * 2.16; // 1728m span covering the full 1600m forest with clean border
	const double HalfSpanCm = SpanCm * 0.5;
	const double ScaleXY = SpanCm / static_cast<double>(QuadsTotal);
	const double MidZCm = MaxElevCm * 0.5;
	// UE Landscape height encoding: WorldZ = ActorZ + (uint16 - 32768) * (ScaleZ / 128.0)
	const double ScaleZ = (MaxElevCm * 1.06) / 512.0; // Covers [-3% .. +103%] of MaxElevCm with sub-cm precision!
	const double InvStepZ = 128.0 / FMath::Max(1e-4, ScaleZ);

	TArray<uint16> Heights;
	Heights.SetNumUninitialized(VertsTotal * VertsTotal);
	for (int32 iy = 0; iy < VertsTotal; ++iy)
	{
		const double WY = -HalfSpanCm + static_cast<double>(iy) * ScaleXY;
		for (int32 ix = 0; ix < VertsTotal; ++ix)
		{
			const double WX = -HalfSpanCm + static_cast<double>(ix) * ScaleXY;
			// Match the original -18cm offset so all 20,000 tree root flares embed solidly with zero floating trunks!
			const double TargetZ = static_cast<double>(SampleBenchmarkLandscapeHeightCm(WX, WY, AreaHalfCm, MaxElevCm)) - 18.0;
			const int32 Encoded = FMath::Clamp(FMath::RoundToInt(32768.0 + (TargetZ - MidZCm) * InvStepZ), 0, 65535);
			Heights[iy * VertsTotal + ix] = static_cast<uint16>(Encoded);
		}
	}

	TMap<FGuid, TArray<uint16>> HeightDataPerLayer;
	HeightDataPerLayer.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> MaterialLayerDataPerLayer;
	MaterialLayerDataPerLayer.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());

	FActorSpawnParameters SpawnP;
	SpawnP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALandscape* Landscape = World->SpawnActor<ALandscape>(
		FVector(-HalfSpanCm, -HalfSpanCm, MidZCm),
		FRotator::ZeroRotator,
		SpawnP);
	if (!Landscape)
	{
		UE_LOG(LogProceduralTreeEditor, Error, TEXT("BuildBenchmarkLandscapeAndGrass: failed to spawn ALandscape."));
		return false;
	}

	Landscape->SetActorLabel(TEXT("BenchmarkForest_Landscape"));
	Landscape->LandscapeMaterial = LandscapeMat;
	Landscape->SetActorRelativeScale3D(FVector(ScaleXY, ScaleXY, ScaleZ));
	Landscape->StaticLightingLOD = 0;
	Landscape->Import(
		FGuid::NewGuid(),
		0, 0,
		VertsTotal - 1, VertsTotal - 1,
		SectionsPerComp,
		QuadsPerSection,
		HeightDataPerLayer,
		TEXT(""),
		MaterialLayerDataPerLayer,
		ELandscapeImportAlphamapType::Additive,
		TArrayView<const FLandscapeLayer>());

	if (ULandscapeInfo* Info = Landscape->GetLandscapeInfo())
	{
		Info->UpdateLayerInfoMap(Landscape);
	}
	Landscape->UpdateAllComponentMaterialInstances(true);
	Landscape->RecreateCollisionComponents();
	Landscape->FlushGrassComponents();
	Landscape->MarkPackageDirty();

	UE_LOG(LogProceduralTreeEditor, Log,
		TEXT("Built Benchmark ALandscape '%s' (%dx%d verts, %.1fm x %.1fm, MaxElev=%.1fm) with M_PFT_BenchmarkLandscape_Grass + LG_PFT_BenchmarkMeadow!"),
		*Landscape->GetActorLabel(), VertsTotal, VertsTotal, SpanCm * 0.01, SpanCm * 0.01, MaxElevationMeters);
	return true;
}
