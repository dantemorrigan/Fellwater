#include "FellSettings.h"

#include "AudioDevice.h"
#include "Engine/World.h"
#include "FellSoundscape.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "RenderUtils.h"
#include "Scalability.h"

#define LOCTEXT_NAMESPACE "FellSettings"

namespace
{
	constexpr const TCHAR* FellMenuSection = TEXT("Fellwater.Menu");
	constexpr int32 ShadowsOff = 4;
	constexpr int32 ScaleSteps[] = { 4, 6, 8, 10 }; // 70, 80, 90, 100 percent
	constexpr int32 TemporalAA = 2;
	constexpr int32 FrameCaps[] = { 0, 30, 45, 60, 75, 90, 120, 144, 165, 240 };

	bool RayShadowsAvailable()
	{
		const auto& Manager = IConsoleManager::Get();
		const auto* Support = Manager.FindConsoleVariable(TEXT("r.RayTracing.Shadows.Supported"));
		const auto* Sun = Manager.FindConsoleVariable(TEXT("r.RayTracing.Shadows.Lights.Directional"));
		return IsRayTracingEnabled() && Support && Support->GetInt() && Sun && Sun->GetInt();
	}

}

void FFellSettings::ApplyCVar(const TCHAR* Name, int32 Value)
{
	// Project render defaults have higher priority than ordinary game settings.
	if (auto* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
	{
		if (CVar->GetInt() != Value) { CVar->Set(Value, ECVF_SetByGameOverride, FName(FellMenuSection)); }
	}
}

FFellSettings::FFellSettings()
	: Rows{
		{ LOCTEXT("Preset", "Quality preset"), nullptr, 3, 3 },
		{ LOCTEXT("Distance", "View distance"), TEXT("Distance"), 3, 3 },
		{ LOCTEXT("Textures", "Textures"), TEXT("Textures"), 3, 3 },
		{ LOCTEXT("Shadows", "Shadows"), TEXT("ShadowDetail"), 3, ShadowsOff },
		{ LOCTEXT("Effects", "Effects"), TEXT("Effects"), 3, 3 },
		{ LOCTEXT("Post", "Post processing"), TEXT("PostProcess"), 3, 3 },
		{ LOCTEXT("Ray", "Ray-traced shadows"), TEXT("RayShadows"), 1, 1 },
		{ LOCTEXT("Scale", "Render scale"), TEXT("ScaleStep"), 10, 10 },
		{ LOCTEXT("AA", "Anti-aliasing"), TEXT("AntiAliasing"), 2, 3 },
		{ LOCTEXT("WindowMode", "Window mode"), nullptr, EWindowMode::WindowedFullscreen, EWindowMode::Windowed },
		{ LOCTEXT("Resolution", "Resolution"), nullptr, 0, 0 },
		{ LOCTEXT("VerticalSync", "Vertical sync (VSync)"), TEXT("VSync"), 0, 1 },
		{ LOCTEXT("FPS", "Frame limit"), TEXT("FrameCapIndex"), 0, UE_ARRAY_COUNT(FrameCaps) - 1 },
		{ LOCTEXT("Upscaler", "Upscaling"), TEXT("Upscaler"), Native, FSR },
		{ LOCTEXT("UpscaleQuality", "Upscaling quality"), TEXT("UpscaleQuality"), 1, 4 },
		{ LOCTEXT("FrameGeneration", "Frame generation"), TEXT("FrameGeneration"), 0, 6 },
		{ LOCTEXT("Reflex", "NVIDIA Reflex"), TEXT("Reflex"), 0, 2 },
		{ LOCTEXT("Subtitles", "Subtitles"), TEXT("Subtitles"), 1, 1 },
		{ LOCTEXT("Master", "Master volume"), TEXT("Master"), 100, 100 },
		{ LOCTEXT("Music", "Music"), TEXT("Music"), 100, 100 },
		{ LOCTEXT("Voice", "Voice"), TEXT("Voice"), 100, 100 },
		{ LOCTEXT("Radio", "Radio"), TEXT("Radio"), 100, 100 },
		{ LOCTEXT("Ambience", "Ambience"), TEXT("Ambience"), 100, 100 },
		{ LOCTEXT("SoundEffects", "Sound effects"), TEXT("SoundEffects"), 100, 100 }
	}, bRayCapable(RayShadowsAvailable())
{
	DetectDisplay();
	ReadWindowMode();
}

void FFellSettings::Load()
{
	// In older saves index zero explicitly disabled shadows.
	int32 LegacyShadow;
	if (GConfig->GetInt(FellMenuSection, TEXT("Shadows"), LegacyShadow, GGameUserSettingsIni))
	{
		Rows[Shadows].Value = LegacyShadow == 0 ? ShadowsOff : FMath::Clamp(LegacyShadow, 1, 3);
	}
	for (FOption& Row : Rows)
	{
		if (Row.Key && GConfig->GetInt(FellMenuSection, Row.Key, Row.Value, GGameUserSettingsIni))
		{
			Row.Value = FMath::Clamp(Row.Value, 0, Row.Max);
		}
	}
	Rows[Preset].Value = Rows[Distance].Value;
	for (int32 Index : { Upscaler, UpscaleQuality, FrameGeneration, Reflex })
	{
		if (!Supports(Index, Rows[Index].Value)) { Rows[Index].Value = Index == UpscaleQuality ? 1 : 0; }
	}
}

void FFellSettings::Save() const
{
	SaveDisplay();
	for (const FOption& Row : Rows)
	{
		if (Row.Key) { GConfig->SetInt(FellMenuSection, Row.Key, Row.Value, GGameUserSettingsIni); }
	}
	GConfig->Flush(false, GGameUserSettingsIni);
}

void FFellSettings::SetSubtitlesEnabled(bool bEnabled)
{
	// Persist this choice without applying any pending display or volume edits.
	FOption& Row = Rows[Subtitles];
	Row.Value = bEnabled ? 1 : 0;
	GConfig->SetInt(FellMenuSection, Row.Key, Row.Value, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void FFellSettings::ApplyVideo() const
{
	auto Quality = Scalability::GetQualityLevels();
	Quality.ViewDistanceQuality = Quality.FoliageQuality = Rows[Distance].Value;
	Quality.TextureQuality = Rows[Textures].Value;
	const int32 Shadow = Rows[Shadows].Value;
	Quality.ShadowQuality = Shadow == ShadowsOff ? 0 : Shadow;
	Quality.EffectsQuality = Quality.ReflectionQuality = Quality.ShadingQuality = Rows[Effects].Value;
	Quality.PostProcessQuality = Rows[PostProcess].Value;
	Scalability::SetQualityLevels(Quality);

	// These project defaults take priority over the engine's scalability groups.
	// The last column preserves the authored Epic settings.
	constexpr int32 Anisotropy[] = { 4, 8, 16, 16 };
	constexpr int32 Reflections[] = { 1, 2, 2, 3 };
	constexpr int32 FogPixelSize[] = { 24, 20, 16, 12 };
	constexpr int32 FogDepth[] = { 32, 40, 48, 64 };
	constexpr int32 ShadowFilter[] = { 3, 4, 4, 5, 0 };
	const int32 FX = Rows[Effects].Value;
	ApplyCVar(TEXT("r.MaxAnisotropy"), Anisotropy[Rows[Textures].Value]);
	ApplyCVar(TEXT("r.SSR.Quality"), Reflections[FX]);
	ApplyCVar(TEXT("r.VolumetricFog.GridPixelSize"), FogPixelSize[FX]);
	ApplyCVar(TEXT("r.VolumetricFog.GridSizeZ"), FogDepth[FX]);
	ApplyCVar(TEXT("r.ShadowQuality"), ShadowFilter[Shadow]);
	const bool bRayShadows = Enabled(RayShadows) && Rows[RayShadows].Value;
	ApplyCVar(TEXT("r.RayTracing.Shadows"), bRayShadows);
	// Conventional cascades redraw the whole tree line, even behind the
	// camera. Budget their reach independently from visible foliage.
	constexpr int32 Cascades[] = { 1, 1, 2, 2, 0 };
	constexpr int32 CascadeResolution[] = { 768, 1024, 1280, 1536, 512 };
	constexpr float Range[] = { .25f, .33f, .42f, .52f, 0.f };
	ApplyCVar(TEXT("r.Shadow.CSM.MaxCascades"), Cascades[Shadow]);
	ApplyCVar(TEXT("r.Shadow.MaxCSMResolution"), CascadeResolution[Shadow]);
	ApplyCVar(TEXT("r.Shadow.CSMCaching"), !bRayShadows && Shadow != ShadowsOff);
	if (auto* Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.DistanceScale")))
	{
		Scale->Set(Range[Shadow], ECVF_SetByGameOverride, FName(FellMenuSection));
	}
	ApplyDisplay();
	ApplyCVar(TEXT("r.VSync"), UseVSync());
	ApplyCVar(TEXT("t.MaxFPS"), FrameCaps[Rows[FrameLimit].Value]);
}

void FFellSettings::PreviewAudio(UFellSoundscape& Sound) const
{
	const auto Volume = [this](EOption Channel) { return Rows[Channel].Value / 100.f; };
	if (FAudioDeviceHandle Device = Sound.GetWorld()->GetAudioDevice())
	{
		Device->SetTransientPrimaryVolume(Volume(Master));
	}
	Sound.SetVolumes(Volume(Ambience), Volume(SoundEffects), Volume(Music), Volume(Voice), Volume(Radio));
}

bool FFellSettings::Enabled(int32 Index) const
{
	if (Index == RenderScale || Index == AntiAliasing) { return Rows[Upscaler].Value == Native; }
	if (Index == Upscaler) { return bFSR || DLSSScale[1] > 0; }
	if (Index == UpscaleQuality) { return Rows[Upscaler].Value != Native; }
	if (Index == Reflex) { return bReflex; }
	if (Index == WindowMode) { return !GIsEditor && FPlatformProperties::SupportsWindowedMode(); }
	if (Index == Resolution) { return Enabled(WindowMode) && Resolutions.Num() > 1; }
	if (Index == FrameGeneration) { return Supports(FrameGeneration, 1) || MaxDLSSFrames >= 2; }
	return Index != RayShadows || (bRayCapable && Rows[Shadows].Value != ShadowsOff);
}

void FFellSettings::Adjust(int32 Index, int32 Direction)
{
	if (!Enabled(Index)) { return; }
	FOption& Row = Rows[Index];
	if (Index >= Master)
	{
		Row.Value = FMath::Clamp(Row.Value + 5 * Direction, 0, 100);
		return;
	}
	if (Index == Reflex && Rows[FrameGeneration].Value >= 2)
	{
		Row.Value = EffectiveReflex() == 1 ? 2 : 1;
		return;
	}
	if (Index == VSync && !Supports(VSync, 1))
	{
		// Selecting On takes precedence over an incompatible DLSS frame generator.
		Rows[FrameGeneration].Value = 0;
		Row.Value = 1;
		return;
	}
	do
	{
		Row.Value = (Row.Value + Direction + Row.Max + 1) % (Row.Max + 1);
	}
	while (!Supports(Index, Row.Value));
	if (Index == WindowMode) { CollectResolutions(); }
	if (Index == Resolution) { PreferredSize = Resolutions[Row.Value]; }
	if (Index == Upscaler && !Supports(UpscaleQuality, Rows[UpscaleQuality].Value))
	{
		Rows[UpscaleQuality].Value = 1;
	}
	if (Index == Preset)
	{
		for (int32 Group = Distance; Group <= PostProcess; ++Group) { Rows[Group].Value = Row.Value; }
		Rows[RayShadows].Value = Row.Value == 3;
		Rows[RenderScale].Value = ScaleSteps[Row.Value];
		Rows[AntiAliasing].Value = TemporalAA;
	}
}

FText FFellSettings::ValueText(int32 Index) const
{
	const int32 Value = Rows[Index].Value;
	const FText Off = LOCTEXT("Off", "Off");
	if (Index == Preset)
	{
		if (Rows[RenderScale].Value != ScaleSteps[Value] || Rows[AntiAliasing].Value != TemporalAA)
		{
			return LOCTEXT("Custom", "Custom");
		}
		for (int32 Group = Distance; Group <= PostProcess; ++Group)
		{
			if (Rows[Group].Value != Value) { return LOCTEXT("Custom", "Custom"); }
		}
		if (Enabled(RayShadows) && (Rows[RayShadows].Value != (Value == 3))) { return LOCTEXT("Custom", "Custom"); }
	}
	if (Index == Shadows && Value == ShadowsOff) { return Off; }
	if (Index <= PostProcess) { return Scalability::GetScalabilityNameFromQualityLevel(Value); }
	if (Index == WindowMode)
	{
		if (!Enabled(Index)) { return LOCTEXT("EditorWindow", "Editor viewport"); }
		if (Value == EWindowMode::Fullscreen) { return LOCTEXT("Fullscreen", "Fullscreen"); }
		if (Value == EWindowMode::WindowedFullscreen) { return LOCTEXT("Borderless", "Borderless fullscreen"); }
		return LOCTEXT("Windowed", "Windowed");
	}
	if (Index == Resolution)
	{
		if (!Resolutions.IsValidIndex(Value)) { return LOCTEXT("Unavailable", "Unavailable"); }
		const FIntPoint Size = Resolutions[Value];
		return FText::Format(Rows[WindowMode].Value == EWindowMode::WindowedFullscreen
			? LOCTEXT("DesktopSize", "{0} × {1} (desktop)") : LOCTEXT("OutputSize", "{0} × {1}"),
			FText::AsNumber(Size.X, &FNumberFormattingOptions::DefaultNoGrouping()),
			FText::AsNumber(Size.Y, &FNumberFormattingOptions::DefaultNoGrouping()));
	}
	if (Index == VSync) { return UseVSync() ? LOCTEXT("On", "On") : Off; }
	if (Index == Subtitles) { return SubtitlesEnabled() ? LOCTEXT("On", "On") : Off; }
	if ((Index == Upscaler || Index == Reflex || Index == FrameGeneration) && !Enabled(Index))
	{
		return LOCTEXT("Unavailable", "Unavailable");
	}
	if (Index == Upscaler)
	{
		const FText Names[] = { Off, LOCTEXT("DLSS", "NVIDIA DLSS"), LOCTEXT("FSR", "AMD FSR") };
		return Names[Value];
	}
	if ((Index == AntiAliasing || Index == RenderScale) && !Enabled(Index)) { return ValueText(Upscaler); }
	if (Index == UpscaleQuality)
	{
		if (!Enabled(Index)) { return Off; }
		const FText Names[] = {
			Rows[Upscaler].Value == DLSS ? LOCTEXT("DLAA", "DLAA") : LOCTEXT("NativeAA", "Native AA"),
			LOCTEXT("Quality", "Quality"), LOCTEXT("Balanced", "Balanced"),
			LOCTEXT("Performance", "Performance"), LOCTEXT("UltraPerf", "Ultra Performance")
		};
		return Names[Value];
	}
	if (Index == FrameGeneration)
	{
		if (!Value) { return Off; }
		return Value == 1 ? LOCTEXT("FSR2x", "AMD FSR 2x") : FText::Format(LOCTEXT("DLSSMulti", "DLSS {0}x"), Value);
	}
	if (Index == Reflex)
	{
		const FText Modes[] = { Off, LOCTEXT("On", "On"), LOCTEXT("Boost", "On + Boost") };
		return Modes[EffectiveReflex()];
	}
	if (Index == RayShadows && !bRayCapable) { return LOCTEXT("Unavailable", "Unavailable"); }
	if (Index == RayShadows) { return Enabled(Index) && Value ? LOCTEXT("On", "On") : Off; }
	if (Index == AntiAliasing)
	{
		const FText Methods[] = { Off, LOCTEXT("FXAA", "FXAA"), LOCTEXT("TAA", "TAA"), LOCTEXT("TSR", "TSR") };
		return Methods[Value];
	}
	if (Index == FrameLimit)
	{
		const int32 Limit = FrameCaps[Value];
		return Limit ? FText::Format(LOCTEXT("Cap", "{0} FPS"), Limit) : LOCTEXT("Unlimited", "Unlimited");
	}
	return FText::AsPercent((Index == RenderScale ? 50 + 5 * Value : Value) / 100.f);
}

#undef LOCTEXT_NAMESPACE
