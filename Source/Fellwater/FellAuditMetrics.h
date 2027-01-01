#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
class UWorld;

struct FFellAuditMetrics
{
	void Initialize(UWorld& World);
	void Begin(const FString& Scene, const FString& Variant);
	void Sample();
	void End();

private:
	TSharedPtr<class FFellAuditView> View;
	FString SceneName, VariantName;
	TArray<double> FrameMs, GpuMs;
	double Start = 0., Previous = 0.;
	uint64 LastFrame = 0, FirstPresent = 0, LastPresent = 0;
	uint64 LocalPeak = 0, LocalUsed = 0, LocalBudget = 0;
	int32 DLSSGPresents = 0;
	int32 PeakStreamingRequests = 0;
	bool bDLSSG = false;
};
#endif
