#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FBlackwaterReview
{
	void Tick(class AFellwaterWalker& Walker, class APlayerController& Player);

private:
	void TickPresets(class AFellwaterWalker& Walker, class APlayerController& Player);
	TSharedPtr<struct FFellSettings> OriginalSettings;
	enum class EStage { Settle, Capture, Walk, Finish };
	EStage Stage = EStage::Settle;
	int32 Leg = 0;
	int32 Point = 0;
	double Start = 0.;
	double LastTick = 0.;
	int32 AirFrames = 0;
	uint32 FirstPipelines = 0;
	uint32 FirstSlowPipelines = 0;
	TArray<double> FrameMs;
	TArray<double> GpuMs;
	FString Report = TEXT("leg,seconds,frames,avg_fps,low_1pct,median_ms,p99_ms,max_ms,gpu_p99_ms,over_35ms,end_x_m,air_frames,reached\n");
};
#endif
