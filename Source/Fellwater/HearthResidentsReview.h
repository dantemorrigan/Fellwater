#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FHearthResidentsReview
{
	bool Tick(class AHearthResidents& Residents);
	bool WarmingUp() const { return Stage == EStage::Loading || Stage == EStage::Empty; }

private:
	enum class EStage
	{
		Loading, Empty, Populated, Carrier, Stride, Neighbours, Portrait, Boots,
		Approach, Walk, Bench, Tower, Gallery, Gate, Done
	};
	EStage Stage = EStage::Loading;
	TWeakObjectPtr<class ACameraActor> Camera;
	TArray<double> FrameMs;
	double Start = 0., LastFrame = 0.;
	int32 Waypoint = 0, Airborne = 0;
	bool ShowHUD = true;
};
#endif
