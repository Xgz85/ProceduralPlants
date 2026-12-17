#include "PCG/PCGFoliageTreeSpawner.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Data/PCGBasePointData.h"
#include "Data/TreeVariantPoolAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Helpers/PCGActorHelpers.h"
#include "MeshSelectors/PCGISMDescriptor.h"
#include "Metadata/PCGMetadata.h"
#include "Metadata/PCGMetadataAttributeTpl.h"
#include "PCG/PCGFoliageTreeScatter.h"
#include "PCGContext.h"
#include "PCGManagedResource.h"
#include "PCGPin.h"
#include "ProceduralTreeRuntimeModule.h"
#include "Runtime/ProceduralTreeBudgetSubsystem.h"

#define LOCTEXT_NAMESPACE "UPCGFoliageTreeSpawnerSettings"

#if WITH_EDITOR
FText UPCGFoliageTreeSpawnerSettings::GetDefaultNodeTitle() const
{
	return LOCTEXT("NodeTitle", "Procedural Tree HISM/ISM Spawner (VSM-Safe)");
}
#endif

TArray<FPCGPinProperties> UPCGFoliageTreeSpawnerSettings::InputPinProperties() const
{
	return Super::DefaultPointInputPinProperties();
}

TArray<FPCGPinProperties> UPCGFoliageTreeSpawnerSettings::OutputPinProperties() const
{
	return Super::DefaultPointOutputPinProperties();
}

FPCGElementPtr UPCGFoliageTreeSpawnerSettings::CreateElement() const
{
	return MakeShared<FPCGFoliageTreeSpawnerElement>();
}

