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

	enum class EFace { Book, Italic, Caps, Key, Count };
	FString FontPath(EFace Face);
	FSlateFontInfo Type(EFace Face, float Size, int32 Tracking = 0);
	const FSlateBrush* Art(FName Name);
}

namespace FellHintStyle
{
	UFont* Face(FellUI::EFace Role, float Points);
}
