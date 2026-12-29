#pragma once

#include "CoreMinimal.h"

class AActor;
class UAudioComponent;

namespace FellJourneyAudio
{
	void Play(AActor& Owner, const TCHAR* Name, float Volume = 1.f);
	void At(AActor& Owner, const TCHAR* Name, FVector Position, float Volume);
	void Steps(AActor& Owner, FVector At, float Amount, int32 Foot);
	UAudioComponent* StartEngine(AActor& Owner);
}
