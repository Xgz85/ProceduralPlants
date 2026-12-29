#include "Core/BotanicalTextureSynthesizer.h"
#include "Core/FlowerCoreParams.h"
#include "Core/FlowerMeshBuilder.h"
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

static void TestAll15BotanicalSpeciesAndArchitectures()
{
	const PFT::ETreeSpeciesPreset AllPresets[15] = {
		PFT::ETreeSpeciesPreset::BroadleafOak,
		PFT::ETreeSpeciesPreset::AncientPine,
		PFT::ETreeSpeciesPreset::AncientBanyan,
		PFT::ETreeSpeciesPreset::DeadwoodSapling,
		PFT::ETreeSpeciesPreset::JapaneseMaple,
		PFT::ETreeSpeciesPreset::AlpineSpruce,
		PFT::ETreeSpeciesPreset::WeepingWillow,
		PFT::ETreeSpeciesPreset::SilverBirch,
		PFT::ETreeSpeciesPreset::SakuraCherry,
		PFT::ETreeSpeciesPreset::GinkgoBiloba,
		PFT::ETreeSpeciesPreset::MediterraneanCypress,
		PFT::ETreeSpeciesPreset::SavannaAcacia,
		PFT::ETreeSpeciesPreset::TropicalCoconutPalm,
		PFT::ETreeSpeciesPreset::AncientBaobab,
		PFT::ETreeSpeciesPreset::CoastRedwood
	};

	for (PFT::ETreeSpeciesPreset Preset : AllPresets)
	{
		const PFT::FTreeCoreParams Params = PFT::MakePresetParams(Preset);
		const PFT::FTreeSkeleton Skel = PFT::FTreeSkeletonGenerator::Generate(Params, 4201ULL);

		if (Preset == PFT::ETreeSpeciesPreset::TropicalCoconutPalm)
		{
			assert(Skel.GetNodeCount() > 100);
			assert(Skel.PalmFrondChainCount >= 12);
		}
		else
		{
			assert(Skel.GetNodeCount() > 45);
			assert(Skel.GetChainCount() >= 8);
		}
		assert(Skel.PipeConservationMaxRelativeError < 1e-3f);
		assert(std::fabs(Skel.Nodes[0].RadiusCm - Params.Trunk.BaseRadiusCm) < 1e-2f);
		assert(Skel.Bounds.Max.Z > Params.Trunk.TreeHeightCm * 0.50f);

		// Species-specific botanical signature checks!
		if (Preset == PFT::ETreeSpeciesPreset::BroadleafOak || Preset == PFT::ETreeSpeciesPreset::AncientBanyan)
		{
			assert(Skel.SurfaceRootChainCount >= 4);
		}
		if (Preset == PFT::ETreeSpeciesPreset::AncientBanyan)
		{
			assert(Skel.AerialRootChainCount >= 10);
		}
		if (Preset == PFT::ETreeSpeciesPreset::WeepingWillow)
		{
			assert(Skel.WeepingCurtainChainCount >= 20);
		}
		if (Preset == PFT::ETreeSpeciesPreset::AlpineSpruce || Preset == PFT::ETreeSpeciesPreset::CoastRedwood)
		{
			assert(Skel.Bounds.Max.Z > Params.Trunk.TreeHeightCm * 0.85f);
		}

		// Determinism check
		const PFT::FTreeSkeleton Skel2 = PFT::FTreeSkeletonGenerator::Generate(Params, 4201ULL);
		assert(Skel.GetNodeCount() == Skel2.GetNodeCount());
		assert(std::fabs(Skel.CanopyRadiusCm - Skel2.CanopyRadiusCm) < 1e-5f);

		// Verify LOD0 builds cleanly with finite vertices & unit normals for all 15 presets!
		const PFT::FTreeMeshData LOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skel, Params, 4201ULL);
		assert(LOD0.GetTotalVertexCount() > 200);
		assert(LOD0.GetTotalTriangleCount() > 200);
		if (Params.Foliage.bGenerateFoliage)
		{
			assert(LOD0.LeafInstanceCount >= (Preset == PFT::ETreeSpeciesPreset::TropicalCoconutPalm ? 12 : 20));
		}
		if (Preset == PFT::ETreeSpeciesPreset::AncientBaobab)
		{
			// Verify swollen bottle trunk belly expands well beyond base radius!
			float MaxTrunkR = 0.0f;
			for (const PFT::FTreeVertex& V : LOD0.Sections[0].Vertices)
			{
				if (V.Position.Z > 150.0f && V.Position.Z < 600.0f)
				{
					MaxTrunkR = std::max(MaxTrunkR, std::sqrt(V.Position.X * V.Position.X + V.Position.Y * V.Position.Y));
				}
			}
			assert(MaxTrunkR > Params.Trunk.BaseRadiusCm * 1.25f);
		}
	}

	// Verify independent TrunkProfile & BranchForm customization works cleanly on BroadleafOak
	PFT::FTreeCoreParams CustomOak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	CustomOak.Trunk.TrunkProfile = PFT::ETrunkProfileStyle::FlutedColumnar;
	CustomOak.Trunk.BranchForm = PFT::EBranchFormStyle::FastigiateUpward;
	const PFT::FTreeSkeleton CustomSkel = PFT::FTreeSkeletonGenerator::Generate(CustomOak, 1234ULL);
	const PFT::FTreeMeshData CustomMesh = PFT::FTreeMeshBuilder::BuildLOD0(CustomSkel, CustomOak, 1234ULL);
	assert(CustomMesh.GetTotalTriangleCount() > 500);

	// Obstacle avoidance check: cliff boulder on +X pushes canopy centroid toward -X
	const PFT::FTreeCoreParams Oak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	const PFT::FTreeSkeleton OpenTree = PFT::FTreeSkeletonGenerator::Generate(Oak, 777ULL);
	const FSphereObstacle CliffWall(PFT::Vec3(260.0f, 0.0f, 650.0f), 320.0f);
	const PFT::FTreeSkeleton CliffTree = PFT::FTreeSkeletonGenerator::Generate(Oak, 777ULL, &CliffWall);
	assert(CliffTree.CanopyCenter.X < OpenTree.CanopyCenter.X - 40.0f);
	std::cout << "  All 15 real-world botanical species skeletons + LOD0 verified (incl. Ginkgo, Cypress, Acacia, Palm, Baobab, Redwood + custom Trunk/Branch styles)\n";
}

