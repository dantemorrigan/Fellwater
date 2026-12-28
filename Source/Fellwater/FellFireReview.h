#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class APlayerController;
struct FSwordInput;

class FFellFireReview
{
public:
	void Tick(AFellwaterWalker& Knight, APlayerController& Player, FSwordInput& Combat, float Dt);

private:
	double Start = FPlatformTime::Seconds();
	double Time = 0.;
	double TorchStart = 0.;
	int32 TorchFrames = 0;
	int32 Frames = 0;
	int32 Captures = 0;
	FVector Entry = FVector::ZeroVector;
	FBox WristRange = FBox(ForceInit);
	double HiltDistance = UE_DOUBLE_BIG_NUMBER;
	float InitialHealth = 0.f;
	bool bPassed = true;
	bool bDone = false;
};
