#include "FellBayReview.h"

#if !UE_BUILD_SHIPPING
#include "ContentStreaming.h"
#include "DynamicRHI.h"
#include "HAL/IConsoleManager.h"
#include "PipelineStateCache.h"
#include "RenderTimer.h"
#include "ShaderPipelineCache.h"

FFellBayReview::FFellBayReview(bool ReturnPass) : Mode(ReturnPass ? TEXT("current") : TEXT("reference"))
{
	for (const TCHAR* Name : {TEXT("r.RayTracing.Shadows"), TEXT("r.VolumetricFog.GridPixelSize"),
		TEXT("r.VolumetricFog.GridSizeZ"), TEXT("r.ScreenPercentage"), TEXT("r.FidelityFX.FI.Enabled"),
		TEXT("foliage.LODDistanceScale"), TEXT("r.ViewDistanceScale"), TEXT("t.MaxFPS")})
	{
		if (const auto* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			UE_LOG(LogTemp,Display,TEXT("BayReview: %s %s %.2f"),Mode,Name,Var->GetFloat());
		}
	}
}

void FFellBayReview::Sample(FName Section, FIntVector Captures)
{
	const double Now = FPlatformTime::Seconds();
	if (Section != Current)
	{
		Finish();
		Current = Section;
		if (Section == TEXT("Brake"))
		{
			if (auto* FI = IConsoleManager::Get().FindConsoleVariable(TEXT("r.FidelityFX.FI.Enabled")))
			{
				UE_LOG(LogTemp,Display,TEXT("BayReview: %s FSR FI during measurement %d"),Mode,FI->GetInt());
			}
		}
		Frame.Reset();
		Game = Render = RHI = GPU = 0.;
		Initial = Latest = Captures;
		FirstPSO = PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations;
		Requests = Multiple = 0;
	}
	else
	{
		Frame.Add(1000.*(Now-Last));
		Game += FPlatformTime::ToMilliseconds(GGameThreadTime);
		Render += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		RHI += FPlatformTime::ToMilliseconds(GRHIThreadTime);
		GPU += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		const FIntVector Added = Captures-Latest;
		if (Added.X+Added.Y+Added.Z > 1) { ++Multiple; }
		Latest = Captures;
		Requests = FMath::Max(Requests,IStreamingManager::Get().GetNumWantingResources());
	}
	Last = Now;
}

void FFellBayReview::Finish()
{
	if (Frame.IsEmpty()) { return; }
	Frame.Sort();
	double Total = 0.;
	for (double Ms : Frame) { Total += Ms; }
	const int32 N = Frame.Num();
	const FIntVector Shots = Latest-Initial;
	const uint32 Created = PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations-FirstPSO;
	UE_LOG(LogTemp,Display,TEXT("BayReview: %s %s %d frames %.1f FPS mean %.2f p95 %.2f p99 %.2f max %.2f ms GT %.2f RT %.2f RHI %.2f GPU %.2f captures %d PSOs %u waiting %u peak requests %d mirror Hz cabin %.1f left %.1f right %.1f multiple %d"),
		Mode,*Current.ToString(),N,N*1000./Total,Total/N,Frame[N*95/100],Frame[N*99/100],Frame.Last(),
		Game/N,Render/N,RHI/N,GPU/N,Shots.X+Shots.Y+Shots.Z,Created,FShaderPipelineCache::NumPrecompilesRemaining(),Requests,
		Shots.X*1000./Total,Shots.Y*1000./Total,Shots.Z*1000./Total,Multiple);
}
#endif