bool FPCGFoliageTreeSpawnerElement::ExecuteInternal(FPCGContext* Context) const
{
	const UPCGFoliageTreeSpawnerSettings* Settings = Context->GetInputSettings<UPCGFoliageTreeSpawnerSettings>();
	check(Settings);

	const UTreeVariantPoolAsset* Pool = Settings->VariantPool;
	if (!Pool || Pool->Variants.IsEmpty())
	{
		return true;
	}

	const int32 NumVariants = Pool->Variants.Num();
	const TArray<FPCGTaggedData> Inputs = Context->InputData.GetInputsByPin(PCGPinConstants::DefaultInputLabel);

	for (const FPCGTaggedData& Input : Inputs)
	{
		const UPCGBasePointData* PointData = Cast<UPCGBasePointData>(Input.Data);
		if (!PointData || PointData->IsEmpty())
		{
			continue;
		}

		AActor* TargetActor = Context->GetTargetActor(PointData);
		if (!TargetActor)
		{
			continue;
		}

		const int32 NumPoints = PointData->GetNumPoints();
		const TConstPCGValueRange<FTransform> Transforms = PointData->GetConstTransformValueRange();
		const TConstPCGValueRange<int32> Seeds = PointData->GetConstSeedValueRange();
		const TConstPCGValueRange<int64> Entries = PointData->GetConstMetadataEntryValueRange();
		const UPCGMetadata* Meta = PointData->ConstMetadata();

		const FPCGMetadataAttribute<int32>* VariantAttr = Meta ? Meta->GetConstTypedAttribute<int32>(UPCGFoliageTreeScatterSettings::Attr_VariantIndex) : nullptr;
		const FPCGMetadataAttribute<float>* PIDAttrs[8] = {
			Meta ? Meta->GetConstTypedAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID0_ColorSeed) : nullptr,
			Meta ? Meta->GetConstTypedAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID1_WindPhase) : nullptr,
			Meta ? Meta->GetConstTypedAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID2_LocalTempOffsetC) : nullptr,
			Meta ? Meta->GetConstTypedAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID3_PhenologyOffset) : nullptr,
			Meta ? Meta->GetConstTypedAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID4_HealthVitality) : nullptr,
			Meta ? Meta->GetConstTypedAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID5_SnowExposure) : nullptr,
			Meta ? Meta->GetConstTypedAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID6_NormalizedAge) : nullptr,
			Meta ? Meta->GetConstTypedAttribute<float>(UPCGFoliageTreeScatterSettings::Attr_PID7_BarkMossOverride) : nullptr
		};

		TArray<TArray<FTransform>> BucketTransforms;
		TArray<TArray<float>> BucketPID;
		BucketTransforms.SetNum(NumVariants);
		BucketPID.SetNum(NumVariants);

		for (int32 i = 0; i < NumPoints; ++i)
		{
			const PCGMetadataEntryKey Key = Entries[i];
			int32 VIdx = VariantAttr
				? FMath::Clamp(VariantAttr->GetValueFromItemKey(Key), 0, NumVariants - 1)
				: Pool->SelectVariantIndex(static_cast<uint32>(Seeds[i]) ^ static_cast<uint32>(i * 2654435761u));

			BucketTransforms[VIdx].Add(Transforms[i]);

			const uint32 FallbackHash = static_cast<uint32>(Seeds[i]) * 747796405u + 2891336453u;
			const float DefaultPID[8] = {
				static_cast<float>(FallbackHash & 0xFFFFu) / 65535.0f,
				static_cast<float>((FallbackHash >> 16) & 0xFFFFu) / 65535.0f * UE_TWO_PI,
				0.0f,
				0.0f,
				1.0f,
				0.85f,
				Pool->Variants[VIdx].AgeNormalized,
				0.55f
			};

			TArray<float>& PID = BucketPID[VIdx];
			for (int32 p = 0; p < 8; ++p)
			{
				PID.Add(PIDAttrs[p] ? PIDAttrs[p]->GetValueFromItemKey(Key) : DefaultPID[p]);
			}
		}

		const int32 EffectiveWPOCm = (Settings->OverrideWPODisableDistanceCm > 0)
			? Settings->OverrideWPODisableDistanceCm
			: FMath::Min(Pool->WPODisableDistanceCm, FProceduralTreeRuntimeModule::GetWPODisableDistanceCm());

		for (int32 VIdx = 0; VIdx < NumVariants; ++VIdx)
		{
			const TArray<FTransform>& InstTransforms = BucketTransforms[VIdx];
			if (InstTransforms.IsEmpty())
			{
				continue;
			}

			const FTreeVariantEntry& Variant = Pool->Variants[VIdx];
			UStaticMesh* Mesh = Variant.StaticMesh.LoadSynchronous();
			if (!Mesh)
			{
				continue;
			}

			const bool bIsNanite = Variant.bUsesNanite || Mesh->HasValidNaniteData();
			const bool bUsePlainISM = bIsNanite && Settings->bPreferISMForNanite;

			FPCGISMComponentBuilderParams BuilderParams;
			BuilderParams.NumCustomDataFloats = 8;
			BuilderParams.bAllowDescriptorChanges = false;
			BuilderParams.Descriptor.ComponentClass = bUsePlainISM
				? UInstancedStaticMeshComponent::StaticClass()
				: UHierarchicalInstancedStaticMeshComponent::StaticClass();
			BuilderParams.Descriptor.StaticMesh = Variant.StaticMesh;
			BuilderParams.Descriptor.Mobility = EComponentMobility::Static;
			BuilderParams.Descriptor.bCastShadow = true;
			BuilderParams.Descriptor.bCastDynamicShadow = true;
			BuilderParams.Descriptor.bCastStaticShadow = false;
			BuilderParams.Descriptor.bAffectDistanceFieldLighting = true;
#if WITH_EDITORONLY_DATA
			BuilderParams.Descriptor.bIncludeInHLOD = Settings->bIncludeInHLOD;
#endif
			BuilderParams.Descriptor.InstanceStartCullDistance = Pool->InstanceStartCullDistanceCm;
			BuilderParams.Descriptor.InstanceEndCullDistance = Pool->InstanceEndCullDistanceCm;
			BuilderParams.Descriptor.WorldPositionOffsetDisableDistance = FMath::Max(250, EffectiveWPOCm);
			BuilderParams.Descriptor.ShadowCacheInvalidationBehavior = FProceduralTreeRuntimeModule::ShouldFreezeFarWindForVSM()
				? EShadowCacheInvalidationBehavior::Auto
				: EShadowCacheInvalidationBehavior::Always;

			UPCGManagedISMComponent* ManagedISMC = UPCGActorHelpers::GetOrCreateManagedISMC(
				TargetActor,
				Context->ExecutionSource.Get(),
				BuilderParams,
				Context);

			if (!ManagedISMC)
			{
				continue;
			}

			if (UInstancedStaticMeshComponent* ISMC = ManagedISMC->GetComponent())
			{
				ISMC->SetNumCustomDataFloats(8);
				const int32 BaseIdx = ISMC->GetInstanceCount();
				ISMC->AddInstances(InstTransforms, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/true);

				const TArray<float>& PID = BucketPID[VIdx];
				for (int32 i = 0; i < InstTransforms.Num(); ++i)
				{
					const TArrayView<const float> Slice(PID.GetData() + i * 8, 8);
					ISMC->SetCustomData(BaseIdx + i, Slice, /*bMarkRenderStateDirty=*/(i + 1 == InstTransforms.Num()));
				}

				if (UWorld* World = TargetActor->GetWorld())
				{
					if (UProceduralTreeBudgetSubsystem* Budget = World->GetSubsystem<UProceduralTreeBudgetSubsystem>())
					{
						Budget->RegisterForestISMComponent(
							ISMC,
							Pool->InstanceStartCullDistanceCm,
							Pool->InstanceEndCullDistanceCm,
							EffectiveWPOCm);
					}
				}
			}
		}

		// Pass through points downstream if user chains undergrowth/grass PCG nodes
		Context->OutputData.TaggedData.Add(Input);
	}

	return true;
}

#undef LOCTEXT_NAMESPACE
