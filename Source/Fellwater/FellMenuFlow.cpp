#include "Fellwater.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FellMenu.h"
#include "Containers/Ticker.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "FellWarmup.h"
#include "FellMenuReview.h"
#include "FellSoundscape.h"
#include "FellSpawn.h"
#include "FellWight.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void AFellwaterWalker::LoadSettings()
{
	if (Settings) { return; }
	if (GetWorld()->WorldType == EWorldType::PIE) { EditorQuality = Scalability::GetQualityLevels(); }
	Settings = MakeShared<FFellSettings>();
	Settings->Load();
	Settings->ApplyVideo();
	if (bBlackwater)
	{
		bool bLimitFrameRate = true;
#if !UE_BUILD_SHIPPING
		bLimitFrameRate = !(GetWorld()->WorldType == EWorldType::Game
			&& FParse::Param(FCommandLine::Get(), TEXT("BlackwaterReview"))
			&& FParse::Param(FCommandLine::Get(), TEXT("BlackwaterUncapped")));
#endif
		if (bLimitFrameRate)
		{
			if (auto* Cap = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
			{
				// Respect a lower player limit even when loading the forest directly.
				constexpr float ForestLimit = 60.f;
				const float Current = Cap->GetFloat();
				const float Limit = Current > 0.f ? FMath::Min(ForestLimit, Current) : ForestLimit;
				Cap->Set(Limit, ECVF_SetByTemp, TEXT("Fellwater.Blackwater"));
				Settings->LocalFrameLimit = FMath::RoundToInt(Cap->GetFloat());
			}
		}
	}
	if (IsExplorationOnly())
	{
		// Negative mip bias and a narrow history filter make the distant
		// slate courses and leaf cutouts shimmer against the mist.
		auto Filter = [](const TCHAR* Name, float Value)
		{
			if (auto* Var = IConsoleManager::Get().FindConsoleVariable(Name))
			{
				Var->Set(Value, ECVF_SetByGameOverride, FName(TEXT("Fellwater.Foliage")));
			}
		};
		Filter(TEXT("r.MipMapLODBias"), 0.f);
		Filter(TEXT("r.TemporalAAFilterSize"), 1.f);
		Filter(TEXT("r.TemporalAACurrentFrameWeight"), .065f);
	}
	Settings->PreviewAudio(*Soundscape);
}

void AFellwaterWalker::OpenMenu(APlayerController& Player, bool bTitle)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport || Menu) { return; }
	LoadSettings();
	bAtTitle = bTitle;
	if (bTitle)
	{
		GoToView(TEXT("Glade"));
		MenuView = Player.GetControlRotation();
		SetActorHiddenInGame(true);
	}
	else
	{
		Player.SetPause(true);
	}

	Menu = SNew(SFellMenu, this);
	Viewport->AddViewportWidgetContent(Menu.ToSharedRef(), 10);
	Player.FlushPressedKeys();
	Player.SetShowMouseCursor(true);
	Player.SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Menu).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
#if !UE_BUILD_SHIPPING
	if (bTitle && GetWorld()->WorldType == EWorldType::Game)
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("StoryReview")))
		{
			FTSTicker::GetCoreTicker().AddTicker(TEXT("StoryTitle"), 1.f, [](float)
			{
				FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/StoryTitle.png")), true, false, false, FIntRect(), true);
				return false;
			});
		}
		// A review leaves the game open. Returning to the title must not restart the route.
		static bool bReviewTravel = FParse::Param(FCommandLine::Get(), TEXT("ControlsReview"))
			|| FParse::Param(FCommandLine::Get(), TEXT("MoonfallReview"))
			|| FParse::Param(FCommandLine::Get(), TEXT("BlackwaterReview"));
		if (bReviewTravel)
		{
			bReviewTravel = false;
			StartMenuReview(*this, true);
		}
		else if (FParse::Param(FCommandLine::Get(), TEXT("MenuReview")) || FParse::Param(FCommandLine::Get(), TEXT("InterfaceReview")))
		{
			StartMenuReview(*this, false);
		}
	}
#endif
}

void AFellwaterWalker::CloseMenu(bool bTravelling)
{
	APlayerController* Player = GetController<APlayerController>();
	if (!Menu || !Player) { return; }
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
	}
	Menu.Reset();
	if (bAtTitle)
	{
		bAtTitle = false;
		if (!bTravelling)
		{
			GoToView(TEXT("Wall"));
			SetActorHiddenInGame(false);
			Warmup = MakeShared<FFellWarmup>();
		}
	}
	else
	{
		Player->SetPause(false);
	}
	Player->SetShowMouseCursor(false);
	Player->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
	Player->FlushPressedKeys();
}

bool AFellwaterWalker::SpawnOpponent()
{
	if (IsExplorationOnly()) { return false; }
	const TOptional<FVector> Spot = FindWightSpawn(*this, Opponent);
	if (!Spot) { return false; }
	AFellWight* Next = AFellWight::Spawn(*this, Spot);
	if (!Next) { return false; }
	ClearDuel();
	Opponent = Next;
	return true;
}

void AFellwaterWalker::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Warmup.Reset();
	EncounterMesh.Reset();
	if (Story)
	{
		IConsoleManager::Get().UnsetAllConsoleVariablesWithTag(TEXT("Fellwater.Mirror"), ECVF_SetByGameOverride);
	}
	if (bBlackwater)
	{
		IConsoleManager::Get().UnsetAllConsoleVariablesWithTag(TEXT("Fellwater.Blackwater"), ECVF_SetByTemp);
	}
	if (IsExplorationOnly())
	{
		IConsoleManager::Get().UnsetAllConsoleVariablesWithTag(TEXT("Fellwater.Foliage"), ECVF_SetByGameOverride);
	}
	if (Menu && GetWorld()->GetGameViewport())
	{
		GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Menu.ToSharedRef());
		Menu.Reset();
	}
	if (EditorQuality)
	{
		IConsoleManager::Get().UnsetAllConsoleVariablesWithTag(TEXT("Fellwater.Menu"), ECVF_SetByGameOverride);
		Scalability::SetQualityLevels(EditorQuality.GetValue());
	}
	Super::EndPlay(EndPlayReason);
}
