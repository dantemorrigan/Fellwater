#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
class UWorld;

class FFellMixReview
{
public:
	void Tick(UWorld& World, float DeltaSeconds);
	void Stop(UWorld& World);
	void Cue(FName Id, float Position);

private:
	double StartedAt = -1.;
	bool bRecording = false;
	FName PendingShot;
	TSet<FName> Captured;
};
#endif
