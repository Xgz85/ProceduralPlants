#include "Core/OctahedralImpostorBaker.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <thread>

namespace PFT
{
	namespace
	{
		uint8_t FloatToByte(float V)
		{
			return static_cast<uint8_t>(std::round(Saturate(V) * 255.0f));
		}

		float LinearToSRGB(float C)
		{
			const float Clamped = Saturate(C);
			if (Clamped <= 0.0031308f)
			{
				return Clamped * 12.92f;
			}
			return 1.055f * std::pow(Clamped, 1.0f / 2.4f) - 0.055f;
		}

		struct FRasterTileBuffer
		{
			int32_t Size = 0;
			std::vector<float> Depth;
			std::vector<Vec4> ColorOpacity;
			std::vector<Vec4> NormalDepth;
			std::vector<Vec4> MaskSSS;

			explicit FRasterTileBuffer(int32_t InSize)
				: Size(InSize)
				, Depth(static_cast<size_t>(InSize * InSize), std::numeric_limits<float>::max())
				, ColorOpacity(static_cast<size_t>(InSize * InSize), Vec4(0.0f, 0.0f, 0.0f, 0.0f))
				, NormalDepth(static_cast<size_t>(InSize * InSize), Vec4(0.5f, 0.5f, 1.0f, 1.0f))
				, MaskSSS(static_cast<size_t>(InSize * InSize), Vec4(0.0f, 0.0f, 0.5f, 0.0f))
			{
			}
		};

		inline float EdgeFunc(const Vec2& A, const Vec2& B, const Vec2& P)
		{
			return (P.X - A.X) * (B.Y - A.Y) - (P.Y - A.Y) * (B.X - A.X);
		}

