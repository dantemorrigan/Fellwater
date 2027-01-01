#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
class AFellwaterWalker;
class APlayerController;

struct FFellAuditRoute
{
	static bool OpenScene(AFellwaterWalker& Walker, int32 Index);
	void Tick(AFellwaterWalker& Walker, APlayerController& Player);

private:
	bool Place(AFellwaterWalker& Walker, APlayerController& Player);
	bool PrepareForest(AFellwaterWalker& Walker, APlayerController& Player, float Dt);
	TSharedPtr<struct FFellGraphicsAudit> Audit;
	TSharedPtr<struct FFellAuditMetrics> Transition;
	int32 Scene = INDEX_NONE;
	float Age = 0.f;
	bool bPlaced = false;
	bool bExitPressed = false;
	bool bTravelling = false;
	FRotator Seat = FRotator::ZeroRotator;
};
#endif
