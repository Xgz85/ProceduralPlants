#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogProceduralTree, Log, All);

class PROCEDURALTREERUNTIME_API FProceduralTreeRuntimeModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	/** Global CVar accessors used by Runtime instancing, PCG, and Climate subsystems */
	static int32 GetWPODisableDistanceCm();
	static bool ShouldFreezeFarWindForVSM();
	static float GetSSSDisableDistanceCm();
	static float GetDetailNormalDisableDistanceCm();
	static float GetCullDistanceScale();
};