		/** Rasterize SourceMesh orthographically from ViewDir into a supersampled TileBuf */
		void RasterizeOrthographicView(
			const FTreeMeshData& SourceMesh,
			const FTreeCoreParams& Params,
			const Vec3& Center,
			float Radius,
			const Vec3& ViewDir,
			FRasterTileBuffer& TileBuf,
			const FPBRBarkTextureSet* BarkTextures,
			const FPBRFoliageSprigSet* FoliageTextures,
			bool bPhotoFoliageColor)
		{
			const Vec3 CamForward = (-ViewDir).Normalized(Vec3(0.0f, 0.0f, -1.0f)); // looking toward center
			Vec3 CamRight, CamUp;
			const Vec3 WorldUp = (std::fabs(ViewDir.Z) < 0.995f) ? Vec3(0.0f, 0.0f, 1.0f) : Vec3(0.0f, 1.0f, 0.0f);
			CamRight = Vec3::Cross(WorldUp, ViewDir).Normalized();
			CamUp = Vec3::Cross(ViewDir, CamRight).Normalized();

			const float InvSpan = 1.0f / std::max(1.0f, Radius * 2.0f);
			const float SizeF = static_cast<float>(TileBuf.Size);
			const float InvDepthRange = 1.0f / std::max(1.0f, Radius * 2.0f);

			const bool bUseBarkTex = (BarkTextures != nullptr && BarkTextures->IsValid());
			const bool bUseFoliageTex = (FoliageTextures != nullptr && FoliageTextures->IsValid()
				&& Params.Foliage.GeometryMode != ELeafGeometryMode::OpaqueSolidLeaf);

			// Normalized artist bark tint relative to synthesized bark style reference luminance
			const Vec3 BarkRef = FBotanicalTextureSynthesizer::GetBarkStyleReferenceColor(Params.Trunk.BarkStyle);
			const Vec3 BarkTint(
				Clamp(Params.Trunk.BarkBaseColor.X / std::max(0.02f, BarkRef.X), 0.45f, 1.75f),
				Clamp(Params.Trunk.BarkBaseColor.Y / std::max(0.02f, BarkRef.Y), 0.45f, 1.75f),
				Clamp(Params.Trunk.BarkBaseColor.Z / std::max(0.02f, BarkRef.Z), 0.45f, 1.75f));

			for (const FTreeMeshSection& Sec : SourceMesh.Sections)
			{
				const bool bIsBark = (Sec.MaterialSlot == static_cast<int32_t>(ETreeMaterialSlot::Bark));
				const bool bIsBlossom = (Sec.MaterialSlot == static_cast<int32_t>(ETreeMaterialSlot::BlossomFruit));
				const float BaseMatMaskR = bIsBark ? 0.0f : (bIsBlossom ? 1.0f : 0.5f);
				const float BaseSSSWeight = bIsBark ? 0.0f : (bIsBlossom ? 0.70f : 0.85f);

				const size_t NumIndices = Sec.Indices.size();
				for (size_t i = 0; i + 2 < NumIndices; i += 3)
				{
					const FTreeVertex& V0 = Sec.Vertices[Sec.Indices[i]];
					const FTreeVertex& V1 = Sec.Vertices[Sec.Indices[i + 1]];
					const FTreeVertex& V2 = Sec.Vertices[Sec.Indices[i + 2]];

					auto ProjectVert = [&](const FTreeVertex& V, Vec2& OutPx, float& OutDepth01)
					{
						const Vec3 Rel = V.Position - Center;
						const float U = Vec3::Dot(Rel, CamRight) * InvSpan + 0.5f;
						const float VCoord = 0.5f - Vec3::Dot(Rel, CamUp) * InvSpan;
						const float DepthVal = Vec3::Dot(Rel, CamForward) + Radius;
						OutPx = Vec2(U * SizeF, VCoord * SizeF);
						OutDepth01 = Saturate(DepthVal * InvDepthRange);
					};

					Vec2 P0, P1, P2;
					float D0, D1, D2;
					ProjectVert(V0, P0, D0);
					ProjectVert(V1, P1, D1);
					ProjectVert(V2, P2, D2);

					const float Area = EdgeFunc(P0, P1, P2);
					if (std::fabs(Area) < 1e-5f)
					{
						continue;
					}
					const float InvArea = 1.0f / Area;
					const bool bFrontFace = (Area > 0.0f);

					// Use sub-pixel conservative margin for tiny OpaqueSolidLeaf micro-blades; alpha-tested sprig cards use exact edges
					const float EdgeTolPx = (bIsBark || bUseFoliageTex) ? 0.0f : 0.42f;
					const float Pad = EdgeTolPx + 0.01f;

					const int32_t MinX = std::max(0, static_cast<int32_t>(std::floor(std::min({P0.X, P1.X, P2.X}) - Pad)));
					const int32_t MaxX = std::min(TileBuf.Size - 1, static_cast<int32_t>(std::ceil(std::max({P0.X, P1.X, P2.X}) + Pad)));
					const int32_t MinY = std::max(0, static_cast<int32_t>(std::floor(std::min({P0.Y, P1.Y, P2.Y}) - Pad)));
					const int32_t MaxY = std::min(TileBuf.Size - 1, static_cast<int32_t>(std::ceil(std::max({P0.Y, P1.Y, P2.Y}) + Pad)));

					if (MinX > MaxX || MinY > MaxY)
					{
						continue;
					}

					const float E0Len = (P2 - P1).Length();
					const float E1Len = (P0 - P2).Length();
					const float E2Len = (P1 - P0).Length();
					const float SignArea = (Area > 0.0f) ? 1.0f : -1.0f;

					for (int32_t Py = MinY; Py <= MaxY; ++Py)
					{
						for (int32_t Px = MinX; Px <= MaxX; ++Px)
						{
							const Vec2 SamplePt(static_cast<float>(Px) + 0.5f, static_cast<float>(Py) + 0.5f);
							const float E0 = EdgeFunc(P1, P2, SamplePt) * SignArea;
							const float E1 = EdgeFunc(P2, P0, SamplePt) * SignArea;
							const float E2 = EdgeFunc(P0, P1, SamplePt) * SignArea;

							if (E0 < -EdgeTolPx * E0Len - 1e-4f
								|| E1 < -EdgeTolPx * E1Len - 1e-4f
								|| E2 < -EdgeTolPx * E2Len - 1e-4f)
							{
								continue;
							}

							const float RawW0 = Saturate(EdgeFunc(P1, P2, SamplePt) * InvArea);
							const float RawW1 = Saturate(EdgeFunc(P2, P0, SamplePt) * InvArea);
							const float RawW2 = Saturate(1.0f - RawW0 - RawW1);
							const float WSum = std::max(Epsilon, RawW0 + RawW1 + RawW2);
							const float W0 = RawW0 / WSum;
							const float W1 = RawW1 / WSum;
							const float W2 = RawW2 / WSum;

							const float Depth = D0 * W0 + D1 * W1 + D2 * W2;
							const size_t PixIdx = static_cast<size_t>(Py * TileBuf.Size + Px);
							if (Depth >= TileBuf.Depth[PixIdx])
							{
								continue;
							}

							const Vec2 InterpUV0(
								V0.UV0.X * W0 + V1.UV0.X * W1 + V2.UV0.X * W2,
								V0.UV0.Y * W0 + V1.UV0.Y * W1 + V2.UV0.Y * W2);

							// Alpha-test botanical foliage sprig texture BEFORE writing depth!
							Vec4 SprigBC(1.0f, 1.0f, 1.0f, 1.0f);
							Vec4 SprigNS(0.5f, 0.5f, 1.0f, 0.85f);
							Vec4 SprigRA(1.0f, 0.45f, 1.0f, 1.0f);
							if (!bIsBark && !bIsBlossom && bUseFoliageTex)
							{
								SprigBC = FBotanicalTextureSynthesizer::SampleRGBA8Bilinear(
									FoliageTextures->BaseColorOpacityRGBA8, FoliageTextures->Width, FoliageTextures->Height,
									InterpUV0.X, InterpUV0.Y, false);
								// Sharper alpha threshold keeps interior sky gaps & serrated leaf edges open instead of fusing into a solid blob!
								if (SprigBC.W < 0.44f)
								{
									continue;
								}
								SprigNS = FBotanicalTextureSynthesizer::SampleRGBA8Bilinear(
									FoliageTextures->NormalSSSRGBA8, FoliageTextures->Width, FoliageTextures->Height,
									InterpUV0.X, InterpUV0.Y, false);
								SprigRA = FBotanicalTextureSynthesizer::SampleRGBA8Bilinear(
									FoliageTextures->RoughAORGBA8, FoliageTextures->Width, FoliageTextures->Height,
									InterpUV0.X, InterpUV0.Y, false);
							}

							TileBuf.Depth[PixIdx] = Depth;

							Vec3 InterpN = (V0.Normal * W0 + V1.Normal * W1 + V2.Normal * W2).Normalized(ViewDir);
							const Vec3 InterpT = (V0.Tangent * W0 + V1.Tangent * W1 + V2.Tangent * W2).Normalized(CamRight);
							if (!bIsBark && !bFrontFace)
							{
								if (Vec3::Dot(InterpN, ViewDir) < -0.15f)
								{
									InterpN = -InterpN;
								}
							}

							const Vec4 InterpCol(
								V0.Color.X * W0 + V1.Color.X * W1 + V2.Color.X * W2,
								V0.Color.Y * W0 + V1.Color.Y * W1 + V2.Color.Y * W2,
								V0.Color.Z * W0 + V1.Color.Z * W1 + V2.Color.Z * W2,
								V0.Color.W * W0 + V1.Color.W * W1 + V2.Color.W * W2);

							const Vec2 InterpUV1(
								V0.UV1.X * W0 + V1.UV1.X * W1 + V2.UV1.X * W2,
								V0.UV1.Y * W0 + V1.UV1.Y * W1 + V2.UV1.Y * W2);

							const Vec2 InterpUV3(
								V0.UV3.X * W0 + V1.UV3.X * W1 + V2.UV3.X * W2,
								V0.UV3.Y * W0 + V1.UV3.Y * W1 + V2.UV3.Y * W2);

							float PixelMatMaskR = BaseMatMaskR;
							float PixelSSSWeight = BaseSSSWeight;
							float PixelBakedAO = 0.85f;
							Vec3 Albedo;
							const Vec3 PosOS = V0.Position * W0 + V1.Position * W1 + V2.Position * W2;

							if (bIsBark)
							{
								if (bUseBarkTex)
								{
									const Vec4 BarkS = FBotanicalTextureSynthesizer::SampleRGBA8Bilinear(
										BarkTextures->AlbedoRGBA8, BarkTextures->Width, BarkTextures->Height,
										InterpUV0.X, InterpUV0.Y, true);
									const Vec4 BarkORM = FBotanicalTextureSynthesizer::SampleRGBA8Bilinear(
										BarkTextures->ORMRGBA8, BarkTextures->Width, BarkTextures->Height,
										InterpUV0.X, InterpUV0.Y, true);
									const Vec3 LinBark(
										std::pow(Saturate(BarkS.X), 2.2f) * BarkTint.X,
										std::pow(Saturate(BarkS.Y), 2.2f) * BarkTint.Y,
										std::pow(Saturate(BarkS.Z), 2.2f) * BarkTint.Z);
									// Organic crevice-broken moss (never a solid mint band!)
									const float MossNoise = 0.5f + 0.5f * Fbm3D(PosOS * 0.025f, 2, 77u);
									const float CreviceMask = 1.0f - SmoothStep(0.25f, 0.78f, BarkORM.Z);
									const float UpSlope = SmoothStep(-0.1f, 0.65f, InterpN.Z);
									const float MossBlend = Saturate(InterpCol.Z * SmoothStep(0.32f, 0.72f, MossNoise) * (0.35f + 0.65f * CreviceMask) * (0.45f + 0.55f * UpSlope));
									PixelBakedAO = Saturate(Lerp(0.42f, 1.0f, BarkORM.X * InterpCol.W));
									Albedo = Vec3::Lerp(LinBark, Params.Trunk.MossColor, MossBlend * 0.78f) * PixelBakedAO;
								}
								else
								{
									const float Grain = 0.85f + 0.30f * (0.5f + 0.5f * std::sin(InterpUV0.X * TwoPi * 8.0f + InterpUV0.Y * 4.0f));
									const Vec3 BarkCol = Params.Trunk.BarkBaseColor * Grain;
									const float MossBlend = Saturate(InterpCol.Z * 0.45f);
									PixelBakedAO = Saturate(Lerp(0.50f, 1.0f, InterpCol.W));
									Albedo = Vec3::Lerp(BarkCol, Params.Trunk.MossColor, MossBlend) * PixelBakedAO;
								}
							}
							else if (bIsBlossom)
							{
								PixelBakedAO = Saturate(Lerp(0.45f, 1.0f, InterpUV3.Y * 0.65f + InterpUV1.X * 0.35f));
								Albedo = Params.Foliage.BlossomFruitColor * Lerp(0.82f, 1.12f, InterpUV0.Y);
							}
							else if (bUseFoliageTex)
							{
								const Vec3 TexLin(
									std::pow(Saturate(SprigBC.X), 2.2f),
									std::pow(Saturate(SprigBC.Y), 2.2f),
									std::pow(Saturate(SprigBC.Z), 2.2f));
								const float LeafVsStem = SprigRA.Z;
								const float LeafAO = Lerp(0.38f, 1.0f, SprigRA.X);
								// Deep crown self-occlusion + 3D sub-lobe clump pocket contrast so distant crowns read as rich tufted foliage instead of smooth balls!
								const float RadialExp = Saturate(InterpUV3.Y * 0.56f + InterpUV1.X * 0.28f + InterpUV1.Y * 0.22f);
								const float ClumpPocket = 0.5f + 0.5f * Fbm3D(PosOS * 0.0115f, 2, 131u);
								const float DepthShadow = Lerp(1.06f, 0.58f, SmoothStep(0.32f, 0.82f, Depth));
								const float CanopyAO = Clamp(Lerp(0.18f, 1.08f, std::pow(RadialExp, 1.22f)) * Lerp(0.68f, 1.12f, ClumpPocket) * DepthShadow, 0.16f, 1.12f);
								const float LeafVar = Lerp(0.82f, 1.18f, InterpCol.W);
								PixelBakedAO = Saturate(CanopyAO * LeafAO);

								if (LeafVsStem < 0.45f)
								{
									// Woody twiglet embedded in sprig atlas!
									Albedo = TexLin * (LeafAO * Lerp(0.48f, 1.0f, CanopyAO));
									PixelMatMaskR = 0.0f;
									PixelSSSWeight = 0.05f;
								}
								else
								{
									// Preserve full photographic foliage RGB when using dedicated photographic sprig textures (no double-multiply!).
									const Vec3 LeafBase = bPhotoFoliageColor
										? TexLin
										: Vec3(
											Params.Foliage.SummerLeafColor.X * TexLin.X,
											Params.Foliage.SummerLeafColor.Y * TexLin.Y,
											Params.Foliage.SummerLeafColor.Z * TexLin.Z);
									Albedo = LeafBase * (LeafVar * CanopyAO * LeafAO);
									PixelMatMaskR = 0.5f;
									PixelSSSWeight = SprigNS.W * 0.85f;
								}

								// Strong leaf-cluster normal breakup + 3D sub-lobe tuft perturbation (eliminates smooth sphere-ball lighting!)
								const Vec3 Bitangent = Vec3::Cross(InterpN, InterpT).Normalized();
								const Vec3 TexTS(SprigNS.X * 2.0f - 1.0f, SprigNS.Y * 2.0f - 1.0f, std::max(0.12f, SprigNS.Z * 2.0f - 1.0f));
								const Vec3 PerturbedN = (InterpT * TexTS.X + Bitangent * TexTS.Y + InterpN * TexTS.Z).Normalized(InterpN);
								const Vec3 ClumpPerturb(
									Fbm3D(PosOS * 0.016f + Vec3(4.1f, 0.0f, 0.0f), 2, 173u),
									Fbm3D(PosOS * 0.016f + Vec3(0.0f, 9.7f, 0.0f), 2, 229u),
									Fbm3D(PosOS * 0.016f + Vec3(0.0f, 0.0f, 15.3f), 2, 281u) * 0.65f);
								InterpN = (Vec3::Lerp(InterpN, PerturbedN, 0.62f) + ClumpPerturb * 0.34f).Normalized(InterpN);
							}
							else
							{
								const float LeafVar = Lerp(0.82f, 1.18f, InterpCol.W);
								const float CanopyAO = Lerp(0.24f, 1.06f, std::pow(Saturate(InterpUV3.Y * 0.55f + InterpUV1.X * 0.35f + InterpUV1.Y * 0.25f), 1.2f));
								PixelBakedAO = Saturate(CanopyAO);
								Albedo = Params.Foliage.SummerLeafColor * (LeafVar * CanopyAO);
							}

							TileBuf.ColorOpacity[PixIdx] = Vec4(Saturate(Albedo.X), Saturate(Albedo.Y), Saturate(Albedo.Z), 1.0f);
							TileBuf.NormalDepth[PixIdx] = Vec4(InterpN.X * 0.5f + 0.5f, InterpN.Y * 0.5f + 0.5f, InterpN.Z * 0.5f + 0.5f, Depth);
							// MaskSSS.A stores true baked interior CanopyAO * LeafAO so distant impostors retain deep crown shadow pockets!
							TileBuf.MaskSSS[PixIdx] = Vec4(PixelMatMaskR, PixelSSSWeight, Saturate(InterpCol.W), PixelBakedAO);
						}
					}
				}
			}
		}

