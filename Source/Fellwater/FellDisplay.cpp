#include "FellSettings.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"
#include "UnrealClient.h"

#if FELL_WITH_NVIDIA
#include "DLSSLibrary.h"
#include "StreamlineLibraryDLSSG.h"
#include "StreamlineLibraryReflex.h"
#endif

#define LOCTEXT_NAMESPACE "FellDisplay"

namespace
{
	constexpr const TCHAR* FSRActive = TEXT("r.FidelityFX.FSR.Enabled");
	constexpr const TCHAR* Interpolation = TEXT("r.FidelityFX.FI.Enabled");

	FViewport* GameViewport()
	{
		return !GIsEditor && GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	}

	FIntPoint PixelSize(const FPlatformRect& Rect)
	{
		return FIntPoint(Rect.Right - Rect.Left, Rect.Bottom - Rect.Top);
	}

#if FELL_WITH_NVIDIA
	constexpr EStreamlineDLSSGMode GenerationModes[] = {
		EStreamlineDLSSGMode::Off, EStreamlineDLSSGMode::Off, EStreamlineDLSSGMode::On2X,
		EStreamlineDLSSGMode::On3X, EStreamlineDLSSGMode::On4X, EStreamlineDLSSGMode::On5X, EStreamlineDLSSGMode::On6X
	};
#endif
}

FFellSettings::FOutput FFellSettings::FOutput::Current()
{
	if (const FViewport* View = GameViewport())
	{
		return {View->GetSizeXY(), View->GetWindowMode(), View->GetCurrentMonitorIndex()};
	}
	return {};
}

bool FFellSettings::FOutput::IsActive() const
{
	const FOutput Actual = Current();
	if (Actual.Mode != Mode || Actual.Monitor != Monitor) { return false; }
	// Leaving exclusive mode can restore a different desktop size.
	if (Mode == EWindowMode::WindowedFullscreen && FSlateApplication::IsInitialized())
	{
		const auto& Screens = FSlateApplication::Get().GetCachedDisplayMetricsByRef().MonitorInfo;
		if (Screens.IsValidIndex(Monitor)) { return Actual.Size == PixelSize(Screens[Monitor].DisplayRect); }
	}
	return Actual.Size == Size;
}

void FFellSettings::FOutput::Request() const
{
	if (!GameViewport() || Size.X <= 0 || Size.Y <= 0) { return; }
	UGameUserSettings* User = GEngine->GetGameUserSettings();
	if (!User) { return; }
	// UE 5.9 auto-confirms windowed resizes in UGameEngine::OnViewportResized.
	// Keep the old preference in memory too, in case the game exits during the preview.
	const FIntPoint Saved = User->GetScreenResolution();
	UGameUserSettings::RequestResolutionChange(Size.X, Size.Y, Mode, false, Monitor);
	IConsoleManager::Get().CallAllConsoleVariableSinks();
	if (User->GetScreenResolution() != Saved)
	{
		User->SetScreenResolution(Saved);
		User->ConfirmVideoMode();
	}
}

void FFellSettings::ReadWindowMode()
{
	// Alt+Enter, dragging a window and launch arguments can override the saved mode.
	if (!GameViewport()) { return; }
	const FOutput Output = FOutput::Current();
	Rows[WindowMode].Value = Output.Mode;
	PreferredSize = Output.Size;
	CollectResolutions();
}

