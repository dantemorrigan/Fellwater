#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class APlayerController;

#if !UE_BUILD_SHIPPING
// Follows both gloves and elbows through the sword review. Each sample reads the
// last rendered pose and adds a row to Saved/Logs/GripReview.csv for the curves.
class FFellGripReview
{
public:
	// Film is the number of the captured frame that shows this pose, or 0.
	void Sample(const AFellwaterWalker& Walker, const APlayerController& Player, int32 Film, float Dt);
	void Report();

private:
	struct FSide
	{
		FVector Elbow[2] = {}; // Relative to the chest, the last two frames.
		FQuat PalmInSleeve = FQuat::Identity;
		bool bHeld = false;
		double Jolt = 0.;      // Largest change of elbow travel between two frames.
		double Creep = 0.;     // Fastest slide of the palm along the leather.
		double Along = 0.;
		double Nearest = UE_DOUBLE_BIG_NUMBER, Farthest = -UE_DOUBLE_BIG_NUMBER;
		int32 Seen = 0;
	} Sides[2];
	struct FFinding
	{
		int32 Count = 0, Sample = 0, Film = 0;
		double Value = 0., Time = 0.;
		const TCHAR* Action = nullptr;
	};
	TMap<FName, FFinding> Findings;
	TArray<int32> Outline;
	int32 Samples = 0;
	int32 Continuous = 0;
	int32 CutFrames = 0;
	double Clock = 0., PoseDt = 0., LastStep = 0.;
	FString Rows;
};
#endif