		/** Downsample 2x2 supersampled tile buffer into target RGBA8 atlas region */
		void DownsampleTileIntoAtlas(
			const FRasterTileBuffer& HiRes,
			int32_t TileOriginX,
			int32_t TileOriginY,
			int32_t TileSize,
			FImpostorAtlasData& OutAtlas)
		{
			for (int32_t y = 0; y < TileSize; ++y)
			{
				for (int32_t x = 0; x < TileSize; ++x)
				{
					Vec3 ColorSum(0.0f);
					Vec3 NormSum(0.0f);
					float DepthSum = 0.0f;
					Vec4 MaskSum(0.0f, 0.0f, 0.0f, 0.0f);
					int32_t Covered = 0;

					for (int32_t sy = 0; sy < 2; ++sy)
					{
						for (int32_t sx = 0; sx < 2; ++sx)
						{
							const size_t SrcIdx = static_cast<size_t>((y * 2 + sy) * HiRes.Size + (x * 2 + sx));
							if (HiRes.ColorOpacity[SrcIdx].W > 0.5f)
							{
								++Covered;
								ColorSum += Vec3(HiRes.ColorOpacity[SrcIdx].X, HiRes.ColorOpacity[SrcIdx].Y, HiRes.ColorOpacity[SrcIdx].Z);
								NormSum += Vec3(
									HiRes.NormalDepth[SrcIdx].X * 2.0f - 1.0f,
									HiRes.NormalDepth[SrcIdx].Y * 2.0f - 1.0f,
									HiRes.NormalDepth[SrcIdx].Z * 2.0f - 1.0f);
								DepthSum += HiRes.NormalDepth[SrcIdx].W;
								MaskSum.X += HiRes.MaskSSS[SrcIdx].X;
								MaskSum.Y += HiRes.MaskSSS[SrcIdx].Y;
								MaskSum.Z += HiRes.MaskSSS[SrcIdx].Z;
								MaskSum.W += HiRes.MaskSSS[SrcIdx].W;
							}
						}
					}

					const size_t DstBase = static_cast<size_t>((TileOriginY + y) * OutAtlas.Width + (TileOriginX + x)) * 4ULL;
					if (Covered > 0)
					{
						const float InvC = 1.0f / static_cast<float>(Covered);
						const Vec3 AvgCol = ColorSum * InvC;
						const Vec3 AvgN = NormSum.Normalized(Vec3(0.0f, 0.0f, 1.0f));
						const float Alpha = static_cast<float>(Covered) * 0.25f;

						OutAtlas.BaseColorOpacityRGBA8[DstBase + 0] = FloatToByte(LinearToSRGB(AvgCol.X));
						OutAtlas.BaseColorOpacityRGBA8[DstBase + 1] = FloatToByte(LinearToSRGB(AvgCol.Y));
						OutAtlas.BaseColorOpacityRGBA8[DstBase + 2] = FloatToByte(LinearToSRGB(AvgCol.Z));
						OutAtlas.BaseColorOpacityRGBA8[DstBase + 3] = FloatToByte(Alpha);

						OutAtlas.NormalDepthRGBA8[DstBase + 0] = FloatToByte(AvgN.X * 0.5f + 0.5f);
						OutAtlas.NormalDepthRGBA8[DstBase + 1] = FloatToByte(AvgN.Y * 0.5f + 0.5f);
						OutAtlas.NormalDepthRGBA8[DstBase + 2] = FloatToByte(AvgN.Z * 0.5f + 0.5f);
						OutAtlas.NormalDepthRGBA8[DstBase + 3] = FloatToByte(DepthSum * InvC);

						OutAtlas.MaskSSSRGBA8[DstBase + 0] = FloatToByte(MaskSum.X * InvC);
						OutAtlas.MaskSSSRGBA8[DstBase + 1] = FloatToByte(MaskSum.Y * InvC);
						OutAtlas.MaskSSSRGBA8[DstBase + 2] = FloatToByte(MaskSum.Z * InvC);
						OutAtlas.MaskSSSRGBA8[DstBase + 3] = FloatToByte(MaskSum.W * InvC);
					}
					else
					{
						OutAtlas.BaseColorOpacityRGBA8[DstBase + 0] = 0;
						OutAtlas.BaseColorOpacityRGBA8[DstBase + 1] = 0;
						OutAtlas.BaseColorOpacityRGBA8[DstBase + 2] = 0;
						OutAtlas.BaseColorOpacityRGBA8[DstBase + 3] = 0;

						OutAtlas.NormalDepthRGBA8[DstBase + 0] = 128;
						OutAtlas.NormalDepthRGBA8[DstBase + 1] = 128;
						OutAtlas.NormalDepthRGBA8[DstBase + 2] = 255;
						OutAtlas.NormalDepthRGBA8[DstBase + 3] = 255;

						OutAtlas.MaskSSSRGBA8[DstBase + 0] = 128;
						OutAtlas.MaskSSSRGBA8[DstBase + 1] = 0;
						OutAtlas.MaskSSSRGBA8[DstBase + 2] = 128;
						OutAtlas.MaskSSSRGBA8[DstBase + 3] = 0;
					}
				}
			}
		}

