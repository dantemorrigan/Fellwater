#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

class UFellSoundscape;
class UWorld;
struct FPostProcessSettings;

struct FFellCalibration
{
	int32 Black = 0;
	int32 White = 0;
	int32 Gamma = 220;
	bool bComplete = false;

	void Load();
	void Confirm();
	// Display-referred input and output in the range 0..1, as in the scene shader.
	float Map(float Code) const;
};

struct FFellSettings
{
	enum EOption
	{
		Preset, Distance, Textures, Shadows, Effects, PostProcess, RayShadows,
		ShadowMethod, Anisotropy, RenderScale, AntiAliasing,
		Diffusion, BloomMethod, Bloom, CinematicDOF, Grain, Aberration, MotionBlur,
		WindowMode, Resolution, VSync, FrameLimit, Upscaler, UpscaleQuality,
		DLSSSharpness, FSRSharpness, FrameGeneration, Reflex, ImageCalibration,
		SprintMode, Subtitles, Master, Music, Voice, Radio, Ambience, SoundEffects, Count
	};

	struct FOption
	{
		FText Label;
		const TCHAR* Key;
		int32 Value;
		int32 Max;
	};

	struct FOutput
	{
		FIntPoint Size = FIntPoint::ZeroValue;
		EWindowMode::Type Mode = EWindowMode::Windowed;
		int32 Monitor = INDEX_NONE;
		static FOutput Current();
		bool IsActive() const;
		void Request() const;
	};

	FFellSettings();
	void Load();
	bool Save() const;
	FText DisplayStatus() const;
	bool UsesSprintToggle() const { return Rows[SprintMode].Value != 0; }
	bool SubtitlesEnabled() const { return Rows[Subtitles].Value != 0; }
	void ReadWindowMode();
	FOutput SelectedOutput() const;
	void RefreshUpscaling();
	void ApplyVideo() const;
	void ApplyCamera(FPostProcessSettings& Glass) const;
	void ApplyLightSources(UWorld& World) const;
	void SetPreset(int32 Level);
	bool MatchesPreset() const;
	void SetPlaying(bool bPlaying) const;
	void PreviewAudio(UFellSoundscape& Sound) const;
	void Adjust(int32 Index, int32 Direction);
	FText ValueText(int32 Index) const;
	FText DisplayHint(int32 Index) const;
	bool Enabled(int32 Index) const;

	FOption Rows[Count];
	FFellCalibration Calibration;
	bool bRayCapable;

private:
	friend struct FEnvironmentReview;
	friend struct FFellGraphicsAudit;
	enum { Native, DLSS, FSR };
	static void ApplyCVar(const TCHAR* Name, int32 Value);
	static void ApplyFloat(const TCHAR* Name, float Value);
	static bool SupportsVirtualShadows();
	void ApplyShadows() const;
	void ApplyOpticsQuality() const;
	int32 PresetValue(int32 Index) const;
	// Frame generation uses zero for off, one for FSR and 2–6 for DLSS multipliers.
	bool Supports(int32 Index, int32 Value) const;
	void DetectDisplay();
	void CollectResolutions();
	void SaveDisplay() const;
	bool UseVSync() const;
	void ApplyDisplay() const;
	int32 EffectiveReflex() const;
	TArray<FIntPoint> Resolutions;
	FIntPoint PreferredSize = FIntPoint::ZeroValue;
	float DLSSScale[5] = {};
	bool bFSR = false;
	bool bVirtualShadows = false;
	bool bConvolution = false;
	bool bSMAA = false;
	bool bTSR = false;
	bool bReflex = false;
	int32 MaxDLSSFrames = 0;
};
