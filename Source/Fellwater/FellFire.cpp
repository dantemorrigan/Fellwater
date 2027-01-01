#include "FellFire.h"

#include "Camera/CameraTypes.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FellSoundscape.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

namespace
{
	constexpr double IgniteAfter = .18;
	constexpr double ReleaseTime = .27;
	constexpr double Recovery = .68;
	constexpr float PatchBurnSeconds = 5.f;
	constexpr float BladeSeconds = 12.f;
	constexpr float BladeRecovery = 6.f;
	constexpr float BladeBurnSeconds = 2.45f;
	constexpr float CoolingTime = .72f;
}

UFellFire::UFellFire()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UFellFire::Equip(AFellwaterWalker& Knight)
{
	Walker = &Knight;
	AddTickPrerequisiteActor(&Knight);
	for (const TCHAR* Name : { TEXT("Spark"), TEXT("Kindle"), TEXT("Flame"), TEXT("Throw"), TEXT("Impact"), TEXT("Extinguish") })
	{
		const FString Asset = FString::Printf(TEXT("/Game/Dale/Fire/%s.%s"), Name, Name);
		Cues.Add(Name, LoadObject<USoundWave>(nullptr, *Asset));
	}
	Spatial = NewObject<USoundAttenuation>(this);
	Spatial->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	Spatial->Attenuation.AttenuationShapeExtents = FVector(240,0,0);
	Spatial->Attenuation.FalloffDistance = 2400.f;
	Spatial->Attenuation.dBAttenuationAtMax = -38.f;
	SetupFX();
}

void UFellFire::Play(FName Cue, float Volume, float Pitch) const
{
	const float Level = Volume * UFellSoundscape::EffectsVolumeFor(GetWorld());
	if (Level > 0.f) { UGameplayStatics::PlaySound2D(this, Cues.FindRef(Cue), Level, Pitch); }
}

