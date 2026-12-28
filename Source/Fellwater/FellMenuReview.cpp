#include "FellMenuReview.h"

#include "AssetCompilingManager.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fellwater.h"
#include "FellLevel.h"
#include "FellSettings.h"
#include "FellWight.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "RHIGlobals.h"
#include "Scalability.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

namespace
{
	enum class EVisit { Valley, Chapel, Hearth, Demo };
	EVisit NextVisit = EVisit::Valley;

	void MenuKey(FKey Key)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0u, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}

	void MenuShot(const TCHAR* Name)
	{
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
		const FString Prefix = FParse::Param(FCommandLine::Get(), TEXT("InterfaceReview")) ? TEXT("Interface") : TEXT("");
		FScreenshotRequest::RequestScreenshot(Folder / (Prefix + Name), true, false, false, FIntRect(), true);
	}

	void AdjustRight(int32 Row)
	{
		MenuKey(EKeys::Home);
		for (int32 I = 0; I < Row; ++I) { MenuKey(EKeys::Down); }
		MenuKey(EKeys::Right);
	}

	enum class EReviewMode { DLSS, FSR, Native };

	void CheckGraphics(EReviewMode Mode, bool bPlaying)
	{
		const bool bDLSS = Mode == EReviewMode::DLSS;
		const bool bFSR = Mode == EReviewMode::FSR;
		auto Read = [](const TCHAR* Name)
		{
			const auto* Var = IConsoleManager::Get().FindConsoleVariable(Name);
			return Var ? Var->GetFloat() : -1.f;
		};
		const float DLSS = Read(TEXT("r.NGX.DLSS.Enable"));
		const float FSR = Read(TEXT("r.FidelityFX.FSR.Enabled"));
		const float FG = Read(TEXT("r.FidelityFX.FI.Enabled"));
		const float Reflex = Read(TEXT("t.Streamline.Reflex.Mode"));
		const float Scale = Read(TEXT("r.ScreenPercentage"));
		UE_LOG(LogTemp, Display, TEXT("GraphicsReview: DLSS %.0f FSR %.0f FSR FG %.0f Reflex %.0f scale %.2f%%"),
			DLSS, FSR, FG, Reflex, Scale);
		const float ExpectedScale = bDLSS ? 100.f / 1.5f : bFSR ? 100.f / 1.7f : 100.f;
		if (DLSS != int(bDLSS) || FSR != int(bFSR) || FG != int(bPlaying) || Reflex != int(bDLSS || bFSR)
			|| !FMath::IsNearlyEqual(Scale, ExpectedScale, 1.f))
		{
			UE_LOG(LogTemp, Error, TEXT("GraphicsReview: unexpected graphics state (expected DLSS %d FSR %d in play %d)"),
				bDLSS, bFSR, bPlaying);
		}
	}
}

void ReviewFreeLocation(UWorld& World)
{
	const bool Chapel = NextVisit == EVisit::Chapel && FellLevel::IsMoonfall(&World);
	const bool Hearth = NextVisit == EVisit::Hearth && FellLevel::IsHearth(&World);
	if ((!Chapel && !Hearth) || !World.IsPaused() || World.URL.HasOption(TEXT("Story")))
	{
		UE_LOG(LogTemp, Error, TEXT("InterfaceReview: unexpected destination or pause state"));
		FPlatformMisc::RequestExit(false);
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("InterfaceReview: free exploration confirmed in %s"), *World.GetMapName());
	NextVisit = Chapel ? EVisit::Hearth : EVisit::Demo;
	FTSTicker::GetCoreTicker().AddTicker(TEXT("ReturnFromFreePlay"), 1.f, [](float)
	{
		MenuKey(EKeys::End);
		MenuKey(EKeys::Up);
		MenuKey(EKeys::Enter);
		return false;
	});
}

