#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;

/**
 * Editor Benchmark & Performance Audit Utility:
 * Spawns a 10,000 - 50,000 tree multi-elevation mountain/valley benchmark forest
 * (demonstrating altitude-driven autumn/snowlines, zero-popping LOD0-4/Impostor or UE5.9 Nanite,
 * and VSM-safe WPO cutoff) and generates a structured profiling audit report.
 */
class PROCEDURALTREEEDITOR_API FTreeBenchmarkSceneBuilder
{
public:
	static AActor* SpawnBenchmarkForest(
		UWorld* World,
		int32 TargetTreeCount = 20000,
		float AreaSizeMeters = 1600.0f,
		float MaxElevationMeters = 450.0f,
		bool bUseNanitePipeline = false);

	static FString GeneratePerformanceAuditReport(UWorld* World);
};
