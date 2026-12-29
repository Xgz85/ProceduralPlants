#include "Benchmark/TreeBenchmarkSceneBuilder.h"

#include "Baking/TreeAssetFactory.h"
#include "Baking/TreeStaticMeshExporter.h"
#include "Climate/ClimateSeasonSubsystem.h"
#include "Core/ForestScatterCore.h"
#include "Data/TreeSpeciesDataAsset.h"
#include "Data/TreeVariantPoolAsset.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "ProceduralMeshComponent.h"
#include "ProceduralTreeEditorModule.h"
#include "ProceduralTreeRuntimeModule.h"
#include "Runtime/ProceduralTreeBudgetSubsystem.h"
#include "Runtime/ProceduralTreeForestComponent.h"

namespace
{
	/** Procedural rolling mountain-valley heightfield (cm) for testing altitude temperature & snowline gradients */
	float SampleBenchmarkTerrainZCm(float XCm, float YCm, float AreaHalfCm, float MaxElevCm, PFT::Vec3& OutNormal)
	{
		const float NX = XCm / FMath::Max(1.0f, AreaHalfCm);
		const float NY = YCm / FMath::Max(1.0f, AreaHalfCm);
		const float DistFromCenter = FMath::Sqrt(NX * NX + NY * NY);
		const float RidgeBias = PFT::SmoothStep(-0.6f, 0.95f, NY * 0.65f + DistFromCenter * 0.45f);
		const float Hills = 0.5f + 0.5f * FMath::Sin(NX * 4.2f) * FMath::Cos(NY * 3.8f);
		const float SubHills = 0.5f + 0.5f * FMath::Sin(NX * 9.5f + 1.2f) * FMath::Sin(NY * 8.7f - 0.8f);
		const float Z = MaxElevCm * PFT::Clamp(RidgeBias * 0.78f + Hills * 0.16f + SubHills * 0.06f, 0.0f, 1.0f);

		const float Eps = 250.0f;
		auto EvalZ = [&](float QX, float QY) -> float
		{
			const float QNX = QX / FMath::Max(1.0f, AreaHalfCm);
			const float QNY = QY / FMath::Max(1.0f, AreaHalfCm);
			const float QDist = FMath::Sqrt(QNX * QNX + QNY * QNY);
			const float QRidge = PFT::SmoothStep(-0.6f, 0.95f, QNY * 0.65f + QDist * 0.45f);
			const float QHills = 0.5f + 0.5f * FMath::Sin(QNX * 4.2f) * FMath::Cos(QNY * 3.8f);
			const float QSub = 0.5f + 0.5f * FMath::Sin(QNX * 9.5f + 1.2f) * FMath::Sin(QNY * 8.7f - 0.8f);
			return MaxElevCm * PFT::Clamp(QRidge * 0.78f + QHills * 0.16f + QSub * 0.06f, 0.0f, 1.0f);
		};

		const float ZX = EvalZ(XCm + Eps, YCm);
		const float ZY = EvalZ(XCm, YCm + Eps);

		const PFT::Vec3 TanX(Eps, 0.0f, ZX - Z);
		const PFT::Vec3 TanY(0.0f, Eps, ZY - Z);
		OutNormal = PFT::Vec3::Cross(TanX, TanY).Normalized(PFT::Vec3(0.0f, 0.0f, 1.0f));
		if (OutNormal.Z < 0.0f)
		{
			OutNormal = -OutNormal;
		}
		return Z;
	}