void UFellFire::BindBlade(UStaticMeshComponent& Weapon)
{
	BladeMesh = &Weapon;
	if (!Weapon.GetStaticMesh()) { return; }
	// Look up the original sections, before the blood film's dynamic
	// instances. The hilt, guard and fittings never get the heat layer.
	for (int32 Slot = 0; Slot < Weapon.GetNumMaterials(); ++Slot)
	{
		const FString Finish = GetNameSafe(Weapon.GetStaticMesh()->GetMaterial(Slot));
		if (Finish == TEXT("M_Edge") || Finish == TEXT("M_Steel") || Finish == TEXT("M_Fuller"))
		{
			SteelSlots.Add(Slot);
		}
	}
	if (auto* Heat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Fire/M_Embersteel.M_Embersteel")))
	{
		SteelGlow = UMaterialInstanceDynamic::Create(Heat, this);
	}
	UE_LOG(LogTemp, Display, TEXT("Fire: embersteel material=%d blade sections=%d"), int32(SteelGlow != nullptr), SteelSlots.Num());
}

void UFellFire::TemperSteel(float Seconds, float Front)
{
	if (!SteelGlow || !BladeMesh) { return; }
	const bool Hot = Seconds > 0.f;
	if (Hot)
	{
		SteelGlow->SetScalarParameterValue(TEXT("Heat"), FMath::SmoothStep(0.f, CoolingTime, Seconds));
		if (Front >= 0.f) { SteelGlow->SetScalarParameterValue(TEXT("Front"), Front); }
	}
	if (Hot != (Cooling > 0.f))
	{
		for (int32 Slot : SteelSlots)
		{
			BladeMesh->SetOverlayMaterial(Hot ? SteelGlow.Get() : nullptr, true, Slot);
		}
	}
	Cooling = Seconds;
}

void UFellFire::StopHand()
{
	if (Hum.IsValid()) { Hum->FadeOut(.13f, 0.f); }
	if (Rise.IsValid()) { Rise->FadeOut(.09f, 0.f); }
	Hum.Reset();
	Rise.Reset();
	Power = 0.;
	Handoff = 0.;
	for (auto& Part : HandFX) { Part->SetVisibility(false); }
	if (Torch) { Torch->SetVisibility(false); }
}

void UFellFire::ConsumeFlame()
{
	// Keep the casting glove raised while the empty palm turns back.
	StopHand();
	bEnter = bTapToClose = bLaunch = bQueuedThrow = false;
	Hold = CastTime = -1.;
}

void UFellFire::TransferFlame()
{
	ConsumeFlame();
	bActive = false;
}

void UFellFire::Reset(bool bKeepBlade)
{
	StopHand();
	if (!bKeepBlade)
	{
		if (Blade.Crackle.IsValid()) { Blade.Crackle->Stop(); }
		TemperSteel(0.f);
		Blade = {};
	}
	bActive = bEnter = bTapToClose = bLaunch = bQueuedThrow = false;
	CastTime = Hold = -1.;
	Raise = 0.;
	for (auto& Ball : Shots)
	{
		if (Ball.Light.IsValid()) { Ball.Light->DestroyComponent(); }
	}
	for (auto& Patch : Burns)
	{
		if (Patch.Light.IsValid()) { Patch.Light->DestroyComponent(); }
		if (Patch.Gouge.IsValid()) { Patch.Gouge->DestroyComponent(); }
		if (Patch.Crackle.IsValid()) { Patch.Crackle->Stop(); }
		if (Patch.Coals.IsValid()) { Patch.Coals->SetScalarParameterValue(TEXT("Heat"), 0.f); }
	}
	Shots.Reset();
	Burns.Reset();
	Motes.Reset();
	for (auto& Batch : Layers) { Batch.Flush(); }
	SetComponentTickEnabled(Blade.Remaining > 0.f);
}

void UFellFire::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hum.IsValid()) { Hum->Stop(); }
	if (Rise.IsValid()) { Rise->Stop(); }
	if (Blade.Crackle.IsValid()) { Blade.Crackle->Stop(); }
	for (auto& Patch : Burns)
	{
		if (Patch.Crackle.IsValid()) { Patch.Crackle->Stop(); }
		if (Patch.Gouge.IsValid()) { Patch.Gouge->DestroyComponent(); }
	}
	Super::EndPlay(Reason);
}

void UFellFire::UpdateBlade(float Dt, bool bImbue, bool bReady, const FVector& Base, const FVector& Tip)
{
	if (!Walker || Dt <= 0.f) { return; }
	Blade.Cooldown = FMath::Max(0.f, Blade.Cooldown - Dt);
	if (Blade.Remaining <= 0.f)
	{
		// The steel stays red briefly after stowing or switching hands.
		// This residual light cannot inflict burn damage.
		if (Cooling > 0.f) { TemperSteel(FMath::Max(0.f, Cooling - Dt)); }
		if (!bImbue || !bReady || Blade.Cooldown > 0.f) { return; }
		Blade.Remaining = BladeSeconds;
		Blade.Base = Base;
		Blade.Tip = Tip;
		Play(TEXT("Spark"), .47f, .88f);
		Play(TEXT("Kindle"), .32f, 1.18f);
		Walker->Pulse(.12f, .29f, .15f);
		SetComponentTickEnabled(true);
		UE_LOG(LogTemp, Display, TEXT("Fire: blade kindled for %.1f s"), BladeSeconds);
	}
	Blade.Remaining = bReady ? FMath::Max(0.f, Blade.Remaining - Dt) : 0.f;
	if (Blade.Remaining <= 0.f)
	{
		if (Blade.Crackle.IsValid()) { Blade.Crackle->FadeOut(.16f, 0.f); }
		if (bReady) { TemperSteel(0.f); }
		Blade = {};
		Blade.Cooldown = BladeRecovery;
		if (Power <= 0.) { Torch->SetVisibility(false); }
		Play(TEXT("Extinguish"), .28f, .91f);
		UE_LOG(LogTemp, Display, TEXT("Fire: blade extinguished"));
		return;
	}
	const float Age = BladeSeconds - Blade.Remaining;
	const float Front = FMath::SmoothStep(0.f, .45f, Age);
	// Let the first band of hot steel reach the fuller before any flame.
	Blade.Heat = FMath::SmoothStep(.25f, .71f, Age) * FMath::SmoothStep(0.f, .83f, Blade.Remaining);
	TemperSteel(FMath::Min(CoolingTime, Blade.Remaining), Front);
	Blade.BaseSpeed = ((Base - Blade.Base) / Dt).GetClampedToMaxSize(2400.);
	Blade.TipSpeed = ((Tip - Blade.Tip) / Dt).GetClampedToMaxSize(3000.);
	Blade.Base = Base;
	Blade.Tip = Tip;
}

