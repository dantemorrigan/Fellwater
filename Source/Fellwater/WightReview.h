#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class AFellWight;
class APlayerController;
struct FSwordInput;

/** Single continuous encounter in the standalone development game. */
class FWightReview
{
public:
	void Tick(AFellwaterWalker& Walker, AFellWight* Wight, APlayerController& Player, FSwordInput& Combat, float Dt);
#if !UE_BUILD_SHIPPING
	bool MeasureCorpse(AFellwaterWalker& Walker, APlayerController& Player, float Dt);
#endif

private:
	void Shot(const TCHAR* Name, bool bUI = false);
	void End(APlayerController& Player, const TCHAR* Result);

	TSet<FName> Captures;
	double SampleStart = 0;
	float Time = 0;
	float LastHealth = 100;
	float HitTime = -1;
	FVector EntryEdge = FVector::ZeroVector;
	float NextCut = 0;
	float AimHeight = 176.f;
	float PromptSince = -1.f;
	float Rest = 0;
	int32 Frames = 0;
	int32 Cuts = 0;
	int32 Hits = 0;
	FVector StartPlayer, StartEnemy;
	double PlayerDrift = 0, EnemyDrift = 0;
	double PeakLift = 0;
	FRotator EntryLook = FRotator::ZeroRotator;
	double StartYaw = 0, EnemyTurn = 0;
	bool bHeldGuard = false;
	bool bSawStab = false;
	bool bParried = false;
	bool bHighHit = false;
	bool bRisingHit = false;
	bool bLinkedRising = false;
	bool bCounter = false;
	bool bExecuted = false;
	bool bDone = false;
};
