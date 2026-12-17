#include "ProceduralTreeRuntimeModule.h"

#include "HAL/IConsoleManager.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "ShaderCore.h"

DEFINE_LOG_CATEGORY(LogProceduralTree);

static TAutoConsoleVariable<int32> CVarProceduralTreeWPODisableDistance(
	TEXT("r.ProceduralTree.WPODisableDistance"),
	4000,
	TEXT("World distance (cm) beyond which tree wind WorldPositionOffset is disabled to protect UE5 Virtual Shadow Maps page caching."),
	ECVF_Scalability | ECVF_RenderThreadSafe);

static TAutoConsoleVariable<int32> CVarProceduralTreeFreezeFarWindForVSM(
	TEXT("r.ProceduralTree.FreezeFarWindForVSM"),
	1,
	TEXT("When 1, distant trees enforce VSM-friendly WPO cutoff and rigid shadow cache invalidation behavior."),
	ECVF_Scalability | ECVF_RenderThreadSafe);

static TAutoConsoleVariable<float> CVarProceduralTreeSSSDisableDistance(
	TEXT("r.ProceduralTree.SSSDisableDistance"),
	6000.0f,
	TEXT("Distance (cm) beyond which foliage shaders fade out Two-Sided Subsurface Scattering."),
	ECVF_Scalability | ECVF_RenderThreadSafe);

static TAutoConsoleVariable<float> CVarProceduralTreeDetailNormalDisableDistance(
	TEXT("r.ProceduralTree.DetailNormalDisableDistance"),
	3500.0f,
	TEXT("Distance (cm) beyond which bark/leaf micro-normal detail maps fade out."),
	ECVF_Scalability | ECVF_RenderThreadSafe);

static TAutoConsoleVariable<float> CVarProceduralTreeCullDistanceScale(
	TEXT("r.ProceduralTree.CullDistanceScale"),
	1.0f,
	TEXT("Scalability multiplier applied to HISM/ISM forest cull distances."),
	ECVF_Scalability);

void FProceduralTreeRuntimeModule::StartupModule()
{
	if (const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("ProceduralFoliageTree")))
	{
		const FString PluginShaderDir = FPaths::Combine(Plugin->GetBaseDir(), TEXT("Shaders"));
		if (FPaths::DirectoryExists(PluginShaderDir))
		{
			AddShaderSourceDirectoryMapping(TEXT("/Plugin/ProceduralFoliageTree"), PluginShaderDir);
			UE_LOG(LogProceduralTree, Log, TEXT("Mapped shader directory /Plugin/ProceduralFoliageTree -> %s"), *PluginShaderDir);
		}
	}
}

void FProceduralTreeRuntimeModule::ShutdownModule()
{
}

int32 FProceduralTreeRuntimeModule::GetWPODisableDistanceCm()
{
	return FMath::Max(0, CVarProceduralTreeWPODisableDistance.GetValueOnAnyThread());
}

bool FProceduralTreeRuntimeModule::ShouldFreezeFarWindForVSM()
{
	return CVarProceduralTreeFreezeFarWindForVSM.GetValueOnAnyThread() != 0;
}

float FProceduralTreeRuntimeModule::GetSSSDisableDistanceCm()
{
	return FMath::Max(100.0f, CVarProceduralTreeSSSDisableDistance.GetValueOnAnyThread());
}

float FProceduralTreeRuntimeModule::GetDetailNormalDisableDistanceCm()
{
	return FMath::Max(100.0f, CVarProceduralTreeDetailNormalDisableDistance.GetValueOnAnyThread());
}

float FProceduralTreeRuntimeModule::GetCullDistanceScale()
{
	return FMath::Clamp(CVarProceduralTreeCullDistanceScale.GetValueOnAnyThread(), 0.25f, 4.0f);
}

IMPLEMENT_MODULE(FProceduralTreeRuntimeModule, ProceduralTreeRuntime)
