#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FEnvironmentReview
{
	void Tick(class AFellwaterWalker& Walker, class APlayerController& Player);

	enum class EStage { View, Sky, Walk, Ground, Detail, Travel };
	EStage Stage = EStage::View;
	double Start = 0.;
	int32 Frames = 0;
	FVector Origin = FVector::ZeroVector;
};
#endif
