#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

struct FSlateBrush;
class UFont;

namespace FellUI
{
	inline const FLinearColor Bone(.92f, .85f, .70f);
	inline const FLinearColor Light(1.f, .95f, .80f);
	inline const FLinearColor Gold(.90f, .63f, .32f);
	inline const FLinearColor Silver(.64f, .63f, .53f);
	inline const FLinearColor Ink(.003f, .005f, .006f);

	// Slate fits the whole page, including its input geometry. Canvas draws
	// at output resolution, so it needs the same fit in physical pixels.
	inline constexpr float MenuScale = .88f;
	inline float CanvasScale(float Width, float Height, float Ratio = .90f)
	{
		const float Fit = FMath::Min(Width / 1920.f, Height / 1080.f);
		// Gradually retain the original sizing on smaller outputs.
		return Fit * FMath::Lerp(1.f, Ratio, FMath::SmoothStep(.67f, 1.f, Fit));
	}

	inline float PromptScale(float Width, float Height)
	{
		return FMath::Min(Width / 1100.f, FMath::Max(.78f, CanvasScale(Width, Height)));
	}

	enum class EFace { Book, Italic, Caps, Key, Count };
	FString FontPath(EFace Face);
	FSlateFontInfo Type(EFace Face, float Size, int32 Tracking = 0);
	const FSlateBrush* Art(FName Name);
}

namespace FellHintStyle
{
	UFont* Face(FellUI::EFace Role, float Points);
}