void FFellSettings::CollectResolutions()
{
	Resolutions.Reset();
	const FOutput Actual = FOutput::Current();
	const auto Mode = EWindowMode::ConvertIntToWindowMode(Rows[WindowMode].Value);
	const auto& Metrics = FSlateApplication::Get().GetCachedDisplayMetricsByRef();
	const auto& Screens = Metrics.MonitorInfo;
	const FMonitorInfo* Screen = Screens.IsValidIndex(Actual.Monitor) ? &Screens[Actual.Monitor] : nullptr;
	const FIntPoint Desktop = Screen ? PixelSize(Screen->DisplayRect) : FIntPoint(Metrics.PrimaryDisplayWidth, Metrics.PrimaryDisplayHeight);
	FIntPoint Target = PreferredSize;

	if (Mode != EWindowMode::WindowedFullscreen)
	{
		const bool bWindow = Mode == EWindowMode::Windowed;
		const FIntPoint Work = Screen ? PixelSize(Screen->WorkArea) : Desktop;
		const auto Add = [&](FIntPoint Size)
		{
			if (Size.X <= 0 || Size.Y <= 0) { return; }
			if (bWindow && (Size.X + 16 > Work.X || Size.Y + 40 > Work.Y)) { return; }
			Resolutions.AddUnique(Size);
		};

		FScreenResolutionArray Modes;
		if (Screen) { RHIGetAvailableResolutionsForDisplay(Modes, true, Screen->NativeHandle); }
		else { RHIGetAvailableResolutions(Modes, true); }
		for (const auto& Entry : Modes) { Add(FIntPoint(Entry.Width, Entry.Height)); }
		if (bWindow)
		{
			// Window client sizes do not require exclusive DXGI modes.
			Add(FIntPoint(1280, 720));
			Add(FIntPoint(1600, 900));
			Add(FIntPoint(1920, 1080));
			const float Scale = FMath::Min3(1.f, .75f * Work.X / 1600.f, .75f * Work.Y / 900.f);
			const FIntPoint Default(FMath::RoundToInt(1600 * Scale), FMath::RoundToInt(900 * Scale));
			if (Resolutions.IsEmpty()) { Add(Default); }
			if (Mode != Actual.Mode && (Target.X >= Work.X || Target.Y >= Work.Y)) { Target = Default; }
		}
		// Keep custom launch sizes and manually resized windows exactly as they are.
		if (Mode == Actual.Mode && Actual.Size.X > 0 && Actual.Size.Y > 0) { Resolutions.AddUnique(Actual.Size); }
	}
	if (Resolutions.IsEmpty()) { Resolutions.Add(Desktop); }
	Resolutions.Sort([](FIntPoint A, FIntPoint B) { return A.X == B.X ? A.Y < B.Y : A.X < B.X; });
	FOption& Row = Rows[Resolution];
	Row.Max = Resolutions.Num() - 1;
	Row.Value = 0;
	for (int32 I = 1; I <= Row.Max; ++I)
	{
		if ((Target - Resolutions[I]).SizeSquared() < (Target - Resolutions[Row.Value]).SizeSquared()) { Row.Value = I; }
	}
}

FFellSettings::FOutput FFellSettings::SelectedOutput() const
{
	const int32 Index = Rows[Resolution].Value;
	if (!Resolutions.IsValidIndex(Index)) { return FOutput::Current(); }
	return {Resolutions[Index], EWindowMode::ConvertIntToWindowMode(Rows[WindowMode].Value), FOutput::Current().Monitor};
}

void FFellSettings::SaveDisplay() const
{
	if (!GameViewport()) { return; }
	UGameUserSettings* User = GEngine->GetGameUserSettings();
	if (!User) { return; }

	const FOutput Output = FOutput::Current();
	const auto& Screens = FSlateApplication::Get().GetCachedDisplayMetricsByRef().MonitorInfo;
	if (Screens.IsValidIndex(Output.Monitor)) { User->SetDisplayProperties(Screens[Output.Monitor].ID, Output.Monitor); }
	User->SetScreenResolution(Output.Size);
	User->SetFullscreenMode(Output.Mode);
	User->SetVSyncEnabled(UseVSync());
	if (Output.Mode != EWindowMode::Windowed && User->GetPreferredFullscreenMode() != Output.Mode)
	{
		// Preserve the newly confirmed fullscreen preference for Alt+Enter.
		User->ApplyResolutionSettings(false);
	}
	User->ConfirmVideoMode();
	User->SaveSettings();
}

