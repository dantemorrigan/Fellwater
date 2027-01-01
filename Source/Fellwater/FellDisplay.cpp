#include "FellSettings.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Modules/ModuleManager.h"
#include "Scalability.h"
#include "SceneUtils.h"
#include "UnrealClient.h"
#include "UObject/UnrealType.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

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

	// SaveSettings() would flush the entire branch and confirm the preview
	// before the menu has committed. Stage only the display fields we own.
	Scalability::SaveState(GGameUserSettingsIni);
	const FString Section = User->GetClass()->GetPathName();
	auto SetNumber = [&Section](const TCHAR* Key, int32 Value)
	{
		GConfig->SetInt(*Section, Key, Value, GGameUserSettingsIni);
	};
	// A new profile needs the engine's validated version or UE resets it at startup.
	if (const auto* Version = FindFProperty<FUInt32Property>(User->GetClass(), TEXT("Version")))
	{
		SetNumber(TEXT("Version"), Version->GetPropertyValue_InContainer(User));
	}
	const FOutput Output = FOutput::Current();
	const auto& Screens = FSlateApplication::Get().GetCachedDisplayMetricsByRef().MonitorInfo;
	if (Screens.IsValidIndex(Output.Monitor))
	{
		const auto& ID = Screens[Output.Monitor].ID;
		GConfig->SetString(*Section, TEXT("DisplayID"), *ID, GGameUserSettingsIni);
		GConfig->SetString(*Section, TEXT("LastUserConfirmedDisplayID"), *ID, GGameUserSettingsIni);
		SetNumber(TEXT("DisplayIndex"), Output.Monitor);
		SetNumber(TEXT("LastUserConfirmedDisplayIndex"), Output.Monitor);
	}
	SetNumber(TEXT("ResolutionSizeX"), Output.Size.X);
	SetNumber(TEXT("ResolutionSizeY"), Output.Size.Y);
	SetNumber(TEXT("LastUserConfirmedResolutionSizeX"), Output.Size.X);
	SetNumber(TEXT("LastUserConfirmedResolutionSizeY"), Output.Size.Y);
	SetNumber(TEXT("FullscreenMode"), Output.Mode);
	SetNumber(TEXT("LastConfirmedFullscreenMode"), Output.Mode);
	if (Output.Mode != EWindowMode::Windowed) { SetNumber(TEXT("PreferredFullscreenMode"), Output.Mode); }
	GConfig->SetBool(*Section, TEXT("bUseVSync"), UseVSync(), GGameUserSettingsIni);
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
	if (Index == AntiAliasing) { return Value == 4 ? bSMAA : Value != 3 || bTSR; }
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
	constexpr EAntiAliasingMethod NativeAA[] = { AAM_None, AAM_FXAA, AAM_TemporalAA, AAM_TSR, AAM_SMAA };
	// A registered third-party upscaler replaces the engine's temporal pass.
	const auto AA = Method == Native ? NativeAA[Rows[AntiAliasing].Value] : AAM_TSR;
	ApplyCVar(TEXT("r.AntiAliasingMethod"), AA);
	if (bFSR)
	{
		ApplyFloat(TEXT("r.FidelityFX.FSR.Sharpness"), Method == FSR ? Rows[FSRSharpness].Value * .01f : 0.f);
	}
	// DLSS no longer has a sharpening control. Tone mapping runs after upscaling and before the HUD.
	float Sharpen = AA == AAM_TSR ? .05f : .20f;
	if (Method == DLSS) { Sharpen = Rows[DLSSSharpness].Value * .01f; }
	if (Method == FSR) { Sharpen = 0.f; }
	ApplyFloat(TEXT("r.Tonemapper.Sharpen"), Sharpen);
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