		/** Dilate RGB/Normal/Mask outward into transparent border pixels to prevent dark mipmap bleeding */
		void DilateBorderPixels(FImpostorAtlasData& Atlas, int32_t Passes = 4)
		{
			const int32_t W = Atlas.Width;
			const int32_t H = Atlas.Height;
			std::vector<uint8_t> ValidMask(static_cast<size_t>(W * H), 0);
			for (int32_t i = 0; i < W * H; ++i)
			{
				if (Atlas.BaseColorOpacityRGBA8[static_cast<size_t>(i) * 4ULL + 3] > 0)
				{
					ValidMask[static_cast<size_t>(i)] = 1;
				}
			}

			std::vector<uint8_t> NextValid = ValidMask;
			std::vector<uint8_t> CopyCol = Atlas.BaseColorOpacityRGBA8;
			std::vector<uint8_t> CopyNorm = Atlas.NormalDepthRGBA8;
			std::vector<uint8_t> CopyMask = Atlas.MaskSSSRGBA8;

			for (int32_t Pass = 0; Pass < Passes; ++Pass)
			{
				for (int32_t y = 0; y < H; ++y)
				{
					for (int32_t x = 0; x < W; ++x)
					{
						const size_t Idx = static_cast<size_t>(y * W + x);
						if (ValidMask[Idx])
						{
							continue;
						}

						int32_t Count = 0;
						int32_t SumCol[3] = {0, 0, 0};
						int32_t SumNorm[4] = {0, 0, 0, 0};
						int32_t SumMask[4] = {0, 0, 0, 0};

						for (int32_t dy = -1; dy <= 1; ++dy)
						{
							const int32_t ny = y + dy;
							if (ny < 0 || ny >= H) continue;
							for (int32_t dx = -1; dx <= 1; ++dx)
							{
								const int32_t nx = x + dx;
								if (nx < 0 || nx >= W) continue;
								const size_t NIdx = static_cast<size_t>(ny * W + nx);
								if (!ValidMask[NIdx]) continue;
								const size_t NB = NIdx * 4ULL;
								SumCol[0] += CopyCol[NB + 0];
								SumCol[1] += CopyCol[NB + 1];
								SumCol[2] += CopyCol[NB + 2];
								for (int c = 0; c < 4; ++c)
								{
									SumNorm[c] += CopyNorm[NB + static_cast<size_t>(c)];
									SumMask[c] += CopyMask[NB + static_cast<size_t>(c)];
								}
								++Count;
							}
						}

						if (Count > 0)
						{
							const size_t B = Idx * 4ULL;
							Atlas.BaseColorOpacityRGBA8[B + 0] = static_cast<uint8_t>(SumCol[0] / Count);
							Atlas.BaseColorOpacityRGBA8[B + 1] = static_cast<uint8_t>(SumCol[1] / Count);
							Atlas.BaseColorOpacityRGBA8[B + 2] = static_cast<uint8_t>(SumCol[2] / Count);
							// Keep Alpha = 0 so silhouette stays razor crisp!
							for (int c = 0; c < 4; ++c)
							{
								Atlas.NormalDepthRGBA8[B + static_cast<size_t>(c)] = static_cast<uint8_t>(SumNorm[c] / Count);
								Atlas.MaskSSSRGBA8[B + static_cast<size_t>(c)] = static_cast<uint8_t>(SumMask[c] / Count);
							}
							NextValid[Idx] = 1;
						}
					}
				}
				ValidMask = NextValid;
				CopyCol = Atlas.BaseColorOpacityRGBA8;
				CopyNorm = Atlas.NormalDepthRGBA8;
				CopyMask = Atlas.MaskSSSRGBA8;
			}
		}
	} // namespace

