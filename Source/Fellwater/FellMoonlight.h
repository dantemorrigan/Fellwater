#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "FellMoonlight.generated.h"

class UDirectionalLightComponent;

UCLASS()
class FELLWATER_API UFellMoonlight : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void OnWorldEndPlay(UWorld& InWorld) override;

private:
	void UpdateLight();

	TWeakObjectPtr<UDirectionalLightComponent> Moon;
	float BaseIntensity = 0.f;
	FTimerHandle PulseTimer;
};