void UFellFire::IgniteBladeHit(AFellWight& Victim, const FHitResult& Hit)
{
	if (Blade.Heat <= 0. || Hit.Item == int32(EWightSurface::Guard)) { return; }
	const FVector Normal = Hit.ImpactNormal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	for (int32 I = 0; I < 16 * Blade.Heat; ++I)
	{
		const FVector Spark = FMath::VRandCone(Normal, 1.4f) * FMath::FRandRange(120.f, 420.f);
		Emit(ELayer::Ember, Hit.ImpactPoint, Spark + FVector(0,0,76), .21, FMath::FRandRange(.13f, .45f));
	}
	if (Victim.IsDead() || Victim.GetHealth() <= 0.f) { return; }

	// One wound per target. A fresh cut moves the fire without stacking
	// damage or delaying the next tick during a quick succession of cuts.
	FBurn* Patch = Burns.FindByPredicate([&Victim](const FBurn& Burn)
	{
		return Burn.bFromBlade && Burn.Victim.Get() == &Victim;
	});
	if (!Patch)
	{
		Patch = &Burns.AddDefaulted_GetRef();
		Patch->bFromBlade = true;
		Patch->Victim = &Victim;
		Patch->Light = Light();
		// Keep the reflection broad and local, including on the visor.
		auto* Glow = Patch->Light.Get();
		Glow->SetUseInverseSquaredFalloff(false);
		Glow->SetIntensityUnits(ELightUnits::Unitless);
		Glow->SetAttenuationRadius(84.f);
		Glow->SetSourceRadius(9.f);
		Glow->SetSoftSourceRadius(17.f);
		Glow->SetLightFalloffExponent(3.2f);
		Glow->SetLightColor(FLinearColor(1.f,.165f,.027f),false);
	}
	Patch->NextDamage -= Patch->Age;
	Patch->Age = 0.f;
	Patch->Strength = Blade.Heat;
	Patch->Center = Hit.ImpactPoint;
	Patch->Normal = Normal;
	Patch->Bone = Hit.BoneName.IsNone() ? FName(TEXT("Chest")) : Hit.BoneName;
	Patch->Local = Victim.BoneLocal(Patch->Bone, Patch->Center);
	if (Patch->Gouge.IsValid())
	{
		Patch->Gouge->SetFadeOut(0.f, .37f, false);
		Patch->Gouge.Reset();
		Patch->Coals.Reset();
	}
	UPrimitiveComponent* Surface = Hit.GetComponent();
	FName Socket = Patch->Bone;
	if (Surface && Victim.IsKnight() && Socket == TEXT("Head"))
	{
		// The collision link belongs to the harness. The actual steel is
		// a separate static mesh parented to the head socket.
		for (USceneComponent* Part : Surface->GetAttachChildren())
		{
			auto* Helm = Cast<UStaticMeshComponent>(Part);
			if (!Helm || Helm->GetAttachSocketName() != Socket) { continue; }
			Surface = Helm;
			Socket = NAME_None;
			break;
		}
	}
	if (Surface && HotGouge && (Victim.IsKnight() || Hit.Item == int32(EWightSurface::Armour)))
	{
		const double Along = FVector::Dist(Blade.Base, Patch->Center) / 107.;
		const FVector Cut = FMath::Lerp(Blade.BaseSpeed, Blade.TipSpeed, FMath::Clamp(Along, 0., 1.));
		const FRotator Axis = FRotationMatrix::MakeFromXZ(-Normal, Cut.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector)).Rotator();
		const FVector Size = FVector(Victim.IsKnight() ? 8. : 4., 7.4, 13.5) * (.7 + .3*Blade.Heat);
		if (auto* Mark = UGameplayStatics::SpawnDecalAttached(HotGouge, Size, Surface, Socket,
			Patch->Center - Normal*2.4, Axis, EAttachLocation::KeepWorldPosition, 0.f))
		{
			Mark->SetWorldScale3D(FVector::OneVector);
			Mark->SetFadeScreenSize(.0005f);
			Mark->SetSortOrder(20);
			Patch->Gouge = Mark;
			Patch->Coals = Mark->CreateDynamicMaterialInstance();
		}
	}
	UGameplayStatics::PlaySoundAtLocation(this, Cues.FindRef(TEXT("Impact")), Patch->Center, FRotator::ZeroRotator,
		.24f * UFellSoundscape::EffectsVolumeFor(GetWorld()), 1.32f, 0.f, Spatial);
	UE_LOG(LogTemp, Display, TEXT("Fire: blade ignited %s on %s, heat %.2f, gouge=%d surface=%s"),
		*Patch->Bone.ToString(), *Victim.GetName(), Blade.Heat, int32(Patch->Gouge.IsValid()), *GetNameSafe(Surface));
}

