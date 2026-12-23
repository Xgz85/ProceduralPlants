#include "Runtime/ProceduralTreeBudgetSubsystem.h"

#include "Climate/ClimateSeasonSubsystem.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "ProceduralTreeRuntimeModule.h"

void UProceduralTreeBudgetSubsystem::RegisterForestISMComponent(
	UInstancedStaticMeshComponent* Component,
	int32 BaseStartCullCm,
	int32 BaseEndCullCm,
	int32 SpeciesWPODisableCm)
{
	if (!Component)
	{
		return;
	}

	// Compact stale entries & update existing entry if already registered
	for (int32 i = TrackedComponents.Num() - 1; i >= 0; --i)
	{
		if (!TrackedComponents[i].Component.IsValid())
		{
			TrackedComponents.RemoveAtSwap(i);
		}
		else if (TrackedComponents[i].Component.Get() == Component)
		{
			TrackedComponents[i].BaseStartCullCm = BaseStartCullCm;
			TrackedComponents[i].BaseEndCullCm = BaseEndCullCm;
			TrackedComponents[i].SpeciesWPODisableCm = SpeciesWPODisableCm;
			EnforceVSMAndCullSettings(Component, BaseStartCullCm, BaseEndCullCm, SpeciesWPODisableCm);
			return;
		}
	}

	FTrackedComponent Entry;
	Entry.Component = Component;
	Entry.BaseStartCullCm = BaseStartCullCm;
	Entry.BaseEndCullCm = BaseEndCullCm;
	Entry.SpeciesWPODisableCm = SpeciesWPODisableCm;
	TrackedComponents.Add(Entry);

	EnforceVSMAndCullSettings(Component, BaseStartCullCm, BaseEndCullCm, SpeciesWPODisableCm);
}

void UProceduralTreeBudgetSubsystem::UnregisterForestISMComponent(UInstancedStaticMeshComponent* Component)
{
	TrackedComponents.RemoveAll([Component](const FTrackedComponent& E)
	{
		return !E.Component.IsValid() || E.Component.Get() == Component;
	});
}

void UProceduralTreeBudgetSubsystem::EnforceVSMAndCullSettings(
	UInstancedStaticMeshComponent* Component,
	int32 BaseStartCullCm,
	int32 BaseEndCullCm,
	int32 SpeciesWPODisableCm)
{
	if (!Component)
	{
		return;
	}

	const int32 GlobalWPOCap = FProceduralTreeRuntimeModule::GetWPODisableDistanceCm();
	const int32 EffectiveWPODisable = (SpeciesWPODisableCm > 0)
		? FMath::Min(SpeciesWPODisableCm, GlobalWPOCap)
		: GlobalWPOCap;

	// VSM REDLINE PROTECTION: never leave WorldPositionOffsetDisableDistance == 0 on large forests!
	Component->SetWorldPositionOffsetDisableDistance(FMath::Max(250, EffectiveWPODisable));
	Component->bEvaluateWorldPositionOffset = (EffectiveWPODisable > 0);
	Component->ShadowCacheInvalidationBehavior = FProceduralTreeRuntimeModule::ShouldFreezeFarWindForVSM()
		? EShadowCacheInvalidationBehavior::Auto
		: EShadowCacheInvalidationBehavior::Always;

	// Scalability-scaled frustum & distance culling
	const float CullScale = FProceduralTreeRuntimeModule::GetCullDistanceScale();
	const int32 ScaledStart = FMath::Max(1000, FMath::RoundToInt(static_cast<float>(BaseStartCullCm) * CullScale));
	const int32 ScaledEnd = FMath::Max(ScaledStart + 500, FMath::RoundToInt(static_cast<float>(BaseEndCullCm) * CullScale));
	Component->SetCullDistances(ScaledStart, ScaledEnd);
}