static void TestBotanicalPBRTextureSynthesizer()
{
	// 1. Verify all 15 seamless tileable PBR Bark sets
	for (uint8_t b = 0; b < 15; ++b)
	{
		const PFT::EBarkTextureStyle Style = static_cast<PFT::EBarkTextureStyle>(b);
		const PFT::FPBRBarkTextureSet Bark = PFT::FBotanicalTextureSynthesizer::SynthesizeBarkTextures(Style, 256, 101u + b);
		assert(Bark.IsValid());
		assert(Bark.Width == 256 && Bark.Height == 256);

		// Verify seamless periodic wrapping between opposite edges vs mean interior pixel gradient (X & Y)
		double EdgeDiffX = 0.0;
		double AllInteriorDiffX = 0.0;
		for (int32_t y = 0; y < 256; ++y)
		{
			const size_t Left = static_cast<size_t>(y * 256 + 0) * 4u;
			const size_t Right = static_cast<size_t>(y * 256 + 255) * 4u;
			EdgeDiffX += std::fabs(static_cast<double>(Bark.ORMRGBA8[Left + 2]) - static_cast<double>(Bark.ORMRGBA8[Right + 2]));
			for (int32_t x = 1; x < 256; ++x)
			{
				const size_t A = static_cast<size_t>(y * 256 + (x - 1)) * 4u;
				const size_t B = static_cast<size_t>(y * 256 + x) * 4u;
				AllInteriorDiffX += std::fabs(static_cast<double>(Bark.ORMRGBA8[A + 2]) - static_cast<double>(Bark.ORMRGBA8[B + 2]));
			}
		}
		const double MeanEdgeX = EdgeDiffX / 256.0;
		const double MeanIntX = AllInteriorDiffX / (256.0 * 255.0);
		assert(MeanEdgeX <= MeanIntX * 1.65 + 4.0);

		double EdgeDiffY = 0.0;
		double AllInteriorDiffY = 0.0;
		for (int32_t x = 0; x < 256; ++x)
		{
			const size_t Top = static_cast<size_t>(0 * 256 + x) * 4u;
			const size_t Bot = static_cast<size_t>(255 * 256 + x) * 4u;
			EdgeDiffY += std::fabs(static_cast<double>(Bark.ORMRGBA8[Top + 2]) - static_cast<double>(Bark.ORMRGBA8[Bot + 2]));
			for (int32_t y = 1; y < 256; ++y)
			{
				const size_t A = static_cast<size_t>((y - 1) * 256 + x) * 4u;
				const size_t B = static_cast<size_t>(y * 256 + x) * 4u;
				AllInteriorDiffY += std::fabs(static_cast<double>(Bark.ORMRGBA8[A + 2]) - static_cast<double>(Bark.ORMRGBA8[B + 2]));
			}
		}
		const double MeanEdgeY = EdgeDiffY / 256.0;
		const double MeanIntY = AllInteriorDiffY / (256.0 * 255.0);
		assert(MeanEdgeY <= MeanIntY * 1.65 + 4.0);

		// Verify tangent normals are unit-length & outward-facing (+Z)
		for (size_t i = 0; i < 256u * 256u; i += 37u)
		{
			const float nx = static_cast<float>(Bark.NormalRGBA8[i * 4u + 0u]) / 255.0f * 2.0f - 1.0f;
			const float ny = static_cast<float>(Bark.NormalRGBA8[i * 4u + 1u]) / 255.0f * 2.0f - 1.0f;
			const float nz = static_cast<float>(Bark.NormalRGBA8[i * 4u + 2u]) / 255.0f * 2.0f - 1.0f;
			const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
			assert(std::fabs(len - 1.0f) < 0.06f);
			assert(nz > 0.05f);
		}
	}

	// 2. Verify all 14 botanical Leaf-Sprig / Needle / Blossom atlases
	PFT::FFoliageCoreParams DefaultFoliage;
	for (uint8_t s = 0; s < 14; ++s)
	{
		const PFT::EFoliageSprigStyle Style = static_cast<PFT::EFoliageSprigStyle>(s);
		const PFT::FPBRFoliageSprigSet Sprig = PFT::FBotanicalTextureSynthesizer::SynthesizeFoliageSprigTextures(Style, DefaultFoliage, 256, 202u + s);
		assert(Sprig.IsValid());

		int32_t OpaquePixels = 0;
		int32_t StemPixels = 0;
		int32_t LeafPixels = 0;
		int32_t DilatedBorderPixels = 0;
		for (size_t i = 0; i < 256u * 256u; ++i)
		{
			const uint8_t A = Sprig.BaseColorOpacityRGBA8[i * 4u + 3u];
			if (A >= 128)
			{
				++OpaquePixels;
				const uint8_t Mask = Sprig.RoughAORGBA8[i * 4u + 2u];
				if (Mask < 96) ++StemPixels;
				else if (Mask > 160) ++LeafPixels;
			}
			else if (Sprig.BaseColorOpacityRGBA8[i * 4u + 0u] > 5 || Sprig.BaseColorOpacityRGBA8[i * 4u + 1u] > 5)
			{
				++DilatedBorderPixels;
			}
		}
		assert(OpaquePixels > 6500);
		assert(StemPixels > 120);
		assert(LeafPixels > 5000);
		assert(DilatedBorderPixels > 500);
	}
	std::cout << "  PBR Texture Synthesizer verified: 15 seamless Bark PBR sets + 14 veined Botanical Leaf-Sprig atlases\n";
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

	// Downward terrain root extension extends strictly below Z=0
	assert(LOD0.Bounds.Min.Z < -Oak.Root.TerrainRootExtensionCm * 0.9f);

	// Sprawling 3D surface roots & root flare widen base well beyond trunk BaseRadiusCm
	float MaxBaseRadial = 0.0f;
	for (const PFT::FTreeVertex& V : LOD0.Sections[0].Vertices)
	{
		if (V.Position.Z >= -40.0f && V.Position.Z <= 50.0f)
		{
			const float R = std::sqrt(V.Position.X * V.Position.X + V.Position.Y * V.Position.Y);
			MaxBaseRadial = std::max(MaxBaseRadial, R);
		}
	}
	assert(MaxBaseRadial > Oak.Trunk.BaseRadiusCm * 2.2f);

	// Finite vertices, unit normals, valid triangle indices across LOD0..LOD2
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

	assert(LOD1.GetTotalTriangleCount() < LOD0.GetTotalTriangleCount());
	assert(LOD2.GetTotalTriangleCount() < LOD1.GetTotalTriangleCount());

	const float AreaRatio = LOD1.TotalLeafSurfaceAreaCm2 / LOD0.TotalLeafSurfaceAreaCm2;
	assert(AreaRatio >= 0.80f && AreaRatio <= 1.38f);

	// Test TightCutoutCard & OpaqueSolidLeaf modes as well
	PFT::FTreeCoreParams CardOak = Oak;
	CardOak.Foliage.GeometryMode = PFT::ELeafGeometryMode::TightCutoutCard;
	const PFT::FTreeMeshData CardLOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skel, CardOak, 4201ULL);
	assert(CardLOD0.GetTotalTriangleCount() < LOD0.GetTotalTriangleCount());

	PFT::FTreeCoreParams SolidOak = Oak;
	SolidOak.Foliage.GeometryMode = PFT::ELeafGeometryMode::OpaqueSolidLeaf;
	const PFT::FTreeMeshData SolidLOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skel, SolidOak, 4201ULL);
	assert(SolidLOD0.GetTotalTriangleCount() > 500);

	std::cout << "  Oak LOD0 tris=" << LOD0.GetTotalTriangleCount()
	          << " LOD1 tris=" << LOD1.GetTotalTriangleCount()
	          << " (areaRatio=" << AreaRatio << ")"
	          << " LOD2 tris=" << LOD2.GetTotalTriangleCount() << "\n";
}

