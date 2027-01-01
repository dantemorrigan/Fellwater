#pragma once

#include "CoreMinimal.h"

class AActor;
class UAudioComponent;
class USoundAttenuation;

namespace FellJourneyAudio
{
	void Play(AActor& Owner, const TCHAR* Name, float Volume = 1.f);
	UAudioComponent* At(AActor& Owner, const TCHAR* Name, FVector Position, float Volume,
		float Rate = 1.f, USoundAttenuation* Attenuation = nullptr);
	void Steps(AActor& Owner, FVector At, float Amount, int32 Foot);
	UAudioComponent* StartEngine(AActor& Owner);
}
