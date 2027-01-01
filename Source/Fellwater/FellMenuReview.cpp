#include "FellMenuReview.h"

#include "AssetCompilingManager.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fellwater.h"
#include "FellLevel.h"
#include "FellLoading.h"
#include "FellDialogue.h"
#include "FellMenu.h"
#include "FellSettings.h"
#include "FellSoundscape.h"
#include "FellWight.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Rendering/SlateRenderer.h"
#include "RHIGPUReadback.h"
#include "Slate/SlateViewportProvider.h"
#include "RHIGlobals.h"
#include "Scalability.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

namespace
{
#if !UE_BUILD_SHIPPING
	// Compare a narrow strip of the final SDR image across consecutive presents,
	// including Slate. Only the opt-in bay check also records short game clips.
	struct FFlashCheck
	{
		TUniquePtr<FRHIGPUTextureReadback> Strips[6], Movie[6];
		int32 TravelFrame[UE_ARRAY_COUNT(Strips)]{};
		int32 SinceSelection = -1, Checked = 0, Uncovered = 0;
		int32 Slot = 0, Samples = 0, Skipped = 0, Spikes = 0;
		double Previous = 0., Last = 0.;
		bool bBay = false, bLoading = false, bSky = false, bTurn = false;
		bool SkyFrame[UE_ARRAY_COUNT(Strips)]{};
		enum EClip { None, Load, Turn, Ridge, Count };
		EClip FullFrame[UE_ARRAY_COUNT(Strips)]{};
		int32 FirstRow[UE_ARRAY_COUNT(Strips)]{};
		int32 SkyCount = 0, SkyFlashes = 0, Continuous = 0;
		double NextCapture = 0.;
		TArray<FColor> Clips[Count];
		FString Folder;

		// Keep a short 400x225 record from the game back buffer for visual
		// review in motion. Never force a render flush to obtain a frame.
		void KeepFrame(TArray<FColor>& Sequence, const uint32* Data, int32 Pitch, EPixelFormat Format)
		{
			for (int32 Y = 2; Y < 900; Y += 4)
			{
				for (int32 X = 2; X < 1600; X += 4)
				{
					const uint32 V = Data[Y*Pitch+X];
					if (Format == PF_A2B10G10R10) { Sequence.Emplace((V>>2)&255,(V>>12)&255,(V>>22)&255); }
					else if (Format == PF_B8G8R8A8) { Sequence.Emplace((V>>16)&255,(V>>8)&255,V&255); }
					else { Sequence.Emplace(V&255,(V>>8)&255,(V>>16)&255); }
				}
			}
		}

