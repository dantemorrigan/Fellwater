#include "FellMoonlight.h"
#include "FellEpilogue.h"
#include "FellLevel.h"
#include "HearthResidents.h"

#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"

void UFellMoonlight::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	const bool bCliff = FellLevel::IsTitanCliff(&InWorld);
	if (FellLevel::IsHearth(&InWorld))
	{
		FFellEpilogue::PrepareHearth(InWorld);
		InWorld.SpawnActor<AHearthResidents>();
	}
	else if (!bCliff && !FellLevel::IsMoonfall(&InWorld)) { return; }

	for (TActorIterator<ADirectionalLight> It(&InWorld); It; ++It)
	{
		if (bCliff && !It->ActorHasTag(TEXT("CliffMoon"))) { continue; }
		auto* Light = It->FindComponentByClass<UDirectionalLightComponent>();
		if (!Light || Light->Mobility != EComponentMobility::Movable) { continue; }

		Moon = Light;
		BaseIntensity = Light->Intensity;
		InWorld.GetTimerManager().SetTimer(PulseTimer, this, &UFellMoonlight::UpdateLight, .08f, true);
		UE_LOG(LogTemp, Display, TEXT("Moonlight: %s, base %.2f lux"), *InWorld.GetMapName(), BaseIntensity);
		break;
	}
}

void UFellMoonlight::UpdateLight()
{
	if (UDirectionalLightComponent* Light = Moon.Get())
	{
		// Match the two slow waves in the sky material, including after pause and travel.
		const double Time = GetWorld()->GetTimeSeconds();
		const double Pulse = .72 * FMath::Sin(.34 * Time) + .28 * FMath::Sin(.137 * Time);
		Light->SetIntensity(BaseIntensity * (1.f + .065f * float(Pulse)));
	}
}

void UFellMoonlight::OnWorldEndPlay(UWorld& InWorld)
{
	if (PulseTimer.IsValid()) { InWorld.GetTimerManager().ClearTimer(PulseTimer); }
	if (Moon.IsValid()) { Moon->SetIntensity(BaseIntensity); }
	Super::OnWorldEndPlay(InWorld);
}
