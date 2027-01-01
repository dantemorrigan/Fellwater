#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FEnvironmentReview
{
	void Tick(class AFellwaterWalker& Walker, class APlayerController& Player);
	void TickPicture(AFellwaterWalker& Walker, APlayerController& Player);
	TSharedPtr<class FFellPictureMeter> PictureMeter;
	void TickTurns(AFellwaterWalker& Walker, APlayerController& Player, struct FSwordInput& Input);
	bool bTurns = false;
	bool bPicturePair = false;
	int32 Sweep = 0;
	uint64 FirstPresent = 0;
	uint32 FirstPipeline = 0;
	double Previous = 0.;
	float MinFOV = 0.f, MaxFOV = 0.f;
	double PeakGpuMs = 0.;
	FRotator PeakView = FRotator::ZeroRotator;
	FRotator Facing = FRotator::ZeroRotator;
	TArray<double> FrameMs, GpuMs, GameMs;

	enum class EStage { View, Sky, Walk, Ground, Detail, Travel, Settle, Turn, Profile, WaitProfile };
	EStage Stage = EStage::View;
	double Start = 0.;
	int32 Frames = 0;
	FVector Origin = FVector::ZeroVector;
};
#endif
