#pragma once

#include "CoreMinimal.h"

class UWorld;

/**
 * Studio-grade, seasonally reactive ground ecology & meadow turf builder for UE 5.9:
 *  - Seamless 1024x1024 anti-tiled MeadowGrass + ForestMulch + MossGranite PBR sets
 *  - Dynamic per-level RootMulchMask generated automatically from all placed tree trunks & canopies
 *  - Real-photo curved GrassTuft, TallSedge, WoodlandFern, Wildflower, Boulder, SteppingStone, and
 *    species-matched fallen Leaf/SakuraPetal litter StaticMeshes
 *  - Zero-tick HISM mass instancing driven in real time by MPC_ClimateSeason (4 seasons, wind wave, snow)
 */
class PROCEDURALTREEEDITOR_API FGroundEcologyBuilder
{
public:
	static bool BuildAndPopulateGroundEcology(
		UWorld* World,
		const FString& RootPackageFolder = TEXT("/Game/ProceduralTrees"));
};
