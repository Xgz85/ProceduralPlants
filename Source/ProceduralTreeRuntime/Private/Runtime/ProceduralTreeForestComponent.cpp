#include "Runtime/ProceduralTreeForestComponent.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Data/TreeVariantPoolAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ProceduralTreeRuntimeModule.h"
#include "Runtime/ProceduralTreeBudgetSubsystem.h"

UProceduralTreeForestComponent::UProceduralTreeForestComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetMobility(EComponentMobility::Static);
}

void UProceduralTreeForestComponent::OnRegister()
{
	Super::OnRegister();

	if (IsTemplate() || !VariantPool)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const int32 WpoDist = (OverrideWPODisableDistanceCm > 0) ? OverrideWPODisableDistanceCm : VariantPool->WPODisableDistanceCm;
	UProceduralTreeBudgetSubsystem* Budget = World->GetSubsystem<UProceduralTreeBudgetSubsystem>();

	for (UInstancedStaticMeshComponent* Comp : VariantComponents)
	{
		if (!Comp)
		{
			continue;
		}

		if (Budget)
		{
			Budget->RegisterForestISMComponent(
				Comp,
				VariantPool->InstanceStartCullDistanceCm,
				VariantPool->InstanceEndCullDistanceCm,
				WpoDist);
		}
		else
		{
			UProceduralTreeBudgetSubsystem::EnforceVSMAndCullSettings(
				Comp,
				VariantPool->InstanceStartCullDistanceCm,
				VariantPool->InstanceEndCullDistanceCm,
				WpoDist);
		}
	}
}

void UProceduralTreeForestComponent::OnUnregister()
{
	if (UWorld* World = GetWorld())
	{
		if (UProceduralTreeBudgetSubsystem* Budget = World->GetSubsystem<UProceduralTreeBudgetSubsystem>())
		{
			for (UInstancedStaticMeshComponent* Comp : VariantComponents)
			{
				Budget->UnregisterForestISMComponent(Comp);
			}
		}
	}
	Super::OnUnregister();
}

void UProceduralTreeForestComponent::ClearAllInstances()
{
	for (UInstancedStaticMeshComponent* Comp : VariantComponents)
	{
		if (Comp)
		{
			Comp->ClearInstances();
		}
	}
}

UInstancedStaticMeshComponent* UProceduralTreeForestComponent::EnsureVariantComponent(int32 VariantIdx)
{
	if (!VariantPool || !VariantPool->Variants.IsValidIndex(VariantIdx))
	{
		return nullptr;
	}

	if (VariantComponents.Num() < VariantPool->Variants.Num())
	{
		VariantComponents.SetNumZeroed(VariantPool->Variants.Num());
	}

	if (VariantComponents[VariantIdx])
	{
		return VariantComponents[VariantIdx];
	}

	const FTreeVariantEntry& Entry = VariantPool->Variants[VariantIdx];
	UStaticMesh* Mesh = Entry.StaticMesh.LoadSynchronous();
	if (!Mesh)
	{
		return nullptr;
	}

	const bool bIsNanite = Entry.bUsesNanite || Mesh->HasValidNaniteData();
	const bool bSpawnPlainISM = bIsNanite && bUseISMForNaniteVariants;

	AActor* Owner = GetOwner();
	UObject* OuterObj = Owner ? static_cast<UObject*>(Owner) : static_cast<UObject*>(this);
	const FName CompName = MakeUniqueObjectName(
		OuterObj,
		bSpawnPlainISM ? UInstancedStaticMeshComponent::StaticClass() : UHierarchicalInstancedStaticMeshComponent::StaticClass(),
		FName(*FString::Printf(TEXT("TreePool_%s_V%d"), *VariantPool->GetName(), VariantIdx)));

	UInstancedStaticMeshComponent* NewComp = bSpawnPlainISM
		? NewObject<UInstancedStaticMeshComponent>(OuterObj, CompName)
		: NewObject<UHierarchicalInstancedStaticMeshComponent>(OuterObj, CompName);

	NewComp->SetStaticMesh(Mesh);
	NewComp->SetNumCustomDataFloats(8);
	NewComp->SetMobility(EComponentMobility::Static);
	NewComp->SetCastShadow(true);
	NewComp->bCastDynamicShadow = true;
	NewComp->bCastStaticShadow = false;
	NewComp->bAffectDistanceFieldLighting = true;
	NewComp->bUseDefaultCollision = true;
#if WITH_EDITORONLY_DATA
	NewComp->bEnableAutoLODGeneration = true;
#endif
	if (UHierarchicalInstancedStaticMeshComponent* HISM = Cast<UHierarchicalInstancedStaticMeshComponent>(NewComp))
	{
		HISM->bEnableDensityScaling = true;
	}

	if (Owner)
	{
		Owner->AddInstanceComponent(NewComp);
	}
	NewComp->SetupAttachment(this);
	if (Owner && Owner->GetWorld())
	{
		NewComp->RegisterComponent();
	}

	const int32 WpoDist = (OverrideWPODisableDistanceCm > 0) ? OverrideWPODisableDistanceCm : VariantPool->WPODisableDistanceCm;
	if (UWorld* World = GetWorld())
	{
		if (UProceduralTreeBudgetSubsystem* Budget = World->GetSubsystem<UProceduralTreeBudgetSubsystem>())
		{
			Budget->RegisterForestISMComponent(
				NewComp,
				VariantPool->InstanceStartCullDistanceCm,
				VariantPool->InstanceEndCullDistanceCm,
				WpoDist);
		}
		else
		{
			UProceduralTreeBudgetSubsystem::EnforceVSMAndCullSettings(
				NewComp,
				VariantPool->InstanceStartCullDistanceCm,
				VariantPool->InstanceEndCullDistanceCm,
				WpoDist);
		}
	}

	VariantComponents[VariantIdx] = NewComp;
	return NewComp;
}

