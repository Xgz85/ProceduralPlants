#pragma once

#include "Core/TreeMathTypes.h"
#include <cstdint>
#include <vector>

namespace PFT
{
	enum class ETreeMaterialSlot : int32_t
	{
		Bark = 0,
		Foliage = 1,
		BlossomFruit = 2,
		TwigCard = 3,
		Impostor = 4
	};

	struct FTreeVertex
	{
		Vec3 Position{0.0f, 0.0f, 0.0f};
		Vec3 Normal{0.0f, 0.0f, 1.0f};
		Vec3 Tangent{1.0f, 0.0f, 0.0f};

		/** UV0: Material Base UV (seamless bark U/arc-length V, or leaf/card/impostor UV) */
		Vec2 UV0{0.0f, 0.0f};
		/** UV1: (CanopyRadial01, TreeHeight01) */
		Vec2 UV1{0.0f, 0.0f};
		/** UV2: (NormalizedBranchLevel [0..1], PerBranchOrLeafWindPhase [0..1]) */
		Vec2 UV2{0.0f, 0.0f};
		/** UV3: (LocalNormalizedT [0..1], InvStiffnessOrCurl [0..1]) */
		Vec2 UV3{0.0f, 0.0f};

		/**
		 * Linear RGBA Vertex Color (zero-collision semantic layout):
		 *  R = TrunkWindWeight [0..1]
		 *  G = BranchWindWeight [0..1]
		 *  B = Bark: RootMossMask [0..1] | Foliage/Blossom: LeafFlutterWeight [0..1]
		 *  A = Bark: CreviceAO [0..1]    | Foliage/Blossom: PhenologyAbscissionOrder [0..1]
		 */
		Vec4 Color{0.0f, 0.0f, 0.0f, 1.0f};
	};

	struct FTreeMeshSection
	{
		int32_t MaterialSlot = 0;
		std::vector<FTreeVertex> Vertices;
		std::vector<uint32_t> Indices;

		int32_t GetTriangleCount() const { return static_cast<int32_t>(Indices.size() / 3); }
		int32_t GetVertexCount() const { return static_cast<int32_t>(Vertices.size()); }
	};

	struct FTreeMeshData
	{
		int32_t LODIndex = 0;
		std::vector<FTreeMeshSection> Sections;

		Box3 Bounds;
		Vec3 BoundingSphereCenter{0.0f, 0.0f, 0.0f};
		float BoundingSphereRadius = 0.0f;

		float TotalLeafSurfaceAreaCm2 = 0.0f;
		int32_t LeafInstanceCount = 0;
		int32_t BlossomInstanceCount = 0;

		FTreeMeshSection& FindOrAddSection(int32_t MaterialSlot)
		{
			for (FTreeMeshSection& S : Sections)
			{
				if (S.MaterialSlot == MaterialSlot)
				{
					return S;
				}
			}
			FTreeMeshSection NewSec;
			NewSec.MaterialSlot = MaterialSlot;
			Sections.push_back(std::move(NewSec));
			return Sections.back();
		}

		int32_t GetTotalVertexCount() const
		{
			int32_t Total = 0;
			for (const FTreeMeshSection& S : Sections)
			{
				Total += S.GetVertexCount();
			}
			return Total;
		}

		int32_t GetTotalTriangleCount() const
		{
			int32_t Total = 0;
			for (const FTreeMeshSection& S : Sections)
			{
				Total += S.GetTriangleCount();
			}
			return Total;
		}

		void ComputeBoundsAndSphere()
		{
			Bounds = Box3{};
			for (const FTreeMeshSection& S : Sections)
			{
				for (const FTreeVertex& V : S.Vertices)
				{
					Bounds.Expand(V.Position);
				}
			}

			if (!Bounds.IsValid())
			{
				BoundingSphereCenter = Vec3(0.0f, 0.0f, 0.0f);
				BoundingSphereRadius = 1.0f;
				return;
			}

			BoundingSphereCenter = Bounds.Center();
			float MaxDistSq = 0.0f;
			for (const FTreeMeshSection& S : Sections)
			{
				for (const FTreeVertex& V : S.Vertices)
				{
					const float DSq = (V.Position - BoundingSphereCenter).LengthSq();
					if (DSq > MaxDistSq)
					{
						MaxDistSq = DSq;
					}
				}
			}
			BoundingSphereRadius = std::max(1.0f, std::sqrt(MaxDistSq));
		}
	};
} // namespace PFT