	Vec3 FOctahedralImpostorBaker::HemiOctGridToDir(const Vec2& GridUV)
	{
		const float SX = GridUV.X * 2.0f - 1.0f;
		const float SY = GridUV.Y * 2.0f - 1.0f;
		const float X = 0.5f * (SX + SY);
		const float Y = 0.5f * (SX - SY);
		const float Z = std::max(0.0f, 1.0f - std::fabs(X) - std::fabs(Y));
		return Vec3(X, Y, Z).Normalized(Vec3(0.0f, 0.0f, 1.0f));
	}

	Vec2 FOctahedralImpostorBaker::DirToHemiOctGrid(const Vec3& Dir)
	{
		Vec3 D = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
		D.Z = std::max(0.0f, D.Z);
		const float L1 = std::max(Epsilon, std::fabs(D.X) + std::fabs(D.Y) + D.Z);
		const float PX = D.X / L1;
		const float PY = D.Y / L1;
		const float SX = PX + PY;
		const float SY = PX - PY;
		return Vec2(Saturate(SX * 0.5f + 0.5f), Saturate(SY * 0.5f + 0.5f));
	}

	Vec3 FOctahedralImpostorBaker::FullOctGridToDir(const Vec2& GridUV)
	{
		const float SX = GridUV.X * 2.0f - 1.0f;
		const float SY = GridUV.Y * 2.0f - 1.0f;
		Vec3 V(SX, SY, 1.0f - std::fabs(SX) - std::fabs(SY));
		if (V.Z < 0.0f)
		{
			const float OldX = V.X;
			const float OldY = V.Y;
			V.X = (1.0f - std::fabs(OldY)) * (OldX >= 0.0f ? 1.0f : -1.0f);
			V.Y = (1.0f - std::fabs(OldX)) * (OldY >= 0.0f ? 1.0f : -1.0f);
		}
		return V.Normalized(Vec3(0.0f, 0.0f, 1.0f));
	}

