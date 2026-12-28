#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class APlayerController;
struct FSwordInput;

class FWightFootworkReview
{
public:
	void Tick(AFellwaterWalker& Walker, APlayerController& Player, FSwordInput& Input, float Dt);

private:
	TSet<FName> Shots;
	FVector Previous = FVector::ZeroVector;
	double PreviousDt = 0.;
	double Start = 0.;
	double Time = 0.;
	double NextSample = 0.;
	double SprintStart = -1.;
	double LeftTime = 0., RightTime = 0.;
	double Settled = 0.;
	float LastHealth = 100.f;
	int32 Frames = 0;
	int32 FeintHits = 0, DoubleHits = 0;
	bool bRan = false;
	bool bSteppedAway = false;
	bool bAttacked = false;
	bool bBackstep = false;
	bool bDone = false;
};
