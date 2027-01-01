#include "FellMenuReview.h"

#if !UE_BUILD_SHIPPING
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FellAuditRoute.h"
#include "FellInterface.h"
#include "FellLevel.h"
#include "FellMenu.h"
#include "FellStory.h"
#include "Fellwater.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"

namespace
{
	bool ClickAuditButton(const TSharedRef<SWidget>& Widget, FName Tag)
	{
		if (Widget->GetTag() == Tag && Widget->GetType() == TEXT("SButton"))
		{
			StaticCastSharedRef<SButton>(Widget)->SimulateClick();
			return true;
		}
		auto* Children = Widget->GetChildren();
		for (int32 I = 0; Children && I < Children->Num(); ++I)
		{
			if (ClickAuditButton(Children->GetChildAt(I), Tag)) { return true; }
		}
		return false;
	}

	void AuditKey(FKey Key)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0u, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}

	void FocusOption(int32 Row)
	{
		const FIntPoint Pos = SFellMenu::OptionLocation(Row);
		AuditKey(EKeys::Home);
		for (int32 I = 0; I < Pos.X; ++I) { AuditKey(EKeys::Gamepad_RightShoulder); }
		for (int32 I = 0; I < Pos.Y; ++I) { AuditKey(EKeys::Gamepad_DPad_Down); }
	}

	void MenuStill(const TCHAR* Name)
	{
		const auto Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name);
		FScreenshotRequest::RequestScreenshot(Path, true, false, false, FIntRect(), true);
	}

	bool AuditProfile(const FFellSettings& Saved, const FString& Ini)
	{
		using F = FFellSettings;
		FConfigFile File;
		File.Read(Ini);
		for (auto Index : { F::Distance, F::Upscaler, F::Anisotropy, F::Grain, F::FrameLimit, F::Subtitles, F::SprintMode })
		{
			int32 Actual = -1;
			const auto& Option = Saved.Rows[Index];
			if (!File.GetInt(TEXT("Fellwater.Menu"), Option.Key, Actual) || Actual != Option.Value) { return false; }
		}
		return Saved.Rows[F::Distance].Value == 2 && Saved.Rows[F::Anisotropy].Value == 4
			&& Saved.Rows[F::Grain].Value == 5 && Saved.Rows[F::FrameLimit].Value == 1
			&& !Saved.SubtitlesEnabled() && Saved.UsesSprintToggle() && !Saved.MatchesPreset();
	}
}

