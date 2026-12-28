#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class APlayerController;
struct FHitResult;

// Standalone-only benchmark. All waits and frame intervals use an unscaled clock.
class FFellProfile
{
public:
	void Tick(AFellwaterWalker& Walker, APlayerController& Player);
	void RecordHit(const FHitResult& Hit);

private:
	enum class EStage { ChangeView, WarmUp, Measure, Screenshot, Movement, Done };
	EStage Stage = EStage::ChangeView;
	int32 View = 0;
	double StageStart = 0.0;
	double LastTick = 0.0;
	TArray<double> FrameMs, GameMs, DrawMs, RhiMs, GpuMs;
	FString ShotPath;
	FString Csv;

	int32 Segment = 0;
	FVector SegmentStart = FVector::ZeroVector;
	FVector WallNormal = FVector::ZeroVector;
	double MinHeadZ = 0.0;
	double MaxHeadZ = 0.0;
	double PeakBob = 0.0;
	double PeakLanding = 0.0;
	double MaxHeight = 0.0;
	double MaxSway = 0.0;

	void EndSample(APlayerController& Player, const TCHAR* Name);
	void TickMovement(AFellwaterWalker& Walker, double Elapsed);
	void Finish(bool bSuccess);
};
