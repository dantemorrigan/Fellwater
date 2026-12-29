#include "ValeMist.h"
#include "FellLevel.h"

#include "Components/LocalFogVolumeComponent.h"
#include "Engine/LocalFogVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

FValeMist::FValeMist(UWorld* World)
{
	if (FellLevel::IsHearth(World)) { HearthView = World->GetFirstPlayerController(); }
	for (TActorIterator<ALocalFogVolume> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("ValeMist"))) { continue; }
		ULocalFogVolumeComponent* Fog = It->GetComponent();
		if (!Fog || Fog->Mobility != EComponentMobility::Movable) { continue; }
		const FVector Anchor = Fog->GetComponentLocation();
		const double Phase = Anchor.X * .00073 + Anchor.Y * .00041;
		const double Radius = Fog->GetComponentScale().GetMax() * Fog->GetBaseVolumeSize();
		Layers.Add(FLayer{Fog, Anchor, Fog->RadialFogExtinction, Fog->HeightFogExtinction, Phase, FMath::Min(Radius * .18, 960.)});
		if (HearthView.IsValid())
		{
			// Order the overlapping banks along the ascent. A turn or head bob
			// must not flip their blend order at equal camera distances.
			Fog->FogSortPriority = FMath::Clamp(-FMath::RoundToInt(Anchor.X / 500.), -127, 127);
			Fog->MarkRenderStateDirty();
		}
	}
	UE_LOG(LogTemp, Display, TEXT("%s: %d drifting mist layers"), *World->GetMapName(), Layers.Num());
}

void FValeMist::Tick(double Time)
{
	if (Time < NextDrift) { return; }
	APlayerController* Viewer = HearthView.Get();
	NextDrift = Time + (Viewer ? .03 : .08);
	FVector Eye = FVector::ZeroVector;
	if (Viewer)
	{
		FRotator Look;
		Viewer->GetPlayerViewPoint(Eye, Look);
	}
	// Density changes recreate the fog render proxy. Stagger the same
	// 0.4 s cycle so a whole valley never rebuilds on a single frame.
	constexpr int32 Groups = 5;
	for (int32 Index = 0; Index < Layers.Num(); ++Index)
	{
		FLayer& Layer = Layers[Index];
		ULocalFogVolumeComponent* Fog = Layer.Fog.Get();
		if (!Fog) { continue; }
		if (Viewer)
		{
			// Hearth has 35 moving banks plus three at Vespers. UE 5.9
			// keeps only 32 per view. The widest 400 m span contains 26
			// moving banks, so blend them out before the renderer drops one.
			const double Distance = FVector::Distance(Eye, Layer.Anchor);
			const float Weight = float(1. - FMath::SmoothStep(14700., 20000., Distance));
			if (Weight != Layer.Visibility)
			{
				if (Weight == 0.f || Layer.Visibility == 0.f) { Fog->SetVisibility(Weight > 0.f); }
				Layer.Visibility = Weight;
				Fog->SetRadialFogExtinction(Layer.Radial * Weight);
				Fog->SetHeightFogExtinction(Layer.Height * Weight);
			}
			if (Weight == 0.f) { continue; }
		}
		const double Drift = Time * (.052 + .014 * FMath::Cos(Layer.Phase));
		const FVector Offset(.17 * FMath::Sin(Drift * .72 + Layer.Phase), FMath::Sin(Drift + Layer.Phase), 0.);
		Fog->SetWorldLocation(Layer.Anchor + Offset * Layer.Travel);
		if (!Viewer && Index % Groups == DensityGroup)
		{
			const float Gain = 1.f + .11f * float(FMath::Sin(Time * .094 + Layer.Phase * 1.7));
			Fog->SetRadialFogExtinction(Layer.Radial * Gain);
			Fog->SetHeightFogExtinction(Layer.Height * Gain);
		}
	}
	DensityGroup = (DensityGroup + 1) % Groups;
}