	/** Build procedural mountain-valley terrain with realistic multi-frequency forest floor shading (moss, leaf litter, rock & alpine snow) */
	void BuildBenchmarkTerrainMesh(
		AActor* OwnerActor,
		USceneComponent* ParentComp,
		float AreaHalfCm,
		float MaxElevCm)
	{
		UProceduralMeshComponent* TerrainMesh = NewObject<UProceduralMeshComponent>(OwnerActor, TEXT("BenchmarkTerrainMesh"));
		TerrainMesh->SetMobility(EComponentMobility::Static);
		OwnerActor->AddInstanceComponent(TerrainMesh);
		TerrainMesh->SetupAttachment(ParentComp);
		TerrainMesh->RegisterComponent();

		constexpr int32 GridN = 112;
		const int32 VertsPerRow = GridN + 1;
		TArray<FVector> Verts;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FLinearColor> Colors;
		TArray<int32> Tris;
		Verts.Reserve(VertsPerRow * VertsPerRow);
		Normals.Reserve(VertsPerRow * VertsPerRow);
		UVs.Reserve(VertsPerRow * VertsPerRow);
		Colors.Reserve(VertsPerRow * VertsPerRow);
		Tris.Reserve(GridN * GridN * 6);

		const float SpanCm = AreaHalfCm * 2.15f;
		const float HalfSpan = SpanCm * 0.5f;

		for (int32 iy = 0; iy <= GridN; ++iy)
		{
			const float V = static_cast<float>(iy) / static_cast<float>(GridN);
			const float Y = -HalfSpan + V * SpanCm;
			for (int32 ix = 0; ix <= GridN; ++ix)
			{
				const float U = static_cast<float>(ix) / static_cast<float>(GridN);
				const float X = -HalfSpan + U * SpanCm;
				PFT::Vec3 N;
				const float Z = SampleBenchmarkTerrainZCm(X, Y, AreaHalfCm, MaxElevCm, N);
				Verts.Add(FVector(X, Y, Z - 20.0f));
				Normals.Add(PFT::ToFVector(N));
				UVs.Add(FVector2D(U * 40.0f, V * 40.0f));

				// Encode normalized altitude (R) & steepness (G) in vertex color for world-space procedural PBR forest floor shader
				const float H01 = PFT::Saturate(Z / FMath::Max(1.0f, MaxElevCm));
				const float Steep01 = PFT::Saturate(1.0f - N.Z);
				Colors.Add(FLinearColor(H01, Steep01, 0.0f, 1.0f));
			}
		}

		for (int32 iy = 0; iy < GridN; ++iy)
		{
			for (int32 ix = 0; ix < GridN; ++ix)
			{
				const int32 I00 = iy * VertsPerRow + ix;
				const int32 I10 = I00 + 1;
				const int32 I01 = I00 + VertsPerRow;
				const int32 I11 = I01 + 1;
				Tris.Add(I00); Tris.Add(I01); Tris.Add(I10);
				Tris.Add(I10); Tris.Add(I01); Tris.Add(I11);
			}
		}

		TArray<FProcMeshTangent> EmptyTangents;
		TerrainMesh->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, EmptyTangents, false, false);

		// Multi-frequency organic forest-floor material (dark damp humus/moss -> fallen amber leaf litter -> granite scree -> clumpy alpine snow)
		UMaterial* TerrainMat = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		TerrainMat->BlendMode = BLEND_Opaque;
		TerrainMat->SetShadingModel(MSM_DefaultLit);

		UMaterialExpressionWorldPosition* WP = NewObject<UMaterialExpressionWorldPosition>(TerrainMat);
		UMaterialExpressionVertexColor* VC = NewObject<UMaterialExpressionVertexColor>(TerrainMat);
		UMaterialExpressionVertexNormalWS* VN = NewObject<UMaterialExpressionVertexNormalWS>(TerrainMat);
		UMaterialExpressionCustom* FloorCustom = NewObject<UMaterialExpressionCustom>(TerrainMat);
		FloorCustom->Description = TEXT("PFT_ProceduralForestFloor");
		FloorCustom->OutputType = CMOT_Float3;
		FloorCustom->IncludeFilePaths.Add(TEXT("/Plugin/ProceduralFoliageTree/Private/TreePhenologyClimate.ush"));
		FloorCustom->Inputs.Empty();
		FloorCustom->AdditionalOutputs.Empty();