FText FFellSettings::DisplayStatus() const
{
	const FViewport* View = GameViewport();
	if (!View) { return LOCTEXT("EditorOutput", "Editor viewport"); }
	const FText Range = View->GetSceneHDREnabled() ? LOCTEXT("ActiveHDR", "HDR active") : LOCTEXT("ActiveSDR", "SDR");
#if PLATFORM_WINDOWS
	// Read the active display mode, not the highest supported refresh rate.
	const auto& Screens = FSlateApplication::Get().GetCachedDisplayMetricsByRef().MonitorInfo;
	const int32 Index = View->GetCurrentMonitorIndex();
	const HMONITOR Monitor = Screens.IsValidIndex(Index) ? static_cast<HMONITOR>(Screens[Index].NativeHandle) : nullptr;
	if (Monitor)
	{
		MONITORINFOEXW Info{};
		Info.cbSize = sizeof(Info);
		DEVMODEW Mode{};
		Mode.dmSize = sizeof(Mode);
		if (::GetMonitorInfoW(Monitor, &Info) && ::EnumDisplaySettingsW(Info.szDevice, ENUM_CURRENT_SETTINGS, &Mode)
			&& Mode.dmDisplayFrequency > 1)
		{
			return FText::Format(LOCTEXT("MonitorOutput", "{0} Hz  ·  {1}"), int32(Mode.dmDisplayFrequency), Range);
		}
	}
#endif
	return Range;
}

