#pragma once

#include "CoreMinimal.h"

class APawn;
class AFellWight;
class UFellSword;

class FFellFinale
{
public:
	void Init(APawn* Pawn, FVector MonsterLocation);
	bool Update(float Delta, bool Started);
	double ExecutionTime() const;

private:
	TWeakObjectPtr<AFellWight> Creature;
	TWeakObjectPtr<UFellSword> Sword;
	FVector Origin = FVector::ZeroVector;
	FRotator EntryLook = FRotator::ZeroRotator;
	double StartYaw = 0.;
	double Time = 0.;
	double Settling = 0.;
	bool bStarted = false;
};
