#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FContactReview
{
	void Tick(class AFellwaterWalker& Walker, class APlayerController& Player);
	bool FernView(const FVector& Position, struct FMinimalViewInfo& View) const;

private:
	void Survey(class AFellwaterWalker& Walker);
	bool Approach(class AFellwaterWalker& Walker, class APlayerController& Player);

	enum class EStage { Survey, Settle, Walk, Finish, Land, Travel };
	EStage Stage = EStage::Survey;
	FVector Origin = FVector::ZeroVector;
	FVector Plant = FVector::ZeroVector;
	FVector Target = FVector::ZeroVector;
	double Start = 0., LastFrame = 0., SampleTime = 0.;
	TArray<FBox> Ivy;
	double Closest = UE_DOUBLE_BIG_NUMBER, IvyMargin = UE_DOUBLE_BIG_NUMBER;
	int32 Frames = 0;
	bool bThrough = false, bDetail = false, bBough = false;
	bool bFernBefore = false, bFernAfter = false;
	bool bWalkOnly = false;
};
#endif