	Vec2 FOctahedralImpostorBaker::DirToFullOctGrid(const Vec3& Dir)
	{
		const Vec3 D = Dir.Normalized(Vec3(0.0f, 0.0f, 1.0f));
		const float L1 = std::max(Epsilon, std::fabs(D.X) + std::fabs(D.Y) + std::fabs(D.Z));
		float OX = D.X / L1;
		float OY = D.Y / L1;
		if (D.Z < 0.0f)
		{
			const float OldX = OX;
			const float OldY = OY;
			OX = (1.0f - std::fabs(OldY)) * (OldX >= 0.0f ? 1.0f : -1.0f);
			OY = (1.0f - std::fabs(OldX)) * (OldY >= 0.0f ? 1.0f : -1.0f);
		}
		return Vec2(Saturate(OX * 0.5f + 0.5f), Saturate(OY * 0.5f + 0.5f));
	}

	FImpostorAtlasData FOctahedralImpostorBaker::BakeOctahedralImpostor(
		const FTreeMeshData& SourceLOD0Mesh,
		const FTreeCoreParams& Params,
		int32_t GridSize,
		int32_t AtlasResolution,
		bool bHemisphere,
		const FPBRBarkTextureSet* BarkTextures,
		const FPBRFoliageSprigSet* FoliageTextures,
		bool bPhotoFoliageColor)
	{
		FImpostorAtlasData Atlas;
		Atlas.GridSize = std::max(2, std::min(16, GridSize));
		const int32_t TileSize = std::max(16, AtlasResolution / Atlas.GridSize);
		Atlas.Width = TileSize * Atlas.GridSize;
		Atlas.Height = TileSize * Atlas.GridSize;
		Atlas.bHemisphere = bHemisphere;
		Atlas.BoundingSphereCenter = SourceLOD0Mesh.BoundingSphereCenter;
		Atlas.BoundingSphereRadius = std::max(10.0f, SourceLOD0Mesh.BoundingSphereRadius * 1.03f); // 3% safety margin

		const size_t ByteCount = static_cast<size_t>(Atlas.Width) * static_cast<size_t>(Atlas.Height) * 4ULL;
		Atlas.BaseColorOpacityRGBA8.assign(ByteCount, 0);
		Atlas.NormalDepthRGBA8.assign(ByteCount, 128);
		Atlas.MaskSSSRGBA8.assign(ByteCount, 0);

		const float Denom = static_cast<float>(std::max(1, Atlas.GridSize - 1));
		const int32_t TotalTiles = Atlas.GridSize * Atlas.GridSize;
		const uint32_t HWThreads = std::max(1u, std::thread::hardware_concurrency());
		const uint32_t WorkerCount = std::min(static_cast<uint32_t>(TotalTiles), std::min(HWThreads, 8u));

		if (WorkerCount <= 1u || TileSize <= 32)
		{
			FRasterTileBuffer HiResTile(TileSize * 2);
			for (int32_t TileIdx = 0; TileIdx < TotalTiles; ++TileIdx)
			{
				const int32_t gy = TileIdx / Atlas.GridSize;
				const int32_t gx = TileIdx % Atlas.GridSize;
				const Vec2 GridUV(static_cast<float>(gx) / Denom, static_cast<float>(gy) / Denom);
				const Vec3 ViewDir = bHemisphere ? HemiOctGridToDir(GridUV) : FullOctGridToDir(GridUV);

				std::fill(HiResTile.Depth.begin(), HiResTile.Depth.end(), std::numeric_limits<float>::max());
				std::fill(HiResTile.ColorOpacity.begin(), HiResTile.ColorOpacity.end(), Vec4(0.0f, 0.0f, 0.0f, 0.0f));

				RasterizeOrthographicView(
					SourceLOD0Mesh, Params, Atlas.BoundingSphereCenter, Atlas.BoundingSphereRadius,
					ViewDir, HiResTile, BarkTextures, FoliageTextures, bPhotoFoliageColor);
				DownsampleTileIntoAtlas(HiResTile, gx * TileSize, gy * TileSize, TileSize, Atlas);
			}
		}
		else
		{
			std::atomic<int32_t> NextTile{0};
			std::vector<std::thread> Workers;
			Workers.reserve(WorkerCount);
			for (uint32_t t = 0; t < WorkerCount; ++t)
			{
				Workers.emplace_back([&]()
				{
					FRasterTileBuffer HiResTile(TileSize * 2);
					while (true)
					{
						const int32_t TileIdx = NextTile.fetch_add(1, std::memory_order_relaxed);
						if (TileIdx >= TotalTiles)
						{
							break;
						}
						const int32_t gy = TileIdx / Atlas.GridSize;
						const int32_t gx = TileIdx % Atlas.GridSize;
						const Vec2 GridUV(static_cast<float>(gx) / Denom, static_cast<float>(gy) / Denom);
						const Vec3 ViewDir = bHemisphere ? HemiOctGridToDir(GridUV) : FullOctGridToDir(GridUV);

						std::fill(HiResTile.Depth.begin(), HiResTile.Depth.end(), std::numeric_limits<float>::max());
						std::fill(HiResTile.ColorOpacity.begin(), HiResTile.ColorOpacity.end(), Vec4(0.0f, 0.0f, 0.0f, 0.0f));

						RasterizeOrthographicView(
							SourceLOD0Mesh, Params, Atlas.BoundingSphereCenter, Atlas.BoundingSphereRadius,
							ViewDir, HiResTile, BarkTextures, FoliageTextures, bPhotoFoliageColor);
						// Disjoint tile coordinates in Atlas RGBA8 buffers -> completely lock-free & thread-safe!
						DownsampleTileIntoAtlas(HiResTile, gx * TileSize, gy * TileSize, TileSize, Atlas);
					}
				});
			}
			for (std::thread& W : Workers)
			{
				W.join();
			}
		}

		DilateBorderPixels(Atlas, 4);
		return Atlas;
	}