void StartGraphicsAudit(AFellwaterWalker& Walker)
{
	const FString Expected = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("GraphicsAudit.ini"));
	const auto* Branch = GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni);
	FString Ini;
	if (!FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Ini) || !Branch
		|| !FPaths::IsSamePath(Ini, Expected) || !FPaths::IsSamePath(Branch->IniPath, Expected))
	{
		UE_LOG(LogTemp, Error, TEXT("GraphicsAudit requires isolated Saved/GraphicsAudit.ini"));
		FPlatformMisc::RequestExit(false);
		return;
	}

	const bool bRestart = FParse::Param(FCommandLine::Get(), TEXT("AuditRestart"));
	if (FParse::Param(FCommandLine::Get(), TEXT("AuditLayout")))
	{
		// Only exercise layout. No quality sweeps, profile writes or combat input.
		FTSTicker::GetCoreTicker().AddTicker(TEXT("FellLayout"), .5f,
			[Step = 0, Ready = 0., Deadline = FPlatformTime::Seconds() + 80.](float) mutable
		{
			const double Now = FPlatformTime::Seconds();
			if (Now > Deadline)
			{
				UE_LOG(LogTemp, Error, TEXT("FellLayout timeout at %d"), Step);
				FPlatformMisc::RequestExit(false);
				return false;
			}
			if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
			auto* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
			auto* Pawn = World ? Cast<AFellwaterWalker>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
			if (!Pawn || !Pawn->bInitializedView || Pawn->Warmup) { return true; }
			const auto Output = FFellSettings::FOutput::Current();
			if (Output.Size != FIntPoint(2560,1440) || Output.Mode != EWindowMode::Windowed)
			{
				UE_LOG(LogTemp, Error, TEXT("FellLayout unexpected display mode"));
				FPlatformMisc::RequestExit(false);
				return false;
			}
			if (Step < 7 && !Pawn->Menu) { return true; }
			switch (Step)
			{
			case 0:
				MenuStill(TEXT("AuditTitle.png"));
				break;
			case 1:
				Pawn->Menu->Activate(SFellMenu::EAction::Settings);
				MenuStill(TEXT("AuditDisplay.png"));
				break;
			case 2:
				FocusOption(FFellSettings::Preset);
				MenuStill(TEXT("AuditQuality.png"));
				break;
			case 3:
				ClickAuditButton(Pawn->Menu.ToSharedRef(), TEXT("Marks/Explore"));
				MenuStill(TEXT("AuditUpscaling.png"));
				break;
			case 4:
				FocusOption(FFellSettings::Grain);
				MenuStill(TEXT("AuditOptics.png"));
				break;
			case 5:
				FocusOption(FFellSettings::ShadowMethod);
				AuditKey(EKeys::End);
				MenuStill(TEXT("AuditLighting.png"));
				break;
			case 6:
				UE_LOG(LogTemp, Display, TEXT("FellLayout page %s, local %s, prompt scale %.3f"),
					*Pawn->Menu->Page->GetCachedGeometry().GetAbsoluteSize().ToString(),
					*Pawn->Menu->Page->GetCachedGeometry().GetLocalSize().ToString(), FellUI::PromptScale(2560,1440));
				AuditKey(EKeys::Escape);
				AuditKey(EKeys::Home);
				AuditKey(EKeys::Gamepad_FaceButton_Bottom);
				break;
			case 7:
				if (!Pawn->Story || !Pawn->Story->InCar()) { return true; }
				if (!Ready) { Ready = Now + 3.2; }
				if (Now < Ready) { return true; }
				MenuStill(TEXT("AuditPrompt.png"));
				break;
			case 8:
				UGameplayStatics::OpenLevel(Pawn, FName(FellLevel::Duel), true, TEXT("quiet?Pad"));
				Ready = 0.;
				break;
			case 9:
				if (!Pawn->bArena) { return true; }
				if (!Ready) { Ready = Now + 1.2; }
				if (Now < Ready) { return true; }
				MenuStill(TEXT("AuditHUD.png"));
				break;
			default:
				UE_LOG(LogTemp, Display, TEXT("FellLayout complete"));
				FPlatformMisc::RequestExit(false);
				return false;
			}
			++Step;
			return true;
		});
		return;
	}
	FTSTicker::GetCoreTicker().AddTicker(TEXT("GraphicsAudit"), .6f,
		[Pawn = MakeWeakObjectPtr(&Walker), Ini, bRestart, Step = 0, Deadline = FPlatformTime::Seconds()+45.](float) mutable
	{
		using F = FFellSettings;
		using Page = SFellMenu::EPage;
		using Action = SFellMenu::EAction;
		if (FPlatformTime::Seconds() > Deadline || !Pawn.IsValid() || !Pawn->Menu)
		{
			UE_LOG(LogTemp, Error, TEXT("GraphicsAudit menu timeout at %d"), Step);
			FPlatformMisc::RequestExit(false);
			return false;
		}
		if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
		const auto Menu = Pawn->Menu;
		const auto& Saved = *Pawn->Settings;
		const auto& Draft = Menu->Draft;
		const auto Open = [&]()
		{
			const int32 Row = Menu->Actions.IndexOfByKey(Action::Settings);
			if (Menu->Current != Page::Home || Row == INDEX_NONE) { return false; }
			AuditKey(EKeys::Home);
			for (int32 I = 0; I < Row; ++I) { AuditKey(EKeys::Down); }
			AuditKey(EKeys::Gamepad_FaceButton_Bottom);
			return Menu->Current == Page::Settings;
		};
		const auto Check = [](bool bOK, const TCHAR* Test)
		{
			if (bOK) { UE_LOG(LogTemp, Display, TEXT("GraphicsAudit menu PASS %s"), Test); }
			else { UE_LOG(LogTemp, Error, TEXT("GraphicsAudit menu FAIL %s"), Test); }
		};
		const auto Output = F::FOutput::Current();
		if (Output.Mode != EWindowMode::Windowed || Output.Size != FIntPoint(2560,1440))
		{
			UE_LOG(LogTemp, Error, TEXT("GraphicsAudit unexpected client %dx%d mode %d"), Output.Size.X, Output.Size.Y, int32(Output.Mode));
			FPlatformMisc::RequestExit(false);
			return false;
		}
		switch (Step++)
		{
		case 0:
			if (!Open()) { Check(false, TEXT("open settings")); Step = 6; break; }
			if (bRestart)
			{
				Check(AuditProfile(Saved, Ini) && AuditProfile(Draft, Ini), TEXT("restart + custom profile"));
				MenuStill(TEXT("AuditDisplay.png"));
				Step = 10;
				break;
			}
			UE_LOG(LogTemp, Display, TEXT("GraphicsAudit menu %s"), *Draft.DisplayStatus().ToString());
			MenuStill(TEXT("AuditDisplay.png"));
			break;
		case 1:
			FocusOption(F::Resolution);
			AuditKey(EKeys::Left);
			UE_LOG(LogTemp, Display, TEXT("GraphicsAudit draft %s"), *Draft.ValueText(F::Resolution).ToString());
			Check(!Draft.SelectedOutput().IsActive(), TEXT("resolution draft"));
			FocusOption(F::WindowMode);
			AuditKey(EKeys::Right);
			Check(Draft.SelectedOutput().Mode != Output.Mode && Output.IsActive(), TEXT("window draft"));
			AuditKey(EKeys::End);
			AuditKey(EKeys::Left);
			AuditKey(EKeys::Enter);
			Check(Draft.SelectedOutput().IsActive(), TEXT("reset draft"));
			FocusOption(F::Subtitles);
			AuditKey(EKeys::Right);
			AuditKey(EKeys::Gamepad_FaceButton_Right);
			Check(Open() && Draft.SubtitlesEnabled() && Draft.SelectedOutput().IsActive(), TEXT("discard"));
			FocusOption(F::Preset);
			AuditKey(EKeys::Gamepad_DPad_Left);
			Check(Draft.MatchesPreset() && Draft.Rows[F::Preset].Value == 2, TEXT("High"));
			MenuStill(TEXT("AuditQuality.png"));
			break;
		case 2:
			FocusOption(F::Anisotropy);
			AuditKey(EKeys::Left);
			FocusOption(F::Grain);
			AuditKey(EKeys::Right);
			FocusOption(F::FrameLimit);
			AuditKey(EKeys::Gamepad_DPad_Right);
			FocusOption(F::Subtitles);
			AuditKey(EKeys::Right);
			FocusOption(F::Upscaler);
			Check(!Draft.MatchesPreset() && Saved.SubtitlesEnabled() && Saved.Rows[F::FrameLimit].Value == 0,
				TEXT("cross-category draft"));
			MenuStill(TEXT("AuditUpscaling.png"));
			break;
		case 3:
			AuditKey(EKeys::Gamepad_FaceButton_Top);
			Check(Menu->Current == Page::Home && AuditProfile(Saved, Ini), TEXT("one apply + disk"));
			break;
		case 4:
			Check(Open() && AuditProfile(Draft, Ini), TEXT("reopen"));
			break;
		case 5:
			FocusOption(F::Grain);
			MenuStill(TEXT("AuditOptics.png"));
			break;
		case 10:
			Check(ClickAuditButton(Menu.ToSharedRef(), TEXT("Marks/Explore")) && Menu->Selected == F::Upscaler,
				TEXT("category click"));
			MenuStill(TEXT("AuditUpscaling.png"));
			break;
		case 11:
			FocusOption(F::Preset);
			MenuStill(TEXT("AuditQuality.png"));
			break;
		case 12:
			FocusOption(F::Grain);
			MenuStill(TEXT("AuditOptics.png"));
			break;
		case 13:
			FocusOption(F::ShadowMethod);
			AuditKey(EKeys::End);
			MenuStill(TEXT("AuditLighting.png"));
			break;
		case 14:
			Check(ClickAuditButton(Menu.ToSharedRef(), TEXT("ApplySettings")) && Menu->Current == Page::Home
				&& AuditProfile(Saved, Ini), TEXT("apply click"));
			if (!Open()) { Step = 6; break; }
			// Exercise the real deadline and discard logic without leaving the 1440p window.
			FocusOption(F::FrameLimit);
			AuditKey(EKeys::Right);
			Menu->PendingOutput = Output;
			Menu->PreviewDisplay();
			break;
		case 15:
			if (Menu->Current == Page::ConfirmDisplay) { --Step; break; }
			Check(Menu->Current == Page::Settings && Menu->Selected == F::Resolution
				&& Draft.Rows[F::FrameLimit].Value != Saved.Rows[F::FrameLimit].Value
				&& AuditProfile(Saved, Ini), TEXT("preview timeout at unchanged resolution"));
			AuditKey(EKeys::Escape);
			break;
		default:
			int32 First = 0;
			const bool bRange = FParse::Value(FCommandLine::Get(), TEXT("AuditStart="), First);
			if (bRestart && !bRange) { FPlatformMisc::RequestExit(false); return false; }
			Pawn->CloseMenu(true);
			if (!FFellAuditRoute::OpenScene(*Pawn, First)) { FPlatformMisc::RequestExit(false); }
			return false;
		}
		return true;
	});
}
#endif
