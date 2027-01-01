#include "FellSoundscape.h"
#include "FellBeck.h"
#include "FellDialogue.h"
#include "FellJourneyAudio.h"

#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellLevel.h"
#include "FellWildlife.h"
#include "GreatHall.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/ReverbEffect.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogFellSound, Log, All);

namespace
{
	const FName HallReverbTag(TEXT("BlackspireVault"));
	const FVector GateArch(25, 0, 1260);
	const FVector RoofRunoff(3100, -630, 28);
	const FVector StairWell(3600, 0, -30);
	constexpr float RumbleLevel = .81f;
	constexpr float SlideLevel = .59f;
	constexpr float PortalReach = 1090.f;

	// Same survey and cubic tangents as Tools/topography.py. Coordinates are in metres.
	double SurveyCurve(TConstArrayView<FVector2D> Points, double X)
	{
		const int32 Last = Points.Num() - 1;
		int32 I = 0;
		while (I < Last - 1 && X > Points[I + 1].X) { ++I; }
		const auto& A = Points[FMath::Max(I - 1, 0)];
		const auto& B = Points[I];
		const auto& C = Points[I + 1];
		const auto& D = Points[FMath::Min(I + 2, Last)];
		const double Span = C.X - B.X;
		const double M = Span * (C.Y - A.Y) / (C.X - A.X);
		const double N = Span * (D.Y - B.Y) / (D.X - B.X);
		return FMath::CubicInterp(B.Y, M, C.Y, N, FMath::Clamp((X - B.X) / Span, 0.0, 1.0));
	}

	double BeckY(double X)
	{
		return FellBeck::FSection(X).Centre;
	}

	using FellBeck::WaterLevel;

	FVector NearestStreamPoint(const FVector& Listener)
	{
		// Only bends within audible range can contribute. Project onto one-metre chords.
		const int32 Center = FMath::Clamp(FMath::RoundToInt32(Listener.X / 100.0), -299, 420);
		const int32 Start = FMath::Max(-299, Center - 32);
		const int32 End = FMath::Min(420, Center + 32);
		FVector A = 100.0 * FVector(Start, BeckY(Start), WaterLevel(Start));
		FVector Best = A;
		for (int32 X = Start + 1; X <= End; ++X)
		{
			const FVector B = 100.0 * FVector(X, BeckY(X), WaterLevel(X));
			const FVector Point = FMath::ClosestPointOnSegment(Listener, A, B);
			if (FVector::DistSquared(Point, Listener) < FVector::DistSquared(Best, Listener))
			{
				Best = Point;
			}
			A = B;
		}
		return Best;
	}

	FSoundAttenuationSettings Spatial(float Near, float Far)
	{
		FSoundAttenuationSettings Settings;
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Settings.AttenuationShapeExtents = FVector(Near, 0, 0);
		Settings.FalloffDistance = Far - Near;
		Settings.dBAttenuationAtMax = -42.0f;
		Settings.NonSpatializedRadiusStart = Near + 240.0f;
		Settings.NonSpatializedRadiusEnd = Near * 0.55f;
		return Settings;
	}

	// Hysteresis keeps the apparent direction stable between two adjacent trees.
	FVector ClosestSource(const TArray<FVector>& Points, const FVector& Ear, FVector Current, bool bReset)
	{
		double Best = bReset ? DBL_MAX : FVector::DistSquared(Ear, Current) * 0.8;
		for (const FVector& Point : Points)
		{
			const double Distance = FVector::DistSquared(Ear, Point);
			if (Distance < Best)
			{
				Best = Distance;
				Current = Point;
			}
		}
		return Current;
	}
}

UFellSoundscape::UFellSoundscape()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.05f;
	// The six loops follow ELayer order. Keep soft references on the default object for cooking.
	for (const TCHAR* Name : {TEXT("Meadow"), TEXT("Stream"), TEXT("FellWind"),
		TEXT("Leaves"), TEXT("Riffle"), TEXT("MeadowLife")})
	{
		Sources.Emplace(FSoftObjectPath(FString::Printf(TEXT("/Game/Dale/Audio/%s.%s"), Name, Name)));
	}
	Grass = AddBank(TEXT("Grass"), 6);
	Gravel = AddBank(TEXT("Gravel"), 5);
	Splash = AddBank(TEXT("Splash"), 6);
	Boots = AddBank(TEXT("Boot"), 4);
	Brush = AddBank(TEXT("Brush"), 4);
	Gear = AddBank(TEXT("Gear"), 4);
	Breath = AddBank(TEXT("Breath"), 4);
	Birds = AddBank(TEXT("Bird"), 6);
	ArmourWalk = AddBank(TEXT("ArmourWalk"), 5);
	ArmourRun = AddBank(TEXT("ArmourRun"), 4);
	Earth = AddBank(TEXT("Earth"), 6);
	LeafStep = AddBank(TEXT("LeafStep"), 4);
	MenuLeaf = AddBank(TEXT("MenuLeaf"), 3);
	MenuClasp = AddBank(TEXT("MenuClasp"), 2);
}

UFellSoundscape::FBank UFellSoundscape::AddBank(const TCHAR* Name, int32 Count)
{
	FBank Bank{Sources.Num(), Count};
	for (int32 Index = 1; Index <= Count; ++Index)
	{
		Sources.Emplace(FSoftObjectPath(FString::Printf(TEXT("/Game/Dale/Audio/%s%d.%s%d"), Name, Index, Name, Index)));
	}
	return Bank;
}

USoundWave* UFellSoundscape::Pick(FBank& Bank)
{
	const int32 Choice = FMath::RandRange(0, Bank.Count - (Bank.Last < 0 ? 1 : 2));
	Bank.Last = Choice + int32(Bank.Last >= 0 && Choice >= Bank.Last);
	return Clips[Bank.First + Bank.Last];
}