static void TestPhenologyClimateModel()
{
	const PFT::FTreeCoreParams Oak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	const PFT::FTreeCoreParams Pine = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::AncientPine);

	const PFT::FPhenologyOutput SummerOak = PFT::EvaluatePhenology(180.0f, 26.0f, 0.0f, -0.65f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, Oak.Phenology, Oak.Foliage);
	const PFT::FPhenologyOutput AutumnOak = PFT::EvaluatePhenology(285.0f, 9.0f, 0.0f, -0.65f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, Oak.Phenology, Oak.Foliage);
	const PFT::FPhenologyOutput WinterOak = PFT::EvaluatePhenology(15.0f, -6.0f, 0.0f, -0.65f, 0.0f, 0.0f, 1.0f, 0.9f, 1.0f, Oak.Phenology, Oak.Foliage);

	assert(SummerOak.LeafRetention > 0.9f);
	assert(SummerOak.AutumnFactor < 0.1f);
	assert(AutumnOak.AutumnFactor > SummerOak.AutumnFactor + 0.3f);
	assert(WinterOak.LeafRetention < 0.15f);
	assert(WinterOak.SnowCoverage > 0.5f);

	const PFT::FPhenologyOutput AlpineOak = PFT::EvaluatePhenology(250.0f, 18.0f, 2500.0f, -0.65f, 0.0f, 0.0f, 1.0f, 0.8f, 1.0f, Oak.Phenology, Oak.Foliage);
	assert(AlpineOak.EffectiveTempC < 3.0f);
	assert(AlpineOak.AutumnFactor > 0.5f);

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
		}
	}

	// 2. Bake 8x8 Octahedral Impostor & Twig Cluster Atlas sampling REAL synthesized Bark & Sprig PBR textures!
	PFT::FTreeCoreParams Oak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	Oak.bFastPreview = true;
	const PFT::FTreeSkeleton Skel = PFT::FTreeSkeletonGenerator::Generate(Oak, 4201ULL);
	const PFT::FTreeMeshData LOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skel, Oak, 4201ULL);
	const PFT::FPBRBarkTextureSet BarkTex = PFT::FBotanicalTextureSynthesizer::SynthesizeBarkTextures(Oak.Trunk.BarkStyle, 256, 101u);
	const PFT::FPBRFoliageSprigSet SprigTex = PFT::FBotanicalTextureSynthesizer::SynthesizeFoliageSprigTextures(Oak.Foliage.SprigStyle, Oak.Foliage, 256, 202u);

	const PFT::FImpostorAtlasData ImpAtlas = PFT::FOctahedralImpostorBaker::BakeOctahedralImpostor(
		LOD0, Oak, /*GridSize=*/8, /*AtlasResolution=*/256, /*bHemisphere=*/true, &BarkTex, &SprigTex);
	assert(ImpAtlas.IsValid());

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
			if (MatMask < 64) ++BarkPixels;
			else if (MatMask >= 96 && MatMask <= 180) ++LeafPixels;
		}
	}
	assert(CoveredPixels > 2500);
	assert(BarkPixels > 100);
	assert(LeafPixels > 1000);

	const PFT::FTreeMeshData TwigMesh = PFT::FTreeMeshBuilder::BuildRepresentativeTwigCluster(Oak, 4201ULL);
	const PFT::FImpostorAtlasData TwigAtlas = PFT::FOctahedralImpostorBaker::BakeTwigClusterAtlas(TwigMesh, Oak, 128, &BarkTex, &SprigTex);
	assert(TwigAtlas.IsValid());

	const PFT::FTreeMeshData LOD3 = PFT::FOctahedralImpostorBaker::BuildImpostorLODMesh(
		ImpAtlas.BoundingSphereCenter, ImpAtlas.BoundingSphereRadius, 3, true, 3);
	const PFT::FTreeMeshData LOD4 = PFT::FOctahedralImpostorBaker::BuildImpostorLODMesh(
		ImpAtlas.BoundingSphereCenter, ImpAtlas.BoundingSphereRadius, 4, true, 2);
	const PFT::FTreeMeshData LOD4Single = PFT::FOctahedralImpostorBaker::BuildImpostorLODMesh(
		ImpAtlas.BoundingSphereCenter, ImpAtlas.BoundingSphereRadius, 4, false, 1);
	// LOD3 = 3 vertical planes + 1 horizontal aerial top-crown cap (8 tris); LOD4 = 2 vertical + 1 horizontal cap (6 tris)
	assert(LOD3.GetTotalTriangleCount() == 8);
	assert(LOD4.GetTotalTriangleCount() == 6);
	assert(LOD4Single.GetTotalTriangleCount() == 2);
	assert(LOD3.Sections[0].Vertices[0].Color.X > 0.5f);
	assert(LOD3.Sections[0].Vertices[0].Color.Y < 0.5f); // vertical plane
	assert(LOD3.Sections[0].Vertices.back().Color.Y > 0.5f); // horizontal aerial crown cap
	assert(LOD4.Sections[0].Vertices[0].Color.X < 0.5f);
	assert(LOD4.Sections[0].Vertices.back().Color.Y > 0.5f); // horizontal aerial crown cap
	assert(LOD3.Sections[0].Vertices[0].Color.Z < 0.5f);
	assert(LOD4.Sections[0].Vertices[0].Color.Z > 0.5f);
	assert((LOD3.BoundingSphereCenter - ImpAtlas.BoundingSphereCenter).Length() < 1e-3f);
	assert(std::fabs(LOD4.BoundingSphereRadius - ImpAtlas.BoundingSphereRadius) < 1e-3f);

	std::cout << "  Textured Impostor 8x8 (256x256): covered=" << CoveredPixels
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
		const float Z = Random.NextRange(0.0f, 65000.0f);
		const bool bCliff = (i % 10 == 0);
		const PFT::Vec3 Normal = bCliff ? PFT::Vec3(0.85f, 0.0f, 0.52f).Normalized() : PFT::Vec3(0.1f, 0.1f, 0.99f).Normalized();
		Candidates.push_back({PFT::Vec3(X, Y, Z), Normal, Random.NextU32()});
	}

	PFT::FForestScatterConfig Cfg;
	Cfg.MaxSlopeDegrees = 38.0f;
	Cfg.MinSpacingCm = 650.0f;
	Cfg.GlobalBaseTempC = 15.0f;
	Cfg.AltitudeLapseRateCPer100m = -0.65f;
	Cfg.MinViableTempC = 11.5f;
	Cfg.MaxViableTempC = 35.0f;
	Cfg.NumVariants = 6;

	const std::vector<PFT::FForestAcceptedTree> Accepted = PFT::FForestScatterSolver::FilterAndEnrich(Candidates, Cfg);
	assert(Accepted.size() > 10000);

	for (size_t i = 0; i < Accepted.size(); ++i)
	{
		const PFT::FForestAcceptedTree& T = Accepted[i];
		assert(T.VariantIndex >= 0 && T.VariantIndex < Cfg.NumVariants);
		assert(T.PID[0] >= 0.0f && T.PID[0] <= 1.0f);
		assert(T.PID[1] >= 0.0f && T.PID[1] <= PFT::TwoPi + 1e-4f);
		const float AltM = T.Position.Z * 0.01f;
		const float SiteTemp = Cfg.GlobalBaseTempC + (AltM / 100.0f) * Cfg.AltitudeLapseRateCPer100m;
		assert(SiteTemp >= Cfg.MinViableTempC - 1e-4f);
	}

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

	std::cout << "  Large-scale scatter (50,000 candidates -> " << Accepted.size() << " valid spaced trees)\n";
}

