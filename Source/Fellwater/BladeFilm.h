#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTexture2D;

// A thin, adherent film and mobile beads share one blade-space texture.
class FBladeFilm
{
public:
	void Bind(UStaticMeshComponent& Blade);
	void Advance(const FTransform& Blade, double Dt, double Depth);

private:
	struct FBead
	{
		FVector2D Point, Speed;
		double Radius;
	};
	void Dab(FVector2D Centre, double Radius, double Amount);
	void Upload();
	TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Surfaces;
	TWeakObjectPtr<UTexture2D> Film;
	TArray<FColor> Pixels;
	TArray<FBead> Beads;
	FVector PreviousPoint = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	double PreviousDepth = 0., Age = 0., Feed = 0.;
	bool Active = false;
};
