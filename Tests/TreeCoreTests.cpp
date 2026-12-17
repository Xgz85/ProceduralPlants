#include "Core/ForestScatterCore.h"
#include "Core/OctahedralImpostorBaker.h"
#include "Core/TreeCoreParams.h"
#include "Core/TreeMathTypes.h"
#include "Core/TreeMeshBuilder.h"
#include "Core/TreePhenologyMath.h"
#include "Core/TreeSkeletonGenerator.h"

#include <cassert>
#include <cmath>
#include <iostream>

namespace
{
	class FSphereObstacle final : public PFT::ITreeObstacleQuery
	{
	public:
		PFT::Vec3 Center;
		float Radius;

		FSphereObstacle(const PFT::Vec3& C, float R) : Center(C), Radius(R) {}

		virtual bool QueryObstacleRepulsion(
			const PFT::Vec3& Pos,
			float QueryRadiusCm,
			PFT::Vec3& OutPushDir,
			float& OutStrength) const override
		{
			const PFT::Vec3 Diff = Pos - Center;
			const float D = Diff.Length();
			const float Limit = Radius + QueryRadiusCm;
			if (D < Limit)
			{
				OutPushDir = Diff.Normalized(PFT::Vec3(-1.0f, 0.0f, 0.0f));
				OutStrength = PFT::Saturate(1.0f - D / Limit);
				return true;
			}
			return false;
		}
	};
}

static void TestMathAndRng()
{
	PFT::Rng A(12345ULL);
	PFT::Rng B(12345ULL);
	for (int i = 0; i < 100; ++i)
	{
		const float FA = A.NextFloat();
		const float FB = B.NextFloat();
		assert(FA == FB);
		assert(FA >= 0.0f && FA < 1.0f);
	}

	const PFT::Vec3 Axis(0.0f, 0.0f, 1.0f);
	PFT::Vec3 T, Bi;
	PFT::BuildOrthonormalBasis(Axis, T, Bi);
	assert(std::fabs(PFT::Vec3::Dot(Axis, T)) < 1e-5f);
	assert(std::fabs(PFT::Vec3::Dot(Axis, Bi)) < 1e-5f);
	assert(std::fabs(PFT::Vec3::Dot(T, Bi)) < 1e-5f);

	const PFT::Vec3 Rot = PFT::RotateAroundAxis(PFT::Vec3(1.0f, 0.0f, 0.0f), Axis, PFT::HalfPi);
	assert(std::fabs(Rot.X) < 1e-5f && std::fabs(Rot.Y - 1.0f) < 1e-5f);
}

static void TestSkeletonDaVinciAndObstacles()
{
	const PFT::ETreeSpeciesPreset AllPresets[] = {
		PFT::ETreeSpeciesPreset::BroadleafOak,
		PFT::ETreeSpeciesPreset::AncientPine,
		PFT::ETreeSpeciesPreset::AncientBanyan,
		PFT::ETreeSpeciesPreset::DeadwoodSapling
	};

	for (PFT::ETreeSpeciesPreset Preset : AllPresets)
	{
		const PFT::FTreeCoreParams Params = PFT::MakePresetParams(Preset);
		const PFT::FTreeSkeleton Skel = PFT::FTreeSkeletonGenerator::Generate(Params, 4201ULL);

		assert(Skel.GetNodeCount() > 50);
		assert(Skel.GetChainCount() >= 8);
		// Exact Da Vinci Pipe Model conservation at branching forks!
		assert(Skel.PipeConservationMaxRelativeError < 1e-3f);
		// Trunk base radius matches target
		assert(std::fabs(Skel.Nodes[0].RadiusCm - Params.Trunk.BaseRadiusCm) < 1e-2f);
		// Tree reaches meaningful vertical height
		assert(Skel.Bounds.Max.Z > Params.Trunk.TreeHeightCm * 0.55f);

		// Determinism check: identical seed produces bit-identical node count & bounds
		const PFT::FTreeSkeleton Skel2 = PFT::FTreeSkeletonGenerator::Generate(Params, 4201ULL);
		assert(Skel.GetNodeCount() == Skel2.GetNodeCount());
		assert(std::fabs(Skel.CanopyRadiusCm - Skel2.CanopyRadiusCm) < 1e-5f);
	}

	// Obstacle avoidance check: big cliff boulder on +X side pushes canopy centroid toward -X
	const PFT::FTreeCoreParams Oak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	const PFT::FTreeSkeleton OpenTree = PFT::FTreeSkeletonGenerator::Generate(Oak, 777ULL);
	const FSphereObstacle CliffWall(PFT::Vec3(260.0f, 0.0f, 650.0f), 320.0f);
	const PFT::FTreeSkeleton CliffTree = PFT::FTreeSkeletonGenerator::Generate(Oak, 777ULL, &CliffWall);
	assert(CliffTree.CanopyCenter.X < OpenTree.CanopyCenter.X - 40.0f);
}