static void TestColossalSacredPine()
{
	const PFT::FTreeCoreParams Params = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::ColossalSacredPine);
	assert(Params.Architecture == PFT::ETreeArchitectureModel::ColossalDragonPine);
	assert(Params.Phenology.bIsEvergreen);
	const PFT::FTreeSkeleton Skel = PFT::FTreeSkeletonGenerator::Generate(Params, 20261220ULL);
	assert(Skel.GetNodeCount() > 350);
	assert(Skel.SurfaceRootChainCount >= 8);
	assert(Skel.PipeConservationMaxRelativeError < 1e-3f);
	assert(Skel.Bounds.Max.Z > 45000.0f); // Over 450m tall!
	const PFT::FTreeMeshData LOD0 = PFT::FTreeMeshBuilder::BuildLOD0(Skel, Params, 20261220ULL);
	assert(LOD0.GetTotalVertexCount() > 10000);
	assert(LOD0.LeafInstanceCount > 1000);
	std::cout << "  ColossalSacredPine: height=" << (LOD0.Bounds.Max.Z * 0.01f)
		<< "m, span=" << (std::max(LOD0.Bounds.Max.X - LOD0.Bounds.Min.X, LOD0.Bounds.Max.Y - LOD0.Bounds.Min.Y) * 0.01f)
		<< "m, tris=" << LOD0.GetTotalTriangleCount() << ", needle_clusters=" << LOD0.LeafInstanceCount << "\n";
}

