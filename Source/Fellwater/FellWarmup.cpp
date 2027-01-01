#include "FellWarmup.h"

#include "AssetCompilingManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "ContentStreaming.h"
#include "Engine/StreamableRenderAsset.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellCombatHUD.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "HAL/IConsoleManager.h"
#include "PipelineStateCache.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ShaderCompiler.h"
#include "ShaderPipelineCache.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"

namespace
{
	const FName StreamingTag(TEXT("Fellwater.Warmup"));

	int32 CountPendingSceneAssets()
	{
		// The wanted count can be zero while an upload is still in flight.
		int32 Pending = 0;
		for (TObjectIterator<UStreamableRenderAsset> Asset; Asset; ++Asset)
		{
			if (Asset->HasPendingInitOrStreaming() && Asset->GetOutermost()->GetName().StartsWith(TEXT("/Game/")))
			{
				++Pending;
			}
		}
		return Pending;
	}
}

void FFellWarmup::Begin(AFellwaterWalker& Walker)
{
	UWorld* World = Walker.GetWorld();
	FirstPSOs = LastPSOs = PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations;
	if (World->WorldType == EWorldType::Game)
	{
		// Keep requests asynchronous. The default 50 MiB staging budget is
		// smaller than a full 8K BC7 mip chain. Leave the texture pool alone.
		auto& Console = IConsoleManager::Get();
		if (auto* Frames = Console.FindConsoleVariable(TEXT("r.Streaming.FramesForFullUpdate")); Frames && Frames->GetInt() > 1)
		{
			Frames->Set(1, ECVF_SetByTemp, StreamingTag);
		}
		if (auto* Temp = Console.FindConsoleVariable(TEXT("r.Streaming.MaxTempMemoryAllowed")); Temp && Temp->GetInt() < 192)
		{
			Temp->Set(192, ECVF_SetByTemp, StreamingTag);
		}
		bFastStreaming = true;
		if (FPlatformProperties::RequiresCookedData())
		{
			FShaderPipelineCache::SetBatchMode(FShaderPipelineCache::BatchMode::Fast);
		}
	}

	if (Walker.bAtTitle) { return; }
	if (!Walker.Story)
	{
		Walker.EncounterMesh = AFellWight::PreloadEncounter(World);
	}
	// Draw the other authored views behind the overlay. This also exercises
	// the real render passes in -game, where automatic PSO precaching is off.
	for (int32 Index = 3; Index > 0; --Index)
	{
		const FName Tag = Walker.ViewTag(Index);
		for (TActorIterator<ACameraActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(Tag))
			{
				Cameras.Add(It->GetCameraComponent()->GetComponentTransform());
				break;
			}
		}
	}
	// A first turn can reveal materials that none of the forward views drew.
	// Prime their pipelines and texture requests while the overlay is still up.
	const FVector Eye = Walker.GetPawnViewLocation();
	const double Facing = Walker.GetControlRotation().Yaw;
	for (double Offset : { 90., 180., 270. })
	{
		Cameras.Emplace(FRotator(0., Facing + Offset, 0.), Eye);
	}
}

FFellWarmup::~FFellWarmup()
{
	if (bFastStreaming)
	{
		IConsoleManager::Get().UnsetAllConsoleVariablesWithTag(StreamingTag, ECVF_SetByTemp);
		if (FPlatformProperties::RequiresCookedData())
		{
			FShaderPipelineCache::SetBatchMode(FShaderPipelineCache::BatchMode::Background);
		}
	}
}

void FFellWarmup::AdvancePreview(APlayerController& Player)
{
	if (PreviewFrame > Cameras.Num() * FramesPerCamera) { return; }
	const AFellCombatHUD* HUD = Cast<AFellCombatHUD>(Player.GetHUD());
	const int32 Next = PreviewFrame / FramesPerCamera;
	const bool bCovered = HUD && HUD->bShowHUD && !HUD->bShowDebugInfo && LastOverlay == GFrameCounter - 1;
	const int32 Index = bCovered && Cameras.IsValidIndex(Next) ? Next : INDEX_NONE;
	if (Index != CameraIndex && Player.PlayerCameraManager)
	{
		Player.PlayerCameraManager->SetGameCameraCutThisFrame();
		if (Index != INDEX_NONE)
		{
			UE_LOG(LogTemp, Log, TEXT("Warmup: drawing route view %d at %s"), Index+1, *Cameras[Index].GetLocation().ToCompactString());
		}
	}
	CameraIndex = Index;
	++PreviewFrame;
}