bool UFellFire::Read(const FSwordInput& Input, float Dt, bool bCanEnter, bool bLodged)
{
	const double Delta = FMath::Min(.1, double(Dt));
	if (bLodged && bEnter)
	{
		bEnter = false;
		Hold = -1.;
	}
	if (Input.MagicPressed && !bLodged)
	{
		bTapToClose = bActive;
		bEnter = !bActive;
		Hold = 0.;
	}
	// Finish the committed stroke or draw before releasing the supporting hand.
	if (bEnter && bCanEnter)
	{
		bEnter = false;
		bActive = true;
	}
	if (!bActive && Raise <= 0.) { return bEnter; }

	if (CastTime >= 0.)
	{
		const double Before = CastTime;
		CastTime += Delta;
		if (Before < .095 && CastTime >= .095) { Play(TEXT("Throw"), .44f); }
		bLaunch |= Before < ReleaseTime && CastTime >= ReleaseTime;
		if (CastTime >= Recovery) { CastTime = -1.; }
	}
	if (Hold >= 0.)
	{
		if (Input.MagicHeld)
		{
			Hold += Delta;
			if (Hold >= IgniteAfter && CastTime < 0. && Raise > .40)
			{
				if (Power == 0.)
				{
					if (auto* Knight = Cast<AFellwaterWalker>(GetOwner())) { Knight->Pulse(.09f,.29f,.13f); }
					Play(TEXT("Spark"), .47f);
					Rise = UGameplayStatics::SpawnSound2D(this, Cues.FindRef(TEXT("Kindle")),
						.31f * UFellSoundscape::EffectsVolumeFor(GetWorld()));
					SetComponentTickEnabled(true);
				}
				Power = FMath::Min(1., Power + Delta / 1.35);
			}
		}
		else
		{
			if (Hold < IgniteAfter && bTapToClose && CastTime < 0.)
			{
				bActive = false;
				bQueuedThrow = false;
				if (Power > 0.) { Play(TEXT("Extinguish"), .35f); }
				StopHand();
			}
			if (Power < .95 && Rise.IsValid()) { Rise->FadeOut(.22f, 0.f); }
			Hold = -1.;
		}
	}
	Raise = FMath::Clamp(Raise + (bActive ? Delta : -Delta) / .38, 0., 1.);
	if (Input.Light && Power > 0. && CastTime < 0.) { bQueuedThrow = true; }
	if (Walker && Walker->bFriendlyInSight) { bQueuedThrow = false; }
	if (bQueuedThrow && Raise >= 1.)
	{
		CastTime = 0.;
		bQueuedThrow = false;
		Hold = -1.;
	}
	return true;
}

