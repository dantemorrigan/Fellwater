#include "FellSettings.h"

#include "AudioDevice.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FellCalibration.h"
#include "FellSoundscape.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "RenderUtils.h"
#include "Scalability.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

#define LOCTEXT_NAMESPACE "FellSettings"

namespace
{
	constexpr const TCHAR* FellMenuSection = TEXT("Fellwater.Menu");
	constexpr const TCHAR* ImageSection = TEXT("Fellwater.ImageCalibration");
	constexpr int32 ShadowsOff = 4;
	constexpr int32 TextureAF[] = { 4, 8, 16, 16 };
	constexpr int32 FrameCaps[] = { 0, 30, 45, 60, 75, 90, 120, 144, 165, 240 };

	bool RayShadowsAvailable()
	{
		const auto& Manager = IConsoleManager::Get();
		const auto* Support = Manager.FindConsoleVariable(TEXT("r.RayTracing.Shadows.Supported"));
		const auto* Sun = Manager.FindConsoleVariable(TEXT("r.RayTracing.Shadows.Lights.Directional"));
		return IsRayTracingEnabled() && Support && Support->GetInt() && Sun && Sun->GetInt();
	}

	void StageCalibration(const FFellCalibration& Image)
	{
		GConfig->SetInt(ImageSection, TEXT("Black"), Image.Black, GGameUserSettingsIni);
		GConfig->SetInt(ImageSection, TEXT("White"), Image.White, GGameUserSettingsIni);
		GConfig->SetInt(ImageSection, TEXT("Gamma"), Image.Gamma, GGameUserSettingsIni);
		GConfig->SetBool(ImageSection, TEXT("Complete"), true, GGameUserSettingsIni);
	}

