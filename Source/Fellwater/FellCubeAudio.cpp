#include "FellCubeAudio.h"
#include "FellCubeMotion.h"

#include "Components/AudioComponent.h"
#include "FellSoundscape.h"
#include "GameFramework/Pawn.h"
#include "Sound/SoundWave.h"

void FFellCubeAudio::Init(APawn* Knight)
{
	// Register on the pawn before warmup. The quiet, close sounds stay
	// centred on the listener and stop with the valley on travel.
	auto Load = [&](ECue Cue, const TCHAR* Path)
	{
		USoundWave* Wave = LoadObject<USoundWave>(nullptr, Path);
		if (!Wave) { return; }
		auto* Voice = NewObject<UAudioComponent>(Knight);
		Voice->SetAutoActivate(false);
		Voice->bAllowSpatialization = false;
		Voice->SetSound(Wave);
		Voice->RegisterComponent();
		Voices[Cue] = Voice;
	};
	Load(Sleeve, TEXT("/Game/Dale/Audio/Gear3.Gear3"));
	Load(Contact, TEXT("/Game/Dale/Knight/HitStone.HitStone"));
	Load(Splash, TEXT("/Game/Dale/Audio/Splash2.Splash2"));
	Load(Glide, TEXT("/Game/Dale/Knight/SwingB.SwingB"));
	Load(Field, TEXT("/Game/Dale/Storm/CubeField.CubeField"));
	Load(Glint, TEXT("/Game/Dale/Storm/CubeGlint.CubeGlint"));
	Load(Flash, TEXT("/Game/Dale/Storm/CubeFlash.CubeFlash"));
	Load(Pull, TEXT("/Game/Dale/Storm/CubePull.CubePull"));
}

void FFellCubeAudio::Update(float Dt, float Inspect, float Burn, float SpinSpeed, float Glow)
{
	UAudioComponent* Loop = Voices[Field].Get();
	if (Inspect < 0.f || !Loop) { return; }
	const float Mix = UFellSoundscape::EffectsVolumeFor(Loop->GetWorld());
	auto Play = [&](ECue Cue, float Gain, float Pitch)
	{
		UAudioComponent* Voice = Voices[Cue].Get();
		if (Voice && Mix > 0.f)
		{
			Voice->SetVolumeMultiplier(Gain * Mix);
			Voice->SetPitchMultiplier(Pitch);
			Voice->Play();
		}
	};
	auto Lift = [&](float At) { return BeforeLift < At && Inspect >= At; };
	auto Transition = [&](float At) { return BeforeBurn < At && Burn >= At; };

	if (Lift(.25f)) { Play(Sleeve, .17f, .81f); }
	if (Lift(FellCubeMotion::Contact)) { Play(Contact, .12f, 1.24f); }
	if (Lift(FellCubeMotion::Pickup)) { Play(Splash, .26f, 1.18f); }
	if (Lift(3.24f)) { Play(Sleeve, .14f, .94f); }
	if (Lift(FellCubeMotion::LiftOff)) { Play(Glide, .13f, .64f); }

	// Vary the existing resonance continuously while turning. A single
	// overtone identifies the star without chattering on the aim boundary.
	const bool bAlignedNow = Glow > 0.f && Inspect >= FellCubeMotion::InspectReady && Burn < 0.f;
	if (bAlignedNow && !bAligned && Inspect >= NextGlint)
	{
		Play(Glint, .69f, 1.15f);
		NextGlint = Inspect + 1.7f;
	}
	bAligned = bAlignedNow;
	Motion = FMath::FInterpTo(Motion, FMath::SmoothStep(0.f, 150.f, SpinSpeed), Dt, 8.f);
	Focus = FMath::FInterpTo(Focus, bAlignedNow ? 1.f : 0.f, Dt, 6.f);
	const float Float = FMath::SmoothStep(FellCubeMotion::LiftOff, FellCubeMotion::InspectReady, Inspect);
	const float Surge = FMath::Sin(UE_PI*Float);
	const float Rise = FMath::SmoothStep(FellCubeMotion::Pickup, FellCubeMotion::LiftOff, Inspect);
	const float Charge = FMath::SmoothStep(0.f,1.f,Glow);
	const float Dark = FMath::SmoothStep(.88f, 2.22f, Burn);
	const float Level = Mix * Rise * (1.f - Dark) *
		(.22f + .17f * Float + .13f * Surge + .14f * Motion + .11f * Focus + .23f * Charge);
	if (Level > .0001f)
	{
		Loop->SetVolumeMultiplier(Level);
		Loop->SetPitchMultiplier(.58f + .24f * Float + .10f * Surge + .21f * Motion + .12f * Focus + .28f * Charge - .55f * Dark);
		if (!Loop->IsPlaying()) { Loop->Play(); }
	}
	else if (Loop->IsPlaying()) { Loop->Stop(); }

	if (Transition(FellCubeMotion::Ignition)) { Play(Flash, .93f, 1.f); }
	// The ring dies out before the air starts rushing into the cube.
	if (Transition(2.60f)) { Play(Pull, .91f, 1.f); }
	if (Transition(4.31f)) { Play(Glide, .25f, .58f); }
	BeforeLift = Inspect;
	BeforeBurn = Burn;
}