		FCustomOutput& OutRough = FloorCustom->AdditionalOutputs.AddDefaulted_GetRef();
		OutRough.OutputName = TEXT("OutRough");
		OutRough.OutputType = CMOT_Float1;

		auto WireIn = [&](FName Name, UMaterialExpression* Expr)
		{
			FCustomInput& In = FloorCustom->Inputs.AddDefaulted_GetRef();
			In.InputName = Name;
			In.Input.Connect(0, Expr);
		};
		WireIn(TEXT("WorldPos"), WP);
		WireIn(TEXT("VertCol"), VC);
		WireIn(TEXT("WorldNorm"), VN);

		FloorCustom->Code = TEXT(
			"float H01 = VertCol.r;\n"
			"float Steep = saturate(1.0f - WorldNorm.z);\n"
			"float MacroN = PFT_Fbm3D(WorldPos * 0.00045f);\n"
			"float MidN   = PFT_Fbm3D(WorldPos * 0.0042f + float3(11.3f, 5.7f, 2.1f));\n"
			"float MicroN = PFT_Fbm3D(WorldPos * 0.032f  + float3(3.1f, 17.9f, 8.4f));\n"
			"// Physically grounded linear forest floor palette (never washed out!)\n"
			"float3 DampMossSoil = lerp(float3(0.028f, 0.044f, 0.018f), float3(0.055f, 0.042f, 0.025f), MidN);\n"
			"float3 LeafLitter   = lerp(float3(0.078f, 0.045f, 0.018f), float3(0.125f, 0.068f, 0.022f), MicroN);\n"
			"float3 GraniteRock  = lerp(float3(0.065f, 0.062f, 0.058f), float3(0.145f, 0.138f, 0.132f), MidN * 0.6f + MicroN * 0.4f);\n"
			"float3 AlpineSnow   = float3(0.62f, 0.68f, 0.76f) * lerp(0.86f, 1.04f, MidN);\n"
			"float LitterMask = smoothstep(0.12f, 0.56f, H01 + (MacroN - 0.5f) * 0.25f) * (1.0f - smoothstep(0.55f, 0.80f, H01));\n"
			"float3 Ground = lerp(DampMossSoil, LeafLitter, saturate(LitterMask * (0.45f + 0.55f * MidN)));\n"
			"float RockMask = smoothstep(0.09f, 0.24f, Steep + (MidN - 0.5f) * 0.08f);\n"
			"Ground = lerp(Ground, GraniteRock, RockMask);\n"
			"float SnowMask = smoothstep(0.58f, 0.84f, H01 + (MacroN - 0.48f) * 0.22f) * (1.0f - smoothstep(0.18f, 0.36f, Steep));\n"
			"Ground = lerp(Ground, AlpineSnow, SnowMask);\n"
			"Ground *= lerp(0.76f, 1.16f, MicroN);\n"
			"OutRough = lerp(lerp(0.94f, 0.84f, RockMask), 0.46f, SnowMask);\n"
			"return Ground;\n");
		FloorCustom->RebuildOutputs();

		TerrainMat->GetExpressionCollection().AddExpression(WP);
		TerrainMat->GetExpressionCollection().AddExpression(VC);
		TerrainMat->GetExpressionCollection().AddExpression(VN);
		TerrainMat->GetExpressionCollection().AddExpression(FloorCustom);
		TerrainMat->GetEditorOnlyData()->BaseColor.Connect(0, FloorCustom);
		TerrainMat->GetEditorOnlyData()->Roughness.Connect(1, FloorCustom);
		TerrainMat->PreEditChange(nullptr);
		TerrainMat->PostEditChange();
		TerrainMesh->SetMaterial(0, TerrainMat);
	}
} // namespace