void FFellWarmup::UpdateProgress(double Now, bool bCompiling, uint32 Remaining)
{
	Progress.Reset();
	if (!bCompiling)
	{
		CompileStarted = -1.;
		bPreparingGraphics = false;
	}
	else
	{
		if (CompileStarted < 0.)
		{
			CompileStarted = Now;
			BatchSize = Remaining;
		}
		else if (Remaining > LastRemaining)
		{
			// The queue grew. Its initial length no longer describes this batch.
			BatchSize = 0;
		}
		LastRemaining = Remaining;
		// One-off pipeline requests on an ordinary map change should not flash a new title.
		bPreparingGraphics = Now - CompileStarted >= .3;
	}

	if (bPreparingGraphics)
	{
		if (BatchSize && Remaining) { Progress = float(BatchSize - Remaining) / BatchSize; }
	}
	else if (CameraIndex != INDEX_NONE)
	{
		// Count completed preview frames, not the frame we're about to render.
		Progress = float(PreviewFrame - 1) / (Cameras.Num() * FramesPerCamera);
	}
}

bool FFellWarmup::PreviewCamera(FMinimalViewInfo& View) const
{
	if (CameraIndex == INDEX_NONE) { return false; }
	View.Location = Cameras[CameraIndex].GetLocation();
	View.Rotation = Cameras[CameraIndex].Rotator();
	return true;
}

bool FFellWarmup::Ready(AFellwaterWalker& Walker, APlayerController& Player, float Delta)
{
	if (bReady || LastFrame == GFrameCounter) { return bReady; }
	LastFrame = GFrameCounter;
	const double Now = FPlatformTime::Seconds();
	if (Started < 0.)
	{
		Started = LastCompileProgress = Now;
		Begin(Walker);
	}

	UWorld* World = Player.GetWorld();
	auto& Streaming = IStreamingManager::Get();
	int32 Width = 0, Height = 0;
	Player.GetViewportSize(Width, Height);
	const bool bRendered = Width > 0 && Height > 0 && !World->ViewLocationsRenderedLastFrame.IsEmpty();
	if (bRendered)
	{
		++Views;
#if !UE_BUILD_SHIPPING
		static const bool bReviewLeaves = FParse::Param(FCommandLine::Get(),TEXT("LeafReview"));
		static const bool bReviewGrass = FParse::Param(FCommandLine::Get(),TEXT("HearthGrassReview"));
		if ((bReviewLeaves || bReviewGrass) && Views > 1 && LastOverlay != GFrameCounter - 1)
		{
			UE_LOG(LogTemp, Error, TEXT("LeafReview: no loading overlay before view %d"), Views);
		}
		if (bReviewLeaves && Walker.bHearth && (Views == 8 || Views == 20))
		{
			const TCHAR* Frame = Views == 8 ? TEXT("Screenshots/LeafLoadingStart.png") : TEXT("Screenshots/LeafLoading.png");
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/Frame),
				false,false,false,FIntRect(),true);
		}
		static bool bLoadingCaptured = false;
		if (Views == 22 && !bLoadingCaptured && FParse::Param(FCommandLine::Get(),TEXT("InterfaceReview")))
		{
			bLoadingCaptured = true;
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/InterfaceLoading.png")),
				false,false,false,FIntRect(),true);
		}
		if ((Views == 64 || Views == 91) && FParse::Param(FCommandLine::Get(),TEXT("StoryReview"))
			&& !World->URL.HasOption(TEXT("Finished")) && !World->URL.HasOption(TEXT("Story")))
		{
			const FString Frame = FString::Printf(TEXT("Screenshots/StoryLoading%d.png"),Views);
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/Frame),
				false,false,false,FIntRect(),true);
		}