void FFellSettings::DetectDisplay()
{
	// PIE shares the editor's render settings and viewport. Only take ownership in a game process.
	if (GIsEditor || !GDynamicRHI || GDynamicRHI->GetInterfaceType() != ERHIInterfaceType::D3D12
		|| GMaxRHIFeatureLevel < ERHIFeatureLevel::SM6) { return; }

	bFSR = FModuleManager::Get().IsModuleLoaded(TEXT("FFXFSRTemporalUpscaling"))
		&& FModuleManager::Get().IsModuleLoaded(TEXT("FFXD3D12Backend"));
#if FELL_WITH_NVIDIA
	if (UDLSSLibrary::IsDLSSSupported())
	{
		constexpr UDLSSMode Modes[] = { UDLSSMode::DLAA, UDLSSMode::Quality, UDLSSMode::Balanced,
			UDLSSMode::Performance, UDLSSMode::UltraPerformance };
		FVector2D Size = FVector2D::ZeroVector;
		if (GEngine && GEngine->GameViewport) { GEngine->GameViewport->GetViewportSize(Size); }
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Modes); ++Index)
		{
			bool bSupported, bFixed;
			float Optimal, Min, Max, Sharpness;
			UDLSSLibrary::GetDLSSModeInformation(Modes[Index], Size, bSupported, Optimal, bFixed, Min, Max, Sharpness);
			DLSSScale[Index] = bSupported ? Optimal : 0.f;
		}
	}
	bReflex = UStreamlineLibraryReflex::IsReflexSupported();
	if (bReflex && UStreamlineLibraryDLSSG::IsDLSSGSupported())
	{
		for (int32 Frames = 2; Frames < UE_ARRAY_COUNT(GenerationModes); ++Frames)
		{
			if (!UStreamlineLibraryDLSSG::IsDLSSGModeSupported(GenerationModes[Frames])) { break; }
			MaxDLSSFrames = Frames;
		}
	}
#endif
}

void FFellSettings::RefreshUpscaling()
{
	// DLSS reports supported quality levels and input scale for the current output size.
	DetectDisplay();
	if (!Supports(Upscaler, Rows[Upscaler].Value)) { Rows[Upscaler].Value = Native; }
	if (!Supports(UpscaleQuality, Rows[UpscaleQuality].Value)) { Rows[UpscaleQuality].Value = 1; }
}

bool FFellSettings::Supports(int32 Index, int32 Value) const
{
	if (Index == WindowMode && Value == EWindowMode::Fullscreen)
	{
		const FViewport* View = GameViewport();
		return View && View->IsExclusiveFullscreenSupported();
	}
#if FELL_WITH_NVIDIA
	if (Index == VSync && Value && Rows[FrameGeneration].Value >= 2)
	{
		return UStreamlineLibraryDLSSG::GetDLSSGIsVsyncSupportAvailable();
	}
#endif
	if (Index == Upscaler) { return Value == Native || (Value == DLSS ? DLSSScale[1] > 0 : bFSR); }
	if (Index == UpscaleQuality) { return Rows[Upscaler].Value != DLSS || DLSSScale[Value] > 0; }
	if (Index == Reflex) { return Value == 0 || bReflex; }
	if (Index != FrameGeneration || !Value) { return true; }
	if (Value >= 2) { return Value <= MaxDLSSFrames; }

	// AMD installs its presenter on the first draw. Keep a saved choice through initial loading.
	const auto* Ready = IConsoleManager::Get().FindConsoleVariable(TEXT("r.FidelityFX.FI.PresenterReady"));
	return bFSR && Ready && Ready->GetInt() != 0;
}

bool FFellSettings::UseVSync() const
{
	return Rows[VSync].Value && Supports(VSync, 1);
}

int32 FFellSettings::EffectiveReflex() const
{
	const int32 Minimum = Rows[FrameGeneration].Value >= 2 ? 1 : 0;
	return FMath::Max(Minimum, Rows[Reflex].Value);
}

