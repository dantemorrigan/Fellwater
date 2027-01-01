#include "BlackwaterReview.h"

#if !UE_BUILD_SHIPPING
#include "Fellwater.h"
#include "FellLevel.h"
#include "Kismet/GameplayStatics.h"
#include "FellSettings.h"
#include "AssetCompilingManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "DynamicRHI.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PipelineStateCache.h"
#include "RenderTimer.h"
#include "UnrealClient.h"

namespace
{
	// Steering targets in metres. The pawn must cover each leg under normal collision.
	const FVector2D BlackwaterRoute[] = {
		{4,-.32}, {8,.18}, {12,.95}, {14,1.35},
		{16,1.7}, {19,1.26}, {23,-.67}, {27,-2.25}, {28,-2.45},
		{30,-2.56}, {34,-1.8}, {38,-1.53}, {42,-.5}, {45,1.02},
		{46,1.3}, {50,2.05}, {54,1.35}, {59,-.6}
	};
	constexpr int32 EndPoints[] = {3,8,13,17};

	void CaptureWood(const FString& Name)
	{
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() /
			(FParse::Param(FCommandLine::Get(), TEXT("PolishReview")) ? TEXT("Screenshots/Polish") : TEXT("Screenshots")));
		FScreenshotRequest::RequestScreenshot(Folder / (TEXT("Blackwater") + Name + TEXT(".png")), false, false);
	}
}

