#include "FellScore.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "FellSoundscape.h"
#include "GameFramework/Actor.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

namespace
{
	const TCHAR* ScorePath(EFellScore Scene)
	{
		switch (Scene)
		{
		case EFellScore::Title:   return TEXT("/Game/Dale/Audio/Score/MenuOfTheDamned.MenuOfTheDamned");
		case EFellScore::Radio:   return TEXT("/Game/Dale/Audio/Score/CountryRadio.CountryRadio");
		case EFellScore::Field:   return TEXT("/Game/Dale/Audio/Score/StartingField.StartingField");
		case EFellScore::House:   return TEXT("/Game/Dale/Audio/Score/HouseUnderMoon.HouseUnderMoon");
		case EFellScore::Village: return TEXT("/Game/Dale/Audio/Score/NightVillage.NightVillage");
		default: return nullptr;
		}
	}

	void PlaceRadio(UAudioComponent& Radio, AActor& Driver)
	{
		// FollowSeat moves the capsule with the seat, independently of free look.
		// Sedan.bin puts GaugeRadio at (41, 0, 81) and Eye at (-19, -36, 114).
		const auto* Eyes = Driver.FindComponentByClass<UCameraComponent>();
		const FVector Seat = Eyes ? Eyes->GetRelativeLocation() : FVector::ZeroVector;
		Radio.SetupAttachment(Driver.GetRootComponent());
		Radio.SetRelativeLocation(Seat + FVector(60., 36., -33.));

		FSoundAttenuationSettings Cabin;
		Cabin.bAttenuate = false;
		Cabin.bSpatialize = true;
		Cabin.bEnableReverbSend = false;
		Cabin.NonSpatializedRadiusStart = 150.f;
		Cabin.NonSpatializedRadiusEnd = 20.f;
		Radio.AdjustAttenuation(Cabin);
	}
}

void FFellScore::Stop()
{
	if (Loading)
	{
		Loading->CancelHandle();
		Loading.Reset();
	}
	if (Track.IsValid()) { Track->Stop(); }
	Track.Reset();
	Mix.Reset();
	Owner.Reset();
	Current = EFellScore::Silent;
}

float FFellScore::FadeOut()
{
	float Fade = 0.f;
	if (Track.IsValid())
	{
		Fade = Current == EFellScore::Radio ? .08f : Current == EFellScore::Title ? .24f : 1.25f;
		UE_LOG(LogTemp, Display, TEXT("Score: fade %s over %.2f s"), ScorePath(Current), Fade);
		Track->FadeOut(Fade, 0.f, EAudioFaderCurve::SCurve);
		Track.Reset(); // Auto-destroy at the end of the fade.
	}
	Stop(); // Also cancel a request that has not finished loading.
	return Fade;
}

void FFellScore::Tick(AActor& Listener, EFellScore Scene, bool bDialogue, bool bDanger, float DeltaSeconds)
{
	if (Scene != Current || (Scene != EFellScore::Silent && Owner.Get() != &Listener))
	{
		FadeOut();
		const TCHAR* Path = ScorePath(Scene);
		if (!Path) { return; }
		Current = Scene;
		Owner = &Listener;
		Mix = Listener.FindComponentByClass<UFellSoundscape>();
		Loading = UAssetManager::GetStreamableManager().RequestAsyncLoad(FSoftObjectPath(Path));
	}
	if (!Loading && !Track.IsValid()) { return; }

	const bool bRadio = Scene == EFellScore::Radio;
	const float Volume = !Mix.IsValid() ? 1.f : bRadio ? Mix->RadioVolume() : Mix->MusicVolume();
	const float Duck = bDanger ? .14f : bDialogue ? .32f : 1.f;
	const float Target = Volume * Duck * (bRadio ? .36f : .24f);
	if (Loading)
	{
		if (!Loading->HasLoadCompleted()) { return; }
		USoundWave* Wave = Loading->GetLoadedAsset<USoundWave>();
		if (!Wave)
		{
			UE_LOG(LogTemp, Warning, TEXT("Score: cannot load %s"), ScorePath(Scene));
			Loading.Reset();
			return;
		}
		auto* Audio = NewObject<UAudioComponent>(&Listener);
		Audio->SetAutoActivate(false);
		Audio->bAutoDestroy = true;
		Audio->bStopWhenOwnerDestroyed = true;
		Audio->bIsUISound = false;
		Audio->bAllowSpatialization = bRadio;
		if (bRadio) { PlaceRadio(*Audio, Listener); }
		Audio->SetSound(Wave);
		Audio->SetVolumeMultiplier(Target);
		Audio->RegisterComponent();
		Loading.Reset();
		const float Intro = Scene == EFellScore::Title ? .45f : bRadio ? .55f : 2.1f;
		Audio->FadeIn(Intro, 1.f, 0.f, EAudioFaderCurve::SCurve);
		if (IsValid(Audio) && Audio->IsPlaying())
		{
			Track = Audio;
			UE_LOG(LogTemp, Display, TEXT("Score: playing %s"), ScorePath(Scene));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("Score: could not start %s"), ScorePath(Scene));
			if (IsValid(Audio)) { Audio->DestroyComponent(); }
		}
		return;
	}

	// A slower release keeps the mix from surging in short gaps between lines.
	const float Level = Track->VolumeMultiplier;
	if (Level != Target)
	{
		const float Speed = Target < Level ? 16.f : 2.3f;
		Track->SetVolumeMultiplier(FMath::FInterpTo(Level, Target, DeltaSeconds, Speed));
	}
}
