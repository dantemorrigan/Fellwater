#include "Fellwater.h"

#if !UE_BUILD_SHIPPING
#include "Containers/Ticker.h"
#include "FellLevel.h"
#include "FellMenu.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	bool CalibrationFailure(const TCHAR* Reason)
	{
		UE_LOG(LogTemp, Error, TEXT("CalibrationReview: %s"), Reason);
		FPlatformMisc::RequestExit(false);
		return false;
	}

	void CalibrationKey(FKey Key)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0u, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
	}

	void CalibrationShot(const TCHAR* Name)
	{
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name);
		FScreenshotRequest::RequestScreenshot(Path, true, false, false, FIntRect(), true);
	}

	void AdjustCalibration()
	{
		CalibrationKey(EKeys::Home);
		for (int32 I = 0; I < 3; ++I) { CalibrationKey(EKeys::Right); }
		CalibrationKey(EKeys::Down);
		CalibrationKey(EKeys::Left);
		CalibrationKey(EKeys::Left);
		CalibrationKey(EKeys::Down);
		for (int32 I = 0; I < 3; ++I) { CalibrationKey(EKeys::Right); }
	}

	bool CalibrationMatches(const FFellCalibration& Value)
	{
		return Value.Black == 3 && Value.White == -2 && Value.Gamma == 235;
	}

	bool SavedCalibrationMatches(const FString& Path)
	{
		FConfigFile File;
		File.Read(Path);
		const TCHAR* Section = TEXT("Fellwater.ImageCalibration");
		FFellCalibration Value;
		return File.GetInt(Section, TEXT("Black"), Value.Black) && File.GetInt(Section, TEXT("White"), Value.White)
			&& File.GetInt(Section, TEXT("Gamma"), Value.Gamma) && File.GetBool(Section, TEXT("Complete"), Value.bComplete)
			&& Value.bComplete && CalibrationMatches(Value);
	}
}