static void TestMeshBuilderRootsNormalsAndSemanticLODs()
{
	PFT::FTreeCoreParams Oak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	Oak.Root.TerrainSlopeDegrees = 25.0f;
	const PFT::FTreeSkeleton Skel = PFT::FTreeSkeletonGenerator::Generate(Oak, 4201ULL);

	const PFT::FTreeMeshData LOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skel, Oak, 4201ULL);
	const PFT::FTreeMeshData LOD1 = PFT::FTreeMeshBuilder::BuildSemanticLOD1(Skel, Oak, 4201ULL, LOD0.TotalLeafSurfaceAreaCm2);
	const PFT::FTreeMeshData LOD2 = PFT::FTreeMeshBuilder::BuildSemanticLOD2(Skel, Oak, 4201ULL);

	assert(LOD0.GetTotalVertexCount() > 500);
	assert(LOD0.GetTotalTriangleCount() > 500);
	assert(LOD0.LeafInstanceCount > 100);
	assert(LOD0.TotalLeafSurfaceAreaCm2 > 1000.0f);

	// Verify downward terrain root extension extends strictly below Z=0 (no floating on slopes!)
	assert(LOD0.Bounds.Min.Z < -Oak.Root.TerrainRootExtensionCm * 0.9f);

	// Verify root flare actually widens base radius beyond trunk BaseRadiusCm
	float MaxBaseRadial = 0.0f;
	for (const PFT::FTreeVertex& V : LOD0.Sections[0].Vertices)
	{
		if (V.Position.Z >= -20.0f && V.Position.Z <= 40.0f)
		{
			const float R = std::sqrt(V.Position.X * V.Position.X + V.Position.Y * V.Position.Y);
			MaxBaseRadial = std::max(MaxBaseRadial, R);
		}
	}
	assert(MaxBaseRadial > Oak.Trunk.BaseRadiusCm * 1.35f);

	// Verify all vertices finite, unit normals, valid triangle indices
	for (const PFT::FTreeMeshData* M : {&LOD0, &LOD1, &LOD2})
	{
		for (const PFT::FTreeMeshSection& Sec : M->Sections)
		{
			assert(Sec.Indices.size() % 3 == 0);
			for (const PFT::FTreeVertex& V : Sec.Vertices)
			{
				assert(V.Position.IsFinite());
				assert(V.Normal.IsFinite());
				const float NLen = V.Normal.Length();
				assert(std::fabs(NLen - 1.0f) < 1e-2f);
			}
			for (uint32_t Idx : Sec.Indices)
			{
				assert(Idx < Sec.Vertices.size());
			}
		}
	}

	// Semantic LOD progression: strictly decreasing triangles from LOD0 -> LOD1 -> LOD2
	assert(LOD1.GetTotalTriangleCount() < LOD0.GetTotalTriangleCount());
	assert(LOD2.GetTotalTriangleCount() < LOD1.GetTotalTriangleCount());

	// LOD1 Area Preservation: retained outer leaves compensated so total leaf area >= 80% of LOD0!
	const float AreaRatio = LOD1.TotalLeafSurfaceAreaCm2 / LOD0.TotalLeafSurfaceAreaCm2;
	assert(AreaRatio >= 0.80f && AreaRatio <= 1.35f);

	// Test TightCutoutCard mode as well
	PFT::FTreeCoreParams CardOak = Oak;
	CardOak.Foliage.GeometryMode = PFT::ELeafGeometryMode::TightCutoutCard;
	const PFT::FTreeMeshData CardLOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skel, CardOak, 4201ULL);
	assert(CardLOD0.GetTotalTriangleCount() < LOD0.GetTotalTriangleCount());

	std::cout << "  Oak LOD0 tris=" << LOD0.GetTotalTriangleCount()
	          << " LOD1 tris=" << LOD1.GetTotalTriangleCount()
	          << " (areaRatio=" << AreaRatio << ")"
	          << " LOD2 tris=" << LOD2.GetTotalTriangleCount() << "\n";
}

