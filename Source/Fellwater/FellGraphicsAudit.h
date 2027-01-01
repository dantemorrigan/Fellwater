#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
#include "FellAuditMetrics.h"
#include "FellSettings.h"

struct FFellGraphicsAudit
{
	bool Tick(class AFellwaterWalker& Walker, class APlayerController& Player, const FString& Scene);
	~FFellGraphicsAudit();

private:
	struct FCase { FString Name; FFellSettings Options; };
	void Plan(const FFellSettings& Base, const FString& Scene);
	void Capture(int32 Width, int32 Height, const TArray<FColor>& Pixels);
	bool InspectStillreach(AFellwaterWalker& Walker, APlayerController& Player);
	void CompareStillreach(int32 Width, int32 Height, const TArray<FColor>& Pixels);
	void PlanStillreach(const FFellSettings& Saved);
	int32 SkyView = 0;
	int32 SweepFrame = 0;
	float NormalTime = 1.f;
	TArray<FCase> Cases;
	TArray<FColor> Sheet;
	FString Location;
	FFellAuditMetrics Metrics;
	FDelegateHandle Shot;
	FRotator Aim = FRotator::ZeroRotator;
	double Start = 0.;
	int32 Index = 0;
	enum class EStep { Apply, Settle, Measure, Still, Save };
	EStep Step = EStep::Apply;
};
#endif
