#pragma once

#include "CoreMinimal.h"
#include "RenderCommandFence.h"

class APlayerController;
class AFellwaterWalker;
struct FMinimalViewInfo;

// The world must keep rendering behind the loading overlay.
class FFellWarmup
{
public:
	~FFellWarmup();
	bool Ready(AFellwaterWalker& Walker, APlayerController& Player, float Delta);
	bool PreviewCamera(FMinimalViewInfo& View) const;
	void OverlayDrawn() { LastOverlay = GFrameCounter; }
	bool PreparingGraphics() const { return bPreparingGraphics; }
	TOptional<float> StageProgress() const { return Progress; }

private:
	void Begin(AFellwaterWalker& Walker);
	void AdvancePreview(APlayerController& Player);
	void UpdateProgress(double Now, bool bCompiling, uint32 Remaining);

	static constexpr int32 FramesPerCamera = 4;
	TArray<FTransform, TInlineAllocator<6>> Cameras;
	int32 PreviewFrame = 0;
	int32 CameraIndex = INDEX_NONE;
	FRenderCommandFence Fence;
	uint64 LastOverlay = MAX_uint64;
	double Started = -1.;
	double LastCompileProgress = 0.;
	double CompileStarted = -1.;
	uint32 BatchSize = 0;
	uint32 LastRemaining = 0;
	TOptional<float> Progress;
	bool bPreparingGraphics = false;
	uint32 LastPSOs = 0;
	uint32 FirstPSOs = 0;
	int32 LastJobs = 0;
	int32 PendingUploads = 0;
	uint64 LastFrame = MAX_uint64;
	int32 Views = 0;
	int32 QuietViews = 0;
	float QuietTime = 0.f;
	bool bFastStreaming = false;
	bool bSubmitted = false;
	bool bReady = false;
};
