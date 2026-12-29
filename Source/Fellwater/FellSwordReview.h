#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class UWorld;
struct FSwordInput;

// One opt-in standalone pass through the same player input and movement code as play.
class FFellSwordReview
{
public:
	static bool RecordMix();
	static void BeginMix(UWorld* World);
	static void EndMix(UWorld* World);
	void Tick(AFellwaterWalker& Walker, APlayerController& Player, FSwordInput& Input, float Dt);
	bool Finished() const { return Done; }

private:
#if !UE_BUILD_SHIPPING
	void CheckPlayer(AFellwaterWalker& Walker, APlayerController& Player, FSwordInput& Input, float Dt);
	float MinFov = 180.f, MaxFov = 0.f;
#endif
	bool Done = false;
	double Time = -4;
	double SampleStart = 0;
	int32 Frames = 0;
	int32 Seen = 0;
	int32 Contacts = 0;
	int32 Crossings = 0;
	double PeakWristAngle = 0.;
	double MaxCuffGap = 0.;
	double MaxTipGap = 0.;
	double LastRecoil = 0;
	bool Lodged = false;
	bool Pulled = false;
	bool Stowed = false;
	double Redraw = -1.;
	double CounterAt = -1.;
	TSet<FName> RangeShots;
};
