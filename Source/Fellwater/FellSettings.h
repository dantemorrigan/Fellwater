#pragma once

#include "CoreMinimal.h"

class UFellSoundscape;

struct FFellSettings
{
	enum EOption
	{
		Preset, Distance, Textures, Shadows, Effects, PostProcess, RayShadows,
		RenderScale, AntiAliasing, WindowMode, VSync, FrameLimit, Upscaler, UpscaleQuality, FrameGeneration, Reflex,
		Subtitles, Master, Music, Voice, Radio, Ambience, SoundEffects, Count
	};

	struct FOption
	{
		FText Label;
		const TCHAR* Key;
		int32 Value;
		int32 Max;
	};

	FFellSettings();
	void Load();
	void Save() const;
	bool SubtitlesEnabled() const { return Rows[Subtitles].Value != 0; }
	void SetSubtitlesEnabled(bool bEnabled);
	void ReadWindowMode();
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
	void SaveDisplay() const;
	bool UseVSync() const;
	void ApplyDisplay() const;
	int32 EffectiveReflex() const;
	float DLSSScale[5] = {};
	bool bFSR = false;
	bool bReflex = false;
	int32 MaxDLSSFrames = 0;
};