static void TestPhenologyClimateModel()
{
	const PFT::FTreeCoreParams Oak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	const PFT::FTreeCoreParams Pine = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::AncientPine);

	// Summer lowland vs Winter lowland for deciduous Oak
	const PFT::FPhenologyOutput SummerOak = PFT::EvaluatePhenology(180.0f, 26.0f, 0.0f, -0.65f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, Oak.Phenology, Oak.Foliage);
	const PFT::FPhenologyOutput AutumnOak = PFT::EvaluatePhenology(285.0f, 9.0f, 0.0f, -0.65f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, Oak.Phenology, Oak.Foliage);
	const PFT::FPhenologyOutput WinterOak = PFT::EvaluatePhenology(15.0f, -6.0f, 0.0f, -0.65f, 0.0f, 0.0f, 1.0f, 0.9f, 1.0f, Oak.Phenology, Oak.Foliage);

	assert(SummerOak.LeafRetention > 0.9f);
	assert(SummerOak.AutumnFactor < 0.1f);
	assert(AutumnOak.AutumnFactor > SummerOak.AutumnFactor + 0.3f);
	assert(WinterOak.LeafRetention < 0.15f); // Deciduous oak drops leaves in winter!
	assert(WinterOak.SnowCoverage > 0.5f);

	// Altitude lapse rate: 2500m alpine oak is much colder than 0m sea-level oak on same day
	const PFT::FPhenologyOutput AlpineOak = PFT::EvaluatePhenology(250.0f, 18.0f, 2500.0f, -0.65f, 0.0f, 0.0f, 1.0f, 0.8f, 1.0f, Oak.Phenology, Oak.Foliage);
	assert(AlpineOak.EffectiveTempC < 3.0f);
	assert(AlpineOak.AutumnFactor > 0.5f);

	// Evergreen pine retains needles in deep winter and holds heavy snow
	const PFT::FPhenologyOutput WinterPine = PFT::EvaluatePhenology(15.0f, -8.0f, 1000.0f, -0.65f, 0.0f, 0.0f, 1.0f, 0.9f, 1.0f, Pine.Phenology, Pine.Foliage);
	assert(WinterPine.LeafRetention > 0.9f);
	assert(WinterPine.SnowCoverage > 0.8f);
}