// Compare the same camera without changing the player's saved options.
void FBlackwaterReview::TickPresets(AFellwaterWalker& Walker, APlayerController& Player)
{
	const TCHAR* Names[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Ultra") };
	const double Now = FPlatformTime::Seconds();
	if (Start == 0.)
	{
		if (!OriginalSettings) { OriginalSettings = Walker.Settings; }
		Walker.Settings = MakeShared<FFellSettings>(*OriginalSettings);
		Walker.Settings->SetPreset(Leg);
		Walker.Settings->ApplyVideo();
		Walker.ApplyLens();
		Start = Now;
		Stage = EStage::Settle;
		return;
	}
	if (Stage == EStage::Settle)
	{
		if (Now - Start < 4. || (Now - Start < 60. && FAssetCompilingManager::Get().GetNumRemainingAssets())) { return; }
		auto Read = [](const TCHAR* Name) { return IConsoleManager::Get().FindConsoleVariable(Name)->GetInt(); };
		UE_LOG(LogTemp, Display, TEXT("PresetReview: %s scale=%d shadows=%d cascades=%d DXR=%d fog=%d grid=%d AO=%d cap=%d"),
			Names[Leg], Read(TEXT("r.ScreenPercentage")), Read(TEXT("r.ShadowQuality")), Read(TEXT("r.Shadow.CSM.MaxCascades")),
			Read(TEXT("r.RayTracing.Shadows")), Read(TEXT("r.VolumetricFog")), Read(TEXT("r.VolumetricFog.GridPixelSize")),
			Read(TEXT("r.AmbientOcclusionLevels")), Read(TEXT("t.MaxFPS")));
		CaptureWood(FString(TEXT("Preset")) + Names[Leg]);
		Start = Now;
		Stage = EStage::Capture;
		return;
	}
	if (Stage == EStage::Capture)
	{
		if (Now - Start < 1. || FScreenshotRequest::IsScreenshotRequested()) { return; }
		Start = LastTick = Now;
		Stage = EStage::Walk;
		return;
	}
	FrameMs.Add((Now - LastTick) * 1000.);
	LastTick = Now;
	if (Now - Start < 5.) { return; }
	FrameMs.Sort();
	UE_LOG(LogTemp, Display, TEXT("PresetReview: %s %.2f FPS, p99 %.2f ms, %d frames"),
		Names[Leg], FrameMs.Num() / (Now - Start), FrameMs[FMath::CeilToInt(FrameMs.Num() * .99) - 1], FrameMs.Num());
	FrameMs.Reset();
	Start = 0.;
	if (++Leg == UE_ARRAY_COUNT(Names))
	{
		Walker.Settings = OriginalSettings;
		Walker.Settings->ApplyVideo();
		Walker.ApplyLens();
		Player.ConsoleCommand(TEXT("quit"));
	}
}

void FBlackwaterReview::Tick(AFellwaterWalker& Walker, APlayerController& Player)
{
	static const bool bPresets = FParse::Param(FCommandLine::Get(), TEXT("PresetReview"));
	if (bPresets) { TickPresets(Walker, Player); return; }
	const double Now = FPlatformTime::Seconds();
	if (Start == 0.)
	{
		Start = Now;
		const auto Stats = PipelineStateCache::GetPSORuntimeCreationStats();
		FirstPipelines = Stats.TotalPSOCreations;
		FirstSlowPipelines = Stats.GraphicsPSOHitches + Stats.ComputePSOHitches;
		const FIntPoint Size = Walker.GetWorld()->GetGameViewport()->Viewport->GetSizeXY();
		UE_LOG(LogTemp, Display, TEXT("BlackwaterReview: viewport %dx%d"), Size.X, Size.Y);
		for (const TCHAR* Name : {TEXT("r.ScreenPercentage"), TEXT("t.MaxFPS"), TEXT("r.VSync"), TEXT("r.RayTracing.Shadows"),
			TEXT("sg.TextureQuality"), TEXT("sg.ShadowQuality"), TEXT("sg.FoliageQuality"), TEXT("r.Streaming.PoolSize"),
			TEXT("r.Streaming.FramesForFullUpdate"), TEXT("r.Streaming.MaxTempMemoryAllowed"), TEXT("r.PSO.RuntimeCreationHitchThreshold")})
		{
			if (auto* Var = IConsoleManager::Get().FindConsoleVariable(Name))
			{
				UE_LOG(LogTemp, Display, TEXT("BlackwaterReview: %s = %s"), Name, *Var->GetString());
			}
		}
	}
	const double Elapsed = Now - Start;
	if (FScreenshotRequest::IsScreenshotRequested() && Elapsed < 6.) { return; }
	if (Stage == EStage::Finish)
	{
		if (Elapsed < 1.25) { return; }
		CaptureWood(TEXT("Ground"));
		const bool Polish = FParse::Param(FCommandLine::Get(), TEXT("PolishReview"));
		const FString File = FPaths::ProjectSavedDir() / (Polish ? TEXT("Profiling/PolishWood.csv") : TEXT("Profiling/Blackwater.csv"));
		if (!FFileHelper::SaveStringToFile(Report, *File))
		{
			UE_LOG(LogTemp, Error, TEXT("BlackwaterReview: cannot write CSV"));
		}
		// Include viewpoint jumps and settling time when looking for first-use stalls.
		const auto Stats = PipelineStateCache::GetPSORuntimeCreationStats();
		UE_LOG(LogTemp, Display, TEXT("BlackwaterReview: after warmup, %u new graphics/compute PSOs, %u slow creations"),
			Stats.TotalPSOCreations - FirstPipelines, Stats.GraphicsPSOHitches + Stats.ComputePSOHitches - FirstSlowPipelines);
		UE_LOG(LogTemp, Display, TEXT("BlackwaterReview: traversal complete"));
		if (Polish) { UGameplayStatics::OpenLevel(&Walker, FName(FellLevel::Approach), true, TEXT("quiet?Story")); }
		else { Player.ConsoleCommand(TEXT("quit")); }
		return;
	}
	const FString Label = Walker.ViewTag(Leg).ToString();
	if (Stage == EStage::Settle)
	{
		if (Elapsed < (Leg == 0 ? 3. : 1.5)) { return; }
		CaptureWood(Label);
		Stage = EStage::Capture;
		Start = Now;
		return;
	}
	if (Stage == EStage::Capture)
	{
		// Allow the readback and PNG write to finish before measuring gameplay.
		if (Elapsed < 1.) { return; }
		Stage = EStage::Walk;
		Start = LastTick = Now;
		return;
	}
	FrameMs.Add(1000. * (Now - LastTick));
	GpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
	LastTick = Now;
	if (Walker.GetCharacterMovement()->IsFalling()) { ++AirFrames; }
	const FVector2D Position = FVector2D(Walker.GetActorLocation()) / 100.;
	const int32 End = EndPoints[Leg];
	while (Point < End && Position.X >= BlackwaterRoute[Point].X - .27) { ++Point; }
	const bool bArrived = Position.X >= BlackwaterRoute[End].X - .13;
	if (!bArrived && Elapsed < 12.)
	{
		const FVector2D Aim = (BlackwaterRoute[Point] - Position).GetSafeNormal();
		const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Aim.Y, Aim.X)) + 30.*FMath::Sin(Elapsed * 1.19);
		const double Pitch = 10.*FMath::Sin(Elapsed * 1.45) - 4.;
		const FRotator Look = FMath::RInterpTo(Player.GetControlRotation(), FRotator(Pitch,Yaw,0.), Walker.GetWorld()->GetDeltaSeconds(), 5.f);
		Player.SetControlRotation(Look);
		Walker.Move(Aim.GetRotated(-Look.Yaw), false, false);
		return;
	}

	FrameMs.Sort();
	GpuMs.Sort();
	const int32 N = FrameMs.Num();
	const int32 Tail = FMath::CeilToInt(N * .01);
	double Slow = 0.;
	for (int32 I = N - Tail; I < N; ++I) { Slow += FrameMs[I]; }
	int32 Missed = 0;
	for (double Ms : FrameMs) { Missed += Ms > 35.; }
	const int32 P99 = FMath::CeilToInt(N * .99) - 1;
	const FString Row = FString::Printf(TEXT("%s,%.3f,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%.2f,%d,%d"),
		*Label,Elapsed,N,N/Elapsed,1000.*Tail/Slow,FrameMs[N/2],FrameMs[P99],FrameMs.Last(),
		GpuMs[P99],Missed,Position.X,AirFrames,int32(bArrived));
	Report += Row + TEXT("\n");
	UE_LOG(LogTemp, Display, TEXT("BlackwaterReview: %s"), *Row);
	if (!bArrived) { UE_LOG(LogTemp, Error, TEXT("BlackwaterReview: blocked on %s"), *Label); }
	FrameMs.Reset();
	GpuMs.Reset();
	AirFrames = 0;
	Start = Now;
	Point = End + 1;
	if (++Leg == UE_ARRAY_COUNT(EndPoints))
	{
		Player.SetControlRotation(FRotator(-46.,-17.,0.));
		Stage = EStage::Finish;
	}
	else
	{
		Walker.GoToView(Walker.ViewTag(Leg));
		Stage = EStage::Settle;
	}
}
#endif