FText FFellSettings::DisplayHint(int32 Index) const
{
	switch (Index)
	{
	case Preset: return LOCTEXT("PresetHelp", "Set graphics, camera effects and upscaling together. Ultra uses the most GPU time.");
	case Distance: return LOCTEXT("DistanceHelp", "Draw trees and objects farther away. Higher levels increase CPU and GPU load.");
	case Textures: return LOCTEXT("TextureHelp", "Higher levels keep sharper textures in video memory. Lower this if textures load slowly.");
	case Shadows: return LOCTEXT("ShadowHelp", "More detailed shadows cost GPU time. Off also disables ray-traced shadows.");
	case Effects: return LOCTEXT("EffectsHelp", "Adjust fog, reflections and particle detail. Lower this for smoother play in dense fog.");
	case PostProcess: return LOCTEXT("PostHelp", "Adjust screen effects such as ambient occlusion. Individual lens controls still apply.");
	case RayShadows:
		if (!bRayCapable) { return LOCTEXT("NoRayHelp", "Ray-traced shadows require a compatible GPU and renderer."); }
		return Enabled(Index)
			? LOCTEXT("RayHelp", "Trace shadows for more accurate contact and soft edges. High GPU cost in forests.")
			: LOCTEXT("RayLocked", "Turn on shadows to enable ray tracing.");
	case RenderScale: return Enabled(Index)
		? LOCTEXT("ScaleHelp", "Lower the internal resolution to save GPU time. The interface stays at output resolution.")
		: LOCTEXT("ScaleLocked", "Turn off upscaling to adjust render scale manually.");
	case Diffusion: return LOCTEXT("LensHelp", "Blend nearby pixels to soften fine detail. Off keeps edges crisp and skips the lens pass.");
	case Bloom: return LOCTEXT("BloomHelp", "Adjust the glow around bright lights. Set to zero to skip bloom.");
	case Grain: return LOCTEXT("GrainHelp", "Add fine film texture, strongest in shadows. Zero gives a cleaner image.");
	case Aberration: return LOCTEXT("FringeHelp", "Add subtle colour separation near the screen edges.");
	case MotionBlur: return LOCTEXT("BlurHelp", "Soften fast movement. Off keeps the scene sharper while turning.");
	case FrameLimit: return LOCTEXT("CapHelp", "Limit rendered frames per second to reduce GPU load and power use.");
	case SprintMode: return LOCTEXT("SprintHelp", "Hold to sprint while pressed, or toggle sprint with each press.");
	}
	if (Index == ImageCalibration)
	{
		return Enabled(Index)
			? LOCTEXT("CalibrateHint", "Preview black level, white level and gamma. Apply saves the result with the other settings.")
			: LOCTEXT("SDRHint", "Image calibration is available with standard SDR output only.");
	}
	if (Index == Subtitles) { return LOCTEXT("SubtitlesHelp", "Show spoken dialogue as text. Apply saves your choice."); }
	if (Index >= Master && Index <= SoundEffects)
	{
		switch (Index)
		{
		case Master: return LOCTEXT("MasterHelp", "Adjust all game audio together. Back restores the previous mix.");
		case Music: return LOCTEXT("MusicHelp", "Adjust the soundtrack independently of the car radio.");
		case Voice: return LOCTEXT("VoiceHelp", "Adjust spoken dialogue. Raise this if voices are hard to hear.");
		case Radio: return LOCTEXT("RadioHelp", "Adjust the radio inside the car.");
		case Ambience: return LOCTEXT("AmbienceHelp", "Adjust environmental sounds such as wind and water.");
		default: return LOCTEXT("EffectsVolumeHelp", "Adjust sounds such as footsteps, impacts and doors.");
		}
	}
	if (Index == AntiAliasing)
	{
		return Rows[Upscaler].Value == Native
			? LOCTEXT("NativeAAHelp", "FXAA is fast. TSR costs more and stabilises fine detail. MSAA requires forward shading.")
			: LOCTEXT("TemporalAAHelp", "Turn off upscaling to choose anti-aliasing. MSAA is unavailable with deferred shading.");
	}
	if (Index == ShadowMethod)
	{
		if (!bVirtualShadows) { return LOCTEXT("NoVirtual", "Virtual shadow maps are unavailable on this renderer."); }
		return Enabled(ShadowMethod)
			? LOCTEXT("ShadowMethodHelp", "Virtual shadow maps can reveal finer detail but may cost more GPU time in dense foliage.")
			: LOCTEXT("ShadowMethodLocked", "Enable shadows and turn off ray-traced shadows to choose a shadow map method.");
	}
	if (Index == Anisotropy) { return LOCTEXT("AFHelp", "Auto follows texture quality. Higher levels keep surfaces clear at shallow angles."); }
	if (Index == BloomMethod) { return bConvolution
		? LOCTEXT("FFTInfo", "Convolution uses a lens kernel and costs more GPU time than Standard.")
		: LOCTEXT("NoFFT", "Convolution is unavailable on this renderer."); }
	if (Index == CinematicDOF) { return LOCTEXT("DofHelp", "Soften distant scenery while keeping nearby objects in focus. Adds a GPU blur pass."); }
	if (GIsEditor) { return LOCTEXT("Standalone", "Use standalone play for window modes, DLSS, FSR and Reflex."); }
	if (Index == DLSSSharpness)
	{
		return Enabled(Index) ? LOCTEXT("DLSSSharpnessHelp", "Sharpen the scene after DLSS, before the HUD is drawn.")
			: LOCTEXT("NeedDLSS", "Select NVIDIA DLSS to adjust its sharpening.");
	}
	if (Index == FSRSharpness)
	{
		return Enabled(Index) ? LOCTEXT("FSRSharpnessHelp", "Adjust AMD FSR's contrast-adaptive sharpening. Set to 0% to disable it.")
			: LOCTEXT("NeedFSR", "Select AMD FSR to adjust its sharpening.");
	}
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
	if (Index == Reflex)
	{
		if (!bReflex) { return LOCTEXT("NoReflex", "Reflex requires a supported NVIDIA GPU and driver."); }
		return Rows[FrameGeneration].Value >= 2
			? LOCTEXT("ReflexRequired", "DLSS frame generation requires Reflex.")
			: LOCTEXT("ReflexHelp", "Reflex reduces input latency. Boost keeps GPU clocks high.");
	}
	if (Index == FrameGeneration)
	{
		if (!Enabled(FrameGeneration)) { return LOCTEXT("NoFG", "Frame generation is unavailable on this display path."); }
		if (!Supports(VSync, 1)) { return LOCTEXT("NoSync", "This DLSS frame generation mode temporarily disables VSync."); }
		return LOCTEXT("FGHelp", "Insert extra frames for smoother motion. May add latency. Pauses in menus and while loading.");
	}
	if (Index == Upscaler)
	{
		return Enabled(Index) ? LOCTEXT("UpscaleHelp", "DLSS and FSR control render scale and anti-aliasing. Only supported options appear.")
			: LOCTEXT("NoUpscale", "No supported upscaler is available on the current GPU and driver.");
	}
	if (Index == UpscaleQuality)
	{
		return Enabled(Index) ? LOCTEXT("UpscaleQualityHelp", "Performance renders fewer pixels. Quality preserves more detail at a higher GPU cost.")
			: LOCTEXT("NeedUpscaler", "Select DLSS or FSR to choose an upscaling quality level.");
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