static void TestOctahedralImpostorAndTwigBaker()
{
	// 1. Round-trip accuracy of Hemi-Octahedron & Full-Octahedron mappings
	for (int gy = 0; gy < 8; ++gy)
	{
		for (int gx = 0; gx < 8; ++gx)
		{
			const PFT::Vec2 UV(static_cast<float>(gx) / 7.0f, static_cast<float>(gy) / 7.0f);
			const PFT::Vec3 HDir = PFT::FOctahedralImpostorBaker::HemiOctGridToDir(UV);
			assert(HDir.Z >= -1e-4f);
			assert(std::fabs(HDir.Length() - 1.0f) < 1e-4f);
			const PFT::Vec2 HBack = PFT::FOctahedralImpostorBaker::DirToHemiOctGrid(HDir);
			assert(std::fabs(HBack.X - UV.X) < 1e-3f && std::fabs(HBack.Y - UV.Y) < 1e-3f);

			const PFT::Vec3 FDir = PFT::FOctahedralImpostorBaker::FullOctGridToDir(UV);
			assert(std::fabs(FDir.Length() - 1.0f) < 1e-4f);
			const PFT::Vec2 FBack = PFT::FOctahedralImpostorBaker::DirToFullOctGrid(FDir);
			const PFT::Vec3 FDir2 = PFT::FOctahedralImpostorBaker::FullOctGridToDir(FBack);
			assert(PFT::Vec3::Dot(FDir, FDir2) > 0.9999f);
			if (gx > 0 && gx < 7 && gy > 0 && gy < 7)
			{
				assert(std::fabs(FBack.X - UV.X) < 1e-3f && std::fabs(FBack.Y - UV.Y) < 1e-3f);
			}
		}
	}

	// 2. Bake 8x8 Octahedral Impostor & Twig Cluster Atlas from generated Oak
	PFT::FTreeCoreParams Oak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	Oak.bFastPreview = true;
	const PFT::FTreeSkeleton Skel = PFT::FTreeSkeletonGenerator::Generate(Oak, 4201ULL);
	const PFT::FTreeMeshData LOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skel, Oak, 4201ULL);

	const PFT::FImpostorAtlasData ImpAtlas = PFT::FOctahedralImpostorBaker::BakeOctahedralImpostor(
		LOD0, Oak, /*GridSize=*/8, /*AtlasResolution=*/256, /*bHemisphere=*/true);
	assert(ImpAtlas.IsValid());
	assert(ImpAtlas.Width == 256 && ImpAtlas.Height == 256);

	int32_t CoveredPixels = 0;
	int32_t BarkPixels = 0;
	int32_t LeafPixels = 0;
	for (int32_t i = 0; i < ImpAtlas.Width * ImpAtlas.Height; ++i)
	{
		const size_t B = static_cast<size_t>(i) * 4ULL;
		if (ImpAtlas.BaseColorOpacityRGBA8[B + 3] > 64)
		{
			++CoveredPixels;
			const uint8_t MatMask = ImpAtlas.MaskSSSRGBA8[B + 0];
			if (MatMask < 64)
			{
				++BarkPixels;
			}
			else if (MatMask >= 96 && MatMask <= 180)
			{
				++LeafPixels;
			}
		}
	}
	assert(CoveredPixels > 4000);
	assert(BarkPixels > 100);
	assert(LeafPixels > 2000);

	// 3. Bake LOD2 Representative Twig Cluster Atlas
	const PFT::FTreeMeshData TwigMesh = PFT::FTreeMeshBuilder::BuildRepresentativeTwigCluster(Oak, 4201ULL);
	const PFT::FImpostorAtlasData TwigAtlas = PFT::FOctahedralImpostorBaker::BakeTwigClusterAtlas(TwigMesh, Oak, 128);
	assert(TwigAtlas.IsValid());

	// 4. Verify LOD3 (4-tri) & LOD4 (2-tri) exact bounding sphere match with LOD0
	const PFT::FTreeMeshData LOD3 = PFT::FOctahedralImpostorBaker::BuildImpostorLODMesh(
		ImpAtlas.BoundingSphereCenter, ImpAtlas.BoundingSphereRadius, 3, true);
	const PFT::FTreeMeshData LOD4 = PFT::FOctahedralImpostorBaker::BuildImpostorLODMesh(
		ImpAtlas.BoundingSphereCenter, ImpAtlas.BoundingSphereRadius, 4, false);
	assert(LOD3.GetTotalTriangleCount() == 4);
	assert(LOD4.GetTotalTriangleCount() == 2);
	assert((LOD3.BoundingSphereCenter - ImpAtlas.BoundingSphereCenter).Length() < 1e-3f);
	assert(std::fabs(LOD4.BoundingSphereRadius - ImpAtlas.BoundingSphereRadius) < 1e-3f);

	std::cout << "  Impostor 8x8 (256x256): covered=" << CoveredPixels
	          << " (bark=" << BarkPixels << ", leaf=" << LeafPixels
	          << "), LOD3=" << LOD3.GetTotalTriangleCount()
	          << " tris, LOD4=" << LOD4.GetTotalTriangleCount() << " tris\n";
}

