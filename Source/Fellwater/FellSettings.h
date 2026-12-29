#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"

class UFellSoundscape;

struct FFellSettings
{
	enum EOption
	{
		Preset, Distance, Textures, Shadows, Effects, PostProcess, RayShadows,
		RenderScale, AntiAliasing, WindowMode, Resolution, VSync, FrameLimit, Upscaler, UpscaleQuality, FrameGeneration, Reflex,
		Subtitles, Master, Music, Voice, Radio, Ambience, SoundEffects, Count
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
	void Save() const;
	bool SubtitlesEnabled() const { return Rows[Subtitles].Value != 0; }
	void SetSubtitlesEnabled(bool bEnabled);
	void ReadWindowMode();
	FOutput SelectedOutput() const;
	void RefreshUpscaling();
	void ApplyVideo() const;
	void SetPlaying(bool bPlaying) const;
	void PreviewAudio(UFellSoundscape& Sound) const;
	void Adjust(int32 Index, int32 Direction);
	FText ValueText(int32 Index) const;
	FText DisplayHint(int32 Index) const;
	bool Enabled(int32 Index) const;

	FOption Rows[Count];
	bool bRayCapable;

private:
	enum { Native, DLSS, FSR };
	static void ApplyCVar(const TCHAR* Name, int32 Value);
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
	bool bReflex = false;
	int32 MaxDLSSFrames = 0;
};
