#pragma once

#include "CoreMinimal.h"

class AActor;
class UAudioComponent;
class UFellSoundscape;
struct FStreamableHandle;

enum class EFellScore { Silent, Radio, Field, House, Village, Title };

class FFellScore
{
public:
	void Tick(AActor& Listener, EFellScore Scene, bool bDialogue, bool bDanger, float DeltaSeconds);
	float FadeOut();
	void Stop();

private:
	EFellScore Current = EFellScore::Silent;
	TWeakObjectPtr<AActor> Owner;
	TWeakObjectPtr<UFellSoundscape> Mix;
	TWeakObjectPtr<UAudioComponent> Track;
	TSharedPtr<FStreamableHandle> Loading;
};