AActor* FTreeBenchmarkSceneBuilder::SpawnBenchmarkForest(
	UWorld* World,
	int32 TargetTreeCount,
	float AreaSizeMeters,
	float MaxElevationMeters,
	bool bUseNanitePipeline)
{
	if (!World)
	{
		return nullptr;
	}

	const double StartSec = FPlatformTime::Seconds();
	const int32 ClampedTrees = FMath::Clamp(TargetTreeCount, 1000, 50000);
	const FString ModeTag = bUseNanitePipeline ? TEXT("Nanite") : TEXT("ClassicLOD");
	const FString BenchFolder = FString::Printf(TEXT("/Game/ProceduralTrees/Benchmark_%s"), *ModeTag);

	// 1. Ensure all 9 Core Species Presets & 1024x1024 PBR Textures exist
	const FTreeCoreAssetBundle Core = FTreeAssetFactory::InitializeOrRebuildCoreAssets();
	if (Core.PresetSpeciesAssets.Num() < 8)
	{
		UE_LOG(LogProceduralTreeEditor, Error, TEXT("Failed to initialize v2.0 species presets for multi-biome benchmark."));
		return nullptr;
	}

	// Select 4 ecologically distinct species across mountain elevation zones:
	//   [0] BroadleafOak    (Valley & lower foothill canopy backbone)
	//   [4] JapaneseMaple   (Crimson autumn accents along valley & foothill slopes)
	//   [7] SilverBirch     (Chalk-white multi-stem birch groves in mid-slopes)
	//   [5] AlpineSpruce    (Snowy dark-emerald conifer spires dominating upper ridges)
	UTreeSpeciesDataAsset* OakSpecies    = Core.PresetSpeciesAssets[0];
	UTreeSpeciesDataAsset* MapleSpecies  = Core.PresetSpeciesAssets[4];
	UTreeSpeciesDataAsset* BirchSpecies  = Core.PresetSpeciesAssets[7];
	UTreeSpeciesDataAsset* SpruceSpecies = Core.PresetSpeciesAssets[5];

	const ETreeRenderPipelineModeBP TargetPipe = bUseNanitePipeline
		? ETreeRenderPipelineModeBP::NaniteFoliage
		: ETreeRenderPipelineModeBP::ClassicMultiLODWithImpostor;

	OakSpecies->LODPipeline.PipelineMode = TargetPipe;
	MapleSpecies->LODPipeline.PipelineMode = TargetPipe;
	BirchSpecies->LODPipeline.PipelineMode = TargetPipe;
	SpruceSpecies->LODPipeline.PipelineMode = TargetPipe;

	// 2. Bake 4 structurally distinct variants per species (16 unique multi-LOD + 1024x1024 Impostor static meshes — crisp & VRAM-lean!)
	constexpr int32 BenchVariantsPerSpecies = 4;
	UTreeVariantPoolAsset* OakPool = FTreeStaticMeshExporter::BakeVariantPoolAsset(
		OakSpecies, BenchVariantsPerSpecies, 1001, BenchFolder, FString::Printf(TEXT("Pool_BenchOak_%s"), *ModeTag));
	UTreeVariantPoolAsset* MaplePool = FTreeStaticMeshExporter::BakeVariantPoolAsset(
		MapleSpecies, BenchVariantsPerSpecies, 2001, BenchFolder, FString::Printf(TEXT("Pool_BenchMaple_%s"), *ModeTag));
	UTreeVariantPoolAsset* BirchPool = FTreeStaticMeshExporter::BakeVariantPoolAsset(
		BirchSpecies, BenchVariantsPerSpecies, 3001, BenchFolder, FString::Printf(TEXT("Pool_BenchBirch_%s"), *ModeTag));
	UTreeVariantPoolAsset* SprucePool = FTreeStaticMeshExporter::BakeVariantPoolAsset(
		SpruceSpecies, BenchVariantsPerSpecies, 4001, BenchFolder, FString::Printf(TEXT("Pool_BenchSpruce_%s"), *ModeTag));

	if (!OakPool || !MaplePool || !BirchPool || !SprucePool)
	{
		return nullptr;
	}

	// 3. Configure crisp golden-autumn mountain climate (warm sunlit golden/crimson valleys -> snowy alpine spruce ridge!)
	if (UClimateSeasonSubsystem* ClimateSub = World->GetSubsystem<UClimateSeasonSubsystem>())
	{
		ClimateSub->SetClimateMPC(Core.ClimateMPC);
		ClimateSub->SetSeasonAndTemperature(/*DayOfYear=*/284.0f, /*BaseTempC=*/14.5f, /*Snow=*/0.88f);
		ClimateSub->SetWindParameters(FVector2D(0.92f, 0.39f), 5.0f, 0.45f);
	}

	// 4. Spawn a single container Actor (ZERO per-tree Actors, ZERO per-tree Tick!)
	FActorSpawnParameters SpawnParams;
	SpawnParams.Name = MakeUniqueObjectName(World->GetCurrentLevel(), AActor::StaticClass(),
		FName(*FString::Printf(TEXT("ProceduralTreeBenchmarkForest_%s_%dk"), *ModeTag, ClampedTrees / 1000)));
	AActor* ForestActor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SpawnParams);
	if (!ForestActor)
	{
		return nullptr;
	}
