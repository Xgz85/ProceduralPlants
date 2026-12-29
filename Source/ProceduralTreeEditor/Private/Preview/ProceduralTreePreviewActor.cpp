#include "Preview/ProceduralTreePreviewActor.h"

#include "Async/Async.h"
#include "Baking/TreeAssetFactory.h"
#include "Baking/TreeStaticMeshExporter.h"
#include "Climate/ClimateSeasonSubsystem.h"
#include "Core/BotanicalTextureSynthesizer.h"
#include "Core/TreeMeshBuilder.h"
#include "Core/TreeSkeletonGenerator.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "ProceduralMeshComponent.h"
#include "ProceduralTreeEditorModule.h"

namespace
{
	/** Lightweight snapshot of world obstacles sampled before launching background generation */
	class FWorldObstacleSnapshot final : public PFT::ITreeObstacleQuery
	{
	public:
		struct FObstacleSphere
		{
			PFT::Vec3 LocalCenter;
			float RadiusCm = 50.0f;
		};

		TArray<FObstacleSphere> Obstacles;

		virtual bool QueryObstacleRepulsion(
			const PFT::Vec3& Pos,
			float QueryRadiusCm,
			PFT::Vec3& OutPushDir,
			float& OutStrength) const override
		{
			PFT::Vec3 TotalPush(0.0f, 0.0f, 0.0f);
			float MaxStr = 0.0f;
			for (const FObstacleSphere& Obs : Obstacles)
			{
				const PFT::Vec3 Diff = Pos - Obs.LocalCenter;
				const float Dist = Diff.Length();
				const float Influence = Obs.RadiusCm + QueryRadiusCm;
				if (Dist < Influence)
				{
					const float Str = PFT::Saturate(1.0f - Dist / FMath::Max(1.0f, Influence));
					TotalPush += Diff.Normalized(PFT::Vec3(0.0f, 0.0f, 1.0f)) * Str;
					MaxStr = FMath::Max(MaxStr, Str);
				}
			}
			if (MaxStr > 0.001f)
			{
				OutPushDir = TotalPush.Normalized(PFT::Vec3(0.0f, 0.0f, 1.0f));
				OutStrength = MaxStr;
				return true;
			}
			return false;
		}
	};

	TSharedPtr<FWorldObstacleSnapshot> CaptureNearbyWorldObstacles(const AActor* Actor, float SearchRadiusCm)
	{
		TSharedPtr<FWorldObstacleSnapshot> Snapshot = MakeShared<FWorldObstacleSnapshot>();
		if (!Actor || !Actor->GetWorld())
		{
			return Snapshot;
		}

		TArray<FOverlapResult> Overlaps;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(Actor);
		const FVector Origin = Actor->GetActorLocation() + FVector(0.0, 0.0, SearchRadiusCm * 0.5);
		const FTransform InvActorXform = Actor->GetActorTransform().Inverse();

		if (Actor->GetWorld()->OverlapMultiByChannel(
			Overlaps,
			Origin,
			FQuat::Identity,
			ECC_WorldStatic,
			FCollisionShape::MakeSphere(SearchRadiusCm),
			QueryParams))
		{
			for (const FOverlapResult& Res : Overlaps)
			{
				const UPrimitiveComponent* Prim = Res.GetComponent();
				if (!Prim)
				{
					continue;
				}
				const FBoxSphereBounds WorldBounds = Prim->Bounds;
				// Skip ground plane directly below trunk base so ground doesn't push tree sideways
				if (WorldBounds.Origin.Z + WorldBounds.BoxExtent.Z < Actor->GetActorLocation().Z + 35.0)
				{
					continue;
				}
				FWorldObstacleSnapshot::FObstacleSphere Sph;
				Sph.LocalCenter = PFT::FromFVector(InvActorXform.TransformPosition(WorldBounds.Origin));
				Sph.RadiusCm = static_cast<float>(FMath::Min(WorldBounds.SphereRadius, 600.0));
				Snapshot->Obstacles.Add(Sph);
			}
		}
		return Snapshot;
	}
} // namespace

AProceduralTreePreviewActor::AProceduralTreePreviewActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bIsEditorOnlyActor = true;

	PreviewMeshComponent = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TreePreviewMesh"));
	PreviewMeshComponent->bUseAsyncCooking = false;
	PreviewMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = PreviewMeshComponent;
}