		void Sample(FRHITexture* Image)
		{
			constexpr int32 Width = 960;
			if (!Image || Image->GetSizeX() < Width || Image->GetSizeY() < 8) { return; }
			const bool TenBit = Image->GetFormat() == PF_A2B10G10R10;
			if (!TenBit && Image->GetFormat() != PF_B8G8R8A8 && Image->GetFormat() != PF_R8G8B8A8) { return; }
			const bool Loading = bLoading, Sky = bSky;
			const EClip Record = Sky ? Ridge : bTurn ? Turn : Loading && Checked < 150 ? Load : None;
			bLoading = bSky = bTurn = false;
			const bool bTravel = bBay ? Loading : SinceSelection >= 0 && SinceSelection < 20;
			const int32 Frame = bTravel ? ++SinceSelection : 0;
			auto& Strip = FullFrame[Slot] ? Movie[Slot] : Strips[Slot];
			if (!Strip) { Strip = MakeUnique<FRHIGPUTextureReadback>(TEXT("FellFlashCheck")); }
			else
			{
				if (!Strip->IsReady()) { ++Skipped; return; }
				int32 Pitch = 0;
				const uint32* Data = static_cast<const uint32*>(Strip->Lock(Pitch));
				if (!Data) { return; }
				// Green has the same byte position in RGBA and BGRA.
				uint32 Sum = 0, Background = 0, Lettering = 0;
				for (int32 X = 0; X < Width; ++X)
				{
					const uint32 Pixel = FullFrame[Slot] ? Data[(FirstRow[Slot]+(X%8))*Pitch + 320+X] : Data[(X % 8)*Pitch+X];
					const uint32 Green = (Pixel >> (TenBit ? 12 : 8)) & 255;
					Sum += Green;
					if (X < 96 || X >= Width - 96) { Background += Green; }
					else if (Green > 40) { ++Lettering; }
				}
				if (FullFrame[Slot]) { KeepFrame(Clips[FullFrame[Slot]],Data,Pitch,Image->GetFormat()); }
				Strip->Unlock();
				const double Value = double(Sum) / Width;
				if (TravelFrame[Slot])
				{
					const double Ink = double(Background) / 192.;
					++Checked;
					if (Ink < 5. || Ink > 25. || Lettering < 5) { ++Uncovered; }
					if (!bBay || Checked == 1)
					{
						UE_LOG(LogTemp, Display, TEXT("LoadingReview: present %02d, background %.1f, heading %u px"),
							TravelFrame[Slot], Ink, Lettering);
					}
				}
				if (SkyFrame[Slot]) { ++SkyCount; ++Continuous; }
				else { Continuous = 0; }
				if (++Samples > 2 && (!bBay || Continuous > 2) && FMath::Abs(Value - Previous) < 3.
					&& FMath::Abs(Last - Value) > 8. && FMath::Abs(Last - Previous) > 8.)
				{
					++Spikes;
					if (Continuous > 2) { ++SkyFlashes; }
					UE_LOG(LogTemp, Display, TEXT("LeafReview: flash at %d (%.1f %.1f %.1f)"), Samples-1, Previous, Last, Value);
				}
				Previous = Last;
				Last = Value;
			}
			auto& Cmd = FRHICommandListImmediate::Get();
			Cmd.Transition(FRHITransitionInfo(Image, ERHIAccess::Unknown, ERHIAccess::CopySrc));
			// Sample through the loading caption, so an empty dark frame cannot pass
			// just because its average matches the background.
			const float Caption = FellLoading::CaptionY(Image->GetSizeX(), Image->GetSizeY());
			const int32 Y = FMath::Clamp(FMath::RoundToInt(Caption)-4, 0, int32(Image->GetSizeY())-8);
			TravelFrame[Slot] = Frame;
			SkyFrame[Slot] = Sky;
			const double Now = FPlatformTime::Seconds();
			FirstRow[Slot] = Sky ? Image->GetSizeY()*6/100 : Y;
			FullFrame[Slot] = Record && Image->GetSizeX() == 1600 && Image->GetSizeY() == 900 &&
				Now >= NextCapture && Clips[Record].Num() < 400*225*60 ? Record : None;
			if (FullFrame[Slot])
			{
				NextCapture = Now + (Record == Turn ? 1./15. : 1./18.);
				// UE readback objects retain the size of their first copy.
				if (!Movie[Slot]) { Movie[Slot] = MakeUnique<FRHIGPUTextureReadback>(TEXT("FellAscent")); }
				Movie[Slot]->EnqueueCopy(Cmd,Image,FIntVector::ZeroValue,0,FIntVector(1600,900,1));
			}
			else
			{
				const int32 Row = FirstRow[Slot];
				Strips[Slot]->EnqueueCopy(Cmd, Image, FIntVector((Image->GetSizeX()-Width)/2,Row,0),0,FIntVector(Width,8,1));
			}
			Slot = (Slot + 1) % UE_ARRAY_COUNT(Strips);
		}
	};
	FDelegateHandle FlashHandle;
	TSharedPtr<FFlashCheck, ESPMode::ThreadSafe> FlashCheck;
#endif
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

	void SelectSetting(int32 Row)
	{
		const FIntPoint Location = SFellMenu::OptionLocation(Row);
		MenuKey(EKeys::Home);
		for (int32 I = 0; I < Location.X; ++I) { MenuKey(EKeys::Gamepad_RightShoulder); }
		for (int32 I = 0; I < Location.Y; ++I) { MenuKey(EKeys::Gamepad_DPad_Down); }
	}