void UFellSoundscape::SetVolumes(float Ambience, float Effects, float Music, float Voice, float Radio)
{
	EffectsVolume = FMath::Clamp(Effects, 0.f, 1.f);
	AmbienceVolume = FMath::Clamp(Ambience, 0.f, 1.f);
	MusicLevel = FMath::Clamp(Music, 0.f, 1.f);
	VoiceLevel = FMath::Clamp(Voice, 0.f, 1.f);
	RadioLevel = FMath::Clamp(Radio, 0.f, 1.f);
	for (int32 Layer = 0; Layer < Beds.Num(); ++Layer)
	{
		if (Beds[Layer]) { Beds[Layer]->SetVolumeMultiplier(BedLevels[Layer] * AmbienceVolume * StoryAmbience); }
	}
	if (BirdVoice.IsValid()) { BirdVoice->SetVolumeMultiplier(BirdLevel * AmbienceVolume); }
	if (FloorRumble.IsValid()) { FloorRumble->SetVolumeMultiplier(RumbleLevel * EffectsVolume); }
	if (FloorSlide.IsValid()) { FloorSlide->SetVolumeMultiplier(SlideLevel * EffectsVolume); }
	if (PortalHum && bInCrypt) { UpdatePortal(GetOwner()->GetActorLocation() - HallOrigin, 0.f); }
}

float UFellSoundscape::EffectsVolumeFor(UWorld* World)
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	const auto* Mix = Player ? Player->FindComponentByClass<UFellSoundscape>() : nullptr;
	return Mix ? Mix->EffectsVolume : 1.f;
}

void UFellSoundscape::PauseTitleAmbience(bool bPause)
{
	// Pausing the beds keeps slider previews from bringing the meadow back.
	SetComponentTickEnabled(!bPause);
	for (UAudioComponent* Bed : Beds)
	{
		if (Bed) { Bed->SetPaused(bPause); }
	}
	if (bPause && BirdVoice.IsValid()) { BirdVoice->Stop(); }
}

void UFellSoundscape::MenuClick(bool bConfirm)
{
	if (Clips.IsEmpty()) { return; }
	// A paused world has no game time. Limit only fast cursor sweeps and key repeats.
	const double Now = FPlatformTime::Seconds();
	if (!bConfirm && Now < NextMenuMove) { return; }
	NextMenuMove = Now + .065;
	if (bConfirm) { Play(MenuClasp, .36f, .97f, true); }
	else { Play(MenuLeaf, .16f, .92f, true); }
}

void UFellSoundscape::Play(FBank& Bank, float Gain, float Pitch, bool bUI)
{
	Gain *= EffectsVolume;
	if (Gain <= 0.f) { return; }
	USoundWave* Wave = Pick(Bank);
	if (!Wave) { return; }
	Pitch *= FMath::FRandRange(0.95f, 1.05f);
	if (bUI)
	{
		// UI sounds play during pause. Let the clasp finish across map travel.
		UGameplayStatics::SpawnSound2D(this, Wave, Gain, Pitch, 0.f, nullptr, &Bank == &MenuClasp);
	}
	else { UGameplayStatics::PlaySound2D(this, Wave, Gain, Pitch, 0.f, nullptr, GetOwner(), false); }
	if (bTraceAudio)
	{
		UE_LOG(LogFellSound, Display, TEXT("%s gain=%.3f pitch=%.2f"), *Wave->GetName(), Gain, Pitch);
	}
}

void UFellSoundscape::BrushPast(float Speed)
{
	if (Clips.IsEmpty()) { return; }
	const float Force = FMath::Clamp(Speed / 505.f, 0.f, 1.f);
	Play(Brush, .22f + .19f * Force, .79f + .24f * Force);
	BrushTime = .65f;
}

void UFellSoundscape::FindHabitats()
{
	if (!bNight)
	{
		for (TActorIterator<AFellWildlife> It(GetWorld()); It; ++It)
		{
			if (It->Group == EFellGroup::Butterflies) { Flowers.Add(It->GetActorLocation()); }
			if (It->Group == EFellGroup::Midges) { Rapids.Add(It->GetActorLocation()); }
		}
		// Boulders breaking the surface in the shallows, surveyed in metres.
		for (FVector2D Rock : {FVector2D(8.14, 6.82), FVector2D(11.52, 9.29), FVector2D(16.34, 8.62), FVector2D(23.0, 7.1)})
		{
			Rapids.Add(100.0 * FVector(Rock.X, Rock.Y, WaterLevel(Rock.X)));
		}
	}
	// The channel is one static mesh. Keep its render component for wet contacts.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		// The small ground decals in Tools/footing.py have no collision of their own.
		if (It->ActorHasTag(TEXT("FellwaterGroundMarks")))
		{
			const UDecalComponent* Mark = It->FindComponentByClass<UDecalComponent>();
			const UMaterialInterface* Material = Mark ? Mark->GetDecalMaterial() : nullptr;
			if (!Material) { continue; }
			const FName Name = Material->GetFName();
			EGround Surface;
			if (Name == TEXT("M_DriftLoam")) { Surface = EGround::Soil; }
			else if (Name == TEXT("M_DriftScree")) { Surface = EGround::Shingle; }
			else if (Name == TEXT("M_DriftFall")) { Surface = EGround::Litter; }
			else { continue; }
			GroundPatches.Add({Mark->GetComponentLocation(), FMath::Square(.8 * Mark->DecalSize.Y), Surface});
			continue;
		}
		if (const auto* Surface = Cast<AStaticMeshActor>(*It))
		{
			UStaticMeshComponent* Part = Surface->GetStaticMeshComponent();
			const FName Name = Part->GetStaticMesh() ? Part->GetStaticMesh()->GetFName() : NAME_None;
			if (Name == TEXT("SM_Beck") || Name == TEXT("SM_BeckCrater") || Name == TEXT("SM_Shallows"))
			{
				WaterSurface = Part;
			}
			else if (bNight && (Name == TEXT("tree_small_02_1k") || Name == TEXT("spruce_full_01") || Name == TEXT("spruce_half_01")))
			{
				Crowns.Add(Part->Bounds.Origin + FVector(0, 0, .4 * Part->Bounds.BoxExtent.Z));
			}
		}
		TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(*It);
		for (const UInstancedStaticMeshComponent* Group : Groups)
		{
			if (!Group->GetStaticMesh()) { continue; }
			const FName Mesh = Group->GetStaticMesh()->GetFName();
			if (bGreenForest && (Mesh == TEXT("SM_Bush_A") || Mesh == TEXT("SM_Bush_C")))
			{
				for (int32 I=0; I<Group->GetInstanceCount(); I+=4)
				{
					FTransform Bush;
					if (Group->GetInstanceTransform(I,Bush,true)) { Flowers.Add(Bush.GetLocation()+FVector(0,0,42)); }
				}
			}
			if (Mesh != TEXT("tree_small_02_1k") && Mesh != TEXT("spruce_full_01") && Mesh != TEXT("spruce_half_01")) { continue; }
			const FBox Box = Group->GetStaticMesh()->GetBoundingBox();
			const FVector Crown(0, 0, FMath::Lerp(Box.Min.Z, Box.Max.Z, 0.70));
			for (int32 Index = 0; Index < Group->GetInstanceCount(); ++Index)
			{
				FTransform Instance;
				if (Group->GetInstanceTransform(Index, Instance, true))
				{
					Crowns.Add(Instance.TransformPosition(Crown));
				}
			}
		}
	}
}

