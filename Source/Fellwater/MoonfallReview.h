#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class APlayerController;

class FMoonfallReview
{
public:
	bool Tick(AFellwaterWalker& Walker, APlayerController& Player);

private:
	enum class EStage { Warmup, Measure, Walk, Settle, Return };
	EStage Stage = EStage::Warmup;
	double Start = FPlatformTime::Seconds();
	int32 Frames = 0;
	int32 Leg = 0;
};
