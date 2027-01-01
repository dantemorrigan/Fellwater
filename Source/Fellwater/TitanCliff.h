#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class APlayerController;
struct FSwordInput;

// Local weather and editor lookouts. Movement, camera and equipment belong to the knight.
class FTitanCliff
{
public:
	explicit FTitanCliff(UWorld& World);
	static FName ViewTag(int32 Index);
	void Follow(const AFellwaterWalker& Knight);
#if !UE_BUILD_SHIPPING
	static bool ExtraView(AFellwaterWalker& Knight, APlayerController& Player);
	bool Reviewing() const { return Shot >= 0 || PairStep >= 0; }
	void Review(AFellwaterWalker& Knight, APlayerController& Player, FSwordInput& Combat, float Dt);
#endif

private:
	TWeakObjectPtr<AActor> Flurries;
#if !UE_BUILD_SHIPPING
	void CompareViews(UWorld* World);
	bool bWalk = false;
	double Elapsed = 0.;
	TSharedPtr<class FTitanGradeMeter, ESPMode::ThreadSafe> GradeMeter;
	int32 PairStep = -1;
	double LastFrame = 0.;
	double GameMs = 0., DrawMs = 0., RhiMs = 0., GpuMs = 0., FrameMs = 0.;
	FString Measurements;
	TWeakObjectPtr<class ACameraActor> StudyCamera;
	int32 Shot = -1;
	int32 Frames = 0;
	double Since = 0.;
	FVector Start = FVector::ZeroVector;
#endif
};