void UFellSoundscape::OpenHall()
{
	HallReverb = NewObject<UReverbEffect>(this);
	HallReverb->bBypassEarlyReflections = false;
	HallReverb->ReflectionsDelay = .038f;
	HallReverb->ReflectionsGain = .19f;
	HallReverb->LateDelay = .057f;
	HallReverb->DecayTime = 4.6f;
	HallReverb->DecayHFRatio = .53f;
	HallReverb->Diffusion = .86f;
	HallReverb->Gain = .43f;
	UGameplayStatics::ActivateReverbEffect(this, HallReverb, HallReverbTag, 1.f, .76f, .7f);

	CryptReverb = DuplicateObject<UReverbEffect>(HallReverb.Get(), this);
	CryptReverb->ReflectionsDelay = .014f;
	CryptReverb->ReflectionsGain = .31f;
	CryptReverb->LateDelay = .024f;
	CryptReverb->DecayTime = 1.9f;
	CryptReverb->DecayHFRatio = .41f;
	StoneImpact = LoadObject<USoundWave>(nullptr, TEXT("/Game/Dale/Knight/Stone.Stone"));

	HallRange = NewObject<USoundAttenuation>(this);
	auto& Range = HallRange->Attenuation;
	Range = Spatial(245, 8500);
	Range.dBAttenuationAtMax = -17.f;
	Range.bEnableReverbSend = true;
	Range.ReverbSendMethod = EReverbSendMethod::Manual;
	Range.ManualReverbSendLevel = .61f;
	Range.bAttenuateWithLPF = true;
	Range.LPFRadiusMin = 280.f;
	Range.LPFRadiusMax = 4600.f;
	Range.LPFFrequencyAtMin = 9300.f;
	Range.LPFFrequencyAtMax = 1450.f;

	// The ring retains the timbre of the cube, but never plays its activation cue.
	auto PortalVoice = [&](const TCHAR* Path) -> UAudioComponent*
	{
		USoundWave* Wave = LoadObject<USoundWave>(nullptr, Path);
		if (!Wave) { return nullptr; }
		auto* Voice = NewObject<UAudioComponent>(GetOwner());
		Voice->SetAutoActivate(false);
		Voice->SetSound(Wave);
		Voice->SetWorldLocation(HallOrigin + FGreatHall::Portal);
		auto NearRing = Spatial(170.f, PortalReach);
		NearRing.NonSpatializedRadiusStart = 128.f;
		NearRing.NonSpatializedRadiusEnd = 32.f;
		NearRing.StereoSpread = 64.f;
		NearRing.dBAttenuationAtMax = -32.f;
		Voice->AdjustAttenuation(NearRing);
		Voice->RegisterComponent();
		return Voice;
	};
	PortalHum = PortalVoice(TEXT("/Game/Dale/Storm/CubeField.CubeField"));
	PortalGlint = PortalVoice(TEXT("/Game/Dale/Storm/CubeGlint.CubeGlint"));
	if (PortalHum) { PortalHum->SetPitchMultiplier(.54f); }
	if (PortalGlint)
	{
		PortalGlint->bEnableHighPassFilter = true;
		PortalGlint->HighPassFilterFrequency = 1120.f;
	}
}

void UFellSoundscape::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HallReverb)
	{
		GetWorld()->GetTimerManager().ClearAllTimersForObject(this);
		UGameplayStatics::DeactivateReverbEffect(this, HallReverbTag);
		UE_LOG(LogFellSound, Display, TEXT("Blackspire audio: released vault reverb"));
	}
	Super::EndPlay(EndPlayReason);
}

void UFellSoundscape::PullHallLever(const FVector& Lever)
{
	if (!HallRange) { return; }
	HallNoiseTime = 11.f;
	if (EffectsVolume > 0.f)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Pick(MenuClasp), Lever, .52f * EffectsVolume, .55f, 0.f, HallRange);
		FellJourneyAudio::At(*GetOwner(), TEXT("Springs"), Lever, .68f, .43f, HallRange);
	}
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(Handle, this, &UFellSoundscape::RaiseHallRail, FGreatHall::LeverTime);
}

void UFellSoundscape::RaiseHallRail()
{
	if (EffectsVolume <= 0.f) { return; }
	FellJourneyAudio::At(*GetOwner(), TEXT("Springs"), HallOrigin + StairWell + FVector(0., 0., 115.), .75f, .37f, HallRange);
	UGameplayStatics::PlaySoundAtLocation(this, Pick(Gear), HallOrigin + StairWell, .51f * EffectsVolume, .53f, 0.f, HallRange);
}

void UFellSoundscape::MoveHallFloor(bool bMoving)
{
	if (!HallRange) { return; }
	UE_LOG(LogFellSound, Display, TEXT("Blackspire audio: floor %s"), bMoving ? TEXT("lowering") : TEXT("seated"));
	if (!bMoving)
	{
		if (FloorRumble.IsValid()) { FloorRumble->FadeOut(.18f, 0.f); }
		if (FloorSlide.IsValid()) { FloorSlide->FadeOut(.12f, 0.f); }
	}
	if (EffectsVolume <= 0.f) { return; }
	UGameplayStatics::PlaySoundAtLocation(this, StoneImpact, HallOrigin + StairWell,
		(bMoving ? .68f : .93f) * EffectsVolume, bMoving ? .46f : .32f, 0.f, HallRange);
	if (!bMoving) { return; }

	// The slow first layer carries the load as the slabs descend. The brighter
	// scrape starts when their edges clear the lip and the two halves part.
	FloorRumble = FellJourneyAudio::At(*GetOwner(), TEXT("Gravel"), HallOrigin + StairWell, RumbleLevel, .41f, HallRange);
	if (FloorRumble.IsValid())
	{
		FloorRumble->SetLowPassFilterEnabled(true);
		FloorRumble->SetLowPassFilterFrequency(405.f);
	}
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(Handle, this, &UFellSoundscape::SlideHallStone, .95f);
}