	void AdjustRight(int32 Row)
	{
		SelectSetting(Row);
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

#if !UE_BUILD_SHIPPING
void FinishPictureReview()
{
	FTSTicker::GetCoreTicker().AddTicker(TEXT("PictureMenu"), .5f, [Step = 0](float) mutable
	{
		if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
		switch (Step++)
		{
		case 0:
			MenuKey(EKeys::End);
			MenuKey(EKeys::Gamepad_DPad_Up);
			MenuKey(EKeys::Gamepad_DPad_Up);
			MenuKey(EKeys::Gamepad_FaceButton_Bottom);
			return true;
		case 1:
			MenuShot(TEXT("PictureMenu.png"));
			return true;
		default:
			FPlatformMisc::RequestExit(false);
			return false;
		}
	});
}

#endif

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

#if !UE_BUILD_SHIPPING
void MarkLoadingReview()
{
	if (FlashCheck && FlashCheck->bBay)
	{
		ENQUEUE_RENDER_COMMAND(MarkBayLoad)([Check = FlashCheck](FRHICommandListImmediate&) { Check->bLoading = true; });
	}
}

void MarkTurnReview()
{
	if (FlashCheck && FlashCheck->bBay)
	{
		ENQUEUE_RENDER_COMMAND(MarkTurn)([Check = FlashCheck](FRHICommandListImmediate&) { Check->bTurn = true; });
	}
}

void MarkSkyReview()
{
	if (FlashCheck && FlashCheck->bBay)
	{
		ENQUEUE_RENDER_COMMAND(MarkSky)([Check = FlashCheck](FRHICommandListImmediate&) { Check->bSky = true; });
	}
}

void FinishBayMenuReview()
{
	FTSTicker::GetCoreTicker().AddTicker(TEXT("BayReturn"),1.2f,[](float)
	{
		EndFlashCheck();
		MenuKey(EKeys::End);
		MenuKey(EKeys::Enter);
		return false;
	});
}

void EndFlashCheck()
{
	if (!FlashCheck) { return; }
	FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().Remove(FlashHandle);
	ENQUEUE_RENDER_COMMAND(ReportFlashCheck)([Check = MoveTemp(FlashCheck)](FRHICommandListImmediate&)
	{
		if (Check->bBay)
		{
			UE_LOG(LogTemp,Display,TEXT("BayReview: checked %d loading frames, %d uncovered, %d sky frames, %d spikes, %d skipped, %d motion samples"),
				Check->Checked,Check->Uncovered,Check->SkyCount,Check->SkyFlashes,Check->Skipped,Check->Clips[FFlashCheck::Ridge].Num()/90000);
			const TCHAR* Files[] = {TEXT(""), TEXT("Loading.bgra"), TEXT("Turn.bgra"), TEXT("Ridge.bgra")};
			for (int32 I=1; I<FFlashCheck::Count; ++I)
			{
				const auto& Clip = Check->Clips[I];
				if (Clip.IsEmpty()) { continue; }
				FFileHelper::SaveArrayToFile(MakeArrayView(reinterpret_cast<const uint8*>(Clip.GetData()),
					Clip.Num()*int32(sizeof(FColor))),*(Check->Folder/Files[I]));
			}
			return;
		}
		UE_LOG(LogTemp, Display, TEXT("LeafReview: sampled %d presents, skipped %d, single-frame spikes %d"),
			Check->Samples, Check->Skipped, Check->Spikes);
		UE_LOG(LogTemp, Display, TEXT("LoadingReview: inspected %d/20 transition frames, inconsistent background or missing heading %d"),
			Check->Checked, Check->Uncovered);
	});
}
#endif

void StartMenuReview(AFellwaterWalker& Walker, bool bMoonfall)
{
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(),TEXT("JourneyReview")))
	{
		if (FParse::Param(FCommandLine::Get(),TEXT("BayReview")))
		{
			FlashCheck = MakeShared<FFlashCheck, ESPMode::ThreadSafe>();
			FlashCheck->bBay = true;
			FlashCheck->SinceSelection = 0;
			FlashCheck->Folder = FPaths::ProjectSavedDir()/(FParse::Param(FCommandLine::Get(),TEXT("BayControl")) ?
				TEXT("Screenshots/BayControl") : TEXT("Screenshots/BayReview"));
			const SWindow* GameWindow = Walker.GetWorld()->GetGameViewport()->GetWindow().Get();
			FlashHandle = FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().AddLambda(
				[GameWindow, Check = FlashCheck](SWindow& Window, ISlateViewportProvider& Viewport)
				{
					if (&Window == GameWindow) { Check->Sample(Viewport.GetBackBufferResource()); }
				});
		}
		FString Suffix;
		const bool bMix = FParse::Param(FCommandLine::Get(), TEXT("JourneyMix")) &&
			FParse::Value(FCommandLine::Get(), TEXT("-saveddirsuffix="), Suffix) && Suffix.StartsWith(TEXT("JourneyMix")) &&
			FPaths::ProjectSavedDir().EndsWith(TEXT("Saved_") + Suffix + TEXT("/"));
		FTSTicker::GetCoreTicker().AddTicker(TEXT("JourneyMenu"), 1.25f,
			[Pawn = MakeWeakObjectPtr(&Walker), bMix, Step = 0](float) mutable
		{
			if (bMix && Pawn.IsValid() && Pawn->bAtTitle)
			{
				using F = FFellSettings;
				if (Step == 0)
				{
					MenuKey(EKeys::End);
					MenuKey(EKeys::Gamepad_DPad_Up);
					MenuKey(EKeys::Gamepad_FaceButton_Bottom);
					SelectSetting(F::Music);
					// Different levels expose swapped channels in both the preview and the capture.
					for (int32 Row = F::Music; Row <= F::Radio; ++Row)
					{
						if (Row != F::Music) { MenuKey(EKeys::Gamepad_DPad_Down); }
						for (int32 I = F::Music; I <= Row; ++I) { MenuKey(EKeys::Gamepad_DPad_Left); }
					}
					++Step;
					return true;
				}
				const bool bPreview = Step == 1;
				if (!bPreview) { MenuKey(EKeys::Gamepad_FaceButton_Right); }
				const auto& Mix = *Pawn->Soundscape;
				const float Levels[] = { Mix.MusicVolume(), Mix.VoiceVolume(), Mix.RadioVolume() };
				for (int32 I = 0; I < UE_ARRAY_COUNT(Levels); ++I)
				{
					const auto& Row = Pawn->Settings->Rows[F::Music + I];
					const int32 Expected = FMath::Max(0, Row.Value - (bPreview ? 5 * (I + 1) : 0));
					if (FMath::RoundToInt(Levels[I] * 100.f) != Expected)
					{
						UE_LOG(LogTemp, Warning, TEXT("JourneyMix: %s %s expected %d, got %.0f"),
							bPreview ? TEXT("preview") : TEXT("Back"), Row.Key, Expected, Levels[I] * 100.f);
					}
				}
				if (bPreview) { MenuShot(TEXT("JourneyAudioMenu.png")); ++Step; return true; }
			}
			MenuKey(EKeys::Home);
			MenuKey(EKeys::Enter);
			UE_LOG(LogTemp,Display,TEXT("Journey: selected Start Demo from title"));
			return false;
		});
		return;
	}
	const bool bReviewGrass = FParse::Param(FCommandLine::Get(), TEXT("HearthGrassReview"));
	if (bReviewGrass || FParse::Param(FCommandLine::Get(), TEXT("LeafReview")))
	{
		// Share the menu route without adding GPU readbacks to the grass pass.
		if (!bReviewGrass)
		{
			FlashCheck = MakeShared<FFlashCheck, ESPMode::ThreadSafe>();
			const SWindow* GameWindow = Walker.GetWorld()->GetGameViewport()->GetWindow().Get();
			FlashHandle = FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().AddLambda(
				[GameWindow, Check = FlashCheck](SWindow& Window, ISlateViewportProvider& Viewport)
				{
					if (&Window == GameWindow) { Check->Sample(Viewport.GetBackBufferResource()); }
				});
		}
		// A Slate screenshot forces another draw of the translucent menu
		// into the same frame. Opt in for art reviews, leave timing undisturbed.
		const bool bMenuShots = !bReviewGrass && FParse::Param(FCommandLine::Get(), TEXT("LeafMenuShots"));
		FTSTicker::GetCoreTicker().AddTicker(TEXT("HearthMenu"), .65f, [Step = 0, bMenuShots, bReviewGrass](float) mutable
		{
			if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
			switch (Step++)
			{
			case 0: if (bMenuShots) { MenuShot(TEXT("LeafTitle.png")); } break;
			case 1:
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				MenuKey(EKeys::Down);
				break;
			case 2: MenuKey(EKeys::Down); break;
			case 3: if (bMenuShots) { MenuShot(TEXT("LeafMenu.png")); } break;
			default:
				MenuKey(EKeys::Enter);
				if (bReviewGrass)
				{
					UE_LOG(LogTemp, Display, TEXT("GrassReview: selected Hearth Vale via Free Exploration"));
					return false;
				}
				ENQUEUE_RENDER_COMMAND(MarkLevelSelection)([Check = FlashCheck](FRHICommandListImmediate&)
				{
					Check->SinceSelection = 0;
				});
				UE_LOG(LogTemp, Display, TEXT("LeafReview: selected Hearth Vale via Free Exploration"));
				return false;
			}
			return true;
		});
		return;
	}
#endif
	const bool bGraphics = FParse::Param(FCommandLine::Get(), TEXT("GraphicsReview"));
	const bool bDisplay = FParse::Param(FCommandLine::Get(), TEXT("DisplayReview"));
	const bool bSubtitles = FParse::Param(FCommandLine::Get(), TEXT("SubtitleReview"));
	if (bGraphics || bDisplay || bSubtitles)
	{
		FString Ini;
		const FString Expected = bSubtitles ? TEXT("SubtitleReview.ini") : bDisplay ? TEXT("TurnReview.ini") : TEXT("GraphicsReview.ini");
		const auto* Branch = GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni);
		if (!FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Ini)
			|| FPaths::GetCleanFilename(Ini) != Expected || !Branch || !FPaths::IsSamePath(Ini, Branch->IniPath))
		{
			UE_LOG(LogTemp, Error, TEXT("Menu tests require an isolated %s"), *Expected);
			FPlatformMisc::RequestExit(false);
			return;
		}
	}
	if (bDisplay)
	{
		FTSTicker::GetCoreTicker().AddTicker(TEXT("DisplayReview"), .75f,
			[Pawn = MakeWeakObjectPtr(&Walker), Step = 0, RollbackAt = 0.](float) mutable
		{
			if (!Pawn.IsValid()) { return false; }
			if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
			using F = FFellSettings;
			const bool bTurns = FParse::Param(FCommandLine::Get(), TEXT("TurnReview"));
			const FIntPoint Start(1600,900), Small(1280,720);
			const auto Actual = F::FOutput::Current();
			const auto Fail = [&](const TCHAR* Reason)
			{
				UE_LOG(LogTemp, Error, TEXT("DisplayReview: step %d, %s, actual %s %dx%d"),
					Step, Reason, LexToString(Actual.Mode), Actual.Size.X, Actual.Size.Y);
				FPlatformMisc::RequestExit(false);
				return false;
			};
			if (Actual.Mode != EWindowMode::Windowed) { return Fail(TEXT("expected Windowed")); }
			const auto Saved = [](FIntPoint Expected)
			{
				const auto* Branch = GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni);
				if (!Branch) { return false; }
				FConfigFile File;
				File.Read(Branch->IniPath);
				const TCHAR* Section = TEXT("/Script/Engine.GameUserSettings");
				int32 X, Y, Mode;
				return File.GetInt(Section, TEXT("ResolutionSizeX"), X) && File.GetInt(Section, TEXT("ResolutionSizeY"), Y)
					&& File.GetInt(Section, TEXT("FullscreenMode"), Mode) && Mode == EWindowMode::Windowed
					&& FIntPoint(X, Y) == Expected;
			};
			const auto SelectSize = [&](FIntPoint Target)
			{
				F Options = *Pawn->Settings;
				Options.ReadWindowMode();
				SelectSetting(F::Resolution);
				for (int32 I = 0; I <= Options.Rows[F::Resolution].Max; ++I)
				{
					if (Options.SelectedOutput().Size == Target) { return true; }
					Options.Adjust(F::Resolution, 1);
					MenuKey(EKeys::Gamepad_DPad_Right);
				}
				return false;
			};
			const auto Apply = [] { MenuKey(EKeys::Gamepad_FaceButton_Top); };
			switch (Step)
			{
			case 0:
				if (Actual.Size != Start) { return Fail(TEXT("start at 1600x900")); }
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				if (bTurns)
				{
					MenuKey(EKeys::End);
					MenuKey(EKeys::Left);
					MenuKey(EKeys::Enter);
					AdjustRight(F::Upscaler);
					AdjustRight(F::FrameGeneration);
					AdjustRight(F::Reflex);
				}
				if (!SelectSize(Small)) { return Fail(TEXT("1280x720 missing")); }
				break;
			case 1: MenuShot(TEXT("DisplaySettings.png")); break;
			case 2: Apply(); break;
			case 3:
				if (Actual.Size != Small || Saved(Small)) { return Fail(TEXT("expected unsaved preview")); }
				MenuShot(TEXT("DisplayConfirm.png"));
				break;
			case 4:
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Gamepad_FaceButton_Bottom);
				if (!Saved(Small)) { return Fail(TEXT("Keep Changes did not save")); }
				UE_LOG(LogTemp, Display, TEXT("DisplayReview: confirmed 1280x720 with gamepad"));
				MenuKey(EKeys::Enter);
				if (!SelectSize(Start)) { return Fail(TEXT("1600x900 missing")); }
				Apply();
				RollbackAt = FPlatformTime::Seconds() + 15.5;
				break;
			case 5:
				if (Actual.Size != Start || !Saved(Small)) { return Fail(TEXT("preview changed saved settings")); }
				break;
			case 6:
				if (FPlatformTime::Seconds() < RollbackAt) { return true; }
				if (Actual.Size != Small || !Saved(Small)) { return Fail(TEXT("timeout did not restore 1280x720")); }
				UE_LOG(LogTemp, Display, TEXT("DisplayReview: timeout restored 1280x720"));
				if (!SelectSize(Start)) { return Fail(TEXT("cannot restore initial size")); }
				Apply();
				break;
			default:
				if (Actual.Size != Start) { return Fail(TEXT("restore failed")); }
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Enter);
				if (!Saved(Start)) { return Fail(TEXT("1600x900 not saved")); }
				UE_LOG(LogTemp, Display, TEXT("DisplayReview: confirmed 1600x900 with keyboard"));
				if (bTurns || FParse::Param(FCommandLine::Get(), TEXT("WindupReview")))
				{
					MenuKey(EKeys::Home);
					MenuKey(EKeys::Down);
					MenuKey(EKeys::Enter);
					MenuKey(EKeys::Enter);
				}
				else { FPlatformMisc::RequestExit(false); }
				return false;
			}
			++Step;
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
	const bool bStillreach = FParse::Param(FCommandLine::Get(), TEXT("StillreachMenuReview"));
	if (bStillreach || FParse::Param(FCommandLine::Get(), TEXT("BlackwaterReview")))
	{
		TWeakPtr<SFellMenu> Title = Walker.Menu;
		TWeakObjectPtr<UGameViewportClient> Viewport = Walker.GetWorld()->GetGameViewport();
		FTSTicker::GetCoreTicker().AddTicker(TEXT("ExplorationMenu"), .8f, [Step = 0, Title, Viewport, bStillreach, bCaptured = false](float) mutable
		{
			if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
			if (bCaptured) { FPlatformMisc::RequestExit(false); return false; }
			switch (Step++)
			{
			case 0:
			{
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				// Optional locations change the distance from the end of the list.
				const auto Menu = Title.Pin();
				const auto Place = bStillreach ? SFellMenu::EAction::Stillreach : SFellMenu::EAction::Blackwater;
				const int32 Row = Menu ? Menu->Actions.IndexOfByKey(Place) : INDEX_NONE;
				if (Row == INDEX_NONE)
				{
					UE_LOG(LogTemp, Error, TEXT("ExplorationMenu: destination missing"));
					FPlatformMisc::RequestExit(false);
					return false;
				}
				for (int32 I = 0; I < Row; ++I) { MenuKey(bStillreach ? EKeys::Gamepad_DPad_Down : EKeys::Down); }
				return true;
			}
			case 1:
				MenuShot(bStillreach ? TEXT("Stillreach/Menu.png") : TEXT("BlackwaterMenu.png"));
				return true;
			case 2:
				MenuKey(bStillreach ? EKeys::Gamepad_FaceButton_Bottom : EKeys::Enter);
				if (bStillreach) { return true; }
				UE_LOG(LogTemp, Display, TEXT("BlackwaterReview: selected Blackwater Wood via Free Exploration"));
				return false;
			}
			UWorld* World = Viewport.IsValid() ? Viewport->GetWorld() : nullptr;
			const auto* Player = World ? World->GetFirstPlayerController() : nullptr;
			const auto* Pawn = Player ? Cast<AFellwaterWalker>(Player->GetPawn()) : nullptr;
			const bool bReady = Pawn && Pawn->bStillreach && Pawn->bInitializedView
				&& !Pawn->Warmup && !Pawn->FramesBeforeInterpolation;
			if (!bReady && Step < 40) { return true; }
			if (bReady && World->URL.HasOption(TEXT("Pad")) && !World->URL.HasOption(TEXT("FromPortal"))
				&& !World->URL.HasOption(TEXT("Story")) && !World->IsPaused())
			{
				UE_LOG(LogTemp, Display, TEXT("StillreachMenuReview: direct entry with gamepad confirmed"));
				MenuShot(TEXT("Stillreach/Arrival.png"));
				bCaptured = true;
				return true;
			}
			UE_LOG(LogTemp, Error, TEXT("StillreachMenuReview: check destination and travel options"));
			FPlatformMisc::RequestExit(false);
			return false;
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
		 bReleaseTab = false, bMoonfall, Interface, bGraphics, bSubtitles, FirstPresent = uint64(0)](float) mutable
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
#if !UE_BUILD_SHIPPING
		if (bSubtitles)
		{
			const auto OpenSubtitles = [](bool bPaused)
			{
				MenuKey(EKeys::End);
				MenuKey(EKeys::Gamepad_DPad_Up);
				if (bPaused) { MenuKey(EKeys::Gamepad_DPad_Up); }
				MenuKey(EKeys::Gamepad_FaceButton_Bottom);
				SelectSetting(FFellSettings::Subtitles);
			};
			const auto SavedChoice = [&](bool Enabled)
			{
				FString Contents;
				const auto* Branch = GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni);
				return Pawn->Settings->SubtitlesEnabled() == Enabled && Branch &&
					FFileHelper::LoadFileToString(Contents, *Branch->IniPath) &&
					Contents.Contains(Enabled ? TEXT("Subtitles=1") : TEXT("Subtitles=0"));
			};
			auto* Dialogue = World->GetSubsystem<UFellDialogue>();
			const float Position = Dialogue->ReviewPosition();
			const auto DrawKey = [Player](bool Down)
			{
				Player->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), EKeys::R,
					Down ? IE_Pressed : IE_Released, Down ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
			};
			switch (Step)
			{
			case 0:
				if (!Pawn->Settings->SubtitlesEnabled()) { return Fail(TEXT("expected fresh subtitle settings")); }
				OpenSubtitles(false);
				MenuKey(EKeys::Gamepad_DPad_Right);
				break;
			case 1:
				if (!Pawn->Settings->SubtitlesEnabled()) { return Fail(TEXT("subtitles changed before Apply")); }
				MenuShot(TEXT("SubtitleOffMenu.png"));
				break;
			case 2:
				MenuKey(EKeys::Gamepad_FaceButton_Top);
				if (!SavedChoice(false)) { return Fail(TEXT("subtitles off not saved")); }
				MenuKey(EKeys::Home);
				MenuKey(EKeys::Down);
				MenuKey(EKeys::Enter);
				MenuKey(EKeys::Enter);
				break;
			case 3:
				if (Pawn->Warmup || Pawn->Menu || Pawn->bAtTitle) { return true; }
				if (World->IsPaused() || Pawn->IsHidden() || Pawn->Story) { return Fail(TEXT("expected valley")); }
				DrawKey(true);
				break;
			case 4:
				DrawKey(false);
				Player->ConsoleCommand(TEXT("Fell.Dialogue demo"));
				break;
			case 5:
				if (Position <= 0.f || !SavedChoice(false)) { return Fail(TEXT("expected playback with subtitles off")); }
				UE_LOG(LogTemp, Display, TEXT("SubtitleReview: off, playing at %.3fs"), Position);
				MenuShot(TEXT("SubtitleOff.png"));
				break;
			case 6: Tab(true); break;
			case 7:
				if (!World->IsPaused() || Position <= 0.f) { return Fail(TEXT("expected paused audio")); }
				Sample = Position;
				OpenSubtitles(true);
				break;
			case 8:
				if (!FMath::IsNearlyEqual(double(Position), Sample, .05)) { return Fail(TEXT("audio advanced during pause")); }
				UE_LOG(LogTemp, Display, TEXT("SubtitleReview: paused at %.3fs, still %.3fs"), Sample, Position);
				MenuKey(EKeys::Gamepad_FaceButton_Bottom);
				break;
			case 9:
				if (!SavedChoice(false)) { return Fail(TEXT("paused subtitle edit saved before Apply")); }
				MenuShot(TEXT("SubtitleOnMenu.png"));
				break;
			case 10:
				MenuKey(EKeys::Gamepad_FaceButton_Top);
				if (!SavedChoice(true)) { return Fail(TEXT("subtitles on not saved")); }
				MenuKey(EKeys::Gamepad_FaceButton_Right);
				break;
			case 11:
				if (World->IsPaused() || Position <= Sample || !SavedChoice(true)) { return Fail(TEXT("resume")); }
				UE_LOG(LogTemp, Display, TEXT("SubtitleReview: on, resumed at %.3fs"), Position);
				MenuShot(TEXT("SubtitleOn.png"));
				break;
			case 12:
				if (Position >= 0.f) { return true; }
				MenuShot(TEXT("SubtitleEnded.png"));
				break;
			case 13: Player->ConsoleCommand(TEXT("Fell.Dialogue MissingReviewClip")); break;
			case 14:
				if (Position >= 0.f) { return Fail(TEXT("unexpected cue after failed playback")); }
				MenuShot(TEXT("SubtitleMissing.png"));
				break;
			default:
				UE_LOG(LogTemp, Display, TEXT("SubtitleReview: complete, finished and missing recordings clear"));
				FPlatformMisc::RequestExit(false);
				return false;
			}
			++Step;
			return true;
		}
#endif
		if (bGraphics)
		{
			const auto Defaults = [] { MenuKey(EKeys::End); MenuKey(EKeys::Left); MenuKey(EKeys::Enter); };
			const auto Apply = [] { MenuKey(EKeys::Gamepad_FaceButton_Top); };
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
			SelectSetting(FFellSettings::Preset);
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
				MenuKey(EKeys::Gamepad_FaceButton_Top);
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
