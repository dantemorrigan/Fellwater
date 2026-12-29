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
		float Visibility = 1.f;
	};
	TArray<FLayer> Layers;
	TWeakObjectPtr<class APlayerController> HearthView;
	double NextDrift = 0.;
	int32 DensityGroup = 0;
};