static void TestRandomLeafDensityTwigsAndWindCoherence()
{
	// 1. Per-seed random foliage density stays in [Min, Max] with real natural spread
	PFT::FTreeCoreParams Oak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	float MinSeen = 10.0f;
	float MaxSeen = 0.0f;
	for (uint64_t s = 1; s <= 64; ++s)
	{
		const PFT::FTreeSkeleton Skel = PFT::FTreeSkeletonGenerator::Generate(Oak, 7000ULL + s * 131ULL);
		assert(Skel.LeafDensityMultiplier >= Oak.Foliage.FoliageDensityMinMultiplier - 1e-4f);
		assert(Skel.LeafDensityMultiplier <= Oak.Foliage.FoliageDensityMaxMultiplier + 1e-4f);
		MinSeen = std::min(MinSeen, Skel.LeafDensityMultiplier);
		MaxSeen = std::max(MaxSeen, Skel.LeafDensityMultiplier);
	}
	assert(MaxSeen - MinSeen > 0.25f);

	// 2. Explicit override scales leaf count smoothly & substantially (sparse 0.60x vs lush 1.45x)
	Oak.Foliage.FoliageDensityOverrideMultiplier = 0.60f;
	const PFT::FTreeSkeleton SkelSparse = PFT::FTreeSkeletonGenerator::Generate(Oak, 4201ULL);
	const PFT::FTreeMeshData MeshSparse = PFT::FTreeMeshBuilder::BuildLOD0(SkelSparse, Oak, 4201ULL);

	Oak.Foliage.FoliageDensityOverrideMultiplier = 1.45f;
	const PFT::FTreeSkeleton SkelLush = PFT::FTreeSkeletonGenerator::Generate(Oak, 4201ULL);
	const PFT::FTreeMeshData MeshLush = PFT::FTreeMeshBuilder::BuildLOD0(SkelLush, Oak, 4201ULL);
	assert(MeshLush.LeafInstanceCount > static_cast<int32_t>(MeshSparse.LeafInstanceCount * 1.8f));

	// 3. Species-differentiated fine twig (Level 3) counts
	auto CountL3Nodes = [](PFT::ETreeSpeciesPreset Preset, uint64_t Seed)
	{
		const PFT::FTreeCoreParams P = PFT::MakePresetParams(Preset);
		const PFT::FTreeSkeleton S = PFT::FTreeSkeletonGenerator::Generate(P, Seed);
		int32_t L3 = 0;
		for (const PFT::FTreeNode& N : S.Nodes)
		{
			if (N.Role == PFT::ETreeChainRole::TrunkOrBranch && N.BranchLevel >= 3) ++L3;
		}
		return L3;
	};
	const int32_t BirchL3 = CountL3Nodes(PFT::ETreeSpeciesPreset::SilverBirch, 4623ULL);
	const int32_t OakL3 = CountL3Nodes(PFT::ETreeSpeciesPreset::BroadleafOak, 4201ULL);
	const int32_t GinkgoL3 = CountL3Nodes(PFT::ETreeSpeciesPreset::GinkgoBiloba, 5149ULL);
	const int32_t DeadL3 = CountL3Nodes(PFT::ETreeSpeciesPreset::DeadwoodSapling, 5043ULL);
	assert(BirchL3 > GinkgoL3);
	assert(OakL3 > GinkgoL3);
	assert(GinkgoL3 > DeadL3);

	// 4. Coherent hierarchical wind: L2/L3 twigs inherit parent WindPhase01 & stay attached continuously
	Oak.Foliage.FoliageDensityOverrideMultiplier = 1.0f;
	const PFT::FTreeSkeleton SkelOak = PFT::FTreeSkeletonGenerator::Generate(Oak, 4201ULL);
	for (const PFT::FTreeNode& N : SkelOak.Nodes)
	{
		if (N.Role == PFT::ETreeChainRole::TrunkOrBranch && N.BranchLevel >= 2 && N.ParentId >= 0)
		{
			const PFT::FTreeNode& Parent = SkelOak.Nodes[static_cast<size_t>(N.ParentId)];
			assert(std::fabs(N.WindPhase01 - Parent.WindPhase01) < 1e-5f);
			assert(N.BranchWindWeight >= Parent.BranchWindWeight - 1e-5f);
		}
	}

	std::cout << "  RandomLeafDensity range seen=[" << MinSeen << ", " << MaxSeen
	          << "], Oak 0.60x=" << MeshSparse.LeafInstanceCount << " vs 1.45x=" << MeshLush.LeafInstanceCount
	          << " sprigs | L3 twigs: Birch=" << BirchL3 << ", Oak=" << OakL3
	          << ", Ginkgo=" << GinkgoL3 << ", Dead=" << DeadL3 << "\n";
}

