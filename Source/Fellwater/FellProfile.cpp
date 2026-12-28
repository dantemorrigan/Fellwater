#include "FellProfile.h"

#include "AssetCompilingManager.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/StaticMesh.h"
#include "Fellwater.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "RenderUtils.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogFellProfile, Log, All);

namespace
{
	constexpr const TCHAR* Views[] = { TEXT("Wall"), TEXT("Brook"), TEXT("Ridge"), TEXT("Glade"), TEXT("Summit") };
	constexpr double WarmUpSeconds = 5.0;
	constexpr double SampleSeconds = 10.0;

	FString TimingColumns(TArray<double>& Times)
	{
		Times.Sort();
		const int32 N = Times.Num();
		const double Median = (Times[(N - 1) / 2] + Times[N / 2]) * 0.5;
		return FString::Printf(TEXT(",%.3f,%.3f"), Median, Times[FMath::CeilToInt(N * 0.95) - 1]);
	}

	void LogRenderSettings()
	{
		UE_LOG(LogFellProfile, Display, TEXT("IsRayTracingEnabled()=%d"), int32(IsRayTracingEnabled()));
		for (const TCHAR* Key : {TEXT("r.RayTracing.Shadows"), TEXT("r.Lumen.HardwareRayTracing"),
			TEXT("r.Nanite"), TEXT("r.ScreenPercentage"), TEXT("r.AntiAliasingMethod"),
			TEXT("r.VSync"), TEXT("t.MaxFPS")})
		{
			if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Key))
			{
				UE_LOG(LogFellProfile, Display, TEXT("%s=%s"), Key, *Var->GetString());
			}
		}
	}
}

void FFellProfile::Tick(AFellwaterWalker& Walker, APlayerController& Player)
{
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = Now - StageStart;
	const TCHAR* Name = Views[View];
	switch (Stage)
	{
	case EStage::ChangeView:
		if (!Walker.GoToView(Name))
		{
			Finish(false);
			return;
		}
		UE_LOG(LogFellProfile, Display, TEXT("Warming up %s"), Name);
		StageStart = Now;
		Stage = EStage::WarmUp;
		break;

	case EStage::WarmUp:
		if (Elapsed < WarmUpSeconds)
		{
			return;
		}
		if (FAssetCompilingManager::Get().GetNumRemainingAssets() ||
			(GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs()))
		{
			if (Elapsed > 35.0)
			{
				UE_LOG(LogFellProfile, Error, TEXT("Compilation still in progress at %s"), Name);
				Finish(false);
			}
			return;
		}
		LogRenderSettings();
		FrameMs.Reset();
		GameMs.Reset();
		DrawMs.Reset();
		RhiMs.Reset();
		GpuMs.Reset();
		StageStart = LastTick = Now;
		Stage = EStage::Measure;
		break;

	case EStage::Measure:
		FrameMs.Add(1000.0 * (Now - LastTick));
		GameMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
		DrawMs.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
		RhiMs.Add(FPlatformTime::ToMilliseconds(GRHIThreadTime));
		GpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
		LastTick = Now;
		if (Elapsed >= SampleSeconds)
		{
			EndSample(Player, Name);
		}
		break;

	case EStage::Screenshot:
		if (Elapsed > 8.0)
		{
			UE_LOG(LogFellProfile, Error, TEXT("Screenshot timeout for %s"), Name);
			Finish(false);
			return;
		}
		if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*ShotPath) <= 0)
		{
			return;
		}
		// Keep both capture readback and the detailed GPU pass outside the timed interval.
		if (View == 0)
		{
			Player.ConsoleCommand(TEXT("r.ProfileGPU.ShowUI 0"));
			Player.ConsoleCommand(TEXT("ProfileGPU"));
		}
		if (View + 1 == UE_ARRAY_COUNT(Views))
		{
			if (!Walker.GoToView(TEXT("Wall")))
			{
				Finish(false);
				return;
			}
			SegmentStart = Walker.GetActorLocation();
			Stage = EStage::Movement;
			StageStart = Now;
			return;
		}
		++View;
		Stage = EStage::ChangeView;
		break;

	case EStage::Movement:
		TickMovement(Walker, Elapsed);
		break;

	case EStage::Done:
		break;
	}
}

void FFellProfile::RecordHit(const FHitResult& Hit)
{
	if (Stage != EStage::Movement || !WallNormal.IsZero() || FMath::Abs(Hit.ImpactNormal.Z) > 0.4)
	{
		return;
	}
	const UStaticMeshComponent* Component = Cast<UStaticMeshComponent>(Hit.GetComponent());
	if (Component && GetNameSafe(Component->GetStaticMesh()).Contains(TEXT("MossyStoneWall")))
	{
		WallNormal = Hit.ImpactNormal.GetSafeNormal2D();
		UE_LOG(LogFellProfile, Display, TEXT("Wall hit: %s at %s, normal %s"),
			*GetNameSafe(Component->GetStaticMesh()), *Hit.ImpactPoint.ToString(), *WallNormal.ToString());
	}
}

