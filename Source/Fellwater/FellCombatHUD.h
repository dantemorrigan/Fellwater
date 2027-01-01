#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FellCombatHUD.generated.h"

UCLASS()
class AFellCombatHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void PostRender() override;
	virtual void DrawHUD() override;
	void Stamp(FName Name, float CenterX, float CenterY, float Width, float Height, FLinearColor Tint);

private:
	void DrawDuel(const class AFellwaterWalker& Knight);
	void DrawLesson(const class AFellwaterWalker& Knight);
	struct FDuelDisplay
	{
		float Health = 1.f, EnemyHealth = 1.f, Stamina = 1.f;
		float LastTime = 0.f, HurtAt = -10.f, SpentAt = -10.f;
		float LessonAt = 0.f, NextLesson = .35f;
		uint8 Lesson = 0, Shown = 0;
		bool bSpent = false, bCritical = false;
	} Duel;
	class UTexture2D* CanvasMark(FName Name);

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<class UTexture2D>> Marks;
};