void StartMenuReview(AFellwaterWalker& Walker, bool bMoonfall)
{
	const bool bGraphics = FParse::Param(FCommandLine::Get(), TEXT("GraphicsReview"));
	const bool bDisplay = FParse::Param(FCommandLine::Get(), TEXT("DisplayReview"));
	if (bGraphics || bDisplay)
	{
		FString Ini;
		const FString Expected = bDisplay ? TEXT("TurnReview.ini") : TEXT("GraphicsReview.ini");
		const auto* Branch = GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni);
		if (!FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Ini)
			|| FPaths::GetCleanFilename(Ini) != Expected || !Branch || !FPaths::IsSamePath(Ini, Branch->IniPath))
		{
			UE_LOG(LogTemp, Error, TEXT("Display tests require an isolated %s"), *Expected);
			FPlatformMisc::RequestExit(false);
			return;
		}
	}
	if (bDisplay)
	{
		FTSTicker::GetCoreTicker().AddTicker(TEXT("DisplayReview"), 1.f, [Pawn = MakeWeakObjectPtr(&Walker), Step = 0](float) mutable
		{
			if (!Pawn.IsValid()) { return false; }
			if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
			if (Step == 0 || Step == 3 || Step == 4)
			{
				const auto* View = Pawn->GetWorld()->GetGameViewport()->Viewport;
				const auto Mode = View->GetWindowMode();
				const FIntPoint Size = View->GetSizeXY();
				const int32 Sync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"))->GetInt();
				const auto Expected = Step == 0 ? EWindowMode::Windowed : Step == 3 ? EWindowMode::Fullscreen : EWindowMode::WindowedFullscreen;
				UE_LOG(LogTemp, Display, TEXT("DisplayReview: %s VSync=%d %dx%d"), LexToString(Mode), Sync, Size.X, Size.Y);
				if (Mode != Expected || Sync != int32(Step == 3)) { UE_LOG(LogTemp, Error, TEXT("DisplayReview: unexpected viewport state")); }
			}
			switch (Step++)
			{
			case 0:
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				MenuKey(EKeys::End);
				MenuKey(EKeys::Left);
				MenuKey(EKeys::Enter);
				AdjustRight(FFellSettings::Upscaler);
				AdjustRight(FFellSettings::FrameGeneration);
				AdjustRight(FFellSettings::Reflex);
				AdjustRight(FFellSettings::WindowMode);
				AdjustRight(FFellSettings::VSync);
				break;
			case 1: MenuShot(TEXT("DisplaySettings.png")); break;
			case 3:
				MenuKey(EKeys::Enter);
				AdjustRight(FFellSettings::WindowMode);
				AdjustRight(FFellSettings::VSync);
				[[fallthrough]];
			case 2:
				MenuKey(EKeys::End);
				MenuKey(EKeys::Enter);
				break;
			default:
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				MenuKey(EKeys::Enter);
				return false;
			}
			return true;
		});
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("FellAudioReview")) && FParse::Param(FCommandLine::Get(), TEXT("FootstepMix")))
	{
		Walker.OpenMenu(*Walker.GetController<APlayerController>(), false);
		FTSTicker::GetCoreTicker().AddTicker(TEXT("FootstepMenu"), .46f, [Step = 0](float) mutable
		{
			switch (Step++)
			{
			case 0: MenuKey(EKeys::Down); break;
			case 1: MenuKey(EKeys::Gamepad_DPad_Down); break;
			case 2: MenuShot(TEXT("FootstepMenu.png")); break;
			case 3: MenuKey(EKeys::Enter); break;
			case 4: MenuKey(EKeys::Down); break;
			case 5: MenuKey(EKeys::Gamepad_FaceButton_Right); break;
			default: MenuKey(EKeys::Escape); return false;
			}
			return true;
		});
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("ControlsReview")))
	{
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ControlsMenu"), 1.f, [Step = 0](float) mutable
		{
			if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
			switch (Step++)
			{
			case 0:
				MenuKey(EKeys::End);
				MenuKey(EKeys::Up);
				MenuKey(EKeys::Enter);
				MenuKey(EKeys::End);
				MenuKey(EKeys::Left);
				MenuKey(EKeys::Left);
				MenuKey(EKeys::Enter);
				if (FParse::Param(FCommandLine::Get(), TEXT("GamepadOnly"))) { Step = 2; }
				break;
			case 1: MenuShot(TEXT("ControlsKeyboard.png")); break;
			case 2: MenuKey(EKeys::Gamepad_DPad_Right); break;
			case 3:
				MenuShot(TEXT("ControlsGamepad.png"));
				return !FParse::Param(FCommandLine::Get(), TEXT("GamepadOnly"));
			case 4: MenuKey(EKeys::Gamepad_FaceButton_Right); break;
			case 5: MenuShot(TEXT("ControlsSettings.png")); break;
			default: return false;
			}
			return true;
		});
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("BlackwaterReview")))
	{
		FTSTicker::GetCoreTicker().AddTicker(TEXT("BlackwaterMenu"), .7f, [Step = 0](float) mutable
		{
			switch (Step++)
			{
			case 0:
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				MenuKey(EKeys::End);
				MenuKey(EKeys::Up);
				return true;
			case 1:
				MenuShot(TEXT("BlackwaterMenu.png"));
				return true;
			default:
				MenuKey(EKeys::Enter);
				UE_LOG(LogTemp, Display, TEXT("BlackwaterReview: selected Blackwater Wood via Free Exploration"));
				return false;
			}
		});
		return;
	}
	const bool Interface = FParse::Param(FCommandLine::Get(), TEXT("InterfaceReview"));
	if (Interface && NextVisit != EVisit::Valley)
	{
		const bool Finished = Walker.GetWorld()->URL.HasOption(TEXT("Finished"));
		FTSTicker::GetCoreTicker().AddTicker(TEXT("NextDestination"), 1.f, [Finished](float)
		{
			if (Finished)
			{
				UE_LOG(LogTemp, Display, TEXT("InterfaceReview: demo returned to title"));
				MenuKey(EKeys::End);
			}
			else
			{
				MenuKey(EKeys::Home);
				if (NextVisit != EVisit::Demo)
				{
					MenuKey(EKeys::Down);
					MenuKey(EKeys::Enter);
					MenuKey(EKeys::Down);
					if (NextVisit == EVisit::Hearth) { MenuKey(EKeys::Down); }
				}
			}
			MenuKey(EKeys::Enter);
			return false;
		});
		return;
	}
	// The encounter menu pauses the world, so drive this pass from the engine ticker.
	const double Begin = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(TEXT("MenuReview"), 0.f,
		[Pawn = MakeWeakObjectPtr(&Walker), Begin, Next = Begin + 3., Sample = 0., Step = 0, Frames = 0,
		 bReleaseTab = false, bMoonfall, Interface, bGraphics, FirstPresent = uint64(0)](float) mutable
	{
		const double Now = FPlatformTime::Seconds();
		const auto Fail = [Step](const TCHAR* Reason)
		{
			UE_LOG(LogTemp, Error, TEXT("MenuReview failed at step %d: %s"), Step, Reason);
			FPlatformMisc::RequestExit(false);
			return false;
		};
		if (Now - Begin > 90.) { return Fail(TEXT("timeout")); }
		APlayerController* Player = Pawn.IsValid() ? Pawn->GetController<APlayerController>() : nullptr;
		if (!Player) { return Fail(TEXT("player lost")); }
		const auto Tab = [&](bool Down)
		{
			Player->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), EKeys::Tab,
				Down ? IE_Pressed : IE_Released, Down ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
			bReleaseTab = Down;
		};
		if (bReleaseTab) { Tab(false); }
		if (Sample > 0.) { ++Frames; }
		if (Now < Next || FScreenshotRequest::IsScreenshotRequested()) { return true; }
		UWorld* World = Pawn->GetWorld();
		Next = Now + .45;
		if (bGraphics)
		{
			const auto Defaults = [] { MenuKey(EKeys::End); MenuKey(EKeys::Left); MenuKey(EKeys::Enter); };
			const auto Apply = [] { MenuKey(EKeys::End); MenuKey(EKeys::Enter); };
			constexpr EReviewMode Modes[] = { EReviewMode::DLSS, EReviewMode::FSR, EReviewMode::Native };
			const int32 Pass = Step / 8;
			const EReviewMode Mode = Modes[Pass];
			switch (Step % 8)
			{
			case 0:
				if (Pass && !World->IsPaused()) { return Fail(TEXT("graphics review did not pause")); }
				if (Pass) { CheckGraphics(Modes[Pass - 1], false); }
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				if (Mode != EReviewMode::FSR) { Defaults(); }
				if (Mode == EReviewMode::Native) { Apply(); break; }
				AdjustRight(FFellSettings::Upscaler);
				if (Mode == EReviewMode::DLSS)
				{
					AdjustRight(FFellSettings::FrameGeneration);
					AdjustRight(FFellSettings::Reflex);
				}
				else { AdjustRight(FFellSettings::UpscaleQuality); }
				break;
			case 1:
				if (Mode == EReviewMode::Native)
				{
					CheckGraphics(Mode, false);
					MenuKey(EKeys::End);
					MenuKey(EKeys::Enter);
					Next = Now + 4.;
					break;
				}
				MenuShot(Mode == EReviewMode::DLSS ? TEXT("GraphicsDLSSMenu.png") : TEXT("GraphicsFSRMenu.png"));
				break;
			case 2:
				if (Mode == EReviewMode::Native) { return Fail(TEXT("graphics review exit")); }
				Apply();
				break;
			case 3:
				if (Pass) { MenuKey(EKeys::Escape); break; }
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				MenuKey(EKeys::Enter);
				break;
			case 4:
				if (Pawn->Warmup) { return true; }
				if (World->IsPaused() || Pawn->IsHidden() || Pawn->Story) { return Fail(TEXT("expected valley play")); }
				break;
			case 5:
				// In the AMD synchronous path each generated frame also calls DXGI Present.
				FlushRenderingCommands();
				FirstPresent = GRHIPresentCounter;
				Sample = FPlatformTime::Seconds();
				Frames = 0;
				Next = Sample + 3.;
				break;
			case 6:
			{
				FlushRenderingCommands();
				const double Seconds = FPlatformTime::Seconds() - Sample;
				const uint64 Presents = GRHIPresentCounter - FirstPresent;
				Sample = 0.;
				CheckGraphics(Mode, true);
				UE_LOG(LogTemp, Display, TEXT("GraphicsReview: %d ticks, %llu presents in %.2fs, %.2f engine FPS, %.2f presents/s"),
					Frames, Presents, Seconds, Frames / Seconds, Presents / Seconds);
				if (Presents < Frames * 1.5) { UE_LOG(LogTemp, Error, TEXT("GraphicsReview: missing extra presents")); }
				MenuShot(Mode == EReviewMode::DLSS ? TEXT("GraphicsDLSSPlay.png") : TEXT("GraphicsFSRPlay.png"));
				break;
			}
			case 7: Tab(true); break;
			}
			++Step;
			return true;
		}
		switch (Step)
		{
		case 0:
			if (FAssetCompilingManager::Get().GetNumRemainingAssets() ||
				(GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs())) { return true; }
			Sample = Now;
			MenuShot(bMoonfall ? TEXT("MoonfallMenu.png") : TEXT("MenuTitle.png"));
			break;
		case 1:
			MenuKey(EKeys::Home);
			MenuKey(EKeys::Down);
			if (bMoonfall)
			{
				MenuKey(EKeys::Enter);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				UE_LOG(LogTemp, Display, TEXT("MoonfallReview: selected Moonfall Chapel via Free Exploration"));
				return false;
			}
			MenuKey(EKeys::Down);
			MenuKey(EKeys::Enter);
			MenuKey(EKeys::Left);
			break;
		case 2:
			MenuShot(TEXT("MenuSettings.png"));
			break;
		case 3:
		{
			// Only exercise Apply if the caller isolated the game settings file.
			FString Ini;
			if (FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Ini) &&
				FPaths::GetCleanFilename(Ini) == TEXT("MenuReview.ini"))
			{
				MenuKey(EKeys::End);
				for (int32 I = 0; I < 4; ++I) { MenuKey(EKeys::Up); }
				MenuKey(EKeys::Left);
				MenuKey(EKeys::End);
				MenuKey(EKeys::Enter);
				const auto* Ray = IConsoleManager::Get().FindConsoleVariable(TEXT("r.RayTracing.Shadows"));
				const int32 Shadows = Scalability::GetQualityLevels().ShadowQuality;
				UE_LOG(LogTemp, Display, TEXT("MenuReview: applied shadow quality %d, ray-traced shadows %d"),
					Shadows, Ray ? Ray->GetInt() : -1);
				if (Shadows != 2 || !Ray || Ray->GetInt() != 0)
				{
					UE_LOG(LogTemp, Error, TEXT("MenuReview failed to apply High preset with raster shadows"));
				}
			}
			else { MenuKey(EKeys::Escape); }
			MenuKey(EKeys::Home);
			MenuKey(EKeys::Down);
			MenuKey(EKeys::Enter);
			MenuKey(EKeys::Gamepad_DPad_Down);
			MenuKey(EKeys::Gamepad_DPad_Down);
			break;
		}
		case 4:
			MenuShot(TEXT("MenuExploration.png"));
			break;
		case 5:
			MenuKey(EKeys::Escape);
			break;
		case 6:
			MenuShot(TEXT("MenuReturn.png"));
			break;
		case 7:
			if (Interface && FParse::Param(FCommandLine::Get(), TEXT("MenuOnly")))
			{
				UE_LOG(LogTemp, Display, TEXT("InterfaceReview: menu captures complete"));
				MenuKey(EKeys::End);
				MenuKey(EKeys::Enter);
				return false;
			}
			// Back must restore Free Exploration. Reopening it must focus the valley.
			MenuKey(EKeys::Enter);
			MenuKey(EKeys::Enter);
			Next = FPlatformTime::Seconds() + 2.;
			break;
		case 8:
			if (Pawn->Warmup) { return true; }
			if (Pawn->Story || Pawn->IsHidden() || World->IsPaused() || TActorIterator<AFellWight>(World))
			{
				return Fail(TEXT("expected Fellwater Valley after returning to Free Exploration"));
			}
			UE_LOG(LogTemp, Display, TEXT("MenuReview: returned from Hearth Vale selection, started Fellwater Valley without an opponent"));
			Tab(true);
			break;
		case 9:
			if (!World->IsPaused()) { return Fail(TEXT("encounter menu did not pause")); }
			MenuShot(TEXT("MenuEncounter.png"));
			break;
		case 10:
			MenuKey(EKeys::Home);
			MenuKey(EKeys::Down);
			MenuKey(EKeys::Enter);
			Next = FPlatformTime::Seconds() + .65;
			break;
		case 11:
		{
			TActorIterator<AFellWight> Enemy(World);
			if (World->IsPaused() || !Enemy || Enemy->IsDead()) { return Fail(TEXT("spawn or resume")); }
			UE_LOG(LogTemp, Display, TEXT("MenuReview: resumed, live wight at %s"), *Enemy->GetActorLocation().ToString());
			MenuShot(TEXT("MenuSpawn.png"));
			break;
		}
		case 12:
			Tab(true);
			break;
		case 13:
			if (!World->IsPaused()) { return Fail(TEXT("remove menu did not pause")); }
			MenuKey(EKeys::Home);
			MenuKey(EKeys::Down);
			MenuKey(EKeys::Down);
			break;
		case 14:
			MenuShot(TEXT("MenuRemove.png"));
			break;
		case 15:
			MenuKey(EKeys::Enter);
			break;
		case 16:
			if (World->IsPaused() || TActorIterator<AFellWight>(World)) { return Fail(TEXT("remove or resume")); }
			UE_LOG(LogTemp, Display, TEXT("MenuReview: opponent removed"));
			Tab(true);
			break;
		case 17:
			if (!World->IsPaused()) { return Fail(TEXT("exit menu did not pause")); }
			UE_LOG(LogTemp, Display, TEXT("MenuReview: %d frames over %.2f s, %.2f FPS including captures"),
				Frames, Now - Sample, Frames / (Now - Sample));
			MenuKey(EKeys::End);
			if (Interface)
			{
				NextVisit = EVisit::Chapel;
				MenuKey(EKeys::Up);
				MenuKey(EKeys::Enter);
				return false;
			}
			MenuKey(EKeys::Enter);
			Next = Now + 4.;
			break;
		default:
			return Fail(TEXT("Exit Game did not quit"));
		}
		++Step;
		return true;
	});
}
