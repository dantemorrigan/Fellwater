#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FStillreachReview
{
	void Tick(class AFellwaterWalker& Walker, class APlayerController& Player, float Dt);
	bool bDrift = false;
	bool bStone = false;
	double CycleStart = -1.;
	int32 View = 0;
	int32 Frames = 0;
	double Elapsed = 0.;
	double Start = 0.;
	FVector Origin = FVector::ZeroVector;
};
#endif