bool UFellFire::Trace(const FVector& Start, const FVector& End, float Radius, FHitResult& Hit) const
{
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(Radius);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FireTravel), true, Walker);
	const bool WorldHit = GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, Sphere, Params);
	// The wight has a query-only pawn capsule and no visibility collider.
	if (IsValid(Walker->Opponent) && !Walker->Opponent->IsDead())
	{
		FHitResult Body;
		Params.bTraceComplex = false;
		if (GetWorld()->SweepSingleByObjectType(Body, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), Sphere, Params)
			&& Body.GetActor() == Walker->Opponent && (!WorldHit || Body.Time < Hit.Time))
		{
			Hit = Body;
			return true;
		}
	}
	return WorldHit;
}

void UFellFire::Launch(const FTransform& View)
{
	bLaunch = false;
	if (auto* Knight = Cast<AFellwaterWalker>(GetOwner())) { Knight->Pulse(.41f,.33f,.14f); }
	const FVector Eye = View.GetLocation();
	const FVector Far = Eye + View.GetUnitAxis(EAxis::X)*9000.;
	FHitResult Sight;
	const FVector Aim = Trace(Eye, Far, .65f, Sight) ? Sight.ImpactPoint : Far;
	FShot Ball{Palm, (Aim-Palm).GetSafeNormal()*FMath::Lerp(1470., 2130., Power), Power, 0.f, Light()};
	FHitResult Wall;
	// Don't let an outstretched wrist fire through the near side of a wall.
	if (Trace(Eye, Palm, float(3.+5.*Power), Wall)) { Impact(Ball, Wall); }
	else { Shots.Add(Ball); }
	UE_LOG(LogTemp, Display, TEXT("Fire: released %.2f at %s"), Power, *Palm.ToCompactString());
	StopHand();
}

void UFellFire::Travel(float Dt)
{
	for (int32 I = Shots.Num() - 1; I >= 0; --I)
	{
		FShot& Ball = Shots[I];
		const FVector Start = Ball.Position;
		const FVector End = Start + Ball.Velocity*Dt;
		const double Q = Ball.Strength;
		FHitResult Hit;
		const bool bHit = Trace(Start, End, float(3.+5.*Q), Hit);
		Ball.Position = bHit ? Hit.Location : End;
		Ball.Age += Dt;
		const FVector Axis = -Ball.Velocity.GetSafeNormal();
		const int32 Count = FMath::CeilToInt(FVector::Distance(Start,Ball.Position)/11.);
		for (int32 J = 0; J < Count; ++J)
		{
			const FVector P = FMath::Lerp(Start, Ball.Position, double(J)/Count);
			Emit(ELayer::Flame, P, Axis*120. + FMath::VRand()*28., 11.+21.*Q, .14f);
			Emit(ELayer::Ember, P, FMath::VRand()*102., .13, FMath::FRandRange(.12f,.38f));
			if (!(J%3)) { Emit(ELayer::Smoke, P, FVector(0,0,39), 13.+18.*Q, .55f); }
		}
		if (bHit)
		{
			Impact(Ball, Hit);
			Shots.RemoveAtSwap(I);
		}
		else if (Ball.Age > 4.2f)
		{
			if (Ball.Light.IsValid()) { Ball.Light->DestroyComponent(); }
			Shots.RemoveAtSwap(I);
		}
		else
		{
			DrawBall(Ball.Position, Q, Axis, true);
			Illuminate(Ball.Light.Get(), Ball.Position, Q*1.65);
		}
	}
}

