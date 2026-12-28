#pragma once

#include "CoreMinimal.h"

struct FValeMist
{
	explicit FValeMist(UWorld* World);
	void Tick(double Time);

private:
	struct FLayer
	{
		TWeakObjectPtr<class ULocalFogVolumeComponent> Fog;
		FVector Anchor;
		float Radial;
		float Height;
		double Phase;
		double Travel;
	};
	TArray<FLayer> Layers;
	double NextDrift = 0.;
	double NextDensity = 0.;
};