void UFellSoundscape::SlideHallStone()
{
	if (EffectsVolume <= 0.f) { return; }
	FloorSlide = FellJourneyAudio::At(*GetOwner(), TEXT("Gravel"), HallOrigin + StairWell + FVector(0., 270., 0.), SlideLevel, 1.02f, HallRange);
	UGameplayStatics::PlaySoundAtLocation(this, Pick(Gravel), HallOrigin + StairWell - FVector(0., 270., 0.), .61f * EffectsVolume, .49f, 0.f, HallRange);
}

void UFellSoundscape::EnterCrypt(bool bBelow)
{
	bInCrypt = bBelow;
	UReverbEffect* Room = bInCrypt ? CryptReverb.Get() : HallReverb.Get();
	UGameplayStatics::ActivateReverbEffect(this, Room, HallReverbTag, 1.f, bInCrypt ? .58f : .76f, .95f);
	bLoggedReturn = false;
	HallNoiseTime = FMath::FRandRange(2.1f, 4.7f);
	UE_LOG(LogFellSound, Display, TEXT("Blackspire audio: %s decay=%.1f s"),
		bInCrypt ? TEXT("crypt") : TEXT("nave"), Room->DecayTime);
}

void UFellSoundscape::UpdatePortal(const FVector& Listener, float Dt)
{
	const double Distance = FVector::Distance(Listener, FGreatHall::Portal);
	const float Mix = AmbienceVolume * StoryAmbience;
	if (!bInCrypt || Distance >= PortalReach || Mix <= 0.f)
	{
		if (PortalHum->IsPlaying()) { PortalHum->Stop(); }
		if (PortalGlint && PortalGlint->IsPlaying()) { PortalGlint->Stop(); }
		return;
	}
	const float Level = .043f * Mix;
	if (PortalHum->VolumeMultiplier != Level) { PortalHum->SetVolumeMultiplier(Level); }
	if (!PortalHum->IsPlaying())
	{
		PortalHum->FadeIn(.64f);
		UE_LOG(LogFellSound, Display, TEXT("Blackspire audio: dormant portal hum at %.1f m"), Distance * .01);
	}
	if (!PortalGlint) { return; }
	if (PortalGlint->VolumeMultiplier != .075f * Mix) { PortalGlint->SetVolumeMultiplier(.075f * Mix); }
	if (Distance > 585. || StoryAmbience < .99f) { return; }
	PortalQuiet -= Dt;
	if (PortalQuiet <= 0.f)
	{
		PortalGlint->SetPitchMultiplier(FMath::FRandRange(1.62f, 1.91f));
		PortalGlint->Play();
		PortalQuiet = FMath::FRandRange(9.f, 18.f);
		if (bTraceAudio) { UE_LOG(LogFellSound, Display, TEXT("Blackspire audio: portal tick at %.1f m"), Distance * .01); }
	}
}

void UFellSoundscape::HallStep(const FVector& Contact, float Force, float Pitch)
{
	const FVector Point = Contact - HallOrigin;
	if (EffectsVolume <= 0.f) { return; }
	USoundWave* Boot = Pick(Boots);
	if (!Boot) { return; }
	const bool bRunner = Point.Z > -15. && FMath::Abs(Point.Y) < 182. &&
		((Point.X > 255. && Point.X < 3155.) || (Point.X > 4041. && Point.X < 5655.));
	const float Gain = (bRunner ? .31f : .46f) * Force;
	Pitch *= FMath::FRandRange(.95f, 1.05f);
	UGameplayStatics::PlaySoundAtLocation(this, Boot, Contact, Gain * EffectsVolume, Pitch, 0.f, HallRange);

	// Below the landing, the far crypt wall replaces the gate as the discrete
	// return. The mixer supplies the diffuse tail. Preserve the original take.
	const FVector Reflection = bInCrypt ?
		FVector(FMath::Min(3450., Point.X), Point.Y > 0. ? -770. : 770., -510.) : GateArch;
	const float Delay = float(2. * FVector::Distance(Point, Reflection) / 34300.);
	const auto Return = FTimerDelegate::CreateUObject(this, &UFellSoundscape::ReturnStep,
		Boots.First + Boots.Last, Gain * (bInCrypt ? .26f : .39f), Pitch, Delay, HallOrigin + Reflection);
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(Handle, Return, Delay, false);
}

void UFellSoundscape::ReturnStep(int32 Clip, float Level, float Pitch, float Delay, FVector Reflection)
{
	if (EffectsVolume <= 0.f) { return; }
	UGameplayStatics::PlaySoundAtLocation(this, Clips[Clip], Reflection, Level * EffectsVolume, Pitch, 0.f, HallRange);
	if (!bLoggedReturn || bTraceAudio)
	{
		const UReverbEffect* Room = bInCrypt ? CryptReverb.Get() : HallReverb.Get();
		const bool bActive = UGameplayStatics::GetCurrentReverbEffect(this) == Room;
		UE_LOG(LogFellSound, Display, TEXT("Blackspire audio: %s return %.0f ms, vault active=%d decay=%.1f s"),
			*Clips[Clip]->GetName(), Delay * 1000.f, int32(bActive), Room->DecayTime);
		bLoggedReturn = true;
	}
}

void UFellSoundscape::HallNoise(const FVector& Listener)
{
	HallNoiseTime = FMath::FRandRange(7.5f, 15.f);
	if (AmbienceVolume <= 0.f || StoryAmbience < .95f) { return; }
	if (bInCrypt)
	{
		const bool bDrip = FMath::FRand() < .63f;
		const FVector Site = bDrip ? FVector(2100., -530., -820.) : FVector(930., 690., -740.);
		USoundWave* Wave = Pick(bDrip ? Splash : Brush);
		if (!Wave) { return; }
		// Keep only the falling water after the first heavy splash.
		const float Start = bDrip ? FMath::Max(0.f, Wave->GetDuration() - .28f) : 0.f;
		const float Pitch = bDrip ? FMath::FRandRange(1.41f, 1.8f) : FMath::FRandRange(.5f, .7f);
		const float Gain = (bDrip ? .19f : .095f) * AmbienceVolume * StoryAmbience;
		UGameplayStatics::PlaySoundAtLocation(this, Wave, HallOrigin + Site, Gain, Pitch, Start, HallRange);
		UE_LOG(LogFellSound, Display, TEXT("Blackspire audio: crypt %s at %s"), *Wave->GetName(), *Site.ToCompactString());
		return;
	}
	// Loose iron above the first bays, a splash under the breach, stone settling
	// on the blocked stair. Keep each source fixed even when the player turns.
	const bool bNearGate = Listener.X < 1830.;
	const bool bLeak = !bNearGate && Listener.X < 3970.;
	const FVector Site = bNearGate ? FVector(1580, 710, 1170) : bLeak ? RoofRunoff :
		FVector(4870, FMath::RandBool() ? 1140 : -1140, 425);
	USoundWave* Wave = Pick(bNearGate ? Gear : bLeak ? Splash : Gravel);
	if (!Wave) { return; }
	const float Gain = (bLeak ? .085f : .195f) * AmbienceVolume * StoryAmbience;
	const float Pitch = bLeak ? FMath::FRandRange(1.45f, 1.72f) : FMath::FRandRange(.43f, .64f);
	UGameplayStatics::PlaySoundAtLocation(this, Wave, HallOrigin + Site, Gain, Pitch, 0.f, HallRange);
	UE_LOG(LogFellSound, Display, TEXT("Blackspire audio: %s at %s gain=%.3f"), *Wave->GetName(), *Site.ToCompactString(), Gain);
}

