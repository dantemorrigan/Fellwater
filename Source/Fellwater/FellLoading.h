#pragma once

class AFellCombatHUD;
class UTexture2D;

namespace FellLoading
{
	void PrepareMap();
	void Draw(AFellCombatHUD& Hud, UTexture2D* Atlas, float Width, float Height);
	float CaptionY(float Width, float Height);
}
