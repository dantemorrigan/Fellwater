#pragma once

#include "CoreMinimal.h"
#include "RenderCommandFence.h"

class APlayerController;
class AFellwaterWalker;
struct FMinimalViewInfo;

struct FFellLoadProgress
{
	enum class EStage { Shaders, Pipelines, Scene, Finishing };
	EStage Stage = EStage::Scene;
	int32 Remaining = 0;
	int32 Peak = 0;
	void Update(EStage Current, int32 Pending);
};

// The world must keep rendering behind the loading overlay.
class FFellWarmup
{
public:
	~FFellWarmup();
	bool Ready(AFellwaterWalker& Walker, APlayerController& Player, float Delta);
	bool PreviewCamera(FMinimalViewInfo& View) const;
	void OverlayDrawn() { LastOverlay = GFrameCounter; }
	const FFellLoadProgress& Progress() const { return Loading; }

private:
	void Begin(AFellwaterWalker& Walker);
	void AdvancePreview(APlayerController& Player);

	TArray<FTransform, TInlineAllocator<6>> Cameras;
	int32 PreviewFrame = 0;
	int32 CameraIndex = INDEX_NONE;
	FRenderCommandFence Fence;
	FFellLoadProgress Loading;
	double NextLabelUpdate = 0.;
	uint64 LastOverlay = MAX_uint64;
	double Started = -1.;
	double LastCompileProgress = 0.;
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