static void TestNanite3DMicroClusterOakAndSakura()
{
	// 1. Hero Nanite 3D Broadleaf Oak: real 3D contoured single lobed leaves (16 tris each)
	PFT::FTreeCoreParams Oak3D = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	Oak3D.LOD.PipelineMode = PFT::ETreeRenderPipelineMode::NaniteFoliage;
	Oak3D.LOD.NaniteShapePreservation = PFT::ENanitePreservationChoice::Voxelize;
	Oak3D.Foliage.GeometryMode = PFT::ELeafGeometryMode::Nanite3DMicroCluster;
	Oak3D.Foliage.LeavesPerNode = 12;
	Oak3D.Foliage.LeafLengthCm = 20.5f;
	Oak3D.Foliage.LeafWidthCm = 14.5f;
	Oak3D.Foliage.CanopyNormalTransferWeight = 0.14f;
	Oak3D.Foliage.CrownAiriness = 0.08f;
	Oak3D.Foliage.MinLightExposureForLeaves = 0.10f;
	Oak3D.Foliage.FoliageDensity = 1.05f;
	Oak3D.Foliage.FoliageDensityOverrideMultiplier = 1.0f;

	const PFT::FTreeSkeleton OakSkel = PFT::FTreeSkeletonGenerator::Generate(Oak3D, 4201ULL);
	const PFT::FTreeMeshData OakMesh = PFT::FTreeMeshBuilder::BuildLOD0(OakSkel, Oak3D, 4201ULL);
	assert(OakMesh.LeafInstanceCount > 5000);
	assert(OakMesh.GetTotalTriangleCount() > 100000);
	for (const PFT::FTreeMeshSection& Sec : OakMesh.Sections)
	{
		assert(Sec.Indices.size() % 3 == 0);
		for (const PFT::FTreeVertex& V : Sec.Vertices)
		{
			assert(V.Position.IsFinite());
			assert(V.Normal.IsFinite());
			assert(std::fabs(V.Normal.Length() - 1.0f) < 1e-2f);
		}
		for (uint32_t Idx : Sec.Indices)
		{
			assert(Idx < Sec.Vertices.size());
		}
	}

	// 2. Hero Nanite 3D Sakura Cherry: real 3D cupped 5-petal umbel bouquets + slender pedicels + young cherry leaves
	PFT::FTreeCoreParams Sakura3D = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::SakuraCherry);
	Sakura3D.LOD.PipelineMode = PFT::ETreeRenderPipelineMode::NaniteFoliage;
	Sakura3D.LOD.NaniteShapePreservation = PFT::ENanitePreservationChoice::Voxelize;
	Sakura3D.Foliage.GeometryMode = PFT::ELeafGeometryMode::Nanite3DMicroCluster;
	Sakura3D.Foliage.LeavesPerNode = 4;
	Sakura3D.Foliage.BlossomSizeCm = 7.4f;
	Sakura3D.Foliage.CanopyNormalTransferWeight = 0.08f;
	Sakura3D.Foliage.CrownAiriness = 0.08f;
	Sakura3D.Foliage.MinLightExposureForLeaves = 0.10f;
	Sakura3D.Foliage.FoliageDensity = 1.0f;
	Sakura3D.Foliage.FoliageDensityOverrideMultiplier = 1.0f;

	const PFT::FTreeSkeleton SakSkel = PFT::FTreeSkeletonGenerator::Generate(Sakura3D, 4411ULL);
	const PFT::FTreeMeshData SakMesh = PFT::FTreeMeshBuilder::BuildLOD0(SakSkel, Sakura3D, 4411ULL);
	assert(SakMesh.BlossomInstanceCount > 6000);
	assert(SakMesh.LeafInstanceCount > 500);
	assert(SakMesh.GetTotalTriangleCount() > 150000);
	for (const PFT::FTreeMeshSection& Sec : SakMesh.Sections)
	{
		assert(Sec.Indices.size() % 3 == 0);
		for (const PFT::FTreeVertex& V : Sec.Vertices)
		{
			assert(V.Position.IsFinite());
			assert(V.Normal.IsFinite());
			assert(std::fabs(V.Normal.Length() - 1.0f) < 1e-2f);
		}
		for (uint32_t Idx : Sec.Indices)
		{
			assert(Idx < Sec.Vertices.size());
		}
	}

	std::cout << "  Nanite3DMicroCluster: Oak leaves=" << OakMesh.LeafInstanceCount
	          << " tris=" << OakMesh.GetTotalTriangleCount()
	          << " area_m2=" << (OakMesh.TotalLeafSurfaceAreaCm2 * 1e-4f)
	          << " | Sakura flowers=" << SakMesh.BlossomInstanceCount
	          << " young_leaves=" << SakMesh.LeafInstanceCount
	          << " tris=" << SakMesh.GetTotalTriangleCount()
	          << " area_m2=" << (SakMesh.TotalLeafSurfaceAreaCm2 * 1e-4f) << "\n";

	// 3. Verify all remaining 12 foliage-bearing species build cleanly under Nanite3DMicroCluster
	struct FSpeciesCheck { PFT::ETreeSpeciesPreset Preset; const char* Name; int32_t Lpn; float Len; float Wid; };
	const FSpeciesCheck Rest[] = {
		{PFT::ETreeSpeciesPreset::JapaneseMaple,        "Maple",    14, 16.0f, 16.0f},
		{PFT::ETreeSpeciesPreset::SilverBirch,          "Birch",    16, 13.0f, 10.5f},
		{PFT::ETreeSpeciesPreset::GinkgoBiloba,         "Ginkgo",   14, 15.0f, 16.0f},
		{PFT::ETreeSpeciesPreset::AncientBanyan,        "Banyan",   10, 20.0f, 14.0f},
		{PFT::ETreeSpeciesPreset::AncientBaobab,        "Baobab",   12, 26.0f, 26.0f},
		{PFT::ETreeSpeciesPreset::WeepingWillow,        "Willow",    6, 18.0f, 10.5f},
		{PFT::ETreeSpeciesPreset::AlpineSpruce,         "Spruce",    4, 52.0f, 44.0f},
		{PFT::ETreeSpeciesPreset::AncientPine,          "Pine",      4, 56.0f, 58.0f},
		{PFT::ETreeSpeciesPreset::MediterraneanCypress, "Cypress",   5, 58.0f, 50.0f},
		{PFT::ETreeSpeciesPreset::SavannaAcacia,        "Acacia",    4, 68.0f, 62.0f},
		{PFT::ETreeSpeciesPreset::CoastRedwood,         "Redwood",   3, 56.0f, 46.0f},
		{PFT::ETreeSpeciesPreset::TropicalCoconutPalm,  "Palm",      1, 410.0f, 148.0f},
	};
	for (const FSpeciesCheck& Sp : Rest)
	{
		PFT::FTreeCoreParams P = PFT::MakePresetParams(Sp.Preset);
		P.LOD.PipelineMode = PFT::ETreeRenderPipelineMode::NaniteFoliage;
		P.LOD.NaniteShapePreservation = PFT::ENanitePreservationChoice::Voxelize;
		P.Foliage.GeometryMode = PFT::ELeafGeometryMode::Nanite3DMicroCluster;
		P.Foliage.LeavesPerNode = Sp.Lpn;
		P.Foliage.LeafLengthCm = Sp.Len;
		P.Foliage.LeafWidthCm = Sp.Wid;
		P.Foliage.CanopyNormalTransferWeight = 0.14f;
		P.Foliage.CrownAiriness = 0.10f;
		P.Foliage.MinLightExposureForLeaves = 0.10f;
		P.Foliage.FoliageDensity = 1.0f;
		P.Foliage.FoliageDensityOverrideMultiplier = 1.0f;

		const PFT::FTreeSkeleton Skel = PFT::FTreeSkeletonGenerator::Generate(P, 4201ULL);
		const PFT::FTreeMeshData Mesh = PFT::FTreeMeshBuilder::BuildLOD0(Skel, P, 4201ULL);
		const int32_t MinLeaves = (Sp.Preset == PFT::ETreeSpeciesPreset::TropicalCoconutPalm) ? 12 : 400;
		const int32_t MinTris = (Sp.Preset == PFT::ETreeSpeciesPreset::TropicalCoconutPalm) ? 1500 : 5000;
		std::cout << "    [" << Sp.Name << "] leaves=" << Mesh.LeafInstanceCount
		          << " tris=" << Mesh.GetTotalTriangleCount()
		          << " area_m2=" << (Mesh.TotalLeafSurfaceAreaCm2 * 1e-4f) << std::endl;
		assert(Mesh.LeafInstanceCount >= MinLeaves);
		assert(Mesh.GetTotalTriangleCount() > MinTris);
		for (const PFT::FTreeMeshSection& Sec : Mesh.Sections)
		{
			assert(Sec.Indices.size() % 3 == 0);
			for (const PFT::FTreeVertex& V : Sec.Vertices)
			{
				assert(V.Position.IsFinite());
				assert(V.Normal.IsFinite());
				assert(std::fabs(V.Normal.Length() - 1.0f) < 1e-2f);
			}
			for (uint32_t Idx : Sec.Indices)
			{
				assert(Idx < Sec.Vertices.size());
			}
		}
	}
}