	FImpostorAtlasData FOctahedralImpostorBaker::BakeTwigClusterAtlas(
		const FTreeMeshData& RepresentativeTwigMesh,
		const FTreeCoreParams& Params,
		int32_t AtlasResolution,
		const FPBRBarkTextureSet* BarkTextures,
		const FPBRFoliageSprigSet* FoliageTextures,
		bool bPhotoFoliageColor)
	{
		FImpostorAtlasData Atlas;
		Atlas.GridSize = 1;
		Atlas.Width = std::max(64, AtlasResolution);
		Atlas.Height = Atlas.Width;
		Atlas.bHemisphere = false;
		Atlas.BoundingSphereCenter = RepresentativeTwigMesh.BoundingSphereCenter;
		Atlas.BoundingSphereRadius = std::max(10.0f, RepresentativeTwigMesh.BoundingSphereRadius * 1.05f);

		const size_t ByteCount = static_cast<size_t>(Atlas.Width) * static_cast<size_t>(Atlas.Height) * 4ULL;
		Atlas.BaseColorOpacityRGBA8.assign(ByteCount, 0);
		Atlas.NormalDepthRGBA8.assign(ByteCount, 128);
		Atlas.MaskSSSRGBA8.assign(ByteCount, 0);

		FRasterTileBuffer HiResTile(Atlas.Width * 2);
		RasterizeOrthographicView(
			RepresentativeTwigMesh,
			Params,
			Atlas.BoundingSphereCenter,
			Atlas.BoundingSphereRadius,
			Vec3(0.0f, -1.0f, 0.0f),
			HiResTile,
			BarkTextures,
			FoliageTextures,
			bPhotoFoliageColor);

		DownsampleTileIntoAtlas(HiResTile, 0, 0, Atlas.Width, Atlas);
		DilateBorderPixels(Atlas, 5);
		return Atlas;
	}