void StartCalibrationReview(AFellwaterWalker& Walker)
{
	const FString Expected = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("CalibrationReview.ini"));
	const auto* Branch = GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni);
	FString Ini;
	if (!FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Ini) || !Branch
		|| !FPaths::IsSamePath(Ini, Expected) || !FPaths::IsSamePath(Branch->IniPath, Expected))
	{
		CalibrationFailure(TEXT("Use an isolated Saved/CalibrationReview.ini"));
		return;
	}

	// The core ticker survives travel. The reopened title supplies the new pawn.
	static TWeakObjectPtr<AFellwaterWalker> Pawn;
	static bool bReloading = false;
	Pawn = &Walker;
	if (bReloading) { bReloading = false; return; }
	FTSTicker::GetCoreTicker().AddTicker(TEXT("CalibrationReview"), .55f,
		[Ini, Step = 0, Deadline = FPlatformTime::Seconds() + 90.](float) mutable
	{
		if (FPlatformTime::Seconds() > Deadline) { return CalibrationFailure(TEXT("Timeout during capture or title reload")); }
		if (bReloading || FScreenshotRequest::IsScreenshotRequested()) { return true; }
		if (!Pawn.IsValid() || !Pawn->Menu || !Pawn->Settings) { return CalibrationFailure(TEXT("Missing title menu")); }
		const auto Menu = Pawn->Menu;
		if (!Menu->HasKeyboardFocus()) { return CalibrationFailure(TEXT("Menu lost keyboard focus")); }
		using Page = SFellMenu::EPage;
		const auto& Draft = Menu->Draft.Calibration;
		const auto& Saved = Pawn->Settings->Calibration;
		const FKey Accept = EKeys::Gamepad_FaceButton_Bottom;
		const FKey Back = EKeys::Gamepad_FaceButton_Right;
		switch (Step++)
		{
		case 0:
			if (Menu->Current != Page::Calibration || Saved.bComplete) { return CalibrationFailure(TEXT("Expected first launch")); }
			CalibrationKey(Back);
			if (Menu->Current != Page::Calibration) { return CalibrationFailure(TEXT("Back skipped calibration")); }
			CalibrationShot(TEXT("CalibrationDefault.png"));
			break;
		case 1:
			AdjustCalibration();
			if (!CalibrationMatches(Draft)) { return CalibrationFailure(TEXT("Pattern adjustments failed")); }
			CalibrationShot(TEXT("CalibrationAdjusted.png"));
			break;
		case 2:
			CalibrationKey(EKeys::Down);
			CalibrationKey(Accept);
			if (Menu->Current != Page::Preview) { return CalibrationFailure(TEXT("Preview did not open")); }
			CalibrationShot(TEXT("CalibrationPreview.png"));
			break;
		case 3:
			CalibrationKey(Back);
			if (Menu->Current != Page::Calibration || !CalibrationMatches(Draft)) { return CalibrationFailure(TEXT("Preview lost edits")); }
			CalibrationKey(EKeys::End);
			CalibrationKey(EKeys::Up);
			CalibrationKey(Accept);
			if (Draft.Black || Draft.White || Draft.Gamma != 220) { return CalibrationFailure(TEXT("Reset failed")); }
			AdjustCalibration();
			CalibrationKey(EKeys::End);
			CalibrationKey(Accept);
			if (Menu->Current != Page::Home || !Saved.bComplete || !CalibrationMatches(Saved) || !SavedCalibrationMatches(Ini))
			{
				return CalibrationFailure(TEXT("Continue did not persist 3, -2, 235"));
			}
			bReloading = true;
			UGameplayStatics::OpenLevel(Pawn.Get(), FName(FellLevel::Valley));
			break;
		case 4:
		{
			if (Menu->Current != Page::Home || !Saved.bComplete || !CalibrationMatches(Saved))
			{
				return CalibrationFailure(TEXT("Title reload did not restore calibration"));
			}
			const int32 SettingsRow = Menu->Actions.IndexOfByKey(SFellMenu::EAction::Settings);
			CalibrationKey(EKeys::Home);
			for (int32 I = 0; I < SettingsRow; ++I) { CalibrationKey(EKeys::Down); }
			if (SettingsRow == INDEX_NONE || Menu->Selected != SettingsRow) { return CalibrationFailure(TEXT("Settings not selected")); }
			CalibrationKey(Accept);
			if (Menu->Current != Page::Settings) { return CalibrationFailure(TEXT("Settings did not open")); }
			const FIntPoint Location = SFellMenu::OptionLocation(FFellSettings::ImageCalibration);
			CalibrationKey(EKeys::Home);
			for (int32 I = 0; I < Location.X; ++I) { CalibrationKey(EKeys::Gamepad_RightShoulder); }
			for (int32 I = 0; I < Location.Y; ++I) { CalibrationKey(EKeys::Gamepad_DPad_Down); }
			CalibrationKey(Accept);
			if (Menu->Current != Page::Calibration || !CalibrationMatches(Draft)) { return CalibrationFailure(TEXT("Reopen failed")); }
			CalibrationKey(EKeys::Home);
			CalibrationKey(EKeys::Left);
			if (Draft.Black != 2) { return CalibrationFailure(TEXT("Second edit failed")); }
			CalibrationKey(EKeys::End);
			CalibrationKey(Accept);
			if (Menu->Current != Page::Settings || Draft.Black != 2 || !CalibrationMatches(Saved) || !SavedCalibrationMatches(Ini))
			{
				return CalibrationFailure(TEXT("Calibration did not stay staged until Apply"));
			}
			CalibrationKey(Accept);
			CalibrationKey(EKeys::Home);
			CalibrationKey(EKeys::Left);
			if (Menu->Current != Page::Calibration || Draft.Black != 1) { return CalibrationFailure(TEXT("Staged edit lost")); }
			CalibrationKey(Back);
			if (Menu->Current != Page::Settings || Draft.Black != 2) { return CalibrationFailure(TEXT("Back lost prior draft")); }
			CalibrationKey(Back);
			if (Menu->Current != Page::Home || !CalibrationMatches(Saved) || !SavedCalibrationMatches(Ini))
			{
				return CalibrationFailure(TEXT("Discard did not preserve the confirmed calibration"));
			}
			UE_LOG(LogTemp, Display, TEXT("CalibrationReview: passed first launch, preview, reset, save, title reload, staging and discard"));
			UGameplayStatics::OpenLevel(Pawn.Get(), FName(FellLevel::Valley), true, TEXT("PicturePair"));
			return false;
		}
		}
		return true;
	});
}
#endif
