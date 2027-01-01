#pragma once

class AFellCombatHUD;
class FFellWarmup;
class UTexture2D;

namespace FellLoading
{
	void PrepareMap();
	void Draw(AFellCombatHUD& Hud, UTexture2D* Atlas, float Width, float Height, const FFellWarmup* Warmup);
	float CaptionY(float Width, float Height);
}