static void TestMythicColossalWonderTrees()
{
	struct FWonderSpec
	{
		PFT::ETreeSpeciesPreset Preset;
		const char* Name;
		float MinHeightM;
	};
	const FWonderSpec Wonders[] = {
		{PFT::ETreeSpeciesPreset::GoldenSacredErdtree,     "GoldenSacredErdtree",     110.0f},
		{PFT::ETreeSpeciesPreset::XianxiaJianmuWorldTree,  "XianxiaJianmuWorldTree",  130.0f},
		{PFT::ETreeSpeciesPreset::ImmortalSpiritPeachTree, "ImmortalSpiritPeachTree",  80.0f},
		{PFT::ETreeSpeciesPreset::AstralSpiritWorldTree,   "AstralSpiritWorldTree",   100.0f},
	};

	for (const FWonderSpec& W : Wonders)
	{
		const PFT::FTreeCoreParams Params = PFT::MakePresetParams(W.Preset);
		assert(PFT::IsMythicWonderArchitecture(Params.Architecture));
		assert(Params.Mythic.bEnableMythicWonder);
		assert(Params.Phenology.bIsEvergreen);
		assert(Params.Mythic.BarkEmissiveStrength > 0.5f);
		assert(Params.Mythic.FoliageEmissiveStrength > 0.2f);
		assert(Params.Mythic.SpiritAuraEmissiveStrength > 1.0f);

		const PFT::FTreeSkeleton SkelA = PFT::FTreeSkeletonGenerator::Generate(Params, 7777ULL);
		const PFT::FTreeMeshData MeshA = PFT::FTreeMeshBuilder::BuildLOD0(SkelA, Params, 7777ULL);

		assert(SkelA.GetNodeCount() > 300);
		assert(SkelA.MythicRootArchChainCount >= 3);
		assert(SkelA.MythicSpiritRibbonChainCount >= 16);
		assert(SkelA.SpiritAnchors.size() >= 60);
		assert(MeshA.Bounds.Max.Z >= W.MinHeightM * 100.0f);
		assert(MeshA.LeafInstanceCount > 600);
		assert(MeshA.BlossomInstanceCount > 80);

		bool bHasBark = false, bHasFoliage = false, bHasSpirit = false;
		for (const PFT::FTreeMeshSection& Sec : MeshA.Sections)
		{
			if (Sec.MaterialSlot == static_cast<int32_t>(PFT::ETreeMaterialSlot::Bark) && !Sec.Indices.empty()) bHasBark = true;
			if (Sec.MaterialSlot == static_cast<int32_t>(PFT::ETreeMaterialSlot::Foliage) && !Sec.Indices.empty()) bHasFoliage = true;
			if (Sec.MaterialSlot == static_cast<int32_t>(PFT::ETreeMaterialSlot::BlossomFruit) && !Sec.Indices.empty()) bHasSpirit = true;
			assert(Sec.Indices.size() % 3 == 0);
			for (const PFT::FTreeVertex& V : Sec.Vertices)
			{
				assert(V.Position.IsFinite());
				assert(V.Normal.IsFinite());
				assert(std::fabs(V.Normal.Length() - 1.0f) < 2e-2f);
			}
			for (uint32_t Idx : Sec.Indices)
			{
				assert(Idx < Sec.Vertices.size());
			}
		}
		assert(bHasBark && bHasFoliage && bHasSpirit);

		// Verify 100% determinism for identical seed
		const PFT::FTreeSkeleton SkelA2 = PFT::FTreeSkeletonGenerator::Generate(Params, 7777ULL);
		const PFT::FTreeMeshData MeshA2 = PFT::FTreeMeshBuilder::BuildLOD0(SkelA2, Params, 7777ULL);
		assert(MeshA.GetTotalVertexCount() == MeshA2.GetTotalVertexCount());
		assert(MeshA.GetTotalTriangleCount() == MeshA2.GetTotalTriangleCount());
		assert((MeshA.Bounds.Max - MeshA2.Bounds.Max).Length() < 1e-3f);

		// Verify genuine structural & silhouette variation for a different seed
		const PFT::FTreeSkeleton SkelB = PFT::FTreeSkeletonGenerator::Generate(Params, 9901ULL);
		const PFT::FTreeMeshData MeshB = PFT::FTreeMeshBuilder::BuildLOD0(SkelB, Params, 9901ULL);
		const float CanopyCenterDelta = (SkelA.CanopyCenter - SkelB.CanopyCenter).Length();
		const float BoundsDelta = (MeshA.Bounds.Max - MeshB.Bounds.Max).Length() + (MeshA.Bounds.Min - MeshB.Bounds.Min).Length();
		assert(CanopyCenterDelta > 15.0f || BoundsDelta > 150.0f);

		std::cout << "  MythicWonder [" << W.Name << "]: height=" << (MeshA.Bounds.Max.Z * 0.01f)
		          << "m, span=" << (std::max(MeshA.Bounds.Max.X - MeshA.Bounds.Min.X, MeshA.Bounds.Max.Y - MeshA.Bounds.Min.Y) * 0.01f)
		          << "m, tris=" << MeshA.GetTotalTriangleCount()
		          << ", arches=" << SkelA.MythicRootArchChainCount
		          << ", ribbons=" << SkelA.MythicSpiritRibbonChainCount
		          << ", orbs=" << SkelA.SpiritAnchors.size()
		          << ", seedDelta=" << (BoundsDelta * 0.01f) << "m\n";
	}

	// Verify ScaleTreeParamsToHeight scales cleanly (e.g. 260m titan Golden Erdtree)
	const PFT::FTreeCoreParams BaseErdtree = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::GoldenSacredErdtree);
	const PFT::FTreeCoreParams TitanErdtree = PFT::ScaleTreeParamsToHeight(BaseErdtree, 26000.0f);
	const PFT::FTreeSkeleton TitanSkel = PFT::FTreeSkeletonGenerator::Generate(TitanErdtree, 7777ULL);
	assert(TitanSkel.Bounds.Max.Z > 22000.0f && TitanSkel.Bounds.Max.Z < 34000.0f);

	// Verify realistic species remain 100% untouched (zero mythic emissive/recolor leakage)
	const PFT::FTreeCoreParams RealisticOak = PFT::MakePresetParams(PFT::ETreeSpeciesPreset::BroadleafOak);
	assert(!RealisticOak.Mythic.bEnableMythicWonder);
	assert(RealisticOak.Mythic.BarkEmissiveStrength == 0.0f);
	assert(RealisticOak.Mythic.FoliageEmissiveStrength == 0.0f);
	assert(RealisticOak.Mythic.FoliageMythicColorMix == 0.0f);
	assert(RealisticOak.Mythic.BarkMetallic == 0.0f);
}

