#include "ValeMist.h"

#include "Components/LocalFogVolumeComponent.h"
#include "Engine/LocalFogVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"

FValeMist::FValeMist(UWorld* World)
{
	for (TActorIterator<ALocalFogVolume> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("ValeMist"))) { continue; }
		ULocalFogVolumeComponent* Fog = It->GetComponent();
		if (!Fog || Fog->Mobility != EComponentMobility::Movable) { continue; }
		const FVector Anchor = Fog->GetComponentLocation();
		const double Phase = Anchor.X * .00073 + Anchor.Y * .00041;
		const double Radius = Fog->GetComponentScale().GetMax() * Fog->GetBaseVolumeSize();
		Layers.Add(FLayer{Fog, Anchor, Fog->RadialFogExtinction, Fog->HeightFogExtinction, Phase, FMath::Min(Radius * .18, 960.)});
	}
	UE_LOG(LogTemp, Display, TEXT("%s: %d drifting mist layers"), *World->GetMapName(), Layers.Num());
}

void FValeMist::Tick(double Time)
{
	if (Time < NextDrift) { return; }
	NextDrift = Time + .08;
	// Density setters rebuild the render proxy. Update them less often than the transforms.
	const bool bDensity = Time >= NextDensity;
	if (bDensity) { NextDensity = Time + .4; }
	for (const FLayer& Layer : Layers)
	{
		ULocalFogVolumeComponent* Fog = Layer.Fog.Get();
		if (!Fog) { continue; }
		const double Drift = Time * (.052 + .014 * FMath::Cos(Layer.Phase));
		const FVector Offset(.17 * FMath::Sin(Drift * .72 + Layer.Phase), FMath::Sin(Drift + Layer.Phase), 0.);
		Fog->SetWorldLocation(Layer.Anchor + Offset * Layer.Travel);
		if (bDensity)
		{
			const float Gain = 1.f + .11f * float(FMath::Sin(Time * .094 + Layer.Phase * 1.7));
			Fog->SetRadialFogExtinction(Layer.Radial * Gain);
			Fog->SetHeightFogExtinction(Layer.Height * Gain);
		}
	}
}
