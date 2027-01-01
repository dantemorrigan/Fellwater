#include "Fellwater.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FellMenu.h"
#include "FellCalibration.h"
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Containers/Ticker.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "FellWarmup.h"
#include "GameDelegates.h"
#include "FellMenuReview.h"
#include "FellSwordReview.h"
#include "FellSoundscape.h"
#include "FellStory.h"
#include "FellSpawn.h"
#include "FellWight.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

void AFellwaterWalker::ApplyCalibration(const FFellCalibration& Values)
{
	ImageCorrection = FellCalibration::Create(*GetWorld(), Values.Black, Values.White, Values.Gamma);
}

void AFellwaterWalker::LoadSettings()
{
	if (Settings) { return; }
	if (GetWorld()->WorldType == EWorldType::PIE) { EditorQuality = Scalability::GetQualityLevels(); }
	Settings = MakeShared<FFellSettings>();
	Settings->Load();
	ApplyCalibration(Settings->Calibration);
	Settings->ApplyVideo();
	ApplyLens();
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

void AFellwaterWalker::ApplyLens()
{
	Settings->ApplyLightSources(*GetWorld());
	if (!LensFilter)
	{
		auto* Glass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Titans/M_SnowLight.M_SnowLight"));
		if (!Glass) { return; }
		LensFilter = UMaterialInstanceDynamic::Create(Glass,this);
		// Keep the cliff's colour grade, but apply its optical pass only once.
		if (Cliff)
		{
			for (TActorIterator<APostProcessVolume> Volume(GetWorld()); Volume; ++Volume)
			{
				if (Volume->ActorHasTag(TEXT("CliffOptics"))) { Volume->Settings.RemoveBlendable(Glass); }
			}
		}
	}
	LensFilter->SetScalarParameterValue(TEXT("Diffusion"), .135f * Settings->Rows[FFellSettings::Diffusion].Value);
	// The selected engine bloom pass already scatters highlights.
	LensFilter->SetScalarParameterValue(TEXT("Scatter"), 0.f);
}

void AFellwaterWalker::OpenMenu(APlayerController& Player, bool bTitle)
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Viewport || Menu) { return; }
	LoadSettings();
	FramesBeforeInterpolation = 0;
	Settings->SetPlaying(false);
	// The title was already framed during warm-up. Repositioning here
	// would discard its accumulated lighting on the first visible frame.
	bAtTitle = bTitle;
	if (Story) { Story->CancelHeldInput(); }
	if (!bTitle) { Player.SetPause(true); }

	Menu = SNew(SFellMenu, this);
	Viewport->AddViewportWidgetContent(Menu.ToSharedRef(), 10);
	Player.FlushPressedKeys();
	Player.SetShowMouseCursor(true);
	Player.SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Menu).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
#if !UE_BUILD_SHIPPING
	if (bTitle && GetWorld()->WorldType == EWorldType::Game)
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("GraphicsAudit")))
		{
			StartGraphicsAudit(*this);
			return;
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("CalibrationReview")))
		{
			StartCalibrationReview(*this);
			return;
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("StoryReview")))
		{
			FTSTicker::GetCoreTicker().AddTicker(TEXT("StoryTitle"), 1.f, [](float)
			{
				FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/StoryTitle.png")), true, false, false, FIntRect(), true);
				return false;
			});
		}
		// A review leaves the game open. Returning to the title must not restart the route.
		static bool bReviewTravel = FParse::Param(FCommandLine::Get(), TEXT("JourneyReview"))
			|| FParse::Param(FCommandLine::Get(), TEXT("ControlsReview"))
			|| FParse::Param(FCommandLine::Get(), TEXT("MoonfallReview"))
			|| FParse::Param(FCommandLine::Get(), TEXT("LeafReview"))
			|| FParse::Param(FCommandLine::Get(), TEXT("HearthGrassReview"))
			|| FParse::Param(FCommandLine::Get(), TEXT("BlackwaterReview"));
		if (GetWorld()->URL.HasOption(TEXT("Finished")) && FParse::Param(FCommandLine::Get(),TEXT("BayReview")) &&
			FParse::Param(FCommandLine::Get(),TEXT("ExitAfterReview")))
		{
			FinishBayMenuReview();
		}
		else if (bReviewTravel)
		{
			bReviewTravel = false;
			StartMenuReview(*this, true);
		}
		else if (FParse::Param(FCommandLine::Get(), TEXT("MenuReview")) || FParse::Param(FCommandLine::Get(), TEXT("InterfaceReview"))
			|| FParse::Param(FCommandLine::Get(), TEXT("GraphicsReview"))
			|| FParse::Param(FCommandLine::Get(), TEXT("DisplayReview")))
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
	Player->SetShowMouseCursor(false);
	Player->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
	Player->FlushPressedKeys();
	if (bTravelling || bAtTitle)
	{
		// Slate can receive the selection after this frame's HUD has drawn.
		// Keep the menu in place until its replacement actually draws.
		Menu->BeginTravel();
		if (!bAtTitle) { Player->SetPause(false); }
		if (!bTravelling)
		{
			bAtTitle = false;
			GoToView(TEXT("Wall"));
			SetActorHiddenInGame(false);
			Warmup = MakeShared<FFellWarmup>();
#if !UE_BUILD_SHIPPING
			if (GetWorld()->WorldType == EWorldType::Game && FParse::Param(FCommandLine::Get(), TEXT("WindupReview")))
			{
				Review = MakeShared<FFellSwordReview>();
			}
#endif
		}
		return;
	}
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Viewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
	}
	Menu.Reset();
	Player->SetPause(false);
	FramesBeforeInterpolation = 3;
}

bool AFellwaterWalker::SpawnOpponent()
{
	if (bAtTitle || Story) { return false; }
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
	ImageCorrection.Reset();
	FGameDelegates::Get().GetExitCommandDelegate().RemoveAll(this);
	if (Settings) { Settings->SetPlaying(false); }
	Warmup.Reset();
	EncounterMesh.Reset();
	if (Story)
	{
		IConsoleManager::Get().UnsetAllConsoleVariablesWithTag(TEXT("Fellwater.Mirror"), ECVF_SetByGameOverride);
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
