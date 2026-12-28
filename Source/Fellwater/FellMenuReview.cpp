#include "FellMenuReview.h"

#include "AssetCompilingManager.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fellwater.h"
#include "FellLevel.h"
#include "FellWight.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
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
		 bReleaseTab = false, bMoonfall, Interface](float) mutable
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