	FTreeMeshData FOctahedralImpostorBaker::BuildImpostorLODMesh(
		const Vec3& BoundingSphereCenter,
		float BoundingSphereRadius,
		int32_t LODIndex,
		bool bCrossedFourTriangles,
		int32_t PlaneCount)
	{
		FTreeMeshData Mesh;
		Mesh.LODIndex = LODIndex;

		const int32_t ResolvedPlanes = (PlaneCount >= 1)
			? std::max(1, std::min(3, PlaneCount))
			: (bCrossedFourTriangles ? 2 : 1);
		const float LayoutFlagR = (ResolvedPlanes == 3) ? 1.0f : 0.0f;

		FTreeMeshSection& ImpSec = Mesh.FindOrAddSection(static_cast<int32_t>(ETreeMaterialSlot::Impostor));
		const float R = std::max(10.0f, BoundingSphereRadius);
		const float InvR = 1.0f / R;

		auto AddCard = [&](const Vec3& Right, const Vec3& Up, const Vec3& Normal, float HalfExtentScale, bool bIsHorizontalCap)
		{
			const uint32_t Base = static_cast<uint32_t>(ImpSec.Vertices.size());
			const float HalfS = R * HalfExtentScale;
			const Vec3 Corners[4] = {
				BoundingSphereCenter - Right * HalfS - Up * HalfS,
				BoundingSphereCenter + Right * HalfS - Up * HalfS,
				BoundingSphereCenter + Right * HalfS + Up * HalfS,
				BoundingSphereCenter - Right * HalfS + Up * HalfS
			};
			const Vec2 UVs[4] = {
				{0.0f, 1.0f},
				{1.0f, 1.0f},
				{1.0f, 0.0f},
				{0.0f, 0.0f}
			};
			for (int i = 0; i < 4; ++i)
			{
				const Vec3 RelNorm = (Corners[i] - BoundingSphereCenter) * InvR;
				FTreeVertex V;
				V.Position = Corners[i];
				V.Normal = Normal;
				V.Tangent = Right;
				V.UV0 = UVs[i];
				// UV1: BoundingSphereRadius & CenterZ for exact world-space sphere-center camera ray alignment
				V.UV1 = Vec2(R, BoundingSphereCenter.Z);
				// UV2 & UV3: Exact normalized object-space offset RelOS/R for zero-squash static ray-plane atlas projection!
				V.UV2 = Vec2(RelNorm.X, RelNorm.Y);
				V.UV3 = Vec2(RelNorm.Z, bIsHorizontalCap ? 1.0f : 0.0f);
				// Color.R = 1.0 for 3-vertical-plane 60° star (LOD3), 0.0 for 1/2-vertical-plane cross (LOD4)
				// Color.G = 1.0 for horizontal top-crown aerial cap plane (active at >41° elevation so aerial views NEVER squash!)
				// Color.B = 1.0 for ultra-far horizon LOD4+ (guarantees zero shadow under UE 5.9 VSM & CSM when LOD4CastShadow=0)
				V.Color = Vec4(LayoutFlagR, bIsHorizontalCap ? 1.0f : 0.0f, (LODIndex >= 4) ? 1.0f : 0.0f, 1.0f);
				ImpSec.Vertices.push_back(V);
			}
			ImpSec.Indices.push_back(Base + 0);
			ImpSec.Indices.push_back(Base + 1);
			ImpSec.Indices.push_back(Base + 2);
			ImpSec.Indices.push_back(Base + 0);
			ImpSec.Indices.push_back(Base + 2);
			ImpSec.Indices.push_back(Base + 3);
		};

		// Zero-WPO static radial cards + horizontal aerial top-crown cap preserve 100% undistorted 3D silhouettes
		// from horizon (0°) to straight-down nadir (90°) while keeping VSM shadow cache 100% static!
		if (ResolvedPlanes == 3)
		{
			// 3 vertical planes at 0°, 60°, 120° (1.44x margin guarantees zero silhouette clipping up to 45° elevation & 30° azimuth)
			const Vec3 Up(0.0f, 0.0f, 1.0f);
			for (int32_t p = 0; p < 3; ++p)
			{
				const float Ang = static_cast<float>(p) * (Pi / 3.0f);
				const Vec3 Right(std::cos(Ang), std::sin(Ang), 0.0f);
				const Vec3 Normal(std::sin(Ang), -std::cos(Ang), 0.0f);
				AddCard(Right, Up, Normal, 1.44f, false);
			}
			// +1 horizontal top-crown aerial cap (1.44x margin covers 45°..90° top-down aerial angles with zero silhouette clipping!)
			AddCard(Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 1.44f, true);
		}
		else if (ResolvedPlanes == 2)
		{
			// 2 orthogonal vertical planes (1.44x margin covers up to 45° azimuth & 45° elevation) + 1 horizontal aerial crown cap
			AddCard(Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), Vec3(0.0f, -1.0f, 0.0f), 1.44f, false);
			AddCard(Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), Vec3(1.0f, 0.0f, 0.0f), 1.44f, false);
			AddCard(Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), 1.44f, true);
		}
		else
		{
			AddCard(Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 0.0f, 1.0f), Vec3(0.0f, -1.0f, 0.0f), 1.0f, false);
		}

		Mesh.ComputeBoundsAndSphere();
		// Force exact alignment with LOD0 bounding sphere
		Mesh.BoundingSphereCenter = BoundingSphereCenter;
		Mesh.BoundingSphereRadius = R;
		return Mesh;
	}
} // namespace PFT