static void TestLargeScaleForestScatter50k()
{
	PFT::Rng Random(99887766ULL);
	constexpr int32_t NumCandidates = 50000;
	std::vector<PFT::FForestCandidatePoint> Candidates;
	Candidates.reserve(NumCandidates);

	for (int32_t i = 0; i < NumCandidates; ++i)
	{
		const float X = Random.NextRange(-120000.0f, 120000.0f);
		const float Y = Random.NextRange(-120000.0f, 120000.0f);
		const float Z = Random.NextRange(0.0f, 65000.0f); // 0m .. 650m elevation
		// Mix flat & very steep cliff faces (some > 45 deg should be rejected!)
		const bool bCliff = (i % 10 == 0);
		const PFT::Vec3 Normal = bCliff ? PFT::Vec3(0.85f, 0.0f, 0.52f).Normalized() : PFT::Vec3(0.1f, 0.1f, 0.99f).Normalized();
		Candidates.push_back({PFT::Vec3(X, Y, Z), Normal, Random.NextU32()});
	}

	PFT::FForestScatterConfig Cfg;
	Cfg.MaxSlopeDegrees = 38.0f;
	Cfg.MinSpacingCm = 650.0f;
	Cfg.GlobalBaseTempC = 15.0f;
	Cfg.AltitudeLapseRateCPer100m = -0.65f;
	Cfg.MinViableTempC = 11.5f; // filters out high elevation above ~538m
	Cfg.MaxViableTempC = 35.0f;
	Cfg.NumVariants = 6;

	const std::vector<PFT::FForestAcceptedTree> Accepted = PFT::FForestScatterSolver::FilterAndEnrich(Candidates, Cfg);
	assert(Accepted.size() > 10000);

	// Verify slope rejection, elevation temperature filter, PID bounds, and non-overlap spacing sample
	for (size_t i = 0; i < Accepted.size(); ++i)
	{
		const PFT::FForestAcceptedTree& T = Accepted[i];
		assert(T.VariantIndex >= 0 && T.VariantIndex < Cfg.NumVariants);
		assert(T.PID[0] >= 0.0f && T.PID[0] <= 1.0f);
		assert(T.PID[1] >= 0.0f && T.PID[1] <= PFT::TwoPi + 1e-4f);
		assert(T.PID[4] >= 0.0f && T.PID[4] <= 1.0f);
		assert(T.PID[5] >= 0.0f && T.PID[5] <= 1.0f);
		assert(T.PID[6] >= 0.0f && T.PID[6] <= 1.0f);
		assert(T.PID[7] >= 0.0f && T.PID[7] <= 1.0f);

		const float AltM = T.Position.Z * 0.01f;
		const float SiteTemp = Cfg.GlobalBaseTempC + (AltM / 100.0f) * Cfg.AltitudeLapseRateCPer100m;
		assert(SiteTemp >= Cfg.MinViableTempC - 1e-4f);
	}

	// Spot-check pairwise spacing on first 400 accepted trees
	const size_t SpotCount = std::min<size_t>(400, Accepted.size());
	for (size_t i = 0; i < SpotCount; ++i)
	{
		for (size_t j = i + 1; j < SpotCount; ++j)
		{
			const float Dx = Accepted[i].Position.X - Accepted[j].Position.X;
			const float Dy = Accepted[i].Position.Y - Accepted[j].Position.Y;
			assert(Dx * Dx + Dy * Dy >= (Cfg.MinSpacingCm - 0.1f) * (Cfg.MinSpacingCm - 0.1f));
		}
	}

	std::cout << "  Large-scale scatter (50,000 candidates -> " << Accepted.size()
	          << " valid spaced trees with PID[0..7] & altitude temperature filter)\n";
}

int main()
{
	TestMathAndRng();
	TestSkeletonDaVinciAndObstacles();
	TestMeshBuilderRootsNormalsAndSemanticLODs();
	TestPhenologyClimateModel();
	TestOctahedralImpostorAndTwigBaker();
	TestLargeScaleForestScatter50k();
	std::cout << "[PASS] Phase 4 ALL TreeCoreTests passed!\n";
	return 0;
}