#if WITH_EDITOR
	ForestActor->SetActorLabel(FString::Printf(TEXT("BenchmarkForest_%s_%dTrees"), *ModeTag, ClampedTrees));
#endif

	USceneComponent* RootComp = NewObject<USceneComponent>(ForestActor, TEXT("ForestRoot"));
	RootComp->SetMobility(EComponentMobility::Static);
	ForestActor->SetRootComponent(RootComp);
	ForestActor->AddInstanceComponent(RootComp);
	RootComp->RegisterComponent();

	// 5. Build procedural multi-biome terrain & scatter components
	const float AreaHalfCm = AreaSizeMeters * 50.0f;
	const float MaxElevCm = MaxElevationMeters * 100.0f;
	BuildBenchmarkTerrainMesh(ForestActor, RootComp, AreaHalfCm, MaxElevCm);

	auto MakeForestComp = [&](const TCHAR* Name, UTreeVariantPoolAsset* Pool) -> UProceduralTreeForestComponent*
	{
		UProceduralTreeForestComponent* Comp = NewObject<UProceduralTreeForestComponent>(ForestActor, Name);
		Comp->VariantPool = Pool;
		Comp->bUseISMForNaniteVariants = true;
		ForestActor->AddInstanceComponent(Comp);
		Comp->SetupAttachment(RootComp);
		Comp->RegisterComponent();
		return Comp;
	};

	UProceduralTreeForestComponent* OakForest    = MakeForestComp(TEXT("OakForestPool"), OakPool);
	UProceduralTreeForestComponent* MapleForest  = MakeForestComp(TEXT("MapleForestPool"), MaplePool);
	UProceduralTreeForestComponent* BirchForest  = MakeForestComp(TEXT("BirchForestPool"), BirchPool);
	UProceduralTreeForestComponent* SpruceForest = MakeForestComp(TEXT("SpruceForestPool"), SprucePool);

	const int32 CandidateCount = static_cast<int32>(ClampedTrees * 3.0f);
	PFT::Rng Random(20261219ULL);
	std::vector<PFT::FForestCandidatePoint> Candidates;
	Candidates.reserve(static_cast<size_t>(CandidateCount));

	for (int32 i = 0; i < CandidateCount; ++i)
	{
		const float X = Random.NextRange(-AreaHalfCm, AreaHalfCm);
		const float Y = Random.NextRange(-AreaHalfCm, AreaHalfCm);
		PFT::Vec3 SurfN;
		const float Z = SampleBenchmarkTerrainZCm(X, Y, AreaHalfCm, MaxElevCm, SurfN);
		Candidates.push_back({PFT::Vec3(X, Y, Z), SurfN, Random.NextU32()});
	}

	const float AreaCm2 = (AreaHalfCm * 2.0f) * (AreaHalfCm * 2.0f);
	const float TargetSpacingCm = FMath::Clamp(FMath::Sqrt(AreaCm2 / static_cast<float>(ClampedTrees)) * 0.56f, 240.0f, 1600.0f);

	PFT::FForestScatterConfig ScatterCfg;
	ScatterCfg.MaxSlopeDegrees = 42.0f;
	ScatterCfg.MinSpacingCm = TargetSpacingCm;
	ScatterCfg.GlobalBaseTempC = 14.5f;
	ScatterCfg.AltitudeLapseRateCPer100m = -0.65f;
	ScatterCfg.MinViableTempC = -22.0f;
	ScatterCfg.MaxViableTempC = 40.0f;
	ScatterCfg.NumVariants = BenchVariantsPerSpecies;

	const std::vector<PFT::FForestAcceptedTree> Accepted = PFT::FForestScatterSolver::FilterAndEnrich(Candidates, ScatterCfg);

	TArray<FTreeInstanceSpawnRecord> OakRecords, MapleRecords, BirchRecords, SpruceRecords;
	const int32 SpawnCap = FMath::Min(static_cast<int32>(Accepted.size()), ClampedTrees);
	for (int32 i = 0; i < SpawnCap; ++i)
	{
		const PFT::FForestAcceptedTree& T = Accepted[static_cast<size_t>(i)];
		PFT::Rng InstRng(static_cast<uint64>(static_cast<uint32>(i)) * 0x9E3779B97F4A7C15ULL ^ 0x51A7F3C9ULL);
		// Independent aspect-ratio scaling (taller slender vs wider spreading crowns) + subtle organic trunk lean
		const float ScaleXY = T.UniformScale * InstRng.NextRange(0.84f, 1.18f);
		const float ScaleZ  = T.UniformScale * InstRng.NextRange(0.82f, 1.22f);
		const float LeanPitchDeg = InstRng.NextRange(-3.2f, 3.2f);
		const float LeanRollDeg  = InstRng.NextRange(-3.2f, 3.2f);
		const FRotator TreeRot(LeanPitchDeg, T.YawDeg, LeanRollDeg);

		FTreeInstanceSpawnRecord Rec;
		Rec.WorldTransform = FTransform(
			TreeRot.Quaternion(),
			PFT::ToFVector(T.Position),
			FVector(ScaleXY, ScaleXY, ScaleZ));
		Rec.VariantIndex = T.VariantIndex % BenchVariantsPerSpecies;
		Rec.ColorSeed01 = T.PID[0];
		Rec.WindPhaseRad = T.PID[1];
		Rec.LocalTempOffsetC = T.PID[2];
		Rec.PhenologyOffset = T.PID[3];
		Rec.HealthVitality = T.PID[4];
		Rec.SnowExposure = T.PID[5];
		Rec.NormalizedAge = T.PID[6];
		Rec.BarkMossOverride = T.PID[7];

		// Ecological elevation + cluster-noise zonation so real species groves emerge naturally!
		const float ElevFrac = PFT::Saturate(T.Position.Z / FMath::Max(1.0f, MaxElevCm));
		const float GroveNoise = 0.5f + 0.5f * PFT::Fbm3D(T.Position * 0.00018f, 2, 91u);
		const float Selector = PFT::Saturate(T.PID[0] * 0.65f + GroveNoise * 0.35f);

		const float SpruceProb = PFT::SmoothStep(0.36f, 0.72f, ElevFrac);
		if (Selector < SpruceProb)
		{
			SpruceRecords.Add(Rec);
		}
		else if (ElevFrac > 0.22f && ElevFrac < 0.65f && GroveNoise > 0.58f)
		{
			BirchRecords.Add(Rec);
		}
		else if (ElevFrac < 0.55f && T.PID[0] > 0.72f)
		{
			MapleRecords.Add(Rec);
		}
		else
		{
			OakRecords.Add(Rec);
		}
	}

	const int32 SpawnedOaks    = OakForest->PopulateInstancesBatch(OakRecords, true);
	const int32 SpawnedMaples  = MapleForest->PopulateInstancesBatch(MapleRecords, true);
	const int32 SpawnedBirches = BirchForest->PopulateInstancesBatch(BirchRecords, true);
	const int32 SpawnedSpruces = SpruceForest->PopulateInstancesBatch(SpruceRecords, true);
	const int32 TotalSpawned   = SpawnedOaks + SpawnedMaples + SpawnedBirches + SpawnedSpruces;
	const double ElapsedSec    = FPlatformTime::Seconds() - StartSec;

	UE_LOG(LogProceduralTreeEditor, Log,
		TEXT("Spawned Multi-Biome Benchmark Forest '%s': %d Oaks + %d Maples + %d Birches + %d Spruces = %d total trees in %.2f s."),
		*ModeTag, SpawnedOaks, SpawnedMaples, SpawnedBirches, SpawnedSpruces, TotalSpawned, ElapsedSec);

	GeneratePerformanceAuditReport(World);
	return ForestActor;
}