int32 UProceduralTreeForestComponent::PopulateInstancesBatch(
	const TArray<FTreeInstanceSpawnRecord>& Records,
	bool bClearExisting)
{
	if (!VariantPool || VariantPool->Variants.IsEmpty())
	{
		UE_LOG(LogProceduralTree, Warning, TEXT("PopulateInstancesBatch: VariantPool is null or empty."));
		return 0;
	}

	if (bClearExisting)
	{
		ClearAllInstances();
	}

	const int32 NumVariants = VariantPool->Variants.Num();
	TArray<TArray<FTransform>> BucketTransforms;
	TArray<TArray<float>> BucketPID;
	BucketTransforms.SetNum(NumVariants);
	BucketPID.SetNum(NumVariants);

	for (const FTreeInstanceSpawnRecord& Rec : Records)
	{
		const int32 VIdx = FMath::Clamp(Rec.VariantIndex, 0, NumVariants - 1);
		BucketTransforms[VIdx].Add(Rec.WorldTransform);

		TArray<float>& PID = BucketPID[VIdx];
		PID.Add(Rec.ColorSeed01);
		PID.Add(Rec.WindPhaseRad);
		PID.Add(Rec.LocalTempOffsetC);
		PID.Add(Rec.PhenologyOffset);
		PID.Add(Rec.HealthVitality);
		PID.Add(Rec.SnowExposure);
		PID.Add(Rec.NormalizedAge);
		PID.Add(Rec.BarkMossOverride);
	}

	int32 TotalAdded = 0;
	for (int32 VIdx = 0; VIdx < NumVariants; ++VIdx)
	{
		const TArray<FTransform>& Transforms = BucketTransforms[VIdx];
		if (Transforms.IsEmpty())
		{
			continue;
		}

		UInstancedStaticMeshComponent* Comp = EnsureVariantComponent(VIdx);
		if (!Comp)
		{
			continue;
		}

		const int32 StartInstanceIdx = Comp->GetInstanceCount();
		Comp->AddInstances(Transforms, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/true);

		const TArray<float>& PID = BucketPID[VIdx];
		for (int32 i = 0; i < Transforms.Num(); ++i)
		{
			const int32 InstIdx = StartInstanceIdx + i;
			const TArrayView<const float> Slice(PID.GetData() + i * 8, 8);
			Comp->SetCustomData(InstIdx, Slice, /*bMarkRenderStateDirty=*/(i + 1 == Transforms.Num()));
		}

		TotalAdded += Transforms.Num();
	}

	return TotalAdded;
}

int32 UProceduralTreeForestComponent::GetTotalInstanceCount() const
{
	int32 Total = 0;
	for (const UInstancedStaticMeshComponent* Comp : VariantComponents)
	{
		if (Comp)
		{
			Total += Comp->GetInstanceCount();
		}
	}
	return Total;
}
