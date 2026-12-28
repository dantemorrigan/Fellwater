#pragma once

#include "CoreMinimal.h"

class UFellSoundscape;

struct FFellSettings
{
	enum EOption
	{
		Preset, Distance, Textures, Shadows, Effects, PostProcess, RayShadows,
		RenderScale, AntiAliasing, FrameLimit, VSync,
		Master, Ambience, SoundEffects, Count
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
	void ApplyVideo() const;
	void PreviewAudio(UFellSoundscape& Sound) const;
	void Adjust(int32 Index, int32 Direction);
	FText ValueText(int32 Index) const;
	bool Enabled(int32 Index) const;

	FOption Rows[Count];
	int32 LocalFrameLimit = 0;
	bool bRayCapable;
};
