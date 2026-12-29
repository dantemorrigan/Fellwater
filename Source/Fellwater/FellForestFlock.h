#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

class FFellForestFlock
{
public:
	explicit FFellForestFlock(AActor& Owner);
	bool Fly(float Seconds);

private:
	struct FSample
	{
		FVector3f Position, Normal;
	};
	void Sample(double Phase);
	TArray<FSample> Cycle;
	TArray<FVector> Points, Normals;
	TArray<TWeakObjectPtr<UProceduralMeshComponent>> Birds;
};
