#pragma once

#include "CoreMinimal.h"

class APawn;
class UAudioComponent;

class FFellCubeAudio
{
public:
	void Init(APawn* Knight);
	void SkipPickup() { BeforeLift = 2.f; }
	void Update(float Dt, float Inspect, float Burn, float SpinSpeed, float Glow);

private:
	enum ECue { Sleeve, Contact, Splash, Glide, Field, Glint, Flash, Pull, Count };
	TWeakObjectPtr<UAudioComponent> Voices[Count];
	float BeforeLift = -1.f, BeforeBurn = -1.f;
	float Motion = 0.f, Focus = 0.f, NextGlint = 0.f;
	bool bAligned = false;
};
