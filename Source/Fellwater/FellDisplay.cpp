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

	FIntPoint MonitorPixels(const FMonitorInfo& Screen, bool bExclusive)
	{
		// Slate's desktop size can be in logical pixels on a scaled Windows desktop.
		FIntPoint Size(Screen.NativeWidth, Screen.NativeHeight);
		if (Size.X <= 0 || Size.Y <= 0) { Size = Screen.MaxResolution; }
		if (bExclusive)
		{
			// An unsupported size makes SceneViewport select the first DXGI mode.
			FScreenResolutionArray Modes;
			RHIGetAvailableResolutionsForDisplay(Modes, true, Screen.NativeHandle);
			const FIntPoint Target = Size;
			int32 Best = MAX_int32;
			for (const FScreenResolutionRHI& Mode : Modes)
			{
				const FIntPoint Candidate(Mode.Width, Mode.Height);
				const int32 Distance = (Target - Candidate).SizeSquared();
				if (Distance < Best) { Size = Candidate; Best = Distance; }
			}
		}
		return Size;
	}

#if FELL_WITH_NVIDIA
	constexpr EStreamlineDLSSGMode GenerationModes[] = {
		EStreamlineDLSSGMode::Off, EStreamlineDLSSGMode::Off, EStreamlineDLSSGMode::On2X,
		EStreamlineDLSSGMode::On3X, EStreamlineDLSSGMode::On4X, EStreamlineDLSSGMode::On5X, EStreamlineDLSSGMode::On6X
	};
#endif
}

void FFellSettings::ReadWindowMode()
{
	// Alt+Enter and launch arguments can override the saved mode.
	if (const FViewport* View = GameViewport()) { Rows[WindowMode].Value = View->GetWindowMode(); }
}

void FFellSettings::SaveDisplay() const
{
	FViewport* View = GameViewport();
	if (!View) { return; }
	UGameUserSettings* User = GEngine->GetGameUserSettings();
	if (!User) { return; }

	const auto Mode = EWindowMode::ConvertIntToWindowMode(Rows[WindowMode].Value);
	const int32 Monitor = View->GetCurrentMonitorIndex();
	const auto& Screens = FSlateApplication::Get().GetCachedDisplayMetricsByRef().MonitorInfo;
	if (Screens.IsValidIndex(Monitor)) { User->SetDisplayProperties(Screens[Monitor].ID, Monitor); }

	FIntPoint Size = View->GetSizeXY();
	const bool bSwitch = Mode != View->GetWindowMode();
	if (bSwitch)
	{
		if (Screens.IsValidIndex(Monitor))
		{
			Size = MonitorPixels(Screens[Monitor], Mode == EWindowMode::Fullscreen);
		}
		if (!Screens.IsValidIndex(Monitor) || Size.X <= 0 || Size.Y <= 0) { Size = User->GetDesktopResolution(); }
		if (Mode == EWindowMode::Windowed)
		{
			// Leave room for the window frame and taskbar on smaller monitors.
			const float Scale = FMath::Min3(1.f, .75f * Size.X / 1600.f, .75f * Size.Y / 900.f);
			Size = FIntPoint(FMath::RoundToInt(1600 * Scale), FMath::RoundToInt(900 * Scale));
		}
	}
	User->SetScreenResolution(Size);
	User->SetFullscreenMode(Mode);
	User->SetVSyncEnabled(UseVSync());
	// The launcher or a developer's -windowed flag should only affect startup.
	if (bSwitch) { User->ApplyResolutionSettings(false); }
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
			if (bSupported) { DLSSScale[Index] = Optimal; }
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
	if (DLSSScale[1] > 0 && UDLSSLibrary::IsDLSSEnabled() != (Method == DLSS))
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
	if (Index == WindowMode)
	{
		return LOCTEXT("WindowHelp", "Choose a window mode, then select Apply to switch.");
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
