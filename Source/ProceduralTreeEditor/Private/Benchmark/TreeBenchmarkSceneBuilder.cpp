#include "Benchmark/TreeBenchmarkSceneBuilder.h"

#include "Baking/TreeAssetFactory.h"
#include "Baking/TreeStaticMeshExporter.h"
#include "Climate/ClimateSeasonSubsystem.h"
#include "Core/ForestScatterCore.h"
#include "Data/TreeSpeciesDataAsset.h"
#include "Data/TreeVariantPoolAsset.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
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
		// Valley in center-south rising smoothly to alpine ridge on north/outer rim
		const float RidgeBias = PFT::SmoothStep(-0.6f, 0.95f, NY * 0.65f + DistFromCenter * 0.45f);
		const float Hills = 0.5f + 0.5f * FMath::Sin(NX * 4.2f) * FMath::Cos(NY * 3.8f);
		const float Z = MaxElevCm * PFT::Clamp(RidgeBias * 0.82f + Hills * 0.18f, 0.0f, 1.0f);

		// Finite difference normal
		const float Eps = 250.0f;
		const float NX2 = (XCm + Eps) / FMath::Max(1.0f, AreaHalfCm);
		const float NY2 = (YCm + Eps) / FMath::Max(1.0f, AreaHalfCm);
		const float RidgeX = PFT::SmoothStep(-0.6f, 0.95f, NY * 0.65f + FMath::Sqrt(NX2 * NX2 + NY * NY) * 0.45f);
		const float RidgeY = PFT::SmoothStep(-0.6f, 0.95f, NY2 * 0.65f + FMath::Sqrt(NX * NX + NY2 * NY2) * 0.45f);
		const float ZX = MaxElevCm * PFT::Clamp(RidgeX * 0.82f + (0.5f + 0.5f * FMath::Sin(NX2 * 4.2f) * FMath::Cos(NY * 3.8f)) * 0.18f, 0.0f, 1.0f);
		const float ZY = MaxElevCm * PFT::Clamp(RidgeY * 0.82f + (0.5f + 0.5f * FMath::Sin(NX * 4.2f) * FMath::Cos(NY2 * 3.8f)) * 0.18f, 0.0f, 1.0f);

		const PFT::Vec3 TanX(Eps, 0.0f, ZX - Z);
		const PFT::Vec3 TanY(0.0f, Eps, ZY - Z);
		OutNormal = PFT::Vec3::Cross(TanX, TanY).Normalized(PFT::Vec3(0.0f, 0.0f, 1.0f));
		if (OutNormal.Z < 0.0f)
		{
			OutNormal = -OutNormal;
		}
		return Z;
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

	// 1. Ensure Core Assets & Presets exist
	const FTreeCoreAssetBundle Core = FTreeAssetFactory::InitializeOrRebuildCoreAssets();
	if (Core.PresetSpeciesAssets.Num() < 2)
	{
		UE_LOG(LogProceduralTreeEditor, Error, TEXT("Failed to initialize core species presets for benchmark."));
		return nullptr;
	}

	UTreeSpeciesDataAsset* OakSpecies = Core.PresetSpeciesAssets[0];
	UTreeSpeciesDataAsset* PineSpecies = Core.PresetSpeciesAssets[1];
	const ETreeRenderPipelineModeBP TargetPipe = bUseNanitePipeline
		? ETreeRenderPipelineModeBP::NaniteFoliage
		: ETreeRenderPipelineModeBP::ClassicMultiLODWithImpostor;

	OakSpecies->LODPipeline.PipelineMode = TargetPipe;
	PineSpecies->LODPipeline.PipelineMode = TargetPipe;

	// 2. Bake 4-variant Oak pool (low/mid elevation broadleaf) & 4-variant Pine pool (mid/high alpine evergreen)
	UTreeVariantPoolAsset* OakPool = FTreeStaticMeshExporter::BakeVariantPoolAsset(
		OakSpecies, 4, 1001, BenchFolder, FString::Printf(TEXT("Pool_BenchOak_%s"), *ModeTag));
	UTreeVariantPoolAsset* PinePool = FTreeStaticMeshExporter::BakeVariantPoolAsset(
		PineSpecies, 4, 2001, BenchFolder, FString::Printf(TEXT("Pool_BenchPine_%s"), *ModeTag));

	if (!OakPool || !PinePool)
	{
		return nullptr;
	}

	// 3. Configure World Climate Subsystem to crisp late-autumn (so valley=green/gold, mid=crimson, peaks=snowy pines!)
	if (UClimateSeasonSubsystem* ClimateSub = World->GetSubsystem<UClimateSeasonSubsystem>())
	{
		ClimateSub->SetClimateMPC(Core.ClimateMPC);
		ClimateSub->SetSeasonAndTemperature(/*DayOfYear=*/285.0f, /*BaseTempC=*/11.5f, /*Snow=*/0.85f);
		ClimateSub->SetWindParameters(FVector2D(0.92f, 0.39f), 5.5f, 0.55f);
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
	RootComp->RegisterComponent();

	UProceduralTreeForestComponent* OakForest = NewObject<UProceduralTreeForestComponent>(ForestActor, TEXT("OakForestPool"));
	OakForest->VariantPool = OakPool;
	OakForest->bUseISMForNaniteVariants = true;
	OakForest->SetupAttachment(RootComp);
	OakForest->RegisterComponent();

	UProceduralTreeForestComponent* PineForest = NewObject<UProceduralTreeForestComponent>(ForestActor, TEXT("PineForestPool"));
	PineForest->VariantPool = PinePool;
	PineForest->bUseISMForNaniteVariants = true;
	PineForest->SetupAttachment(RootComp);
	PineForest->RegisterComponent();

	// 5. Generate dense candidate cloud across rolling mountain-valley and scatter via spatial-hash solver
	const float AreaHalfCm = AreaSizeMeters * 50.0f;
	const float MaxElevCm = MaxElevationMeters * 100.0f;
	const int32 CandidateCount = static_cast<int32>(ClampedTrees * 1.85f);

	PFT::Rng Random(20261216ULL);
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

	// Compute spacing dynamically so we hit TargetTreeCount cleanly across AreaSizeMeters
	const float AreaCm2 = (AreaHalfCm * 2.0f) * (AreaHalfCm * 2.0f);
	const float TargetSpacingCm = FMath::Clamp(FMath::Sqrt(AreaCm2 / static_cast<float>(ClampedTrees)) * 0.72f, 260.0f, 1600.0f);

	PFT::FForestScatterConfig ScatterCfg;
	ScatterCfg.MaxSlopeDegrees = 42.0f;
	ScatterCfg.MinSpacingCm = TargetSpacingCm;
	ScatterCfg.GlobalBaseTempC = 11.5f;
	ScatterCfg.AltitudeLapseRateCPer100m = -0.65f;
	ScatterCfg.MinViableTempC = -20.0f;
	ScatterCfg.MaxViableTempC = 40.0f;
	ScatterCfg.NumVariants = 4;

	const std::vector<PFT::FForestAcceptedTree> Accepted = PFT::FForestScatterSolver::FilterAndEnrich(Candidates, ScatterCfg);

	TArray<FTreeInstanceSpawnRecord> OakRecords;
	TArray<FTreeInstanceSpawnRecord> PineRecords;
	OakRecords.Reserve(static_cast<int32>(Accepted.size()) / 2);
	PineRecords.Reserve(static_cast<int32>(Accepted.size()) / 2);

	const int32 SpawnCap = FMath::Min(static_cast<int32>(Accepted.size()), ClampedTrees);
	for (int32 i = 0; i < SpawnCap; ++i)
	{
		const PFT::FForestAcceptedTree& T = Accepted[static_cast<size_t>(i)];
		FTreeInstanceSpawnRecord Rec;
		Rec.WorldTransform = FTransform(
			FQuat(FVector::UpVector, FMath::DegreesToRadians(T.YawDeg)),
			PFT::ToFVector(T.Position),
			FVector(T.UniformScale));
		Rec.VariantIndex = T.VariantIndex;
		Rec.ColorSeed01 = T.PID[0];
		Rec.WindPhaseRad = T.PID[1];
		Rec.LocalTempOffsetC = T.PID[2];
		Rec.PhenologyOffset = T.PID[3];
		Rec.HealthVitality = T.PID[4];
		Rec.SnowExposure = T.PID[5];
		Rec.NormalizedAge = T.PID[6];
		Rec.BarkMossOverride = T.PID[7];

		// Ecological elevation zonation: broadleaf oak dominates valley/mid slopes, evergreen pine dominates alpine slopes
		const float ElevFrac = PFT::Saturate(T.Position.Z / FMath::Max(1.0f, MaxElevCm));
		const float PineProb = PFT::SmoothStep(0.32f, 0.72f, ElevFrac);
		if (T.PID[0] < PineProb)
		{
			PineRecords.Add(Rec);
		}
		else
		{
			OakRecords.Add(Rec);
		}
	}

	const int32 SpawnedOaks = OakForest->PopulateInstancesBatch(OakRecords, true);
	const int32 SpawnedPines = PineForest->PopulateInstancesBatch(PineRecords, true);
	const double ElapsedSec = FPlatformTime::Seconds() - StartSec;

	UE_LOG(LogProceduralTreeEditor, Log,
		TEXT("Spawned Benchmark Forest '%s': %d Oaks + %d Pines = %d total trees in %.2f s."),
		*ModeTag, SpawnedOaks, SpawnedPines, SpawnedOaks + SpawnedPines, ElapsedSec);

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
