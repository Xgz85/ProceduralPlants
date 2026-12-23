#include "Runtime/TreeStaticMeshBuilder.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "PhysicsEngine/AggregateGeom.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralTreeRuntimeModule.h"
#include "StaticMeshAttributes.h"

FName FTreeStaticMeshBuilder::GetMaterialSlotName(PFT::ETreeMaterialSlot Slot)
{
	switch (Slot)
	{
	case PFT::ETreeMaterialSlot::Bark:         return FName(TEXT("Bark"));
	case PFT::ETreeMaterialSlot::Foliage:      return FName(TEXT("Foliage"));
	case PFT::ETreeMaterialSlot::BlossomFruit: return FName(TEXT("BlossomFruit"));
	case PFT::ETreeMaterialSlot::TwigCard:     return FName(TEXT("TwigCard"));
	case PFT::ETreeMaterialSlot::Impostor:     return FName(TEXT("Impostor"));
	default:                                   return FName(TEXT("Bark"));
	}
}

namespace
{
	void ConvertTreeMeshToMeshDescription(
		const PFT::FTreeMeshData& SrcMesh,
		FMeshDescription& OutDesc)
	{
		OutDesc.Empty();
		FStaticMeshAttributes Attrs(OutDesc);
		Attrs.Register();

		TVertexAttributesRef<FVector3f> VertexPositions = Attrs.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attrs.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tangents = Attrs.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> BinormalSigns = Attrs.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector4f> Colors = Attrs.GetVertexInstanceColors();
		TVertexInstanceAttributesRef<FVector2f> UVs = Attrs.GetVertexInstanceUVs();
		TPolygonGroupAttributesRef<FName> PolyGroupNames = Attrs.GetPolygonGroupMaterialSlotNames();

		// Allocate all 4 UV channels: UV0=Material, UV1=Canopy/Height, UV2=Level/WindPhase, UV3=LocalT/Stiffness
		UVs.SetNumChannels(4);

		int32 TotalVerts = 0;
		int32 TotalTris = 0;
		for (const PFT::FTreeMeshSection& Sec : SrcMesh.Sections)
		{
			TotalVerts += Sec.GetVertexCount();
			TotalTris += Sec.GetTriangleCount();
		}

		OutDesc.ReserveNewVertices(TotalVerts);
		OutDesc.ReserveNewVertexInstances(TotalTris * 3);
		OutDesc.ReserveNewPolygons(TotalTris);

		for (const PFT::FTreeMeshSection& Sec : SrcMesh.Sections)
		{
			if (Sec.Vertices.empty() || Sec.Indices.size() < 3)
			{
				continue;
			}

			const FPolygonGroupID GroupID = OutDesc.CreatePolygonGroup();
			PolyGroupNames[GroupID] = FTreeStaticMeshBuilder::GetMaterialSlotName(
				static_cast<PFT::ETreeMaterialSlot>(Sec.MaterialSlot));

			TArray<FVertexID> VertexIDs;
			VertexIDs.SetNumUninitialized(static_cast<int32>(Sec.Vertices.size()));
			for (size_t v = 0; v < Sec.Vertices.size(); ++v)
			{
				const FVertexID VID = OutDesc.CreateVertex();
				VertexPositions[VID] = PFT::ToFVector3f(Sec.Vertices[v].Position);
				VertexIDs[static_cast<int32>(v)] = VID;
			}

			TArray<FVertexInstanceID> TriCornerIDs;
			TriCornerIDs.SetNum(3);

			for (size_t i = 0; i + 2 < Sec.Indices.size(); i += 3)
			{
				const uint32 I0 = Sec.Indices[i];
				const uint32 I1 = Sec.Indices[i + 1];
				const uint32 I2 = Sec.Indices[i + 2];

				// Guard against degenerate triangles (equal vertex IDs)
				if (I0 == I1 || I1 == I2 || I2 == I0
					|| I0 >= Sec.Vertices.size() || I1 >= Sec.Vertices.size() || I2 >= Sec.Vertices.size())
				{
					continue;
				}

				const uint32 TriIdx[3] = {I0, I1, I2};
				for (int32 c = 0; c < 3; ++c)
				{
					const PFT::FTreeVertex& V = Sec.Vertices[TriIdx[c]];
					const FVertexInstanceID InstID = OutDesc.CreateVertexInstance(VertexIDs[static_cast<int32>(TriIdx[c])]);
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

	void BuildSimpleTrunkCollision(
		UStaticMesh* TargetMesh,
		const PFT::FTreeSkeleton& Skeleton,
		const PFT::FTreeCoreParams& Params)
	{
		if (!TargetMesh)
		{
			return;
		}
		TargetMesh->CreateBodySetup();
		UBodySetup* BodySetup = TargetMesh->GetBodySetup();
		if (!BodySetup)
		{
			return;
		}

		BodySetup->RemoveSimpleCollision();
		BodySetup->CollisionTraceFlag = CTF_UseSimpleAsComplex;

		// Build 1-2 tightly fitted trunk capsules along the Level 0 trunk chain
		float TrunkTopZ = Params.Trunk.TreeHeightCm * Params.Trunk.CrownBaseRatio * 1.15f;
		FVector TrunkStart(0.0, 0.0, 0.0);
		FVector TrunkEnd(0.0, 0.0, TrunkTopZ);
		float AvgRadius = Params.Trunk.BaseRadiusCm * 0.82f;

		if (!Skeleton.Chains.empty() && Skeleton.Chains[0].NodeIds.size() >= 2)
		{
			const PFT::FTreeBranchChain& TrunkChain = Skeleton.Chains[0];
			const size_t MidIdx = TrunkChain.NodeIds.size() / 2;
			const PFT::FTreeNode& N0 = Skeleton.Nodes[static_cast<size_t>(TrunkChain.NodeIds.front())];
			const PFT::FTreeNode& NMid = Skeleton.Nodes[static_cast<size_t>(TrunkChain.NodeIds[MidIdx])];
			const PFT::FTreeNode& NTop = Skeleton.Nodes[static_cast<size_t>(TrunkChain.NodeIds.back())];

			TrunkStart = PFT::ToFVector(N0.Position);
			const FVector MidPos = PFT::ToFVector(NMid.Position);
			TrunkEnd = PFT::ToFVector(NTop.Position);
			AvgRadius = FMath::Max(8.0f, (N0.RadiusCm + NMid.RadiusCm) * 0.45f);

			auto AddCapsule = [&](const FVector& A, const FVector& B, float Radius)
			{
				const FVector Delta = B - A;
				const float SegLen = static_cast<float>(Delta.Size());
				if (SegLen < 10.0f)
				{
					return;
				}
				FKSphylElem Capsule;
				Capsule.Center = (A + B) * 0.5;
				Capsule.Rotation = FRotationMatrix::MakeFromZ(Delta.GetSafeNormal()).Rotator();
				Capsule.Radius = FMath::Max(6.0f, Radius);
				Capsule.Length = FMath::Max(10.0f, SegLen - Capsule.Radius);
				BodySetup->AggGeom.SphylElems.Add(Capsule);
			};

			AddCapsule(TrunkStart, MidPos, N0.RadiusCm * 0.85f);
			AddCapsule(MidPos, TrunkEnd, FMath::Max(8.0f, NMid.RadiusCm * 0.72f));
		}
		else
		{
			FKSphylElem Capsule;
			Capsule.Center = (TrunkStart + TrunkEnd) * 0.5;
			Capsule.Rotation = FRotator::ZeroRotator;
			Capsule.Radius = FMath::Max(8.0f, AvgRadius);
			Capsule.Length = FMath::Max(20.0f, TrunkTopZ);
			BodySetup->AggGeom.SphylElems.Add(Capsule);
		}

		BodySetup->InvalidatePhysicsData();
		BodySetup->CreatePhysicsMeshes();
	}
} // namespace

bool FTreeStaticMeshBuilder::PopulateStaticMeshFromLODs(
	UStaticMesh* TargetStaticMesh,
	const TArray<PFT::FTreeMeshData>& LODMeshes,
	const PFT::FTreeSkeleton& Skeleton,
	const PFT::FTreeCoreParams& Params,
	const FTreeStaticMeshMaterialSet& Materials,
	bool bMarkPackageDirty)
{
	if (!TargetStaticMesh || LODMeshes.IsEmpty())
	{
		return false;
	}

#if WITH_EDITOR
	// Collect unique material slots used across all LODs in deterministic order
	TArray<PFT::ETreeMaterialSlot> UsedSlots;
	for (const PFT::FTreeMeshData& LOD : LODMeshes)
	{
		for (const PFT::FTreeMeshSection& Sec : LOD.Sections)
		{
			if (!Sec.Vertices.empty() && !Sec.Indices.empty())
			{
				const PFT::ETreeMaterialSlot Slot = static_cast<PFT::ETreeMaterialSlot>(Sec.MaterialSlot);
				UsedSlots.AddUnique(Slot);
			}
		}
	}
	UsedSlots.Sort([](PFT::ETreeMaterialSlot A, PFT::ETreeMaterialSlot B)
	{
		return static_cast<int32>(A) < static_cast<int32>(B);
	});

	TArray<FStaticMaterial> StaticMaterials;
	for (PFT::ETreeMaterialSlot Slot : UsedSlots)
	{
		UMaterialInterface* Mat = nullptr;
		switch (Slot)
		{
		case PFT::ETreeMaterialSlot::Bark:         Mat = Materials.BarkMaterial; break;
		case PFT::ETreeMaterialSlot::Foliage:      Mat = Materials.FoliageMaterial; break;
		case PFT::ETreeMaterialSlot::BlossomFruit: Mat = Materials.BlossomFruitMaterial ? Materials.BlossomFruitMaterial : Materials.FoliageMaterial; break;
		case PFT::ETreeMaterialSlot::TwigCard:     Mat = Materials.TwigCardMaterial ? Materials.TwigCardMaterial : Materials.FoliageMaterial; break;
		case PFT::ETreeMaterialSlot::Impostor:     Mat = Materials.ImpostorMaterial ? Materials.ImpostorMaterial : Materials.FoliageMaterial; break;
		}
		const FName SlotName = GetMaterialSlotName(Slot);
		StaticMaterials.Add(FStaticMaterial(Mat, SlotName, SlotName));
	}
	TargetStaticMesh->SetStaticMaterials(StaticMaterials);

	const bool bUseNanite = (Params.LOD.PipelineMode == PFT::ETreeRenderPipelineMode::NaniteFoliage);
	const int32 NumLODsToBuild = bUseNanite ? 1 : LODMeshes.Num();

	TargetStaticMesh->SetNumSourceModels(NumLODsToBuild);
	TargetStaticMesh->SetAutoComputeLODScreenSize(false);

	TArray<FMeshDescription> MeshDescs;
	MeshDescs.SetNum(NumLODsToBuild);
	TArray<const FMeshDescription*> MeshDescPtrs;
	MeshDescPtrs.Reserve(NumLODsToBuild);

	for (int32 LodIdx = 0; LodIdx < NumLODsToBuild; ++LodIdx)
	{
		ConvertTreeMeshToMeshDescription(LODMeshes[LodIdx], MeshDescs[LodIdx]);
		MeshDescPtrs.Add(&MeshDescs[LodIdx]);

		FStaticMeshSourceModel& SrcModel = TargetStaticMesh->GetSourceModel(LodIdx);
		// Explicitly disable UE auto-decimation so our custom semantic LOD1, LOD2 (Twig Cards) & LOD3/LOD4 (Impostors) are preserved verbatim!
		SrcModel.ReductionSettings = FMeshReductionSettings();
		SrcModel.ReductionSettings.PercentTriangles = 1.0f;
		SrcModel.ReductionSettings.PercentVertices = 1.0f;
		SrcModel.ReductionSettings.MaxDeviation = 0.0f;
		SrcModel.ReductionSettings.BaseLODModel = LodIdx;
		SrcModel.BuildSettings.bRecomputeNormals = false;
		SrcModel.BuildSettings.bRecomputeTangents = true;
		SrcModel.BuildSettings.bUseMikkTSpace = true;
		SrcModel.BuildSettings.bGenerateLightmapUVs = false;
		SrcModel.BuildSettings.bRemoveDegenerates = true;
		SrcModel.BuildSettings.bUseFullPrecisionUVs = true;
		SrcModel.BuildSettings.bBuildReversedIndexBuffer = true;

		const int32 ClampedIdx = FMath::Clamp(LodIdx, 0, 4);
		SrcModel.ScreenSize.Default = Params.LOD.LODScreenSizes[static_cast<size_t>(ClampedIdx)];
	}

	// Configure UE 5.9 Nanite Foliage Settings cleanly via accessor API
	FMeshNaniteSettings NaniteSettings = TargetStaticMesh->GetNaniteSettings();
	NaniteSettings.bEnabled = bUseNanite;
	if (bUseNanite)
	{
		switch (Params.LOD.NaniteShapePreservation)
		{
		case PFT::ENanitePreservationChoice::Voxelize:
			NaniteSettings.ShapePreservation = ENaniteShapePreservation::Voxelize;
			break;
		case PFT::ENanitePreservationChoice::PreserveArea:
			NaniteSettings.ShapePreservation = ENaniteShapePreservation::PreserveArea;
			break;
		default:
			NaniteSettings.ShapePreservation = ENaniteShapePreservation::None;
			break;
		}
		NaniteSettings.bLerpUVs = true;
		NaniteSettings.bExplicitTangents = false;
		NaniteSettings.KeepPercentTriangles = 1.0f;
		NaniteSettings.FallbackPercentTriangles = 0.08f;
		NaniteSettings.FallbackRelativeError = 1.5f;
	}
	else
	{
		NaniteSettings.ShapePreservation = ENaniteShapePreservation::None;
	}
	TargetStaticMesh->SetNaniteSettings(NaniteSettings);

	// Explicitly bind every LOD's sections to the exact StaticMaterials slot (Bark=0, Foliage=1, TwigCard=2, Impostor=3, etc.)
	// Without this, UE5 BuildFromMeshDescriptions defaults section 0 of LOD3/LOD4 to material index 0 (Bark)!
	TargetStaticMesh->GetSectionInfoMap().Clear();
	TargetStaticMesh->GetOriginalSectionInfoMap().Clear();
	for (int32 LodIdx = 0; LodIdx < NumLODsToBuild; ++LodIdx)
	{
		int32 SectionIdx = 0;
		for (const PFT::FTreeMeshSection& Sec : LODMeshes[LodIdx].Sections)
		{
			if (Sec.Vertices.empty() || Sec.Indices.size() < 3)
			{
				continue;
			}
			const PFT::ETreeMaterialSlot Slot = static_cast<PFT::ETreeMaterialSlot>(Sec.MaterialSlot);
			const int32 MatIdx = UsedSlots.IndexOfByKey(Slot);
			if (MatIdx != INDEX_NONE)
			{
				FMeshSectionInfo SecInfo(MatIdx);
				// Ultra-far LOD4 horizon Impostors disable shadow casting by default to protect VSM pages & eliminate card self-shadows
				SecInfo.bCastShadow = (LodIdx == 4) ? Params.LOD.bLOD4CastShadow : true;
				SecInfo.bEnableCollision = (LodIdx == 0 && Slot == PFT::ETreeMaterialSlot::Bark);
				TargetStaticMesh->GetSectionInfoMap().Set(LodIdx, SectionIdx, SecInfo);
				TargetStaticMesh->GetOriginalSectionInfoMap().Set(LodIdx, SectionIdx, SecInfo);
			}
			++SectionIdx;
		}
	}

	// Build from MeshDescriptions (already commits all custom LOD MeshDescriptions and rebuilds RenderData — do NOT double-build with PostEditChange!)
	UStaticMesh::FBuildMeshDescriptionsParams BuildParams;
	BuildParams.bBuildSimpleCollision = false; // We construct tight botanical trunk capsules below
	BuildParams.bFastBuild = false;
	BuildParams.bCommitMeshDescription = true;
	TargetStaticMesh->BuildFromMeshDescriptions(MeshDescPtrs, BuildParams);

	// Re-apply LOD4 shadow policy AFTER BuildFromMeshDescriptions (UE 5.9 Build()/ResolveSectionInfo may overwrite SectionInfoMap defaults)
	if (NumLODsToBuild > 4 && TargetStaticMesh->GetRenderData() && TargetStaticMesh->GetRenderData()->LODResources.IsValidIndex(4))
	{
		FStaticMeshLODResources& LOD4Res = TargetStaticMesh->GetRenderData()->LODResources[4];
		for (int32 SecIdx = 0; SecIdx < LOD4Res.Sections.Num(); ++SecIdx)
		{
			FMeshSectionInfo Info = TargetStaticMesh->GetSectionInfoMap().Get(4, SecIdx);
			Info.bCastShadow = Params.LOD.bLOD4CastShadow;
			TargetStaticMesh->GetSectionInfoMap().Set(4, SecIdx, Info);
			TargetStaticMesh->GetOriginalSectionInfoMap().Set(4, SecIdx, Info);
			LOD4Res.Sections[SecIdx].bCastShadow = Params.LOD.bLOD4CastShadow;
		}
		UE_LOG(LogProceduralTree, Log, TEXT("Enforced LOD4 bCastShadow=%d on %d section(s) of '%s'."),
			Params.LOD.bLOD4CastShadow ? 1 : 0, LOD4Res.Sections.Num(), *TargetStaticMesh->GetName());
	}

	BuildSimpleTrunkCollision(TargetStaticMesh, Skeleton, Params);

	if (bMarkPackageDirty)
	{
		TargetStaticMesh->MarkPackageDirty();
	}

	UE_LOG(LogProceduralTree, Log, TEXT("Built StaticMesh '%s' (%s, %d LODs, %d material slots)."),
		*TargetStaticMesh->GetName(),
		bUseNanite ? TEXT("UE5.9 Nanite Foliage") : TEXT("Classic Semantic Multi-LOD + Impostor"),
		NumLODsToBuild,
		StaticMaterials.Num());
	return true;
#else
	UE_LOG(LogProceduralTree, Warning, TEXT("PopulateStaticMeshFromLODs requires Editor data (bake StaticMesh assets in Editor, instantiate via HISM/ISM/PCG at runtime)."));
	return false;
#endif
}