void UFellFire::Impact(FShot& Shot, const FHitResult& Hit)
{
	FBurn& Patch = Burns.AddDefaulted_GetRef();
	Patch.Center = Hit.ImpactPoint;
	Patch.Normal = Hit.ImpactNormal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	Patch.Strength = Shot.Strength;
	Patch.Light = Shot.Light;
	const double Q = Shot.Strength;
	if (auto* Enemy = Cast<AFellWight>(Hit.GetActor()))
	{
		Patch.Victim = Enemy;
		const double Height = Patch.Center.Z-Enemy->GetActorLocation().Z;
		Patch.Bone = Height > 174. ? TEXT("Head") : Height > 101. ? TEXT("Chest") : TEXT("Waist");
		const FVector Contact = Enemy->Point(Patch.Bone);
		Patch.Center = Contact + (Patch.Center - Contact).GetClampedToMaxSize(20.);
		Patch.Local = Enemy->BoneLocal(Patch.Bone, Patch.Center);
		FFellBurnDamage Event;
		Event.HitInfo = Hit;
		Event.HitInfo.BoneName = Patch.Bone;
		Event.ShotDirection = Shot.Velocity.GetSafeNormal();
		Enemy->TakeDamage(float(10.+30.*Q), Event, Walker->GetController(), Walker);
	}
	else
	{
		const double Radius = 34.+53.*Q;
		FRotator Projection = (-Patch.Normal).Rotation();
		Projection.Roll = FMath::FRandRange(-180.f,180.f);
		if (auto* Mark = UGameplayStatics::SpawnDecalAtLocation(this, Scorch, FVector(13.,Radius,Radius*.93),
			Patch.Center, Projection, 120.f))
		{
			Mark->SetFadeScreenSize(.0005f);
			Mark->SetFadeOut(110.f,10.f,false);
			Patch.Coals = Mark->CreateDynamicMaterialInstance();
			if (Marks.Num() >= 32)
			{
				if (Marks[0].IsValid()) { Marks[0]->DestroyComponent(); }
				Marks.RemoveAt(0);
			}
			Marks.Add(Mark);
		}
	}
	const float Volume = UFellSoundscape::EffectsVolumeFor(GetWorld());
	UGameplayStatics::PlaySoundAtLocation(this, Cues.FindRef(TEXT("Impact")), Patch.Center, FRotator::ZeroRotator,
		Volume*.77f, float(1.23-Q*.25), 0.f, Spatial);
	Patch.Crackle = UGameplayStatics::SpawnSoundAtLocation(this, Cues.FindRef(TEXT("Flame")), Patch.Center,
		FRotator::ZeroRotator, .24f*Volume, .87f, 0.f, Spatial);
	for (int32 I = 0; I < 30 + int32(70*Q); ++I)
	{
		const FVector Ray = FMath::VRandCone(Patch.Normal, 1.54f);
		const FVector V = Ray*FMath::FRandRange(92.f, 537.f) + FVector(0,0,82);
		Emit(ELayer::Ember, Patch.Center, V, FMath::FRandRange(.08f,.34f), FMath::FRandRange(.16f,.86f));
		if (I < 13) { Emit(ELayer::Flame, Patch.Center, V*.46, 34.+46.*Q, FMath::FRandRange(.24f,.55f)); }
		if (I < 22) { Emit(ELayer::Ash, Patch.Center, V*.55, FMath::FRandRange(.14f,.52f), FMath::FRandRange(.5f,1.7f)); }
	}
	UE_LOG(LogTemp, Display, TEXT("Fire: impact on %s at %s, burn %.1fs, scorch=%d"), *GetNameSafe(Hit.GetActor()),
		*Patch.Center.ToCompactString(), PatchBurnSeconds, int32(Patch.Coals.IsValid()));
}