PFT::FTreeCoreParams AProceduralTreePreviewActor::BuildActiveCoreParams(bool bForceHighRes) const
{
	const bool bUseFast = bForceHighRes ? false : bFastPreviewMode;
	if (SpeciesAsset)
	{
		return SpeciesAsset->ToCoreParams(AgeOverride, bUseFast);
	}

	PFT::FTreeCoreParams Params = PFT::MakePresetParams(static_cast<PFT::ETreeSpeciesPreset>(FallbackPreset));
	Params.bFastPreview = bUseFast;
	if (AgeOverride >= 0.0f)
	{
		Params = PFT::ApplyAgeModulation(Params, AgeOverride);
		Params.bFastPreview = bUseFast;
	}
	return Params;
}

void AProceduralTreePreviewActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	SyncClimatePreviewToWorld();
	RebuildPreviewAsync();
}

void AProceduralTreePreviewActor::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && GetWorld())
	{
		SyncClimatePreviewToWorld();
	}
}

void AProceduralTreePreviewActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	const FName PropName = PropertyChangedEvent.GetPropertyName();
	if (PropName == GET_MEMBER_NAME_CHECKED(AProceduralTreePreviewActor, PreviewDayOfYear)
		|| PropName == GET_MEMBER_NAME_CHECKED(AProceduralTreePreviewActor, PreviewTemperatureC)
		|| PropName == GET_MEMBER_NAME_CHECKED(AProceduralTreePreviewActor, PreviewSnowAccumulation)
		|| PropName == GET_MEMBER_NAME_CHECKED(AProceduralTreePreviewActor, PreviewWindSpeedMps))
	{
		// Instant GPU-only climate feedback: ZERO mesh rebuild!
		SyncClimatePreviewToWorld();
		return;
	}

	SyncClimatePreviewToWorld();
	RebuildPreviewAsync();
}

void AProceduralTreePreviewActor::SyncClimatePreviewToWorld()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UClimateSeasonSubsystem* ClimateSub = World->GetSubsystem<UClimateSeasonSubsystem>())
	{
		if (SpeciesAsset && !SpeciesAsset->ClimateMPC.IsNull())
		{
			if (UMaterialParameterCollection* MPC = SpeciesAsset->ClimateMPC.LoadSynchronous())
			{
				ClimateSub->SetClimateMPC(MPC);
			}
		}

		FTreeClimateState State = ClimateSub->GetClimateState();
		State.DayOfYear = PreviewDayOfYear;
		State.GlobalBaseTemperatureC = PreviewTemperatureC;
		State.SnowAccumulation = PreviewSnowAccumulation;
		State.WindSpeedMps = PreviewWindSpeedMps;
		ClimateSub->SetClimateState(State);
	}
}

void AProceduralTreePreviewActor::BakeHighResStaticMesh()
{
	const PFT::FTreeCoreParams Params = BuildActiveCoreParams(/*bForceHighRes=*/true);
	const FString BaseName = SpeciesAsset
		? FString::Printf(TEXT("%s_S%d"), *SpeciesAsset->GetName(), PreviewSeed)
		: FString::Printf(TEXT("TreePreset%d_S%d"), static_cast<int32>(FallbackPreset), PreviewSeed);

	FTreeStaticMeshExporter::BakeSingleTreeAsset(
		SpeciesAsset,
		Params,
		PreviewSeed,
		ExportPackageFolder,
		BaseName);
}

void AProceduralTreePreviewActor::BakeVariantSeedPool()
{
	if (!SpeciesAsset)
	{
		UE_LOG(LogProceduralTreeEditor, Warning, TEXT("Assign a UTreeSpeciesDataAsset to SpeciesAsset before baking a Variant Pool."));
		return;
	}

	const FString PoolName = FString::Printf(TEXT("Pool_%s"), *SpeciesAsset->GetName());
	FTreeStaticMeshExporter::BakeVariantPoolAsset(
		SpeciesAsset,
		VariantPoolCount,
		PreviewSeed,
		ExportPackageFolder,
		PoolName);
}