void UProceduralTreeBudgetSubsystem::RefreshAllRegisteredComponents()
{
	for (int32 i = TrackedComponents.Num() - 1; i >= 0; --i)
	{
		if (UInstancedStaticMeshComponent* Comp = TrackedComponents[i].Component.Get())
		{
			EnforceVSMAndCullSettings(
				Comp,
				TrackedComponents[i].BaseStartCullCm,
				TrackedComponents[i].BaseEndCullCm,
				TrackedComponents[i].SpeciesWPODisableCm);
		}
		else
		{
			TrackedComponents.RemoveAtSwap(i);
		}
	}

	if (UWorld* World = GetWorld())
	{
		if (UClimateSeasonSubsystem* ClimateSub = World->GetSubsystem<UClimateSeasonSubsystem>())
		{
			ClimateSub->PushParametersToMPC();
		}
	}
}

void UProceduralTreeBudgetSubsystem::ApplyScalabilityTier(ETreePerformanceTier Tier)
{
	int32 WpoDist = 4000;
	float SssDist = 6000.0f;
	float NormDist = 3500.0f;
	float CullScale = 1.0f;

	switch (Tier)
	{
	case ETreePerformanceTier::Low:
		WpoDist = 1800; SssDist = 2500.0f; NormDist = 1500.0f; CullScale = 0.35f;
		break;
	case ETreePerformanceTier::Medium:
		WpoDist = 2800; SssDist = 4200.0f; NormDist = 2400.0f; CullScale = 0.60f;
		break;
	case ETreePerformanceTier::High:
		WpoDist = 4000; SssDist = 6000.0f; NormDist = 3500.0f; CullScale = 1.00f;
		break;
	case ETreePerformanceTier::Epic:
		WpoDist = 6500; SssDist = 9000.0f; NormDist = 5500.0f; CullScale = 1.35f;
		break;
	case ETreePerformanceTier::Cinematic:
		WpoDist = 12000; SssDist = 16000.0f; NormDist = 9000.0f; CullScale = 1.80f;
		break;
	}

	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ProceduralTree.WPODisableDistance")))
	{
		Var->Set(WpoDist, ECVF_SetByCode);
	}
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ProceduralTree.SSSDisableDistance")))
	{
		Var->Set(SssDist, ECVF_SetByCode);
	}
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ProceduralTree.DetailNormalDisableDistance")))
	{
		Var->Set(NormDist, ECVF_SetByCode);
	}
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ProceduralTree.CullDistanceScale")))
	{
		Var->Set(CullScale, ECVF_SetByCode);
	}

	RefreshAllRegisteredComponents();
}

FProceduralTreeWorldStats UProceduralTreeBudgetSubsystem::CollectWorldStats() const
{
	FProceduralTreeWorldStats Stats;
	Stats.ActiveWPODisableDistanceCm = FProceduralTreeRuntimeModule::GetWPODisableDistanceCm();

	for (const FTrackedComponent& Entry : TrackedComponents)
	{
		const UInstancedStaticMeshComponent* Comp = Entry.Component.Get();
		if (!Comp)
		{
			continue;
		}
		++Stats.RegisteredComponents;
		Stats.TotalInstances += Comp->GetInstanceCount();

		const bool bIsHISM = Comp->IsA<UHierarchicalInstancedStaticMeshComponent>();
		const UStaticMesh* Mesh = Comp->GetStaticMesh();
		const bool bIsNanite = Mesh && Mesh->HasValidNaniteData();

		if (bIsNanite)
		{
			++Stats.NaniteISMComponents;
		}
		else if (bIsHISM)
		{
			++Stats.ClassicHISMComponents;
		}

		// Non-compliant if WPO is enabled with infinite disable distance (0) — VSM performance redline!
		if (Comp->bEvaluateWorldPositionOffset && Comp->GetWorldPositionOffsetDisableDistance() <= 0)
		{
			++Stats.VSMNonCompliantComponents;
		}
	}
	return Stats;
}