#endif
		// The live viewport supplies the exact first view, including VT and
		// Nanite feedback. Also request standing height and the first few
		// steps while the waking camera is still looking up from the grass.
		if (APawn* Pawn = Player.GetPawn())
		{
			const FVector Eye = Pawn->GetPawnViewLocation();
			const FVector Ahead = FRotator(0,Player.GetControlRotation().Yaw,0).Vector();
			const float Fov = Player.PlayerCameraManager ? Player.PlayerCameraManager->GetFOVAngle() : 78.f;
			const float Screen = float(Width) / FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(Fov,45.f,120.f)*.5f));
			Streaming.AddViewInformation(Eye,float(Width),Screen,1.f,false,0.f,nullptr,World);
			Streaming.AddViewInformation(Eye+Ahead*420.,float(Width),Screen,.72f,false,0.f,nullptr,World);
		}
	}

	const uint32 Pipelines = FShaderPipelineCache::NumPrecompilesRemaining();
	const int32 Wanted = Streaming.GetNumWantingResources();
	const int32 Compiling = FAssetCompilingManager::Get().GetNumRemainingAssets();
	const bool bShaders = GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
	const bool bLoading = IsAsyncLoading();
	const uint32 Created = PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations;
	const bool bNewPipeline = Created != LastPSOs;
	LastPSOs = Created;
	const int32 ShaderJobs = bShaders ? GShaderCompilingManager->GetNumRemainingJobs() : 0;
	const int32 Jobs = Compiling + int32(Pipelines) + ShaderJobs;
	if (Jobs != LastJobs)
	{
		LastJobs = Jobs;
		LastCompileProgress = Now;
	}
	if (bRendered && Views >= 4 && !Cameras.IsEmpty() && (PreviewFrame > 0 || (!bShaders && !bLoading && !Compiling)))
	{
		AdvancePreview(Player);
	}
	UpdateProgress(Now, bShaders || Pipelines != 0, Pipelines + uint32(ShaderJobs));
	// Only scan loaded objects at feedback intervals and at the final handoff.
	if (bRendered && (Views % 5 == 0 || bSubmitted)) { PendingUploads = CountPendingSceneAssets(); }
	const bool bIdle = bRendered && CameraIndex == INDEX_NONE && !bLoading && !Pipelines && !Wanted &&
		!Compiling && !bShaders && !bNewPipeline && !PendingUploads;
	if (!bIdle)
	{
		QuietTime = 0.f;
		QuietViews = 0;
		bSubmitted = false;
	}
	else
	{
		++QuietViews;
		QuietTime += FMath::Clamp(Delta,0.f,.05f);
		// Allow multiple streaming updates and temporal feedback cycles
		// before checking that the RHI has submitted the visible work.
		if (Views >= 32 && QuietViews >= 16 && QuietTime >= .45f && Fence.IsFenceComplete())
		{
			if (bSubmitted) { bReady = true; }
			else
			{
				Fence.BeginFence(FRenderCommandFence::ESyncDepth::RHIThread);
				bSubmitted = true;
			}
		}
	}

#if !UE_BUILD_SHIPPING
	static const bool bReviewLoading = FParse::Param(FCommandLine::Get(), TEXT("LoadingStagesReview"));
	if (bReviewLoading && bRendered && !FScreenshotRequest::IsScreenshotRequested())
	{
		static bool bCapturedGraphics = false;
		static bool bCapturedStreaming = false;
		const TCHAR* Sample = nullptr;
		if (Walker.bAtTitle && Views == 18) { Sample = TEXT("Title"); }
		else if (CameraIndex != INDEX_NONE && PreviewFrame == Cameras.Num() * FramesPerCamera / 2 + 1) { Sample = TEXT("Views"); }
		else if (bPreparingGraphics && !bCapturedGraphics) { Sample = TEXT("Graphics"); bCapturedGraphics = true; }
		else if (!Walker.bAtTitle && QuietViews == 8 && !bCapturedStreaming) { Sample = TEXT("Streaming"); bCapturedStreaming = true; }
		if (Sample)
		{
			UE_LOG(LogTemp, Display, TEXT("LoadingStages: %s graphics=%d progress=%.3f (-1 = unknown)"),
				Sample, int32(bPreparingGraphics), Progress.Get(-1.f));
			const FString File = FString::Printf(TEXT("Screenshots/LoadingStages/%s.png"), Sample);
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / File),
				false, false, false, FIntRect(), true);
		}
	}
	// Keep screenshot readback outside the measured forest transition.
	if (Walker.bAtTitle && Views == 48 && FParse::Param(FCommandLine::Get(), TEXT("BlackwaterReview")))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/BlackwaterLoading.png")),
			false, false, false, FIntRect(), true);
	}
#endif
	// A cold shader cache can take longer than a streaming timeout. Give
	// progressing jobs time to finish without hanging on a stalled queue.
	if (!bReady && (Now-LastCompileProgress > 25. || Now-Started > 300.) && (CameraIndex == INDEX_NONE || !bRendered))
	{
		UE_LOG(LogTemp, Warning, TEXT("Warmup timeout: %d views, %d wanted, %d compiling, shaders %d, %u PSOs, async %d"),
			Views,Wanted,Compiling,int32(bShaders),Pipelines,int32(bLoading));
		bReady = true;
	}
	if (bReady)
	{
		UE_LOG(LogTemp, Display, TEXT("Warmup: %d views, %d quiet, %.2f s, %s, %u runtime PSOs, %d wanted, %d compiling, shaders %d, %u pending PSOs"),
			Views,QuietViews,Now-Started,*World->GetMapName(),Created-FirstPSOs,Wanted,Compiling,int32(bShaders),Pipelines);
#if !UE_BUILD_SHIPPING
		if (bReviewLoading && !Walker.bAtTitle && FParse::Param(FCommandLine::Get(), TEXT("ExitAfterReview")))
		{
			FPlatformMisc::RequestExit(false);
		}
#endif
	}
	return bReady;
}