void FFellSettings::ApplyDisplay() const
{
	const int32 Method = Rows[Upscaler].Value;
	const int32 Quality = Rows[UpscaleQuality].Value;
	// FSR saves and restores screen percentage on its enable edge. Release it before setting DLSS or native scale.
	if (bFSR && Method != FSR) { ApplyCVar(FSRActive, 0); }
#if FELL_WITH_NVIDIA
	if (!GIsEditor && UDLSSLibrary::IsDLSSSupported() && UDLSSLibrary::IsDLSSEnabled() != (Method == DLSS))
	{
		UDLSSLibrary::EnableDLSS(Method == DLSS);
	}
	if (bReflex)
	{
		constexpr EStreamlineReflexMode Modes[] = {
			EStreamlineReflexMode::Off, EStreamlineReflexMode::Enabled, EStreamlineReflexMode::Boost
		};
		UStreamlineLibraryReflex::SetReflexMode(Modes[EffectiveReflex()]);
	}
#endif
	const int32 AA = Rows[AntiAliasing].Value;
	ApplyCVar(TEXT("r.AntiAliasingMethod"), Method != Native || AA == 3 ? 4 : AA);
	if (Method == FSR)
	{
		ApplyCVar(TEXT("r.FidelityFX.FSR.QualityMode"), Quality);
		ApplyCVar(FSRActive, 1);
	}
	else if (auto* Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
	{
		const float Percent = Method == DLSS ? DLSSScale[Quality] : 50.f + 5.f * Rows[RenderScale].Value;
		Scale->Set(Percent, ECVF_SetByGameOverride, TEXT("Fellwater.Menu"));
	}
}

void FFellSettings::SetPlaying(bool bPlaying) const
{
	const int32 Mode = bPlaying ? Rows[FrameGeneration].Value : 0;
	if (bFSR && Mode != 1) { ApplyCVar(Interpolation, 0); }
#if FELL_WITH_NVIDIA
	if (MaxDLSSFrames && UStreamlineLibraryDLSSG::GetDLSSGMode() != GenerationModes[Mode])
	{
		UStreamlineLibraryDLSSG::SetDLSSGMode(GenerationModes[Mode]);
	}
#endif
	if (Mode == 1 && Supports(FrameGeneration, Mode)) { ApplyCVar(Interpolation, 1); }
}

FText FFellSettings::DisplayHint(int32 Index) const
{
	if (Index == Subtitles) { return LOCTEXT("SubtitlesHelp", "Show dialogue as text. Your choice is saved immediately."); }
	if (Index >= Master && Index <= SoundEffects)
	{
		return LOCTEXT("VolumeHelp", "Apply saves the mix. Back restores the previous levels.");
	}
	if (GIsEditor) { return LOCTEXT("Standalone", "Use standalone play for window modes, DLSS, FSR and Reflex."); }
	if (Index == Resolution)
	{
		if (Rows[WindowMode].Value == EWindowMode::WindowedFullscreen)
		{
			return LOCTEXT("DesktopHelp", "Borderless fullscreen uses the desktop resolution. Switch window mode to change it.");
		}
		return LOCTEXT("ResolutionHelp", "Choose the output size. Render scale, DLSS and FSR only change the internal resolution.");
	}
	if (Index == WindowMode)
	{
		return LOCTEXT("WindowHelp", "Apply previews the new display settings. Confirm within 15 seconds to keep them.");
	}
	if (Index == VSync)
	{
		return Supports(VSync, 1)
			? LOCTEXT("SyncHelp", "Sync frames to the display refresh rate to reduce tearing.")
			: LOCTEXT("SyncConflict", "Turning on VSync will turn off DLSS frame generation.");
	}
	if (Index == Reflex && bReflex)
	{
		return Rows[FrameGeneration].Value >= 2
			? LOCTEXT("ReflexRequired", "DLSS frame generation requires Reflex.")
			: LOCTEXT("ReflexHelp", "Reflex reduces input latency. Boost keeps GPU clocks high.");
	}
	if (Index == FrameGeneration)
	{
		if (!Enabled(FrameGeneration)) { return LOCTEXT("NoFG", "Frame generation is unavailable on this display path."); }
		if (!Supports(VSync, 1)) { return LOCTEXT("NoSync", "This DLSS frame generation mode temporarily disables VSync."); }
		return LOCTEXT("FGHelp", "Frame generation pauses in menus and while loading.");
	}
	if (Rows[Upscaler].Value != Native || Index == Upscaler || Index == UpscaleQuality)
	{
		return LOCTEXT("UpscaleHelp", "DLSS and FSR control render scale and anti-aliasing.");
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