void AProceduralTreePreviewActor::RebuildPreviewAsync()
{
	const uint64 ThisToken = ++GenerationToken;
	const PFT::FTreeCoreParams Params = BuildActiveCoreParams(/*bForceHighRes=*/false);
	const uint64 Seed64 = static_cast<uint64>(static_cast<uint32>(PreviewSeed));
	const int32 TargetLOD = FMath::Clamp(PreviewLODIndex, 0, 2);

	TSharedPtr<FWorldObstacleSnapshot> ObstacleSnapshot = bAvoidWorldObstacles
		? CaptureNearbyWorldObstacles(this, Params.Trunk.TreeHeightCm * 1.15f)
		: nullptr;

	TWeakObjectPtr<AProceduralTreePreviewActor> WeakThis(this);

	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [WeakThis, ThisToken, Params, Seed64, TargetLOD, ObstacleSnapshot]()
	{
		const double StartTime = FPlatformTime::Seconds();

		PFT::FTreeSkeleton Skeleton = PFT::FTreeSkeletonGenerator::Generate(
			Params,
			Seed64,
			ObstacleSnapshot.IsValid() ? ObstacleSnapshot.Get() : nullptr);

		PFT::FTreeMeshData MeshData;
		if (TargetLOD == 0)
		{
			MeshData = PFT::FTreeMeshBuilder::BuildLOD0(Skeleton, Params, Seed64);
		}
		else if (TargetLOD == 1)
		{
			const PFT::FTreeMeshData RefLOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skeleton, Params, Seed64);
			MeshData = PFT::FTreeMeshBuilder::BuildSemanticLOD1(Skeleton, Params, Seed64, RefLOD0.TotalLeafSurfaceAreaCm2);
		}
		else
		{
			MeshData = PFT::FTreeMeshBuilder::BuildSemanticLOD2(Skeleton, Params, Seed64);
		}

		const double ElapsedMs = (FPlatformTime::Seconds() - StartTime) * 1000.0;

		AsyncTask(ENamedThreads::GameThread, [WeakThis, ThisToken, MeshData = MoveTemp(MeshData), Skeleton = MoveTemp(Skeleton), ElapsedMs]()
		{
			if (AProceduralTreePreviewActor* StrongThis = WeakThis.Get())
			{
				StrongThis->ApplyGeneratedMeshOnGameThread(ThisToken, MeshData, Skeleton, ElapsedMs);
			}
		});
	});
}

