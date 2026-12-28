#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FHearthReview
{
	explicit FHearthReview(bool bShadow) : Stage(bShadow ? EStage::StepBack : EStage::Village) {}
	bool Tick(class AFellwaterWalker& Walker, struct FSwordInput& Input);

private:
	enum class EStage { Village, TemporalA, TemporalB, WalkVillage, Ascent, WalkAscent, Gate, Return,
		StepBack, Standing, Drawn, Hangers, Stowed, Belt, Done };
	EStage Stage;
	TWeakObjectPtr<class ACameraActor> SideView;
	double Start = 0.;
	int32 Frames = 0;
	FVector Origin = FVector::ZeroVector;
};
#endif