void UFellSoundscape::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) { SetComponentTickEnabled(false); return; }
	bBlackwater = FellLevel::IsBlackwater(GetWorld());
	bGreenForest = bBlackwater && GetWorld()->URL.HasOption(TEXT("Story"));
	bHearth = FellLevel::IsHearth(GetWorld());
	bStillreach = FellLevel::IsStillreach(GetWorld());
	if (bHearth) { HallOrigin = FGreatHall::HearthOrigin; }
	bInHall = FellLevel::IsGreatHall(GetWorld());
	if (bInHall) { OpenHall(); }
	bNight = bBlackwater || bHearth || bStillreach || HallReverb || FellLevel::IsMoonfall(GetWorld()) || FellLevel::IsDuel(GetWorld());
#if !UE_BUILD_SHIPPING
	bReview = FParse::Param(FCommandLine::Get(), TEXT("FellAudioReview")) && GetWorld()->WorldType == EWorldType::Game;
	bTraceAudio = bReview || FParse::Param(FCommandLine::Get(), TEXT("FellProfile")) ||
		((bHearth || bInHall) && FParse::Param(FCommandLine::Get(), TEXT("GreatHallReview")));
#endif
	int32 Loaded = 0;
	for (const auto& Source : Sources)
	{
		USoundWave* Wave = Source.LoadSynchronous();
		Clips.Add(Wave);
		if (Wave) { ++Loaded; }
		else { UE_LOG(LogFellSound, Warning, TEXT("Missing %s"), *Source.ToString()); }
	}

	if (!HallReverb)
	{
		FindHabitats();
		BirdRange = NewObject<USoundAttenuation>(this);
		BirdRange->Attenuation = Spatial(1050, 5600);
		BirdTime = FMath::FRandRange(2.4f, 5.5f);
	}
	Beds.SetNumZeroed(LayerCount);
	const FVector Ear = GetOwner()->GetActorLocation();
	int32 LoopCount = 0;
	for (int32 Layer = 0; Layer < LayerCount; ++Layer)
	{
		if (bNight && Layer != Wind && Layer != (HallReverb ? Riffle : Canopy) &&
			!(bHearth && Layer == Riffle) && !(bGreenForest && Layer==Insects)) { continue; }
		if (!Clips[Layer]) { continue; }
		UAudioComponent* Voice = NewObject<UAudioComponent>(GetOwner());
		Beds[Layer] = Voice;
		Voice->SetAutoActivate(false);
		Voice->SetSound(Clips[Layer]);
		Voice->bAllowSpatialization = Layer != Meadow && Layer != Wind;
		Voice->SetWorldLocation(Ear);
		switch (Layer)
		{
		case Stream: Voice->AdjustAttenuation(Spatial(260, 3100)); break;
		case Canopy: Voice->AdjustAttenuation(Spatial(450, 2750)); break;
		case Riffle: Voice->AdjustAttenuation(Spatial(230, (bHearth || bInHall) ? 2650 : 1180)); break;
		case Insects: Voice->AdjustAttenuation(Spatial(240, 1220)); break;
		}
		if (bInHall || (bHearth && Layer == Riffle))
		{
			if (Layer == Riffle) { Voice->SetWorldLocation(HallOrigin + RoofRunoff); }
			Voice->SetPitchMultiplier(Layer == Wind ? .56f : .74f);
			// The filter setters only update an already active mixer voice.
			Voice->bEnableLowPassFilter = true;
			Voice->LowPassFilterFrequency = Layer == Wind ? 610.f : 3300.f;
		}
		Voice->RegisterComponent();
		if (Clips[Layer]->IsLooping()) { ++LoopCount; }
	}
	UpdateBeds(Ear, 0);
	int32 Voices = 0;
	for (UAudioComponent* Voice : Beds)
	{
		if (!Voice) { continue; }
		Voice->FadeIn(1.25f, 1.0f, FMath::FRandRange(0.0f, Voice->GetSound()->GetDuration() * 0.85f));
		Voices += int32(Voice->IsPlaying());
	}
	UE_LOG(LogFellSound, Display, TEXT("Loaded %d/%d waves, %d/%d loops, %d playing, %d trees, %d flowers, %d riffles"),
		Loaded, Clips.Num(), LoopCount, bNight ? ((bGreenForest || bHearth) ? 3 : 2) : int32(LayerCount), Voices, Crowns.Num(), Flowers.Num(), Rapids.Num());
}