void AProceduralTreePreviewActor::ApplyGeneratedMeshOnGameThread(
	uint64 Token,
	const PFT::FTreeMeshData& MeshData,
	const PFT::FTreeSkeleton& Skeleton,
	double ElapsedMs)
{
	// Discard stale background jobs if user dragged slider again
	if (Token != GenerationToken.Load() || !PreviewMeshComponent)
	{
		return;
	}

	PreviewMeshComponent->ClearAllMeshSections();

	for (int32 SecIdx = 0; SecIdx < static_cast<int32>(MeshData.Sections.size()); ++SecIdx)
	{
		const PFT::FTreeMeshSection& Src = MeshData.Sections[static_cast<size_t>(SecIdx)];
		if (Src.Vertices.empty() || Src.Indices.empty())
		{
			continue;
		}

		const int32 NumVerts = static_cast<int32>(Src.Vertices.size());
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FVector2D> UV0, UV1, UV2, UV3;
		TArray<FLinearColor> Colors;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> Triangles;

		Positions.Reserve(NumVerts);
		Normals.Reserve(NumVerts);
		UV0.Reserve(NumVerts);
		UV1.Reserve(NumVerts);
		UV2.Reserve(NumVerts);
		UV3.Reserve(NumVerts);
		Colors.Reserve(NumVerts);
		Tangents.Reserve(NumVerts);

		for (const PFT::FTreeVertex& V : Src.Vertices)
		{
			Positions.Add(PFT::ToFVector(V.Position));
			Normals.Add(PFT::ToFVector(V.Normal));
			UV0.Add(FVector2D(V.UV0.X, V.UV0.Y));
			UV1.Add(FVector2D(V.UV1.X, V.UV1.Y));
			UV2.Add(FVector2D(V.UV2.X, V.UV2.Y));
			UV3.Add(FVector2D(V.UV3.X, V.UV3.Y));
			Colors.Add(FLinearColor(V.Color.X, V.Color.Y, V.Color.Z, V.Color.W));
			Tangents.Add(FProcMeshTangent(PFT::ToFVector(V.Tangent), false));
		}

		Triangles.Reserve(static_cast<int32>(Src.Indices.size()));
		for (uint32 Idx : Src.Indices)
		{
			Triangles.Add(static_cast<int32>(Idx));
		}

		PreviewMeshComponent->CreateMeshSection_LinearColor(
			SecIdx,
			Positions,
			Triangles,
			Normals,
			UV0,
			UV1,
			UV2,
			UV3,
			Colors,
			Tangents,
			/*bCreateCollision=*/false,
			/*bSRGBConversion=*/false);

		// Assign species-configured dynamic PBR material instance so live Preview shows real 1024x1024 bark & sprigs!
		if (SpeciesAsset)
		{
			const PFT::FTreeCoreParams LiveParams = BuildActiveCoreParams(/*bForceHighRes=*/false);
			UMaterialInterface* BaseMat = nullptr;
			const bool bIsBarkSlot = (Src.MaterialSlot == static_cast<int32>(PFT::ETreeMaterialSlot::Bark));
			const bool bIsFoliageSlot = (Src.MaterialSlot == static_cast<int32>(PFT::ETreeMaterialSlot::Foliage)
				|| Src.MaterialSlot == static_cast<int32>(PFT::ETreeMaterialSlot::TwigCard));
			const bool bIsBlossomSlot = (Src.MaterialSlot == static_cast<int32>(PFT::ETreeMaterialSlot::BlossomFruit));

			if (bIsBarkSlot && !SpeciesAsset->BarkMasterMaterial.IsNull())
			{
				BaseMat = SpeciesAsset->BarkMasterMaterial.LoadSynchronous();
			}
			else if (bIsFoliageSlot && !SpeciesAsset->FoliageMasterMaterial.IsNull())
			{
				BaseMat = SpeciesAsset->FoliageMasterMaterial.LoadSynchronous();
			}
			else if (bIsBlossomSlot && !SpeciesAsset->BlossomFruitMasterMaterial.IsNull())
			{
				BaseMat = SpeciesAsset->BlossomFruitMasterMaterial.LoadSynchronous();
			}

			if (BaseMat)
			{
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, PreviewMeshComponent);
				if (MID)
				{
					MID->SetScalarParameterValue(TEXT("IsEvergreen"), LiveParams.Phenology.bIsEvergreen ? 1.0f : 0.0f);
					MID->SetScalarParameterValue(TEXT("BudburstTempC"), LiveParams.Phenology.BudburstTempC);
					MID->SetScalarParameterValue(TEXT("AutumnStartTempC"), LiveParams.Phenology.AutumnStartTempC);
					MID->SetScalarParameterValue(TEXT("LeafDropTempC"), LiveParams.Phenology.LeafDropTempC);
					MID->SetScalarParameterValue(TEXT("SnowRetentionFactor"), LiveParams.Phenology.SnowRetentionFactor);
					MID->SetVectorParameterValue(TEXT("SpringLeafColor"), FLinearColor(LiveParams.Foliage.SpringLeafColor.X, LiveParams.Foliage.SpringLeafColor.Y, LiveParams.Foliage.SpringLeafColor.Z, 1.0f));
					MID->SetVectorParameterValue(TEXT("SummerLeafColor"), FLinearColor(LiveParams.Foliage.SummerLeafColor.X, LiveParams.Foliage.SummerLeafColor.Y, LiveParams.Foliage.SummerLeafColor.Z, 1.0f));
					MID->SetVectorParameterValue(TEXT("AutumnLeafColor"), FLinearColor(LiveParams.Foliage.AutumnLeafColor.X, LiveParams.Foliage.AutumnLeafColor.Y, LiveParams.Foliage.AutumnLeafColor.Z, 1.0f));
					MID->SetVectorParameterValue(TEXT("MossColor"), FLinearColor(LiveParams.Trunk.MossColor.X, LiveParams.Trunk.MossColor.Y, LiveParams.Trunk.MossColor.Z, 1.0f));

					if (bIsBarkSlot)
					{
						const PFT::Vec3 RefCol = PFT::FBotanicalTextureSynthesizer::GetBarkStyleReferenceColor(LiveParams.Trunk.BarkStyle);
						const float TintMin = LiveParams.Mythic.bEnableMythicWonder ? 0.22f : 0.45f;
						const float TintMax = LiveParams.Mythic.bEnableMythicWonder ? 2.60f : 1.75f;
						MID->SetVectorParameterValue(TEXT("BaseAlbedoColor"), FLinearColor(
							FMath::Clamp(LiveParams.Trunk.BarkBaseColor.X / FMath::Max(0.02f, RefCol.X), TintMin, TintMax),
							FMath::Clamp(LiveParams.Trunk.BarkBaseColor.Y / FMath::Max(0.02f, RefCol.Y), TintMin, TintMax),
							FMath::Clamp(LiveParams.Trunk.BarkBaseColor.Z / FMath::Max(0.02f, RefCol.Z), TintMin, TintMax),
							1.0f));
						FLinearColor YoungTwigCol;
						float YoungTwigRgh = 0.58f;
						float YoungTwigStr = 0.45f;
						FTreeAssetFactory::GetYoungTwigBarkParams(LiveParams.Trunk.BarkStyle, YoungTwigCol, YoungTwigRgh, YoungTwigStr);
						if (LiveParams.Mythic.bEnableMythicWonder) YoungTwigStr = 0.0f;
						MID->SetVectorParameterValue(TEXT("YoungTwigColor"), YoungTwigCol);
						MID->SetScalarParameterValue(TEXT("YoungTwigRoughness"), YoungTwigRgh);
						MID->SetScalarParameterValue(TEXT("YoungTwigStrength"), YoungTwigStr);
						MID->SetVectorParameterValue(TEXT("BarkEmissiveColor"),
							FLinearColor(LiveParams.Mythic.BarkEmissiveColor.X, LiveParams.Mythic.BarkEmissiveColor.Y, LiveParams.Mythic.BarkEmissiveColor.Z, 1.0f));
						MID->SetScalarParameterValue(TEXT("BarkEmissiveStrength"),
							LiveParams.Mythic.bEnableMythicWonder ? LiveParams.Mythic.BarkEmissiveStrength : 0.0f);
						MID->SetScalarParameterValue(TEXT("BarkMetallic"),
							LiveParams.Mythic.bEnableMythicWonder ? LiveParams.Mythic.BarkMetallic : 0.0f);
						MID->SetScalarParameterValue(TEXT("SpiritVeinScale"), LiveParams.Mythic.SpiritVeinScale);
						MID->SetScalarParameterValue(TEXT("SpiritPulseSpeed"), LiveParams.Mythic.SpiritPulseSpeed);
						if (UTexture2D* T = SpeciesAsset->BarkAlbedoTex.LoadSynchronous()) MID->SetTextureParameterValue(TEXT("BarkAlbedoTex"), T);
						if (UTexture2D* T = SpeciesAsset->BarkNormalTex.LoadSynchronous()) MID->SetTextureParameterValue(TEXT("BarkNormalTex"), T);
						if (UTexture2D* T = SpeciesAsset->BarkORMTex.LoadSynchronous())    MID->SetTextureParameterValue(TEXT("BarkORMTex"), T);
					}
					else if (bIsFoliageSlot)
					{
						const bool bUsesSprig = (LiveParams.Foliage.GeometryMode != PFT::ELeafGeometryMode::OpaqueSolidLeaf);
						const float PhotoMode = bUsesSprig ? FTreeAssetFactory::GetSprigPhotoColorMode(LiveParams.Foliage.SprigStyle) : 0.0f;
						MID->SetScalarParameterValue(TEXT("UseAlphaTexture"), bUsesSprig ? 1.0f : 0.0f);
						MID->SetScalarParameterValue(TEXT("IsPreTintedCard"), PhotoMode);
						MID->SetScalarParameterValue(TEXT("UseSprigNormalMap"), bUsesSprig ? 1.0f : 0.0f);
						MID->SetVectorParameterValue(TEXT("MythicAlbedoColor"),
							FLinearColor(LiveParams.Mythic.FoliageMythicAlbedoColor.X, LiveParams.Mythic.FoliageMythicAlbedoColor.Y, LiveParams.Mythic.FoliageMythicAlbedoColor.Z, 1.0f));
						MID->SetScalarParameterValue(TEXT("MythicColorMix"),
							LiveParams.Mythic.bEnableMythicWonder ? LiveParams.Mythic.FoliageMythicColorMix : 0.0f);
						MID->SetVectorParameterValue(TEXT("FoliageEmissiveColor"),
							FLinearColor(LiveParams.Mythic.FoliageEmissiveColor.X, LiveParams.Mythic.FoliageEmissiveColor.Y, LiveParams.Mythic.FoliageEmissiveColor.Z, 1.0f));
						MID->SetScalarParameterValue(TEXT("FoliageEmissiveStrength"),
							LiveParams.Mythic.bEnableMythicWonder ? LiveParams.Mythic.FoliageEmissiveStrength : 0.0f);
						MID->SetScalarParameterValue(TEXT("SpiritPulseSpeed"), LiveParams.Mythic.SpiritPulseSpeed);
						if (UTexture2D* T = SpeciesAsset->FoliageBaseColorAlphaTex.LoadSynchronous()) MID->SetTextureParameterValue(TEXT("FoliageBaseColorAlphaTex"), T);
						if (UTexture2D* T = SpeciesAsset->FoliageNormalSSSTex.LoadSynchronous())      MID->SetTextureParameterValue(TEXT("FoliageNormalSSSTex"), T);
						if (UTexture2D* T = SpeciesAsset->FoliageRoughAOTex.LoadSynchronous())        MID->SetTextureParameterValue(TEXT("FoliageRoughAOTex"), T);
					}
					else if (bIsBlossomSlot && LiveParams.Mythic.bEnableMythicWonder)
					{
						const FLinearColor AuraCol(LiveParams.Mythic.SpiritAuraColor.X, LiveParams.Mythic.SpiritAuraColor.Y, LiveParams.Mythic.SpiritAuraColor.Z, 1.0f);
						MID->SetVectorParameterValue(TEXT("BaseAlbedoColor"), AuraCol);
						MID->SetScalarParameterValue(TEXT("UseAlphaTexture"), 0.0f);
						MID->SetScalarParameterValue(TEXT("IsPreTintedCard"), 1.0f);
						MID->SetScalarParameterValue(TEXT("UseSprigNormalMap"), 0.0f);
						MID->SetVectorParameterValue(TEXT("MythicAlbedoColor"), AuraCol);
						MID->SetScalarParameterValue(TEXT("MythicColorMix"), 1.0f);
						MID->SetVectorParameterValue(TEXT("FoliageEmissiveColor"),
							FLinearColor(LiveParams.Mythic.SpiritAuraEmissiveColor.X, LiveParams.Mythic.SpiritAuraEmissiveColor.Y, LiveParams.Mythic.SpiritAuraEmissiveColor.Z, 1.0f));
						MID->SetScalarParameterValue(TEXT("FoliageEmissiveStrength"), LiveParams.Mythic.SpiritAuraEmissiveStrength);
						MID->SetScalarParameterValue(TEXT("SpiritPulseSpeed"), LiveParams.Mythic.SpiritPulseSpeed);
					}
					PreviewMeshComponent->SetMaterial(SecIdx, MID);
				}
				else
				{
					PreviewMeshComponent->SetMaterial(SecIdx, BaseMat);
				}
			}
		}
	}

	LastGenerationTimeMs = static_cast<float>(ElapsedMs);
	LastVertexCount = MeshData.GetTotalVertexCount();
	LastTriangleCount = MeshData.GetTotalTriangleCount();
	LastBranchCount = Skeleton.GetChainCount();
	LastLeafAreaSqMeters = MeshData.TotalLeafSurfaceAreaCm2 * 0.0001f;

	if (bDrawSkeletonDebug && GetWorld())
	{
		const FTransform ActorXform = GetActorTransform();
		for (const PFT::FTreeNode& N : Skeleton.Nodes)
		{
			if (N.ParentId >= 0)
			{
				const FVector A = ActorXform.TransformPosition(PFT::ToFVector(Skeleton.Nodes[static_cast<size_t>(N.ParentId)].Position));
				const FVector B = ActorXform.TransformPosition(PFT::ToFVector(N.Position));
				const FColor Col = (N.BranchLevel == 0) ? FColor::Red
					: (N.BranchLevel == 1) ? FColor::Orange
					: (N.BranchLevel == 2) ? FColor::Yellow
					: FColor::Green;
				DrawDebugLine(GetWorld(), A, B, Col, false, 4.0f, 0, FMath::Max(1.0f, N.RadiusCm * 0.12f));
			}
		}
	}
}