void FFellProfile::TickMovement(AFellwaterWalker& Walker, double Elapsed)
{
	struct FLeg
	{
		const TCHAR* Name;
		double Seconds;
	};
	constexpr FLeg Legs[] = {
		{TEXT("Walk"), 1.8}, {TEXT("Run"), 1.2}, {TEXT("Brake"), 0.65},
		{TEXT("Jump"), 1.25}, {TEXT("Approach"), 1.25}, {TEXT("Push"), 0.85}
	};
	const FVector Delta = Walker.GetActorLocation() - SegmentStart;
	const auto& Head = Walker.Head;
	MinHeadZ = FMath::Min(MinHeadZ, Head.Offset.Z);
	MaxHeadZ = FMath::Max(MaxHeadZ, Head.Offset.Z);
	PeakBob = FMath::Max(PeakBob, FMath::Abs(Head.Bob));
	PeakLanding = FMath::Max(PeakLanding, FMath::Abs(Head.Compression));
	MaxHeight = FMath::Max(MaxHeight, Delta.Z);
	MaxSway = FMath::Max(MaxSway, Head.Offset.Size2D());
	if (Elapsed >= Legs[Segment].Seconds)
	{
		UE_LOG(LogFellProfile, Display,
			TEXT("%s: displacement_cm=(%s) head_z_cm=[%.2f,%.2f] peak_xy_cm=%.2f bob_cm=%.2f landing_cm=%.2f rise_cm=%.2f wall_hit=%d"),
			Legs[Segment].Name, *Delta.ToString(), MinHeadZ, MaxHeadZ, MaxSway, PeakBob, PeakLanding,
			MaxHeight, int32(!WallNormal.IsZero()));
		if (++Segment == UE_ARRAY_COUNT(Legs))
		{
			const bool bBlocked = !WallNormal.IsZero() && Delta.Size2D() < 5.0;
			const bool bStill = MaxSway < 0.3 && PeakBob < 0.1;
			UE_LOG(LogFellProfile, Display, TEXT("Pushing into wall: blocked=%d camera_settled=%d"), int32(bBlocked), int32(bStill));
			Finish(bBlocked && bStill);
			return;
		}
		SegmentStart = Walker.GetActorLocation();
		MinHeadZ = MaxHeadZ = PeakBob = PeakLanding = MaxHeight = MaxSway = 0.0;
		StageStart = FPlatformTime::Seconds();
		if (Segment == 3)
		{
			Walker.Move(FVector2D::ZeroVector, false, true);
			return;
		}
	}
	if (Segment < 2)
	{
		Walker.Move(FVector2D(1, 0), Segment == 1, false);
	}
	else if (Segment >= 4)
	{
		// Push perpendicular to the actual stone face, avoiding tangential sliding.
		const FRotator Facing(0, Walker.GetControlRotation().Yaw, 0);
		const FVector TowardWall = WallNormal.IsZero() ? FVector(0, -1, 0) : Facing.UnrotateVector(-WallNormal);
		Walker.Move(FVector2D(TowardWall.X, TowardWall.Y), false, false);
	}
	else
	{
		Walker.StopJumping();
	}
}

void FFellProfile::EndSample(APlayerController& Player, const TCHAR* Name)
{
	int32 Width, Height;
	Player.GetViewportSize(Width, Height);
	const int32 Count = FrameMs.Num();
	const double AverageFps = Count / (LastTick - StageStart);
	const FString FrameColumns = TimingColumns(FrameMs);

	// 1% low is the reciprocal mean duration of the slowest 1% of frames.
	const int32 Tail = FMath::DivideAndRoundUp(Count, 100);
	double TailMs = 0;
	for (int32 I = 0; I < Tail; ++I)
	{
		TailMs += FrameMs.Last(I);
	}
	const FString Row = FString::Printf(TEXT("%s,%d,%d,%d,%.2f,%.2f"), Name, Width, Height, Count,
		AverageFps, 1000.0 * Tail / TailMs) + FrameColumns + TimingColumns(GameMs) +
		TimingColumns(DrawMs) + TimingColumns(RhiMs) + TimingColumns(GpuMs);
	UE_LOG(LogFellProfile, Display, TEXT("%s"), *Row);
	if (Csv.IsEmpty())
	{
		Csv = TEXT("view,width,height,frames,avg_fps,low_1pct_fps,frame_p50_ms,frame_p95_ms,")
			TEXT("game_p50_ms,game_p95_ms,draw_p50_ms,draw_p95_ms,rhi_p50_ms,rhi_p95_ms,gpu_p50_ms,gpu_p95_ms\n");
	}
	Csv += Row + TEXT("\n");
	const FString Saved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
	IFileManager::Get().MakeDirectory(*(Saved / TEXT("Profiling")), true);
	if (!FFileHelper::SaveStringToFile(Csv, *(Saved / TEXT("Profiling/FellProfile.csv"))))
	{
		UE_LOG(LogFellProfile, Error, TEXT("Failed to save FellProfile.csv"));
		Finish(false);
		return;
	}

	IFileManager::Get().MakeDirectory(*(Saved / TEXT("Screenshots")), true);
	ShotPath = Saved / TEXT("Screenshots") / (FString(Name) + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(ShotPath, false, false);
	StageStart = FPlatformTime::Seconds();
	Stage = EStage::Screenshot;
}

void FFellProfile::Finish(bool bSuccess)
{
	Stage = EStage::Done;
	UE_LOG(LogFellProfile, Display, TEXT("Benchmark complete, success=%d"), int32(bSuccess));
	FPlatformMisc::RequestExitWithStatus(false, bSuccess ? 0 : 1, TEXT("FellProfile"));
}