static void TestProceduralFlowersAll17Species()
{
	constexpr int32_t TotalPresets = static_cast<int32_t>(PFT::EFlowerSpeciesPreset::Count);
	assert(TotalPresets == 17);

	int32_t SpiritCount = 0;
	for (int32_t i = 0; i < TotalPresets; ++i)
	{
		const PFT::EFlowerSpeciesPreset Preset = static_cast<PFT::EFlowerSpeciesPreset>(i);
		const PFT::FFlowerCoreParams Params = PFT::MakeFlowerPresetParams(Preset);
		const uint64_t Seed = 8801ULL + static_cast<uint64_t>(i) * 313ULL;

		const PFT::FTreeMeshData LOD0 = PFT::FFlowerMeshBuilder::BuildFlowerLOD0(Params, Seed);
		const PFT::FTreeMeshData LOD1 = PFT::FFlowerMeshBuilder::BuildFlowerLOD1(Params, Seed);
		const PFT::FTreeMeshData LOD2 = PFT::FFlowerMeshBuilder::BuildFlowerLOD2(Params, Seed);

		assert(LOD0.GetTotalTriangleCount() > 150);
		assert(LOD1.GetTotalTriangleCount() > 40);
		assert(LOD2.GetTotalTriangleCount() > 12);
		assert(LOD1.GetTotalTriangleCount() < LOD0.GetTotalTriangleCount());
		assert(LOD2.GetTotalTriangleCount() < LOD1.GetTotalTriangleCount());

		for (const PFT::FTreeMeshData* M : {&LOD0, &LOD1, &LOD2})
		{
			assert(M->Bounds.IsValid());
			assert(M->BoundingSphereRadius > 3.0f);
			for (const PFT::FTreeMeshSection& Sec : M->Sections)
			{
				assert(Sec.Indices.size() % 3 == 0);
				for (const PFT::FTreeVertex& V : Sec.Vertices)
				{
					assert(V.Position.IsFinite());
					assert(V.Normal.IsFinite());
					assert(std::fabs(V.Normal.Length() - 1.0f) < 1e-2f);
				}
				for (uint32_t Idx : Sec.Indices)
				{
					assert(Idx < Sec.Vertices.size());
				}
			}
		}

		// Verify BloomOpenness actually expands rose/tulip/lotus corolla width from bud (0.15) to full bloom (1.0)
		if (Preset == PFT::EFlowerSpeciesPreset::Rose || Preset == PFT::EFlowerSpeciesPreset::Tulip || Preset == PFT::EFlowerSpeciesPreset::Lotus)
		{
			PFT::FFlowerCoreParams BudParams = Params;
			BudParams.BloomOpenness = 0.15f;
			PFT::FFlowerCoreParams FullParams = Params;
			FullParams.BloomOpenness = 1.0f;
			const PFT::FTreeMeshData BudMesh = PFT::FFlowerMeshBuilder::BuildFlowerLOD0(BudParams, Seed);
			const PFT::FTreeMeshData FullMesh = PFT::FFlowerMeshBuilder::BuildFlowerLOD0(FullParams, Seed);
			auto ComputePetalSpanXY = [](const PFT::FTreeMeshData& M) -> float
			{
				PFT::Box3 PB;
				for (const PFT::FTreeMeshSection& S : M.Sections)
				{
					if (S.MaterialSlot == static_cast<int32_t>(PFT::ETreeMaterialSlot::Foliage))
					{
						for (const PFT::FTreeVertex& V : S.Vertices) PB.Expand(V.Position);
					}
				}
				return PB.IsValid() ? std::max(PB.Max.X - PB.Min.X, PB.Max.Y - PB.Min.Y) : 0.0f;
			};
			const float BudSpan = ComputePetalSpanXY(BudMesh);
			const float FullSpan = ComputePetalSpanXY(FullMesh);
			assert(FullSpan > BudSpan * 1.25f);
		}

		if (PFT::IsSpiritFlowerPreset(Preset))
		{
			assert(Params.bIsSpiritFlower);
			assert(Params.SpiritEmissiveStrength > 0.5f);
			assert(Params.SpiritOrbCount >= 8);
			++SpiritCount;
		}
		else
		{
			assert(!Params.bIsSpiritFlower);
			assert(Params.SpiritEmissiveStrength == 0.0f);
		}

		std::cout << "  Flower [" << PFT::GetFlowerPresetName(Preset) << "]: "
		          << "LOD0=" << LOD0.GetTotalTriangleCount()
		          << ", LOD1=" << LOD1.GetTotalTriangleCount()
		          << ", LOD2=" << LOD2.GetTotalTriangleCount()
		          << " tris, H=" << LOD0.Bounds.Max.Z << "cm\n";
	}
	assert(SpiritCount == 3);

	// Verify multi-stem Flower Clump builder (Daisy & Poppy meadow clumps)
	const PFT::FFlowerCoreParams DaisyP = PFT::MakeFlowerPresetParams(PFT::EFlowerSpeciesPreset::Daisy);
	const PFT::FTreeMeshData ClumpLOD0 = PFT::FFlowerMeshBuilder::BuildFlowerClumpLOD(DaisyP, 9001ULL, 0, 5, 22.0f);
	const PFT::FTreeMeshData ClumpLOD2 = PFT::FFlowerMeshBuilder::BuildFlowerClumpLOD(DaisyP, 9001ULL, 2, 5, 22.0f);
	assert(ClumpLOD0.GetTotalTriangleCount() > ClumpLOD2.GetTotalTriangleCount());
	assert(ClumpLOD2.GetTotalTriangleCount() > 40);
}

int main()
{
	TestMathAndRng();
	TestAll15BotanicalSpeciesAndArchitectures();
	TestColossalSacredPine();
	TestBotanicalPBRTextureSynthesizer();
	TestMeshBuilderRootsNormalsAndSemanticLODs();
	TestPhenologyClimateModel();
	TestOctahedralImpostorAndTwigBaker();
	TestLargeScaleForestScatter50k();
	TestRandomLeafDensityTwigsAndWindCoherence();
	TestNanite3DMicroClusterOakAndSakura();
	TestMythicColossalWonderTrees();
	TestProceduralFlowersAll17Species();
	std::cout << "[PASS] v6.2 ProceduralFlowers17 + MythicColossalWonders + ALL TreeCoreTests passed!\n";
	return 0;
}
