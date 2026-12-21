// Standalone CLI Mesh + 1024x1024 PBR Texture Exporter for ProceduralFoliageTree (PFT_STANDALONE=1)
// Exports compact binary .pftbin mesh (meters), skeleton anchor JSON, and synthesized 32-bit TGA PBR maps.

#include "Core/BotanicalTextureSynthesizer.h"
#include "Core/TreeCoreParams.h"
#include "Core/TreeMeshBuilder.h"
#include "Core/TreeSkeletonGenerator.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
	bool WriteTGA32(const fs::path& Path, int32_t W, int32_t H, const std::vector<uint8_t>& RGBA)
	{
		if (W <= 0 || H <= 0 || RGBA.size() != static_cast<size_t>(W) * static_cast<size_t>(H) * 4u)
		{
			return false;
		}
		std::ofstream Out(Path, std::ios::binary);
		if (!Out) return false;

		uint8_t Header[18] = {};
		Header[2] = 2; // Uncompressed True-Color
		Header[12] = static_cast<uint8_t>(W & 0xFF);
		Header[13] = static_cast<uint8_t>((W >> 8) & 0xFF);
		Header[14] = static_cast<uint8_t>(H & 0xFF);
		Header[15] = static_cast<uint8_t>((H >> 8) & 0xFF);
		Header[16] = 32;   // 32-bit BGRA
		Header[17] = 0x28; // Top-left origin + 8 alpha bits
		Out.write(reinterpret_cast<const char*>(Header), 18);

		std::vector<uint8_t> BGRA(RGBA.size());
		for (size_t i = 0; i < RGBA.size(); i += 4)
		{
			BGRA[i + 0] = RGBA[i + 2];
			BGRA[i + 1] = RGBA[i + 1];
			BGRA[i + 2] = RGBA[i + 0];
			BGRA[i + 3] = RGBA[i + 3];
		}
		Out.write(reinterpret_cast<const char*>(BGRA.data()), static_cast<std::streamsize>(BGRA.size()));
		return static_cast<bool>(Out);
	}

	bool WritePFTBin(const fs::path& Path, const PFT::FTreeMeshData& Mesh)
	{
		std::ofstream Out(Path, std::ios::binary);
		if (!Out) return false;

		const char Magic[4] = {'P', 'F', 'T', '1'};
		Out.write(Magic, 4);
		const uint32_t NumSections = static_cast<uint32_t>(Mesh.Sections.size());
		Out.write(reinterpret_cast<const char*>(&NumSections), sizeof(uint32_t));

		for (const PFT::FTreeMeshSection& Sec : Mesh.Sections)
		{
			const int32_t Slot = Sec.MaterialSlot;
			const uint32_t NumVerts = static_cast<uint32_t>(Sec.Vertices.size());
			const uint32_t NumIndices = static_cast<uint32_t>(Sec.Indices.size());
			Out.write(reinterpret_cast<const char*>(&Slot), sizeof(int32_t));
			Out.write(reinterpret_cast<const char*>(&NumVerts), sizeof(uint32_t));
			Out.write(reinterpret_cast<const char*>(&NumIndices), sizeof(uint32_t));

			// Packed vertex stride = 14 floats: pos(3m), norm(3), uv0(2), uv1(2), color(4)
			std::vector<float> VBuf;
			VBuf.reserve(static_cast<size_t>(NumVerts) * 14u);
			for (const PFT::FTreeVertex& V : Sec.Vertices)
			{
				// Convert cm -> meters for Blender / metric pipelines
				VBuf.push_back(V.Position.X * 0.01f);
				VBuf.push_back(V.Position.Y * 0.01f);
				VBuf.push_back(V.Position.Z * 0.01f);
				VBuf.push_back(V.Normal.X);
				VBuf.push_back(V.Normal.Y);
				VBuf.push_back(V.Normal.Z);
				VBuf.push_back(V.UV0.X);
				// Flip V for Blender standard bottom-left UV vs DirectX/TGA top-left texture origin
				VBuf.push_back(1.0f - V.UV0.Y);
				VBuf.push_back(V.UV1.X);
				VBuf.push_back(V.UV1.Y);
				VBuf.push_back(V.Color.X);
				VBuf.push_back(V.Color.Y);
				VBuf.push_back(V.Color.Z);
				VBuf.push_back(V.Color.W);
			}
			Out.write(reinterpret_cast<const char*>(VBuf.data()), static_cast<std::streamsize>(VBuf.size() * sizeof(float)));
			Out.write(reinterpret_cast<const char*>(Sec.Indices.data()), static_cast<std::streamsize>(Sec.Indices.size() * sizeof(uint32_t)));
		}
		return static_cast<bool>(Out);
	}

	bool WriteSkeletonJSON(const fs::path& Path, const PFT::FTreeSkeleton& Skel, const PFT::FTreeMeshData& Mesh)
	{
		std::ofstream Out(Path);
		if (!Out) return false;
		Out << std::fixed << std::setprecision(3);
		Out << "{\n";
		Out << "  \"seed\": " << Skel.Seed << ",\n";
		Out << "  \"node_count\": " << Skel.GetNodeCount() << ",\n";
		Out << "  \"chain_count\": " << Skel.GetChainCount() << ",\n";
		Out << "  \"surface_root_chains\": " << Skel.SurfaceRootChainCount << ",\n";
		Out << "  \"vertex_count\": " << Mesh.GetTotalVertexCount() << ",\n";
		Out << "  \"triangle_count\": " << Mesh.GetTotalTriangleCount() << ",\n";
		Out << "  \"leaf_instance_count\": " << Mesh.LeafInstanceCount << ",\n";
		Out << "  \"bounds_min_m\": [" << Mesh.Bounds.Min.X * 0.01f << ", " << Mesh.Bounds.Min.Y * 0.01f << ", " << Mesh.Bounds.Min.Z * 0.01f << "],\n";
		Out << "  \"bounds_max_m\": [" << Mesh.Bounds.Max.X * 0.01f << ", " << Mesh.Bounds.Max.Y * 0.01f << ", " << Mesh.Bounds.Max.Z * 0.01f << "],\n";
		Out << "  \"canopy_center_m\": [" << Skel.CanopyCenter.X * 0.01f << ", " << Skel.CanopyCenter.Y * 0.01f << ", " << Skel.CanopyCenter.Z * 0.01f << "],\n";
		Out << "  \"canopy_radius_m\": " << Skel.CanopyRadiusCm * 0.01f << ",\n";

		// Export trunk spine & primary Level 1 dragon bough anchors (in meters!) so buildings can snap directly to boughs!
		Out << "  \"primary_chains\": [\n";
		bool bFirstChain = true;
		for (const PFT::FTreeBranchChain& Ch : Skel.Chains)
		{
			if (Ch.Role != PFT::ETreeChainRole::TrunkOrBranch || Ch.BranchLevel > 1 || Ch.NodeIds.size() < 2)
			{
				continue;
			}
			if (!bFirstChain) Out << ",\n";
			bFirstChain = false;
			const PFT::FTreeNode& N0 = Skel.Nodes[static_cast<size_t>(Ch.NodeIds.front())];
			const PFT::FTreeNode& NMid = Skel.Nodes[static_cast<size_t>(Ch.NodeIds[Ch.NodeIds.size() / 2])];
			const PFT::FTreeNode& NEnd = Skel.Nodes[static_cast<size_t>(Ch.NodeIds.back())];
			Out << "    {\"branch_id\": " << Ch.BranchId
				<< ", \"level\": " << Ch.BranchLevel
				<< ", \"max_radius_m\": " << Ch.MaxRadiusCm * 0.01f
				<< ", \"length_m\": " << Ch.TotalLengthCm * 0.01f
				<< ", \"start_m\": [" << N0.Position.X * 0.01f << ", " << N0.Position.Y * 0.01f << ", " << N0.Position.Z * 0.01f << "]"
				<< ", \"mid_m\": [" << NMid.Position.X * 0.01f << ", " << NMid.Position.Y * 0.01f << ", " << NMid.Position.Z * 0.01f << "]"
				<< ", \"end_m\": [" << NEnd.Position.X * 0.01f << ", " << NEnd.Position.Y * 0.01f << ", " << NEnd.Position.Z * 0.01f << "]}";
		}
		Out << "\n  ]\n}\n";
		return static_cast<bool>(Out);
	}

	PFT::ETreeSpeciesPreset ParsePreset(const std::string& Name)
	{
		if (Name == "ColossalSacredPine") return PFT::ETreeSpeciesPreset::ColossalSacredPine;
		if (Name == "AncientPine") return PFT::ETreeSpeciesPreset::AncientPine;
		if (Name == "BroadleafOak") return PFT::ETreeSpeciesPreset::BroadleafOak;
		if (Name == "AncientBanyan") return PFT::ETreeSpeciesPreset::AncientBanyan;
		if (Name == "DeadwoodSapling") return PFT::ETreeSpeciesPreset::DeadwoodSapling;
		if (Name == "JapaneseMaple") return PFT::ETreeSpeciesPreset::JapaneseMaple;
		if (Name == "AlpineSpruce") return PFT::ETreeSpeciesPreset::AlpineSpruce;
		if (Name == "WeepingWillow") return PFT::ETreeSpeciesPreset::WeepingWillow;
		if (Name == "SilverBirch") return PFT::ETreeSpeciesPreset::SilverBirch;
		if (Name == "SakuraCherry") return PFT::ETreeSpeciesPreset::SakuraCherry;
		return PFT::ETreeSpeciesPreset::ColossalSacredPine;
	}
}

