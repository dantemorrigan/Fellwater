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
