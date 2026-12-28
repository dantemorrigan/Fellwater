#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FVespersReview
{
	void Tick(class AFellwaterWalker& Walker, class APlayerController& Player);

private:
	FTransform Portal;
	int32 Stop = INDEX_NONE;
	double Arrived = 0.;
	double LastFrame = 0.;
	double Travel = 0.;
	double WalkTime = 0.;
	int32 Frames = 0;
	int32 AirFrames = 0;
};
#endif