int main(int argc, char** argv)
{
	std::string PresetName = "ColossalSacredPine";
	std::string OutDirStr = "./pft_out";
	std::string Prefix = "tree";
	uint64_t Seed = 20261220ULL;
	float OverrideHeightM = -1.0f;
	float OverrideRadiusM = -1.0f;
	float OverrideCrownM = -1.0f;
	float OverrideLeafM = -1.0f;
	float FoliageDensityMul = 1.0f;
	int32_t TexRes = 1024;
	int32_t LodIdx = 0;
	bool bExportTextures = true;

	for (int i = 1; i < argc; ++i)
	{
		std::string Arg = argv[i];
		auto NextStr = [&]() -> std::string { return (i + 1 < argc) ? std::string(argv[++i]) : std::string(); };
		if (Arg == "--preset") PresetName = NextStr();
		else if (Arg == "--out-dir") OutDirStr = NextStr();
		else if (Arg == "--prefix") Prefix = NextStr();
		else if (Arg == "--seed") Seed = std::stoull(NextStr());
		else if (Arg == "--height-m") OverrideHeightM = std::stof(NextStr());
		else if (Arg == "--radius-m") OverrideRadiusM = std::stof(NextStr());
		else if (Arg == "--crown-m") OverrideCrownM = std::stof(NextStr());
		else if (Arg == "--leaf-m") OverrideLeafM = std::stof(NextStr());
		else if (Arg == "--foliage-mul") FoliageDensityMul = std::stof(NextStr());
		else if (Arg == "--lod") LodIdx = std::stoi(NextStr());
		else if (Arg == "--tex-res") TexRes = std::stoi(NextStr());
		else if (Arg == "--no-textures") bExportTextures = false;
	}

	fs::path OutDir(OutDirStr);
	fs::create_directories(OutDir);

	PFT::FTreeCoreParams Params = PFT::MakePresetParams(ParsePreset(PresetName));
	if (OverrideHeightM > 0.0f)
	{
		const float ScaleRatio = (OverrideHeightM * 100.0f) / std::max(100.0f, Params.Trunk.TreeHeightCm);
		Params.Trunk.TreeHeightCm = OverrideHeightM * 100.0f;
		Params.Crown.CrownHeightCm *= ScaleRatio;
		Params.Crown.StepLengthCm *= ScaleRatio;
	}
	if (OverrideRadiusM > 0.0f)
	{
		Params.Trunk.BaseRadiusCm = OverrideRadiusM * 100.0f;
	}
	if (OverrideCrownM > 0.0f)
	{
		Params.Crown.CrownRadiusCm = OverrideCrownM * 100.0f;
	}
	if (OverrideLeafM > 0.0f)
	{
		const float Aspect = Params.Foliage.LeafWidthCm / std::max(1.0f, Params.Foliage.LeafLengthCm);
		Params.Foliage.LeafLengthCm = OverrideLeafM * 100.0f;
		Params.Foliage.LeafWidthCm = OverrideLeafM * 100.0f * Aspect;
	}
	Params.Foliage.FoliageDensity *= FoliageDensityMul;

	const PFT::FTreeSkeleton Skel = PFT::FTreeSkeletonGenerator::Generate(Params, Seed);
	const PFT::FTreeMeshData Mesh = (LodIdx == 1)
		? PFT::FTreeMeshBuilder::BuildSemanticLOD1(Skel, Params, Seed)
		: PFT::FTreeMeshBuilder::BuildLOD0(Skel, Params, Seed);

	const fs::path BinPath = OutDir / (Prefix + ".pftbin");
	const fs::path JsonPath = OutDir / (Prefix + "_skeleton.json");
	if (!WritePFTBin(BinPath, Mesh) || !WriteSkeletonJSON(JsonPath, Skel, Mesh))
	{
		std::cerr << "ERROR: Failed writing mesh/skeleton to " << OutDir << "\n";
		return 1;
	}

	if (bExportTextures)
	{
		const PFT::FPBRBarkTextureSet BarkTex = PFT::FBotanicalTextureSynthesizer::SynthesizeBarkTextures(
			Params.Trunk.BarkStyle, TexRes, static_cast<uint32_t>(Seed & 0xFFFFu));
		WriteTGA32(OutDir / (Prefix + "_Bark_Albedo.tga"), BarkTex.Width, BarkTex.Height, BarkTex.AlbedoRGBA8);
		WriteTGA32(OutDir / (Prefix + "_Bark_Normal.tga"), BarkTex.Width, BarkTex.Height, BarkTex.NormalRGBA8);
		WriteTGA32(OutDir / (Prefix + "_Bark_ORM.tga"), BarkTex.Width, BarkTex.Height, BarkTex.ORMRGBA8);

		if (Params.Foliage.bGenerateFoliage)
		{
			const PFT::FPBRFoliageSprigSet LeafTex = PFT::FBotanicalTextureSynthesizer::SynthesizeFoliageSprigTextures(
				Params.Foliage.SprigStyle, Params.Foliage, TexRes, static_cast<uint32_t>((Seed >> 8) & 0xFFFFu));
			WriteTGA32(OutDir / (Prefix + "_Foliage_BaseAlpha.tga"), LeafTex.Width, LeafTex.Height, LeafTex.BaseColorOpacityRGBA8);
			WriteTGA32(OutDir / (Prefix + "_Foliage_NormalSSS.tga"), LeafTex.Width, LeafTex.Height, LeafTex.NormalSSSRGBA8);
			WriteTGA32(OutDir / (Prefix + "_Foliage_RoughAO.tga"), LeafTex.Width, LeafTex.Height, LeafTex.RoughAORGBA8);
		}
	}

	std::cout << "PFT_EXPORT OK preset=" << PresetName
		<< " seed=" << Seed
		<< " nodes=" << Skel.GetNodeCount()
		<< " verts=" << Mesh.GetTotalVertexCount()
		<< " tris=" << Mesh.GetTotalTriangleCount()
		<< " leaves=" << Mesh.LeafInstanceCount
		<< " height_m=" << (Mesh.Bounds.Max.Z - std::min(0.0f, Mesh.Bounds.Min.Z)) * 0.01f
		<< " span_m=" << std::max(Mesh.Bounds.Max.X - Mesh.Bounds.Min.X, Mesh.Bounds.Max.Y - Mesh.Bounds.Min.Y) * 0.01f
		<< "\n";
	return 0;
}