void UFellFire::Burn(float Dt)
{
	for (int32 I = Burns.Num()-1; I >= 0; --I)
	{
		FBurn& Patch = Burns[I];
		Patch.Age += Dt;
		AFellWight* Target = Walker->Opponent;
		const bool Attached = !Patch.Bone.IsNone();
		const float Lifetime = Patch.bFromBlade ? BladeBurnSeconds : PatchBurnSeconds;
		if (Patch.Age >= Lifetime || (Attached && (!Patch.Victim.IsValid() || Patch.Victim.Get() != Target)))
		{
			if (Patch.Light.IsValid()) { Patch.Light->DestroyComponent(); }
			if (Patch.Gouge.IsValid()) { Patch.Gouge->DestroyComponent(); }
			if (Patch.Crackle.IsValid()) { Patch.Crackle->FadeOut(.18f,0.f); }
			if (Patch.Coals.IsValid()) { Patch.Coals->SetScalarParameterValue(TEXT("Heat"), 0.f); }
			Burns.RemoveAtSwap(I);
			continue;
		}
		if (Attached) { Patch.Center = Target->BoneWorld(Patch.Bone, Patch.Local); }
		DrawBurn(Patch);
		if (Patch.Age < Patch.NextDamage) { continue; }
		Patch.NextDamage += .55f;
		if (!IsValid(Target) || Target->GetHealth() <= 0 || Target->IsDead()) { continue; }
		if (!Attached)
		{
			const FVector Feet = Target->GetActorLocation();
			const FVector TestPoint = Feet + FVector(0,0,FMath::Clamp(Patch.Center.Z-Feet.Z, 12., 175.));
			if (FVector::DistSquared(Patch.Center, TestPoint) > FMath::Square(33.+44.*Patch.Strength)
				|| GetWorld()->LineTraceTestByChannel(Patch.Center+Patch.Normal*4., TestPoint, ECC_Visibility,
					FCollisionQueryParams(SCENE_QUERY_STAT(HeatReach), false, Walker))) { continue; }
		}
		FFellBurnDamage Event;
		Event.bLingering = true;
		Event.HitInfo.ImpactPoint = Patch.Center;
		Event.HitInfo.ImpactNormal = Patch.Normal;
		Event.HitInfo.BoneName = Patch.Bone;
		Event.ShotDirection = -Patch.Normal;
		const double Damage = Patch.bFromBlade ? 2.*Patch.Strength : 1.+2.*Patch.Strength;
		Target->TakeDamage(float(Damage), Event, Walker->GetController(), Walker);
	}
}

void UFellFire::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(Dt, TickType, Tick);
	if (!Walker || Dt <= 0.f) { return; }
	Step = FMath::Min(.1f, Dt);
	Clock += Step;
	FMinimalViewInfo View;
	Walker->CalcCamera(0.f, View);
	Viewer = View.Location;
	if (bLaunch && !Walker->bFriendlyInSight) { Launch(FTransform(View.Rotation, Viewer)); }
	else if (bLaunch) { bLaunch = false; }
	if (Power > 0.)
	{
		// Charge still drives the casting pose until the wick catches.
		const double Remaining = 1. - Handoff;
		const double Strength = FMath::SmoothStep(0., 1., Power) * Remaining;
		DrawBall(Palm, Strength, FVector::UpVector, false);
		Illuminate(Torch, Palm, .035*Remaining + Strength);
		const float Volume = float(.22*FMath::Sqrt(Strength)) * UFellSoundscape::EffectsVolumeFor(GetWorld());
		if (Volume > .001f && !Hum.IsValid())
		{
			Hum = UGameplayStatics::SpawnSound2D(this,Cues.FindRef(TEXT("Flame")),Volume);
		}
		if (Hum.IsValid()) { Hum->SetVolumeMultiplier(Volume); }
	}
	else if (Blade.Remaining > 0.f) { DrawBlade(); }
	Travel(Step);
	Burn(Step);
	DrawMotes(Step);
	for (auto& Batch : Layers) { Batch.Flush(); }
	if (Power == 0. && Blade.Remaining <= 0.f && Shots.IsEmpty() && Burns.IsEmpty() && Motes.IsEmpty())
	{
		SetComponentTickEnabled(false);
	}
}