void UFellSoundscape::UpdateBeds(const FVector& Listener, float Dt)
{
	const bool bReset = Dt == 0 || FVector::DistSquared(LastListener, Listener) > 300.0 * 300.0;
	LastListener = Listener;
	if (Beds[Stream])
	{
		Beds[Stream]->SetWorldLocation(NearestStreamPoint(Listener));
	}
	HabitatTime -= Dt;
	if (bReset || HabitatTime <= 0)
	{
		HabitatTime = 0.3f;
		auto Locate = [&](ELayer Layer, const TArray<FVector>& Sites)
		{
			if (Beds[Layer] && !Sites.IsEmpty())
			{
				const FVector Position = ClosestSource(Sites, Listener, Beds[Layer]->GetComponentLocation(), bReset);
				Beds[Layer]->SetWorldLocation(Position);
			}
		};
		Locate(Canopy, Crowns);
		Locate(Insects, Flowers);
		if (!bHearth) { Locate(Riffle, Rapids); }
	}

	const FVector Tree = Beds[Canopy] ? Beds[Canopy]->GetComponentLocation() : Listener;
	const double Open = Crowns.IsEmpty() ? 1.0 : FMath::SmoothStep(450.0, 1650.0, FVector::Distance(Listener, Tree));
	const double Height = FMath::SmoothStep(280.0, 1900.0, Listener.Z);
	// Follow the gust phase of the broadleaf material in Tools/breeze.py.
	const double Along = (Tree.X + 0.36 * Tree.Y) / 1.06283;
	const double Gust = FMath::Sin(Along * 0.0036 - GetWorld()->GetTimeSeconds() * 1.25 + 0.32);
	auto Level = [&](ELayer Layer, float Target)
	{
		if (UAudioComponent* Voice = Beds[Layer])
		{
			// Keep tracking the habitat mix while muted so it returns at the right level.
			float& LevelBeforeMix = BedLevels[Layer];
			LevelBeforeMix = Dt == 0 ? Target : FMath::FInterpTo(LevelBeforeMix, Target, Dt, 3.0f);
			const float Gain = LevelBeforeMix * AmbienceVolume * StoryAmbience;
			if (Dt == 0 || !FMath::IsNearlyEqual(Gain, Voice->VolumeMultiplier, 0.0001f))
			{
				Voice->SetVolumeMultiplier(Gain);
			}
		}
	};
	const FVector Local = Listener - HallOrigin;
	if (bHearth)
	{
		// Different entry/exit planes avoid switching the mix on every step at the sill.
		const bool Inside = Local.X > (bInHall ? -45. : 15.) && Local.X < 7200. &&
			FMath::Abs(Local.Y) < 1600. && Local.Z > -1050. && Local.Z < 2510.;
		if (Inside != bInHall)
		{
			bInHall = Inside;
			if (Inside)
			{
				if (!HallReverb) { OpenHall(); }
				else { EnterCrypt(false); }
			}
			else
			{
				UGameplayStatics::DeactivateReverbEffect(this, HallReverbTag);
				bInCrypt = false;
				if (PortalHum) { UpdatePortal(Local, Dt); }
			}
			if (Beds[Wind])
			{
				Beds[Wind]->SetLowPassFilterEnabled(Inside);
				if (!Inside) { Beds[Wind]->SetPitchMultiplier(1.f); }
			}
		}
		Level(Inside ? Canopy : Riffle, 0.f);
	}
	if (bInHall)
	{
		// Do not swap the reverb twice during a jump on the winding stair.
		if (Local.Z < -510. && !bInCrypt) { EnterCrypt(true); }
		else if (Local.Z > -270. && bInCrypt) { EnterCrypt(false); }
		if (PortalHum) { UpdatePortal(Local, Dt); }
		const double Depth = FMath::SmoothStep(300., 745., -Local.Z);
		const double Breach = 1. - FMath::SmoothStep(300., 2340., FVector::Dist2D(Local, RoofRunoff));
		const double Time = GetWorld()->GetTimeSeconds();
		const double Draft = .036 + .029 * FMath::Sin(.67 * Time + .84 * FMath::Sin(.29 * Time));
		Level(Wind, FMath::Lerp(.059 + .009 * Gust + .04 * Breach, Draft, Depth));
		Level(Riffle, .092 * (1. - Depth));
		const float Pitch = float(.56 - .21 * Depth);
		if (Beds[Wind] && !FMath::IsNearlyEqual(Beds[Wind]->PitchMultiplier, Pitch, .001f))
		{
			Beds[Wind]->SetPitchMultiplier(Pitch);
			Beds[Wind]->LowPassFilterFrequency = float(610. - 335. * Depth);
			Beds[Wind]->SetLowPassFilterFrequency(Beds[Wind]->LowPassFilterFrequency);
		}
		HallNoiseTime -= Dt;
		if (HallNoiseTime <= 0.f) { HallNoise(Local); }
		return;
	}
	if (bNight)
	{
		Level(Wind, bStillreach ? .24 + .11 * Open + .085 * Gust : .072 + .042 * Open + .012 * Gust);
		Level(Canopy, Crowns.IsEmpty() ? 0.0 : .165 + .045 * Gust);
		if (bGreenForest)
		{
			const float Chorus = FMath::SmoothStep(.24f,.89f,FMath::Cos(float(GetWorld()->GetTimeSeconds())*.69f));
			Level(Insects,Flowers.IsEmpty() ? 0.f : .078f*Chorus*FMath::SmoothStep(.47f,.90f,StoryAmbience));
			if (BirdVoice.IsValid()) { BirdVoice->SetVolumeMultiplier(BirdLevel*AmbienceVolume*FMath::SmoothStep(.52f,.95f,StoryAmbience)); }
		}
		return;
	}
	Level(Meadow, 0.235f - 0.115f * Height);
	Level(Wind, 0.085 + 0.10 * Open + 0.26 * Height + .29 * StormGust);
	Level(Canopy, Crowns.IsEmpty() ? 0.0 : 0.285 + 0.070 * Gust + .21 * StormGust);
	if (BirdVoice.IsValid())
	{
		BirdVoice->SetVolumeMultiplier(BirdLevel*AmbienceVolume*FMath::SmoothStep(.56f,.94f,StoryAmbience));
	}
	Level(Insects, Flowers.IsEmpty() ? 0.0f : 0.068f);
	Level(Stream, 0.355f);
	Level(Riffle, 0.192f);
}

void UFellSoundscape::Birdsong(const FVector& Listener)
{
	BirdTime = FMath::FRandRange(6.5f, 16.5f);
	// Pick a single, fixed perch for the entire phrase. Leave bare hills quiet.
	int32 Available = 0;
	FVector Perch = FVector::ZeroVector;
	for (const FVector& Point : Crowns)
	{
		const double Distance = FVector::DistSquared(Listener, Point);
		if (Distance < 650.0 * 650.0 || Distance > 3000.0 * 3000.0) { continue; }
		++Available;
		if (FMath::RandHelper(Available) == 0)
		{
			Perch = Point;
		}
	}
	if (!Available || AmbienceVolume <= 0.f) { return; }
	if (USoundWave* Wave = Pick(Birds))
	{
		BirdLevel = FMath::FRandRange(0.115f, 0.18f);
		BirdVoice = UGameplayStatics::SpawnSoundAtLocation(this, Wave, Perch, FRotator::ZeroRotator,
			BirdLevel * AmbienceVolume, FMath::FRandRange(0.945f, 1.055f), 0.f, BirdRange);
		if (bTraceAudio)
		{
			UE_LOG(LogFellSound, Display, TEXT("%s perch=%.1fm"), *Wave->GetName(), FVector::Distance(Listener, Perch) / 100.0);
		}
	}
}

