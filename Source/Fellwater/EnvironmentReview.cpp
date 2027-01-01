#include "EnvironmentReview.h"

#if !UE_BUILD_SHIPPING
#include "Fellwater.h"
#include "FellSettings.h"
#include "FellSword.h"
#include "FellLevel.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "DynamicRHI.h"
#include "Engine/DirectionalLight.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PipelineStateCache.h"
#include "RenderTimer.h"
#include "RHIGlobals.h"
#include "UnrealClient.h"

// A single standalone session follows the three saved terrain meshes through level travel.
void FEnvironmentReview::Tick(AFellwaterWalker& Walker, APlayerController& Player)
{
	if (FScreenshotRequest::IsScreenshotRequested()) { return; }
	static const bool bPicture = FParse::Param(FCommandLine::Get(), TEXT("PictureReview"));
	if (bPicture || bPicturePair) { TickPicture(Walker, Player); return; }
	UWorld* World = Walker.GetWorld();
	const double Now = FPlatformTime::Seconds();
	if (Frames++ == 0) { Start = Now; }
	const double Elapsed = Now - Start;
	auto Capture = [&](const TCHAR* Shot, EStage Next)
	{
		const FString Name = World->GetMapName() + Shot;
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
		FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), false, false);
		TActorIterator<ADirectionalLight> Key(World);
		const float Lux = Key ? Key->FindComponentByClass<UDirectionalLightComponent>()->Intensity : 0.f;
		UE_LOG(LogTemp, Display, TEXT("EnvironmentReview: %s at %.2f s, %.3f lux"), *Name, World->GetTimeSeconds(), Lux);
		Stage = Next;
		Frames = 0;
	};
	switch (Stage)
	{
	case EStage::View:
		if (Elapsed < 2.5 || Frames < 30) { return; }
		Origin = Walker.GetActorLocation();
		UE_LOG(LogTemp, Display, TEXT("EnvironmentReview: %s %.1f FPS over %.2f s"), *World->GetMapName(), (Frames - 1) / Elapsed, Elapsed);
		Capture(TEXT("Landscape"), Walker.IsNight() ? EStage::Sky : EStage::Walk);
		break;
	case EStage::Sky:
		Player.SetControlRotation(FRotator(17., Walker.bHearth ? -2. : 0., 0.));
		if (Frames > 15 && World->GetTimeSeconds() >= 16.60) { Capture(TEXT("Firmament"), EStage::Walk); }
		break;
	case EStage::Walk:
		Player.SetControlRotation(FRotator(-29., Walker.bHearth ? 23. : Walker.bMoonfall ? -17. : 4., 0.));
		if (Elapsed < 1.) { Walker.Move(FVector2D(1., 0.), false, false); return; }
		Stage = EStage::Ground;
		Frames = 0;
		break;
	case EStage::Ground:
	{
		if (Elapsed < .65) { return; }
		const double Distance = FVector::Dist2D(Origin, Walker.GetActorLocation());
		const bool bGrounded = Walker.GetCharacterMovement()->IsMovingOnGround();
		UE_LOG(LogTemp, Display, TEXT("EnvironmentReview: walked %.0f cm, grounded=%d"), Distance, int32(bGrounded));
		if (!bGrounded || Distance < 90.) { UE_LOG(LogTemp, Error, TEXT("EnvironmentReview: check walk")); }
		Capture(TEXT("Footing"), EStage::Detail);
		break;
	}
	case EStage::Detail:
		if (Frames == 1)
		{
			if (!Walker.IsNight()) { Walker.GoToView(TEXT("Brook")); }
			const double Yaw = Walker.bHearth ? 1. : Walker.bMoonfall ? -27. : 27.;
			Player.SetControlRotation(FRotator(-50., Yaw, 0.));
		}
		if (Elapsed >= 1.5) { Capture(TEXT("Close"), EStage::Travel); }
		break;
	case EStage::Travel:
		if (Walker.bHearth)
		{
			UE_LOG(LogTemp, Display, TEXT("EnvironmentReview: complete"));
			Player.ConsoleCommand(TEXT("quit"));
		}
		else
		{
			UGameplayStatics::OpenLevel(World, Walker.bMoonfall ? TEXT("/Game/Hearth/Hearth") : TEXT("/Game/Moonfall/Moonfall"));
		}
		break;
	default: checkNoEntry();
	}
}

