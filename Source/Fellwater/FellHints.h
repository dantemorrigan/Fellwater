#pragma once

#include "EngineFwd.h"
#include "CoreMinimal.h"
#include "FellInterface.h"

namespace FellHintStyle
{
	UFont* Face(FellUI::EFace Role, float Points);
}

class AFellCombatHUD;
struct FFellLoadProgress;

namespace FFellHints
{
	// Localized prompts may contain multiple inline keys, e.g. "[Left Stick] Move".
	void Prompt(AFellCombatHUD& Hud, int32 Width, int32 Height, const FText& Text,
		float Level = .865f, float Remaining = -1.f, float CenterX = .5f, float Alpha = 1.f);
	void End(AFellCombatHUD& Hud, int32 Width, int32 Height, const FText& Text, float Alpha = 1.f);
	void Loading(AFellCombatHUD& Hud, int32 Width, int32 Height, const FFellLoadProgress& Progress);
}