void UFellSoundscape::UpdateTraveller(float Dt)
{
	BrushTime -= Dt;
	const ACharacter* Walker = CastChecked<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Walker->GetCharacterMovement();
	const FVector Velocity = Walker->GetVelocity();
	if (!bInAir && Movement->IsFalling() && Velocity.Z > 180)
	{
		Play(Gear, 0.20f, 1.14f);
		GearTime = 0.8f;
	}
	bInAir = Movement->IsFalling();
	GearTime -= Dt;

	// Effort builds during a sustained run, then decays while the player catches their breath.
	const bool bRunning = Movement->IsMovingOnGround() && Velocity.SizeSquared2D() > 320.0 * 320.0;
	Exertion = FMath::Clamp(Exertion + Dt * (bRunning ? 0.135f : -0.105f), 0.0f, 1.0f);
	BreathTime -= Dt;
	if (Exertion > 0.30f && BreathTime <= 0)
	{
		const auto* Dialogue = GetWorld()->GetSubsystem<UFellDialogue>();
		if (!Dialogue || !Dialogue->IsSpeaking())
		{
			Play(Breath, 0.045f + 0.117f * Exertion, 0.93f + 0.1f * Exertion);
		}
		BreathTime = FMath::FRandRange(2.75f, 3.4f) - 0.85f * Exertion;
	}
}

void UFellSoundscape::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	const FVector Listener = GetOwner()->GetActorLocation();
	UpdateBeds(Listener, DeltaTime);
	BirdTime -= DeltaTime;
	if ((!bNight || bGreenForest) && StoryAmbience > .9f && BirdTime <= 0) { Birdsong(Listener); }
	UpdateTraveller(DeltaTime);
}

UFellSoundscape::EGround UFellSoundscape::GroundAt(const FVector& Point) const
{
	if (bStillreach)
	{
		const UStaticMeshComponent* Water = WaterSurface.Get();
		if (Water && Water->Bounds.GetBox().IsInsideXY(Point) && Point.Z < Water->Bounds.Origin.Z + 1.)
		{
			return EGround::Water;
		}
		return EGround::Soil;
	}
	const double X = Point.X / 100.;
	const double Y = Point.Y / 100.;
	const double Z = Point.Z / 100.;
	if (bBlackwater)
	{
		if (bGreenForest && X < -2.5 && FMath::Abs(Y) < 76.) { return EGround::Shingle; }
		// Tools/blackwater_survey.py paints worn peat between the leaf banks.
		static const FVector2D Line[] = {
			{-17,4},{-6,1.7},{-2,.1},{0,0},{4,-.32},{8,.18},{12,.95},{16,1.7},{19,1.26},{23,-.67},
			{27,-2.25},{30,-2.56},{34,-1.8},{38,-1.53},{42,-.5},{46,1.3},{50,2.05},{54,1.35},{59,-.6},{66,-2.8}
		};
		static const FVector2D Width[] = {
			{-9,1.05},{0,.84},{3,.64},{6.8,.84},{9,.65},{13,.95},{17,.63},{20,.89},
			{26,.61},{30,.76},{36,.9},{42,.66},{50,1.19},{56,.73},{62,.28}
		};
		const double Edge = FMath::Abs(Y - SurveyCurve(Line, X)) - SurveyCurve(Width, X)
			+ .09 * FMath::Sin(2.72*X - 3.05*Y) + .07 * FMath::Sin(5.42*X + 3.7*Y) + .04 * FMath::Cos(9.5*Y + 6.6*X);
		return X > -8.5 && X < 59.5 && Edge < 0. ? EGround::Soil : EGround::Litter;
	}

	double Bank = DBL_MAX;
	if (!bNight && X >= -299. && X <= 420.)
	{
		const FellBeck::FSection Channel(X);
		Bank = FMath::Abs(Y - Channel.Centre) / Channel.Radius;
		// The same component switches meshes on the strike and on reset.
		// The central shelf stays dry even though it lies below the old waterline tolerance.
		if (FellBeck::InImpactPool(X,Y) && WaterSurface.IsValid())
		{
			const UStaticMesh* Mesh = WaterSurface->GetStaticMesh();
			if (Mesh && Mesh->GetFName() == TEXT("SM_BeckCrater"))
			{
				return Z < FellBeck::PoolLevel + .002 ? EGround::Water : EGround::Shingle;
			}
		}
		if (Bank < 1.13 && Z < WaterLevel(X) + .02) { return EGround::Water; }
	}
	for (const FGroundPatch& Patch : GroundPatches)
	{
		if (FVector::DistSquared2D(Point, Patch.Centre) < Patch.RadiusSquared) { return Patch.Surface; }
	}
	if (bHearth)
	{
		// Gravel wheel tracks flank the packed centre of the road in hearth_survey.py.
		static const FVector2D Lane[] = {
			{-75,-22},{-20,-10},{0,0},{12,4},{33,-5},{49,-6},{68,4},{85,1},{121,-19},
			{165,15},{218,-24},{268,23},{317,-27},{363,18},{402,-15},{438,10},{462,0},{480,0}
		};
		const double Slope = SurveyCurve(Lane, X + .5) - SurveyCurve(Lane, X - .5);
		const double Offset = FMath::Abs(Y - SurveyCurve(Lane, X)) / FMath::Sqrt(1. + Slope * Slope);
		const double Width = 1.605 - .39 * FMath::SmoothStep(85., 184., X) + .14 * FMath::Sin(.41*X) + .09 * FMath::Cos(4*Y + 2*X);
		if (X < -41.5 || X > 474. || Offset > Width) { return EGround::Turf; }
		return Offset < .4 ? EGround::Soil : EGround::Shingle;
	}
	if (bNight)
	{
		// Gravel tread in moonfall_survey.py.
		static const FVector2D Bend[] = {
			{-26,-8},{-13,-6},{-5,-3},{-1,-1.58},{2.55,-1.04},{4,-.62},{5.3,.08},{7.7,1.46},
			{9.7,2.11},{12.8,2.72},{15.5,3.36},{17.25,3.56},{19.1,3.50},{20.6,3.1},{23,2.22},{30,-.33}
		};
		static const FVector2D Width[] = {
			{-20,.25},{-6,.55},{1,.46},{4.8,.51},{8,.50},{11.5,.47},{14,.53},{17.6,.39},{20.6,.87},{24,.92}
		};
		const double Edge = FMath::Abs(Y - SurveyCurve(Bend, X)) - SurveyCurve(Width, X)
			+ .038 * FMath::Sin(8.51*X - 6.75*Y) + .048 * FMath::Cos(4.21*X + 3.42*Y) + .056 * FMath::Sin(2.67*X - 7.2*Y);
		return X > -16. && X < 22.6 && Edge < 0. ? EGround::Shingle : EGround::Turf;
	}
	// Match the shingle and scree painted into SM_Dale in topography.weights().
	const double Coarse = FMath::Sin(.42*X + .17*Y) + .63 * FMath::Cos(.62*Y - .16*X) + .5 * FMath::Sin(.87*X + .91*Y);
	const double Scree = FMath::SmoothStep(12., 36., Z) * FMath::SmoothStep(-.32, 1.7, Coarse + FMath::Sin(.21*X - .1*Y));
	const double Shore = Bank + .07 * Coarse;
	if (Shore < 1.435 || Scree > .45) { return EGround::Shingle; }
	return Shore < 1.67 ? EGround::Soil : EGround::Turf;
}