FString FTreeBenchmarkSceneBuilder::GeneratePerformanceAuditReport(UWorld* World)
{
	if (!World)
	{
		return TEXT("No valid UWorld.");
	}

	FProceduralTreeWorldStats Stats;
	if (UProceduralTreeBudgetSubsystem* Budget = World->GetSubsystem<UProceduralTreeBudgetSubsystem>())
	{
		Stats = Budget->CollectWorldStats();
	}

	const FString Report = FString::Printf(
		TEXT("\n================ ProceduralFoliageTree Performance & VSM Audit ================\n")
		TEXT("Total Instanced Trees           : %d\n")
		TEXT("Managed ISM/HISM Components     : %d (Nanite ISM: %d | Classic HISM: %d)\n")
		TEXT("Per-Tree Tick Actors            : 0 (Strictly Zero-Tick Instanced Architecture)\n")
		TEXT("Active VSM WPO Disable Distance : %d cm (r.ProceduralTree.WPODisableDistance)\n")
		TEXT("VSM Non-Compliant Components    : %d (MUST BE 0!)\n")
		TEXT("SSS Cutoff Distance             : %.0f cm (r.ProceduralTree.SSSDisableDistance)\n")
		TEXT("Detail Normal Cutoff Distance   : %.0f cm (r.ProceduralTree.DetailNormalDisableDistance)\n")
		TEXT("Cull Distance Scale             : %.2f (r.ProceduralTree.CullDistanceScale)\n")
		TEXT("-------------------------------------------------------------------------------\n")
		TEXT("Recommended UE5.9 Viewport Profiling Commands:\n")
		TEXT("  stat unit\n")
		TEXT("  stat rhi\n")
		TEXT("  stat nanite\n")
		TEXT("  stat shadowrendering\n")
		TEXT("  r.Shadow.Virtual.ShowStats 1\n")
		TEXT("===============================================================================\n"),
		Stats.TotalInstances,
		Stats.RegisteredComponents,
		Stats.NaniteISMComponents,
		Stats.ClassicHISMComponents,
		Stats.ActiveWPODisableDistanceCm,
		Stats.VSMNonCompliantComponents,
		FProceduralTreeRuntimeModule::GetSSSDisableDistanceCm(),
		FProceduralTreeRuntimeModule::GetDetailNormalDisableDistanceCm(),
		FProceduralTreeRuntimeModule::GetCullDistanceScale());

	UE_LOG(LogProceduralTreeEditor, Log, TEXT("%s"), *Report);
	return Report;
}
