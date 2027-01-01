#pragma once

#if !UE_BUILD_SHIPPING
#include "GripReview.h"

struct FDuelReview
{
	void Tick(AFellwaterWalker& Player, APlayerController& Pad, struct FSwordInput& Input, float Dt);
	FFellGripReview Grips;
	FString Folder;
	int32 Frame = 0, LastFilm = 0, Round = 0, Strike = 0;
	float Time = 0.f, Next = 0.f, Record = 0.f;
	bool Counter = false, Done = false;
	bool WeightReview = false, KnockedDown = false;
	bool ArmReview = false, Links = false, Edges = false, Ward = false, Outside = false;
	void SetOutside(AFellwaterWalker& Player, bool Side);
	void ArmView(const AFellwaterWalker& Player, struct FMinimalViewInfo& View) const;
	FVector StepStart = FVector::ZeroVector;
	float ChargeStart = -1.f, CounterStart = -1.f;
	void ReviewKit(AFellwaterWalker& Player, class AFellWight& Enemy, struct FSwordInput& Input, float Previous);
	void ReviewWeight(AFellwaterWalker& Player, class AFellWight& Enemy, struct FSwordInput& Input, double Range, float Previous);
};
#endif