void UFellSoundscape::StrikeGround(const FVector& Point, float Strength)
{
	if (Clips.IsEmpty()) { return; }
	switch (GroundAt(Point))
	{
		case EGround::Water: Play(Splash, .55f * Strength, 1.13f); break;
		case EGround::Shingle: Play(Gravel, .58f * Strength, .83f); break;
		case EGround::Soil: Play(Earth, .56f * Strength, .81f); break;
		case EGround::Litter: Play(LeafStep, .55f * Strength, .8f); break;
		case EGround::Turf: Play(Grass, .63f * Strength, .74f); break;
	}
}

void UFellSoundscape::Ripple(const FVector& Point, float Force, bool bLanding)
{
	UStaticMeshComponent* Surface = WaterSurface.Get();
	if (!Surface) { return; }
	// M_Stream consumes six XY / game time / amplitude records. Expiry and
	// advection are handled by the material, with no per-frame CPU updates.
	const int32 Slot = NextRipple % 6;
	const double Strength = bLanding ? 0.8 + Force : 0.45 + 0.7 * Force;
	Surface->SetCustomPrimitiveDataVector4(4 * Slot, FVector4(Point.X, Point.Y, GetWorld()->GetTimeSeconds(), Strength));
	if (NextRipple < 2 || bTraceAudio || bLanding)
	{
		UE_LOG(LogFellSound, Display, TEXT("Stream ripple %s at %s strength=%.2f slot=%d"),
			bLanding ? TEXT("landing") : TEXT("step"), *Point.ToString(), Strength, Slot);
	}
	++NextRipple;
}

void UFellSoundscape::Footfall(float Intensity, const FVector& Foot, const FHitResult* Landing)
{
	if (Intensity <= 0.0f || GetNetMode() == NM_DedicatedServer) { return; }
	const ACharacter* Walker = CastChecked<ACharacter>(GetOwner());
	const FHitResult* Floor = Landing ? Landing : &Walker->GetCharacterMovement()->CurrentFloor.HitResult;
	FVector Contact = Foot;
	if (!Landing) { Contact.Z = Walker->GetNavAgentLocation().Z; }
	// On a bank one boot can be submerged while the capsule is still dry.
	FHitResult Sole;
	if (!bNight && !Landing && FMath::Abs(Foot.Y - BeckY(Foot.X / 100.) * 100.) < 330.)
	{
		const FCollisionQueryParams Probe(SCENE_QUERY_STAT(StreamFootfall), false, Walker);
		if (GetWorld()->LineTraceSingleByChannel(Sole, Foot + FVector(0, 0, 20), Foot - FVector(0, 0, 60),
			ECC_Visibility, Probe))
		{
			Floor = &Sole;
			Contact = Sole.ImpactPoint;
		}
	}
	const UStaticMeshComponent* Ground = Cast<UStaticMeshComponent>(Floor->GetComponent());
	const bool bAsphalt = bGreenForest && FMath::Abs(Contact.X+960.)<365. && FMath::Abs(Contact.Y)<7600.;
	const bool bStone = bInHall || bAsphalt || (Ground && Ground->GetStaticMesh() && !FellLevel::IsTerrain(Ground));
	const EGround Terrain = GroundAt(Contact);
	const bool bWet = Terrain == EGround::Water;
	const float Force = FMath::Clamp(Intensity, 0.0f, 1.0f);
	if (bWet) { Ripple(Contact, Force, Landing != nullptr); }
	if (Clips.IsEmpty()) { return; }
	const float Pitch = Landing ? 0.86f : 0.94f + 0.13f * Force;
	if (bInHall) { HallStep(Contact, Force, Pitch); }
	else if (bWet) { Play(Splash, 0.49f * Force, Pitch); }
	else if (bStone) { Play(Boots, 0.46f * Force, Pitch); }
	else if (bStillreach)
	{
		Play(Earth, .42f * Force, .92f * Pitch);
		Play(Gravel, .14f * Force, .95f * Pitch);
	}
	else if (Terrain == EGround::Shingle) { Play(Gravel, .46f * Force, Pitch); }
	else if (Terrain == EGround::Soil) { Play(Earth, .54f * Force, Pitch); }
	else if (Terrain == EGround::Litter) { Play(LeafStep, .48f * Force, Pitch); }
	else
	{
		Play(Grass, 0.58f * Force, Pitch);
		if (!Landing && BrushTime <= 0)
		{
			Play(Brush, 0.14f * Force, Pitch);
			BrushTime = FMath::FRandRange(0.83f, 2.1f);
		}
	}
	if (Landing && !bStone) { Play(Boots, (bWet ? 0.22f : 0.40f) * Force, 0.80f); }
	if (!bGreenForest)
	{
		// Only the knight wears plate. Blend the rattle during acceleration.
		const float Run = FMath::SmoothStep(.60f, .98f, Force);
		const float Rattle = Force * FMath::Lerp(.15f, .225f, Run) * FMath::FRandRange(.92f, 1.08f);
		Play(ArmourWalk, Rattle * (1.f - Run), .91f);
		Play(ArmourRun, Rattle * Run, Landing ? .84f : .96f);
	}
	if (Landing || GearTime <= 0)
	{
		Play(Gear, (Landing ? .26f : .14f) * Force, Pitch);
		GearTime = FMath::FRandRange(0.75f, 1.65f);
	}
}