	bool CommitSettings(TFunctionRef<void()> Stage)
	{
		FConfigBranch* Branch = GConfig->FindBranch(*GGameUserSettingsIni, GGameUserSettingsIni);
		if (!Branch || Branch->IniPath.IsEmpty() || Branch->InMemoryFile.NoSave || GConfig->AreFileOperationsDisabled()) { return false; }

		// Keep UE's merged sections and its normal diff/array serialization. Only
		// redirect this branch's synchronous flush to a sibling of the real file.
		const FConfigFile Previous(Branch->InMemoryFile);
		const FConfigCommandStream PreviousLayer = Branch->SavedLayer;
		const FString Temp = FPaths::CreateTempFilename(*FPaths::GetPath(Branch->IniPath), TEXT("FellSettings-"));
		Stage();
		bool bWritten;
		{
			TGuardValue<FString> Destination(Branch->IniPath, Temp);
			Branch->InMemoryFile.Dirty = true;
			bWritten = GConfig->Flush(false, Branch->IniName.ToString());
		}
		auto& Files = IFileManager::Get();
		if (bWritten && Files.FileSize(*Temp) > 0)
		{
#if PLATFORM_WINDOWS
			// IFileManager::Move can delete the destination before renaming.
			const FString From = Files.ConvertToAbsolutePathForExternalAppForWrite(*Temp);
			const FString To = Files.ConvertToAbsolutePathForExternalAppForWrite(*Branch->IniPath);
			const bool bReplaced = ::MoveFileExW(*From, *To, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
			const bool bReplaced = IPlatformFile::GetPlatformPhysical().MoveFile(*Branch->IniPath, *Temp);
#endif
			if (bReplaced)
			{
				Branch->InMemoryFile.Dirty = false;
				return true;
			}
		}
		Files.Delete(*Temp);
		UE_LOG(LogTemp, Warning, TEXT("Could not commit GameUserSettings.ini. Restoring the previous settings."));
		Branch->InMemoryFile = Previous;
		Branch->SavedLayer = PreviousLayer;
		return false;
	}
}

void FFellCalibration::Load()
{
	*this = FFellCalibration();
	GConfig->GetBool(ImageSection, TEXT("Complete"), bComplete, GGameUserSettingsIni);
	if (!bComplete) { return; }
	GConfig->GetInt(ImageSection, TEXT("Black"), Black, GGameUserSettingsIni);
	GConfig->GetInt(ImageSection, TEXT("White"), White, GGameUserSettingsIni);
	GConfig->GetInt(ImageSection, TEXT("Gamma"), Gamma, GGameUserSettingsIni);
	Black = FMath::Clamp(Black, -10, 10);
	White = FMath::Clamp(White, -10, 10);
	Gamma = FMath::Clamp(Gamma, 180, 260);
}

void FFellCalibration::Confirm()
{
	bComplete = CommitSettings([this] { StageCalibration(*this); });
}

float FFellCalibration::Map(float Code) const
{
	const float X = FMath::Pow(Code, 220.f / Gamma);
	const float Dark = FMath::Square(FMath::Square(1.f - X));
	const float Bright = FMath::Square(FMath::Square(X));
	return X + .075f * X * (1.f - X) * (Black * Dark + White * Bright);
}

void FFellSettings::ApplyCVar(const TCHAR* Name, int32 Value)
{
	// Project render defaults have higher priority than ordinary game settings.
	if (auto* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
	{
		if (CVar->GetInt() != Value) { CVar->Set(Value, ECVF_SetByGameOverride, FName(FellMenuSection)); }
	}
}

void FFellSettings::ApplyFloat(const TCHAR* Name, float Value)
{
	if (auto* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
	{
		if (!FMath::IsNearlyEqual(CVar->GetFloat(), Value)) { CVar->Set(Value, ECVF_SetByGameOverride, FName(FellMenuSection)); }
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
		{ LOCTEXT("ShadowMethod", "Shadow method"), TEXT("ShadowMethod"), 0, 1 },
		{ LOCTEXT("Anisotropy", "Anisotropic filtering"), TEXT("Anisotropy"), 0, 5 },
		{ LOCTEXT("Scale", "Render scale"), TEXT("ScaleStep"), 10, 10 },
		{ LOCTEXT("AA", "Anti-aliasing"), TEXT("AntiAliasing"), 2, 4 },
		{ LOCTEXT("Diffusion", "Lens diffusion"), TEXT("LensDiffusion"), 2, 4 },
		{ LOCTEXT("BloomMethod", "Bloom method"), TEXT("BloomMethod"), 0, 1 },
		{ LOCTEXT("BloomIntensity", "Bloom intensity"), TEXT("BloomIntensity"), 46, 100 },
		{ LOCTEXT("CinematicDOF", "Cinematic depth of field"), TEXT("CinematicDOF"), 0, 1 },
		{ LOCTEXT("Grain", "Film grain"), TEXT("FilmGrain"), 4, 20 },
		{ LOCTEXT("Aberration", "Chromatic aberration"), TEXT("Aberration"), 0, 30 },
		{ LOCTEXT("Shutter", "Motion blur"), TEXT("MotionBlurLevel"), 1, 5 },
		{ LOCTEXT("WindowMode", "Window mode"), nullptr, EWindowMode::WindowedFullscreen, EWindowMode::Windowed },
		{ LOCTEXT("Resolution", "Resolution"), nullptr, 0, 0 },
		{ LOCTEXT("VerticalSync", "Vertical sync (VSync)"), TEXT("VSync"), 0, 1 },
		{ LOCTEXT("FPS", "Frame limit"), TEXT("FrameCapIndex"), 0, UE_ARRAY_COUNT(FrameCaps) - 1 },
		{ LOCTEXT("Upscaler", "Upscaling"), TEXT("Upscaler"), Native, FSR },
		{ LOCTEXT("UpscaleQuality", "Upscaling quality"), TEXT("UpscaleQuality"), 1, 4 },
		{ LOCTEXT("DLSSSharpness", "DLSS sharpness"), TEXT("DLSSSharpness"), 10, 100 },
		{ LOCTEXT("FSRSharpness", "FSR sharpness"), TEXT("FSRSharpness"), 0, 100 },
		{ LOCTEXT("FrameGeneration", "Frame generation"), TEXT("FrameGeneration"), 0, 6 },
		{ LOCTEXT("Reflex", "NVIDIA Reflex"), TEXT("Reflex"), 0, 2 },
		{ LOCTEXT("ImageCalibration", "Image calibration"), nullptr, 0, 0 },
		{ LOCTEXT("SprintMode", "Sprint mode"), TEXT("SprintMode"), 1, 1 },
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
	if (GEngine && GDynamicRHI)
	{
		bVirtualShadows = SupportsVirtualShadows();
		bTSR = SupportsTSR(GMaxRHIShaderPlatform);
		bSMAA = FPackageName::DoesPackageExist(GEngine->SMAAAreaTextureName.GetLongPackageName())
			&& FPackageName::DoesPackageExist(GEngine->SMAASearchTextureName.GetLongPackageName());
		bConvolution = FDataDrivenShaderPlatformInfo::GetSupportsFFTBloom(GMaxRHIShaderPlatform)
			&& FPackageName::DoesPackageExist(GEngine->DefaultBloomKernelTextureName.GetLongPackageName());
	}
	ReadWindowMode();
}

void FFellSettings::Load()
{
	Calibration.Load();
	// In older saves index zero explicitly disabled shadows.
	int32 LegacyShadow;
	if (GConfig->GetInt(FellMenuSection, TEXT("Shadows"), LegacyShadow, GGameUserSettingsIni))
	{
		Rows[Shadows].Value = LegacyShadow == 0 ? ShadowsOff : FMath::Clamp(LegacyShadow, 1, 3);
	}
	// The original camera controls stored quarter steps. Explicit new keys take precedence.
	int32 Legacy;
	if (GConfig->GetInt(FellMenuSection, TEXT("Bloom"), Legacy, GGameUserSettingsIni))
	{
		Rows[Bloom].Value = 23 * FMath::Clamp(Legacy, 0, 4);
	}
	if (GConfig->GetInt(FellMenuSection, TEXT("MotionBlur"), Legacy, GGameUserSettingsIni))
	{
		constexpr int32 NearestBlur[] = { 0, 1, 1, 2, 4 };
		Rows[MotionBlur].Value = NearestBlur[FMath::Clamp(Legacy, 0, 4)];
	}
	for (FOption& Row : Rows)
	{
		if (Row.Key && GConfig->GetInt(FellMenuSection, Row.Key, Row.Value, GGameUserSettingsIni))
		{
			Row.Value = FMath::Clamp(Row.Value, 0, Row.Max);
		}
	}
	Rows[Preset].Value = Rows[Distance].Value;
	if (!Supports(AntiAliasing, Rows[AntiAliasing].Value)) { Rows[AntiAliasing].Value = 2; }
	if (!bConvolution) { Rows[BloomMethod].Value = 0; }
	if (!bVirtualShadows) { Rows[ShadowMethod].Value = 0; }
	for (int32 Index : { Upscaler, UpscaleQuality, FrameGeneration, Reflex })
	{
		if (!Supports(Index, Rows[Index].Value)) { Rows[Index].Value = Index == UpscaleQuality ? 1 : 0; }
	}
	// Old profiles persisted every row, including the preset's optics.
	// Upgrade only an exact match. Keep individually chosen effects intact.
	int32 Revision = 0;
	GConfig->GetInt(FellMenuSection, TEXT("PresetRevision"), Revision, GGameUserSettingsIni);
	if (!Revision && Rows[Preset].Value == 3 && Rows[Diffusion].Value == 2
		&& Rows[BloomMethod].Value == int32(bConvolution) && Rows[Bloom].Value == 35
		&& Rows[CinematicDOF].Value == 1 && Rows[Grain].Value == 6 && Rows[Aberration].Value == 5
		&& Rows[MotionBlur].Value == 2 && Rows[DLSSSharpness].Value == 5)
	{
		FFellSettings Updated = *this;
		for (int32 Index = Diffusion; Index <= MotionBlur; ++Index) { Updated.Rows[Index].Value = PresetValue(Index); }
		Updated.Rows[DLSSSharpness].Value = PresetValue(DLSSSharpness);
		if (Updated.MatchesPreset()) { SetPreset(3); }
	}
}

bool FFellSettings::Save() const
{
	const bool bSaved = CommitSettings([this]
	{
		SaveDisplay();
		if (Calibration.bComplete) { StageCalibration(Calibration); }
		GConfig->SetInt(FellMenuSection, TEXT("PresetRevision"), 1, GGameUserSettingsIni);
		for (const FOption& Row : Rows)
		{
			if (Row.Key) { GConfig->SetInt(FellMenuSection, Row.Key, Row.Value, GGameUserSettingsIni); }
		}
	});
	if (bSaved && !GIsEditor && GEngine && GEngine->GameViewport && GEngine->GetGameUserSettings())
	{
		// Adopt the confirmed mode (including Alt+Enter preference) from the
		// committed cache without requesting another window transition.
		GEngine->GetGameUserSettings()->LoadSettings(false);
	}
	return bSaved;
}

void FFellSettings::ApplyVideo() const
{
	auto Quality = Scalability::GetQualityLevels();
	Quality.ViewDistanceQuality = Quality.FoliageQuality = Rows[Distance].Value;
	Quality.TextureQuality = Rows[Textures].Value;
	Quality.AntiAliasingQuality = Rows[PostProcess].Value;
	const int32 Shadow = Rows[Shadows].Value;
	Quality.ShadowQuality = Shadow == ShadowsOff ? 0 : Shadow;
	Quality.EffectsQuality = Quality.ReflectionQuality = Quality.ShadingQuality = Rows[Effects].Value;
	Quality.PostProcessQuality = Rows[PostProcess].Value;
	Scalability::SetQualityLevels(Quality);

	// These project defaults take priority over the engine's scalability groups.
	constexpr int32 Reflections[] = { 1, 2, 2, 3 };
	constexpr int32 FogPixelSize[] = { 24, 20, 16, 12 };
	constexpr int32 FogDepth[] = { 32, 40, 48, 64 };
	const int32 FX = Rows[Effects].Value;
	const int32 Filter = Rows[Anisotropy].Value;
	ApplyCVar(TEXT("r.MaxAnisotropy"), Filter ? 1 << (Filter - 1) : TextureAF[Rows[Textures].Value]);
	ApplyCVar(TEXT("r.SSR.Quality"), Reflections[FX]);
	ApplyCVar(TEXT("r.VolumetricFog.GridPixelSize"), FogPixelSize[FX]);
	ApplyCVar(TEXT("r.VolumetricFog.GridSizeZ"), FogDepth[FX]);
	ApplyShadows();
	ApplyOpticsQuality();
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
	if (Index == ImageCalibration) { return FellCalibration::SupportsSDR(); }
	if (Index == ShadowMethod) { return bVirtualShadows && Rows[Shadows].Value != ShadowsOff && !(bRayCapable && Rows[RayShadows].Value); }
	if (Index == BloomMethod) { return bConvolution; }
	if (Index == DLSSSharpness) { return Rows[Upscaler].Value == DLSS; }
	if (Index == FSRSharpness) { return Rows[Upscaler].Value == FSR; }
	if (Index == RenderScale || Index == AntiAliasing) { return Rows[Upscaler].Value == Native; }
	if (Index == Upscaler) { return bFSR || DLSSScale[1] > 0; }
	if (Index == UpscaleQuality) { return Rows[Upscaler].Value != Native; }
	if (Index == Reflex) { return bReflex; }
	if (Index == WindowMode) { return !GIsEditor && FPlatformProperties::SupportsWindowedMode(); }
	if (Index == Resolution) { return Enabled(WindowMode) && Resolutions.Num() > 1; }
	if (Index == FrameGeneration) { return Supports(FrameGeneration, 1) || MaxDLSSFrames >= 2; }
	return Index != RayShadows || (bRayCapable && Rows[Shadows].Value != ShadowsOff);
}

// Use the same values when applying a preset and recognising it after Load.
int32 FFellSettings::PresetValue(int32 Index) const
{
	const int32 Level = Rows[Preset].Value;
	const bool bUltra = Level == 3;
	const bool bHigh = Level >= 2;
	constexpr int32 Scale[] = { 4, 6, 5, 10 }; // 70, 80, 75, 100 percent without a plugin
	constexpr int32 LightSpill[] = { 15, 25, 30, 30 };
	constexpr int32 Film[] = { 0, 2, 4, 2 };
	switch (Index)
	{
	case Distance: case Textures: case Shadows: case Effects: case PostProcess: return Level;
	case RayShadows: return bUltra && bRayCapable;
	case ShadowMethod: return 0;
	case Anisotropy: return bHigh ? 5 : 0;
	case RenderScale: return Scale[Level];
	case AntiAliasing: return bHigh && bTSR ? 3 : 2;
	case Upscaler: return bHigh && DLSSScale[1] > 0 && (!bUltra || DLSSScale[0] > 0) ? DLSS : Native;
	case UpscaleQuality: return bUltra ? 0 : 1;
	case DLSSSharpness: return 10;
	case FSRSharpness: return 0;
	// Preserve distant detail on Ultra. Lens effects remain available individually.
	case Diffusion: case MotionBlur: return Level > 0 && !bUltra;
	case BloomMethod: case CinematicDOF: case Aberration: return 0;
	case Bloom: return LightSpill[Level];
	case Grain: return Film[Level];
	default: return INDEX_NONE;
	}
}

void FFellSettings::SetPreset(int32 Level)
{
	Rows[Preset].Value = FMath::Clamp(Level, 0, Rows[Preset].Max);
	for (int32 Index = Distance; Index <= FSRSharpness; ++Index)
	{
		const int32 Value = PresetValue(Index);
		if (Value != INDEX_NONE) { Rows[Index].Value = Value; }
	}
}

bool FFellSettings::MatchesPreset() const
{
	for (int32 Index = Distance; Index <= FSRSharpness; ++Index)
	{
		const int32 Expected = PresetValue(Index);
		if (Expected != INDEX_NONE && Rows[Index].Value != Expected) { return false; }
	}
	return true;
}

void FFellSettings::Adjust(int32 Index, int32 Direction)
{
	if (!Enabled(Index)) { return; }
	FOption& Row = Rows[Index];
	if (Index >= Master || Index == DLSSSharpness || Index == FSRSharpness || Index == Bloom)
	{
		Row.Value = FMath::Clamp(Row.Value + 5 * Direction, 0, 100);
		return;
	}
	if (Index == Grain || Index == Aberration)
	{
		Row.Value = FMath::Clamp(Row.Value + Direction, 0, Row.Max);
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
	if (Index == Preset) { SetPreset(Row.Value); }
}

FText FFellSettings::ValueText(int32 Index) const
{
	const int32 Value = Rows[Index].Value;
	const FText Off = LOCTEXT("Off", "Off");
	if (Index == ImageCalibration) { return Enabled(Index) ? LOCTEXT("Calibrate", "Calibrate") : LOCTEXT("SDROnly", "SDR only"); }
	if (Index == Preset && !MatchesPreset()) { return LOCTEXT("Custom", "Custom"); }
	if (Index == Shadows && Value == ShadowsOff) { return Off; }
	if (Index <= PostProcess && Value == 3) { return LOCTEXT("Ultra", "Ultra"); }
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
	if (Index == SprintMode) { return UsesSprintToggle() ? LOCTEXT("ToggleSprint", "Toggle") : LOCTEXT("HoldSprint", "Hold"); }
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
	if (Index == ShadowMethod)
	{
		if (Rows[Shadows].Value == ShadowsOff) { return Off; }
		if (bRayCapable && Rows[RayShadows].Value) { return LOCTEXT("RTActive", "Ray tracing"); }
		return Value && bVirtualShadows ? LOCTEXT("VSM", "Virtual shadow maps") : LOCTEXT("CSM", "Shadow maps");
	}
	if (Index == Anisotropy)
	{
		if (Value == 0) { return FText::Format(LOCTEXT("AutoAF", "Auto ({0}x)"), TextureAF[Rows[Textures].Value]); }
		return Value == 1 ? Off : FText::Format(LOCTEXT("FilterLevel", "{0}x"), 1 << (Value - 1));
	}
	if (Index == AntiAliasing)
	{
		const FText Methods[] = { Off, LOCTEXT("FXAA", "FXAA"), LOCTEXT("TAA", "TAA"), LOCTEXT("TSR", "TSR"), LOCTEXT("SMAA", "SMAA") };
		return Methods[Value];
	}
	if (Index == Diffusion) { return Value ? FText::AsPercent(Value * .25f) : Off; }
	if (Index == BloomMethod) { return Value ? LOCTEXT("FFT", "Convolution") : LOCTEXT("Standard", "Standard"); }
	if (Index == CinematicDOF) { return Value ? LOCTEXT("Far", "Far only") : Off; }
	if (Index == Grain || Index == Aberration || Index == MotionBlur || Index == Bloom)
	{
		if (!Value) { return Off; }
		FNumberFormattingOptions Format;
		Format.SetMinimumFractionalDigits(2).SetMaximumFractionalDigits(2);
		return FText::AsNumber((Index == MotionBlur ? 15 + 5 * Value : Value) / 100.f, &Format);
	}
	if (Index == FrameLimit)
	{
		const int32 Limit = FrameCaps[Value];
		return Limit ? FText::Format(LOCTEXT("Cap", "{0} FPS"), Limit) : LOCTEXT("Unlimited", "Unlimited");
	}
	return FText::AsPercent((Index == RenderScale ? 50 + 5 * Value : Value) / 100.f);
}

#undef LOCTEXT_NAMESPACE
