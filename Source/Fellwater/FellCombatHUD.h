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
	class UTexture2D* CanvasMark(FName Name);

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<class UTexture2D>> Marks;
};
