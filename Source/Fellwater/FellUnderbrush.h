#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialParameterCollectionInstance;

// The scripted encounter keeps the walker stationary. Borrow its existing
// foliage contact field for the moving Hollow until the encounter ends.
class FFellUnderbrush
{
public:
	explicit FFellUnderbrush(AActor& Owner);
	~FFellUnderbrush();
	FFellUnderbrush(const FFellUnderbrush&) = delete;
	FFellUnderbrush& operator=(const FFellUnderbrush&) = delete;

	void Tick(FVector Feet, FVector KnuckleL, FVector KnuckleR, FVector ToeL, FVector ToeR,
		float Dt, float Cycle);

private:
	void BeginContact();
	void Footfalls(const FVector (&Points)[4], float Cycle);

	TWeakObjectPtr<AActor> Walker;
	TWeakObjectPtr<UMaterialParameterCollectionInstance> Wind;
	FDelegateHandle PostActors;
	FLinearColor Previous[6], Contact[6];
	FVector Wake = FVector::ZeroVector;
	float LastCycle = -1.f, SinceStep = 1.f, Side = 0.f, Pace = 0.f;
	int32 Steps = 0;
};