// Keep screenshots and travel out of the turn samples. Each pair follows the
// same camera path with and without the player's selected frame generator.
void FEnvironmentReview::TickTurns(AFellwaterWalker& Walker, APlayerController& Player, FSwordInput& Input)
{
	if (FScreenshotRequest::IsScreenshotRequested()) { return; }
	UWorld* World = Walker.GetWorld();
	const double Now = FPlatformTime::Seconds();
	if (Start == 0.) { Start = Now; }
	const double Elapsed = Now - Start;
	auto Read = [](const TCHAR* Name)
	{
		const auto* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		return Var ? Var->GetFloat() : -1.f;
	};
	const bool bNightGPU = FParse::Param(FCommandLine::Get(), TEXT("NightGPU"));
	if (bNightGPU && Walker.bHearth && Sweep == 0) { Sweep = 4; }
	if (bNightGPU && Walker.bMoonfall && Sweep == 0) { Sweep = 2; }
	if (Sweep < (bNightGPU && Walker.bHearth ? 6 : 8))
	{
		const FName View = Walker.ViewTag(Sweep / 2);
		if (Stage == EStage::Profile)
		{
			if (Elapsed < .8) { return; }
			Player.ConsoleCommand(TEXT("ProfileGPU"));
			Stage = EStage::WaitProfile;
			Start = Now;
			return;
		}
		if (Stage == EStage::WaitProfile)
		{
			if (Elapsed < 1.) { return; }
			Sweep += Walker.bMoonfall && Sweep == 2 ? 4 : 2;
			Stage = EStage::View;
			return;
		}
		if (Stage == EStage::View)
		{
			if (!Walker.GoToView(View)) { FPlatformMisc::RequestExit(false); return; }
			Facing = Player.GetControlRotation();
			Walker.Settings->SetPlaying(Sweep % 2 != 0);
			Stage = EStage::Settle;
			Start = Now;
			return;
		}
		if (Stage == EStage::Settle)
		{
			if (Elapsed < 1.) { return; }
			const FIntPoint Size = World->GetGameViewport()->Viewport->GetSizeXY();
			UE_LOG(LogTemp, Display, TEXT("TurnReview: %s %dx%d %s DLSS=%.0f scale=%.2f FG=%.0f sync=%.0f limit=%.0f DXR=%.0f"),
				*View.ToString(), Size.X, Size.Y, *Walker.Settings->ValueText(FFellSettings::Preset).ToString(),
				Read(TEXT("r.NGX.DLSS.Enable")), Read(TEXT("r.ScreenPercentage")), Read(TEXT("r.FidelityFX.FI.Enabled")),
				Read(TEXT("r.VSync")), Read(TEXT("t.MaxFPS")), Read(TEXT("r.RayTracing.Shadows")));
			FirstPresent = GRHIPresentCounter;
			PeakGpuMs = 0.;
			MinFOV = MaxFOV = Player.PlayerCameraManager->GetFOVAngle();
			FirstPipeline = PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations;
			Start = Previous = Now;
			Stage = EStage::Turn;
			return;
		}
		FrameMs.Add((Now - Previous) * 1000.);
		GpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
		if (bNightGPU && GpuMs.Last() > PeakGpuMs)
		{
			PeakGpuMs = GpuMs.Last();
			PeakView = Player.GetControlRotation();
		}
		GameMs.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
		const float FOV = Player.PlayerCameraManager->GetFOVAngle();
		MinFOV = FMath::Min(MinFOV, FOV);
		MaxFOV = FMath::Max(MaxFOV, FOV);
		Previous = Now;
		Player.SetControlRotation(Facing + FRotator(0., 120. * Elapsed, 0.));
		if (Elapsed < 3.) { return; }
		const int32 N = FrameMs.Num();
		const int32 Tail = FMath::CeilToInt(.99 * N) - 1;
		int32 Late = 0;
		for (double Ms : FrameMs) { Late += Ms > 1000./60.; }
		FrameMs.Sort();
		GpuMs.Sort();
		GameMs.Sort();
		UE_LOG(LogTemp, Display, TEXT("TurnReview: %s/%s mode=%d frames=%d fps=%.2f presents=%.2f p99=%.2f max=%.2f late=%d GPU99=%.2f game99=%.2f FOV=%.2f..%.2f PSOs=%u"),
			*World->GetMapName(), *View.ToString(), Sweep % 2, N, N / Elapsed, (GRHIPresentCounter - FirstPresent) / Elapsed,
			FrameMs[Tail], FrameMs.Last(), Late, GpuMs[Tail], GameMs[Tail], MinFOV, MaxFOV,
			PipelineStateCache::GetPSORuntimeCreationStats().TotalPSOCreations - FirstPipeline);
		FrameMs.Reset();
		GpuMs.Reset();
		GameMs.Reset();
		if (bNightGPU)
		{
			Player.SetControlRotation(PeakView);
			Stage = EStage::Profile;
			Start = Now;
			return;
		}
		++Sweep;
		Stage = EStage::View;
		return;
	}

	const bool bDisplay = FParse::Param(FCommandLine::Get(), TEXT("DisplayReview"));
	if (bDisplay && (Walker.bHearth || Walker.bBlackwater) && Stage != EStage::Travel)
	{
		auto Shot = [&](const TCHAR* Name, EStage Next)
		{
			const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name);
			FScreenshotRequest::RequestScreenshot(Path, true, false, false, FIntRect(), true);
			Stage = Next;
			Start = Now;
		};
		if (Walker.bBlackwater)
		{
			if (Stage == EStage::View)
			{
				Walker.GoToView(TEXT("Bough"));
				Player.SetControlRotation(FRotator(-86., 0., 0.));
				Start = Now;
				Stage = EStage::Ground;
			}
			else if (Stage == EStage::Ground && Elapsed > 1.5)
			{
				Shot(TEXT("ForestArmour.png"), EStage::Detail);
			}
			else if (Stage == EStage::Detail)
			{
				Player.SetControlRotation(FRotator(-11., 0., 0.));
				Input.Draw = true;
				Start = Now;
				Stage = EStage::Walk;
			}
			else if (Stage == EStage::Walk && Elapsed > 2.5)
			{
				UE_LOG(LogTemp, Display, TEXT("TurnReview: forest hidden=%d sheathed=%d"),
					int32(Walker.IsHidden()), int32(Walker.Sword->IsSheathed()));
				Shot(TEXT("ForestBlade.png"), EStage::Travel);
			}
			return;
		}
		if (Stage == EStage::View)
		{
			// Croft 04, from the grassy verge to the top step.
			Origin = FVector(4921., -262., 147.);
			Walker.SetActorLocation(Origin, false, nullptr, ETeleportType::TeleportPhysics);
			Walker.Head.LastPosition = Origin;
			Player.SetControlRotation(FRotator(-80.,98.,0.));
			Walker.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			Start = Now;
			Stage = EStage::Ground;
		}
		else if (Stage == EStage::Ground)
		{
			if (Elapsed > 1.6) { Walker.Move(FVector2D(1,0),false,false); }
			if (Elapsed > 2.2) { Shot(TEXT("CroftGrass.png"), EStage::Detail); }
		}
		else if (Stage == EStage::Detail)
		{
			Player.SetControlRotation(FRotator(-6.,98.,0.));
			if (Elapsed > 1.5) { Shot(TEXT("CroftDoor.png"), EStage::Walk); }
		}
		else if (Elapsed < 2.6) { Walker.Move(FVector2D(1,0),false,false); }
		else
		{
			UE_LOG(LogTemp, Display, TEXT("TurnReview: Croft 04 reached %s grounded=%d"),
				*Walker.GetActorLocation().ToString(), int32(Walker.GetCharacterMovement()->IsMovingOnGround()));
			Shot(TEXT("CroftThreshold.png"), EStage::Travel);
		}
		return;
	}
	if (Walker.bBlackwater || (bNightGPU && Walker.bHearth))
	{
		if (bDisplay)
		{
			const bool bSpawned = Walker.SpawnOpponent();
			UE_LOG(LogTemp, Display, TEXT("TurnReview: forest encounter=%d"), int32(bSpawned));
			Walker.ClearDuel();
			Walker.Settings->SetPlaying(false);
			UGameUserSettings::RequestResolutionChange(1600, 900, EWindowMode::Windowed, false);
		}
		Player.ConsoleCommand(TEXT("quit"));
	}
	else
	{
		UGameplayStatics::OpenLevel(World, Walker.bHearth ? FellLevel::Blackwater : Walker.bMoonfall ? FellLevel::Hearth : FellLevel::Chapel);
	}
}
#endif
