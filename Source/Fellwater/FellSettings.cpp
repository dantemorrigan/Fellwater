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
	constexpr const TCHAR* Section = TEXT("Fellwater.Menu");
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

	void ApplyCVar(const TCHAR* Name, int32 Value)
	{
		// Project render defaults have higher priority than ordinary game settings.
		if (auto* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			if (CVar->GetInt() != Value) { CVar->Set(Value, ECVF_SetByGameOverride, FName(Section)); }
		}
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
		{ LOCTEXT("FPS", "Frame limit"), TEXT("FrameCapIndex"), 0, UE_ARRAY_COUNT(FrameCaps) - 1 },
		{ LOCTEXT("VSync", "VSync"), TEXT("VSync"), 0, 1 },
		{ LOCTEXT("Master", "Master volume"), TEXT("Master"), 100, 100 },
		{ LOCTEXT("Ambience", "Ambience"), TEXT("Ambience"), 100, 100 },
		{ LOCTEXT("SoundEffects", "Sound effects"), TEXT("SoundEffects"), 100, 100 }
	}, bRayCapable(RayShadowsAvailable())
{
}

void FFellSettings::Load()
{
	// In older saves index zero explicitly disabled shadows.
	int32 LegacyShadow;
	if (GConfig->GetInt(Section, TEXT("Shadows"), LegacyShadow, GGameUserSettingsIni))
	{
		Rows[Shadows].Value = LegacyShadow == 0 ? ShadowsOff : FMath::Clamp(LegacyShadow, 1, 3);
	}
	for (FOption& Row : Rows)
	{
		if (Row.Key && GConfig->GetInt(Section, Row.Key, Row.Value, GGameUserSettingsIni))
		{
			Row.Value = FMath::Clamp(Row.Value, 0, Row.Max);
		}
	}
	Rows[Preset].Value = Rows[Distance].Value;
}

void FFellSettings::Save() const
{
	for (const FOption& Row : Rows)
	{
		if (Row.Key) { GConfig->SetInt(Section, Row.Key, Row.Value, GGameUserSettingsIni); }
	}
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
	constexpr int32 ShadowFilter[] = { 3, 4, 5, 5, 0 };
	const int32 FX = Rows[Effects].Value;
	ApplyCVar(TEXT("r.MaxAnisotropy"), Anisotropy[Rows[Textures].Value]);
	ApplyCVar(TEXT("r.SSR.Quality"), Reflections[FX]);
	ApplyCVar(TEXT("r.VolumetricFog.GridPixelSize"), FogPixelSize[FX]);
	ApplyCVar(TEXT("r.VolumetricFog.GridSizeZ"), FogDepth[FX]);
	ApplyCVar(TEXT("r.ShadowQuality"), ShadowFilter[Shadow]);
	ApplyCVar(TEXT("r.RayTracing.Shadows"), Enabled(RayShadows) && Rows[RayShadows].Value);
	ApplyCVar(TEXT("r.ScreenPercentage"), 50 + Rows[RenderScale].Value * 5);
	ApplyCVar(TEXT("r.AntiAliasingMethod"), Rows[AntiAliasing].Value == 3 ? 4 : Rows[AntiAliasing].Value);
	ApplyCVar(TEXT("r.VSync"), Rows[VSync].Value);
	if (!LocalFrameLimit) { ApplyCVar(TEXT("t.MaxFPS"), FrameCaps[Rows[FrameLimit].Value]); }
}

void FFellSettings::PreviewAudio(UFellSoundscape& Sound) const
{
	if (FAudioDeviceHandle Device = Sound.GetWorld()->GetAudioDevice())
	{
		Device->SetTransientPrimaryVolume(Rows[Master].Value / 100.f);
	}
	Sound.SetVolumes(Rows[Ambience].Value / 100.f, Rows[SoundEffects].Value / 100.f);
}

bool FFellSettings::Enabled(int32 Index) const
{
	if (Index == FrameLimit) { return !LocalFrameLimit; }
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
	Row.Value = (Row.Value + Direction + Row.Max + 1) % (Row.Max + 1);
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
	if (Index == RayShadows && !bRayCapable) { return LOCTEXT("Unavailable", "Unavailable"); }
	if (Index == RayShadows || Index == VSync) { return Enabled(Index) && Value ? LOCTEXT("On", "On") : Off; }
	if (Index == AntiAliasing)
	{
		const FText Methods[] = { Off, LOCTEXT("FXAA", "FXAA"), LOCTEXT("TAA", "TAA"), LOCTEXT("TSR", "TSR") };
		return Methods[Value];
	}
	if (Index == FrameLimit)
	{
		const int32 Limit = LocalFrameLimit ? LocalFrameLimit : FrameCaps[Value];
		return Limit ? FText::Format(LOCTEXT("Cap", "{0} FPS"), Limit) : LOCTEXT("Unlimited", "Unlimited");
	}
	return FText::AsPercent((Index == RenderScale ? 50 + 5 * Value : Value) / 100.f);
}

#undef LOCTEXT_NAMESPACE
