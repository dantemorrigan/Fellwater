#include "WightFX.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellSoundscape.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

void FWightFX::Preload(UWorld* World, bool bEncounter)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer) { return; }
	TActorIterator<AWightEffects> Existing(World);
	AWightEffects* FX = Existing ? *Existing : World->SpawnActor<AWightEffects>();
	if (FX && bEncounter) { FX->PrepareEncounter(); }
}

float FWightFX::BladeStrength(float RawDamage)
{
	// Sword point damage carries 0.14 units per joule, before armour and head bonuses.
	return 1.f - FMath::Exp(-FMath::Max(0.f, RawDamage) / (134.f * .14f));
}

void FWightFX::Emit(UWorld* World, EWightCue Cue, const FVector& Where, const FVector& Direction, float Strength)
{
	if (!World) { return; }
	TActorIterator<AWightEffects> FX(World);
	if (FX) { FX->Impact(Cue, Where, Direction, FMath::Clamp(Strength, 0.f, 1.f)); }
}

void FWightFX::Spatter(USceneComponent& Surface, FName Bone, FVector Offset, FRotator Rotation, float Radius, float Lifetime)
{
	auto* Material = FindObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_PooledBlood.M_PooledBlood"));
	if (!Material) { return; }
	Rotation.Roll += FMath::FRandRange(-85.f, 85.f);
	const double Depth = Bone == TEXT("Head") ? 3.2 : 1.5;
	if (auto* Mark = UGameplayStatics::SpawnDecalAttached(Material, FVector(Depth, Radius, Radius*.58),
		&Surface, Bone, Offset, Rotation, EAttachLocation::KeepRelativeOffset, Lifetime))
	{
		Mark->SetFadeScreenSize(.001f);
		Mark->SetFadeOut(Lifetime*.8f, Lifetime*.2f, false);
	}
}

void FWightFX::Wound(USceneComponent& Surface, FName Bone, FVector Point, FVector Normal, FVector Direction,
	float Damage, bool bArmour, float MetalDepth)
{
	if (Normal.IsNearlyZero()) { return; }
	const FTransform Frame = Surface.GetSocketTransform(Bone);
	const FVector Local = Frame.InverseTransformPosition(Point);
	const FVector Projection = Frame.InverseTransformVectorNoScale(-Normal);
	const FVector Slash = Frame.InverseTransformVectorNoScale(Direction);
	const FRotator Axis = FRotationMatrix::MakeFromXZ(Projection, Slash).Rotator();
	const double Severity = BladeStrength(Damage);
	const double Length = 1.55 + (bArmour ? 9.3 : 10.5)*Severity;
	if (!bArmour)
	{
		// Follow the edge tangent on the skin. Only the small flecks rotate freely.
		auto* Blood = FindObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_PooledBlood.M_PooledBlood"));
		if (!Blood) { return; }
		const FVector Tangent = Axis.RotateVector(FVector::UpVector);
		const FVector Size(1.85, .58 + Severity * 1.23, Length);
		if (auto* Line = UGameplayStatics::SpawnDecalAttached(Blood, Size, &Surface, Bone,
			Local + Tangent*(Length*.24), Axis, EAttachLocation::KeepRelativeOffset, 90.f))
		{
			Line->SetFadeScreenSize(.0005f);
			Line->SetFadeOut(72.f, 18.f, false);
		}
		for (int32 I = 0; I < 1 + FMath::RoundToInt(Severity*4.); ++I)
		{
			const FVector Drop = Local + Tangent*Length*FMath::FRandRange(-.37f, .86f) + FMath::VRand()*1.5;
			Spatter(Surface, Bone, Drop, Axis, FMath::FRandRange(.8f, 2.5f), 90.f);
		}
		return;
	}
	auto* Metal = FindObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_SwordGouge.M_SwordGouge"));
	if (!Metal) { return; }
	// Decal U follows local Z. The shallow projection keeps a chest hit off the backplate.
	if (auto* Mark = UGameplayStatics::SpawnDecalAttached(Metal, FVector(MetalDepth, .39 + 1.54*Severity, Length),
		&Surface, Bone, Local, Axis, EAttachLocation::KeepRelativeOffset, 0.f))
	{
		Mark->SetFadeScreenSize(.0005f);
	}
}

AWightEffects::AWightEffects()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Impacts")));
	Sparks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Sparks"));
	Blood = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Blood"));
	Splinters = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Bark splinters"));
	for (auto* Batch : { Sparks.Get(), Blood.Get(), Splinters.Get() })
	{
		Batch->SetupAttachment(RootComponent);
		Batch->SetMobility(EComponentMobility::Movable);
		Batch->SetCanEverAffectNavigation(false);
		Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Batch->SetGenerateOverlapEvents(false);
		Batch->SetCastShadow(false);
		Batch->SetVisibleInRayTracing(false);
		Batch->SetReceivesDecals(false);
	}
}

void AWightEffects::BeginPlay()
{
	Super::BeginPlay();
	// The knight's fire already uses both meshes and both materials.
	Sparks->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Splinters->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Splinters->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Fire/M_Cinder.M_Cinder")));
	Sparks->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_HotFleck.M_HotFleck")));
}

void AWightEffects::PrepareEncounter()
{
	if (Spatial) { return; }
	Blood->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Blood->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_WetBlood.M_WetBlood")));
	StainMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_PooledBlood.M_PooledBlood"));
	GougeMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_SwordGouge.M_SwordGouge"));

	Spatial = NewObject<USoundAttenuation>(this);
	auto& Settings = Spatial->Attenuation;
	Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	Settings.AttenuationShapeExtents = FVector(175, 0, 0);
	Settings.FalloffDistance = 1850.f;
	Settings.dBAttenuationAtMax = -34.f;
	Settings.NonSpatializedRadiusStart = 100.f;
	Settings.NonSpatializedRadiusEnd = 32.f;
	const auto Cache = [&](const TCHAR* Folder, const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Dale/%s/%s.%s"), Folder, Name, Name);
		Clips.Add(Name, LoadObject<USoundWave>(nullptr, *Path));
	};
	for (const TCHAR* Name : {TEXT("Breath"), TEXT("Notice"), TEXT("Scream")}) { Cache(TEXT("Wight"), Name); }
	for (const TCHAR* Name : {TEXT("Cut"), TEXT("BladeClash"), TEXT("HitPlate"), TEXT("HitFleshA"),
		TEXT("HitFleshB"), TEXT("PullFlesh")}) { Cache(TEXT("Knight"), Name); }
	for (const TCHAR* Name : {TEXT("Gear2"), TEXT("Gear4"), TEXT("Brush2"), TEXT("Gear3"),
		TEXT("Grass1"), TEXT("Grass4"), TEXT("Boot2")}) { Cache(TEXT("Audio"), Name); }
	UE_LOG(LogTemp, Display, TEXT("Wight FX: surfaces %d, voice %d"), int32(StainMaterial &&
		Blood->GetMaterial(0) && Sparks->GetMaterial(0)), int32(Clips[TEXT("Breath")] && Clips[TEXT("Notice")] && Clips[TEXT("Scream")]));
}

void AWightEffects::Foley(EWightCue Cue, const FVector& Location, float Strength)
{
	const float Effects = UFellSoundscape::EffectsVolumeFor(GetWorld());
	if (Effects <= 0.f) { return; }
	const auto Play = [&](FName Name, float Volume, float Pitch)
	{
		USoundWave* Wave = Clips.FindRef(Name);
		if (!Wave) { return; }
		Volume *= Effects;
		if (Cue == EWightCue::Flesh || Cue == EWightCue::Plate || Cue == EWightCue::Block)
		{
			Volume *= .43f + .76f * Strength;
			Pitch *= (1.10f - .14f * Strength) * FMath::FRandRange(.98f, 1.02f);
		}
		else { Pitch *= FMath::FRandRange(.94f, 1.05f); }
		UE_LOG(LogTemp, Verbose, TEXT("Wight foley: %s gain=%.2f pitch=%.2f"), *Wave->GetName(), Volume, Pitch);
		if (Cue == EWightCue::Breath || Cue == EWightCue::Notice || Cue == EWightCue::Scream)
		{
			if (Voice.IsValid()) { Voice->FadeOut(.09f, 0.f); }
			Voice = UGameplayStatics::SpawnSoundAtLocation(this, Wave, Location, FRotator::ZeroRotator, Volume, Pitch, 0.f, Spatial);
		}
		else { UGameplayStatics::PlaySoundAtLocation(this, Wave, Location, Volume, Pitch, 0.f, Spatial); }
	};
	switch (Cue)
	{
		case EWightCue::Wood:
		case EWightCue::Stone: break; // The sword plays these clips with the matching controller pulse.
		case EWightCue::Breath: Play(TEXT("Breath"), .54f, .92f); break;
		case EWightCue::Notice: Play(TEXT("Notice"), 1.f, .96f); break;
		case EWightCue::Scream: Play(TEXT("Scream"), .89f, 1.f); break;
		case EWightCue::Step:
			Play(FMath::RandBool() ? TEXT("Grass1") : TEXT("Grass4"), .45f, .77f);
			Play(TEXT("Gear2"), .35f, .84f);
			break;
		case EWightCue::Swing: Play(TEXT("Cut"), .68f, .76f); break;
		case EWightCue::Knee:
			Play(TEXT("Boot2"), .68f, .74f);
			Play(TEXT("Gear4"), .43f, .81f);
			break;
		case EWightCue::Catch:
			Play(TEXT("Gear2"), .51f, .92f);
			Play(TEXT("Brush2"), .28f, .75f);
			break;
		case EWightCue::Squeeze: Play(TEXT("Gear3"), .39f, .73f); break;
		case EWightCue::Shove: Play(TEXT("Gear4"), .52f, .89f); break;
		case EWightCue::Block: Play(TEXT("BladeClash"), .54f, .95f); break;
		case EWightCue::Plate: Play(TEXT("HitPlate"), .59f, .96f); break;
		case EWightCue::Flesh:
			Play(bSecondFleshHit ? TEXT("HitFleshB") : TEXT("HitFleshA"), .65f, .96f);
			bSecondFleshHit = !bSecondFleshHit;
			break;
		case EWightCue::Withdraw: Play(TEXT("PullFlesh"), .28f, .93f); break;
		case EWightCue::Pierce:
			if (Voice.IsValid()) { Voice->FadeOut(.07f, 0.f); }
			Play(TEXT("HitPlate"), .34f, .73f);
			Play(TEXT("HitFleshB"), .81f, .89f);
			break;
		case EWightCue::Drive:
			Play(TEXT("HitFleshA"), .78f, .68f);
			Play(TEXT("Boot2"), .34f, .74f);
			break;
		case EWightCue::Drip: break;
		case EWightCue::Strain:
			Play(TEXT("Gear3"), .49f, .72f);
			Play(TEXT("PullFlesh"), .35f, .61f);
			break;
		case EWightCue::Extract:
			Play(TEXT("PullFlesh"), .88f, 1.07f);
			Play(TEXT("Cut"), .39f, .74f);
			break;
		case EWightCue::Sever:
			if (Voice.IsValid()) { Voice->FadeOut(.12f, 0.f); }
			Play(TEXT("HitFleshA"), .79f, .82f);
			Play(TEXT("HitPlate"), .28f, .82f);
			break;
		case EWightCue::Fall:
			Play(TEXT("Boot2"), .86f, .62f);
			Play(TEXT("Gear4"), .64f, .72f);
			break;
	}
}

void AWightEffects::Stain(const FVector& Where, float Size, bool bPool)
{
	FHitResult Floor;
	if (!StainMaterial || !GetWorld()->LineTraceSingleByObjectType(Floor, Where + FVector(0,0,36),
		Where - FVector(0,0,285), FCollisionObjectQueryParams(ECC_WorldStatic))) { return; }
	FRotator Angle = (-Floor.ImpactNormal).Rotation();
	Angle.Roll = FMath::FRandRange(-180.f, 180.f);
	const FVector Box(bPool ? 10.f : 5.f, Size, Size * FMath::FRandRange(.55f, .9f));
	if (auto* Mark = UGameplayStatics::SpawnDecalAtLocation(this, StainMaterial, Box, Floor.ImpactPoint, Angle, 105.f))
	{
		Mark->SetFadeScreenSize(.003f);
		Mark->SetFadeOut(95.f, 10.f, false);
		if (bPool)
		{
			Mark->SetWorldScale3D(FVector(1, .1, .1));
			Pools.Add(FPool{Mark, 0.f});
			SetActorTickEnabled(true);
		}
	}
}

void AWightEffects::Impact(EWightCue Cue, const FVector& Where, const FVector& Direction, float Strength)
{
	Foley(Cue, Where, Strength);
	if (Cue == EWightCue::Fall) { Stain(Where, 45.f, true); return; }
	const bool bWood = Cue == EWightCue::Wood;
	const bool bStone = Cue == EWightCue::Stone;
	if ((bWood || bStone) && Strength < .03f) { return; }
	const bool bHot = Cue == EWightCue::Block || Cue == EWightCue::Plate || bStone;
	const bool bExtract = Cue == EWightCue::Extract;
	const bool bJet = Cue == EWightCue::Pierce || Cue == EWightCue::Sever || bExtract;
	const bool bFlow = Cue == EWightCue::Drive || Cue == EWightCue::Drip || Cue == EWightCue::Strain;
	if (!bHot && !bWood && !bJet && !bFlow && Cue != EWightCue::Flesh && Cue != EWightCue::Withdraw) { return; }

	FHitResult Floor;
	const bool bFloor = GetWorld()->LineTraceSingleByObjectType(Floor, Where, Where - FVector(0,0,300),
		FCollisionObjectQueryParams(ECC_WorldStatic));
	const float Height = bFloor ? FMath::Max(1.f, float(Floor.Distance)) : 280.f;
	const FVector Forward = Direction.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Forward);
	const FVector Up = FVector::UpVector;
	FSpray& Spray = bWood ? Chips : bHot ? Flecks : Liquid;
	auto Launch = [&](FVector Velocity, float Delay, float Width, float Trail, bool bPaint)
	{
		// Solve time to the local ground plane once. Only the larger spatters
		// need a second trace at their landing positions.
		const float V = float(Velocity.Z);
		float Life = (V + FMath::Sqrt(V*V + 1960.f * Height)) / 980.f;
		if (bHot) { Life = FMath::Min(Life, FMath::FRandRange(.08f, .32f)); }
		Spray.Drops.Add(FDrop{Where, Velocity, -Delay, Life, Width, Trail, bPaint});
	};
	if (bWood)
	{
		const int32 Count = 2 + FMath::RoundToInt(11.f * Strength);
		for (int32 I = 0; I < Count; ++I)
		{
			const FVector Scatter = Direction + FMath::VRand() * .76 + .18 * Up;
			const float Speed = FMath::FRandRange(72.f, 140.f + 145.f * Strength);
			Launch(Scatter * Speed, FMath::FRandRange(0.f,.026f), FMath::FRandRange(.08f,.24f),
				FMath::FRandRange(.37f,1.55f), false);
		}
		SetActorTickEnabled(true);
		return;
	}
	if (bFlow)
	{
		// The first pulse breaks sideways. Later streams fall from the
		// tracked entry point, rather than hanging at the impact position.
		const bool bDrive = Cue == EWightCue::Drive;
		const int32 Count = bDrive ? 48 : 9;
		for (int32 I = 0; I < Count; ++I)
		{
			const float T = float(I)/Count;
			const FVector Flow = Forward * (bDrive ? 44. : 14.) - Up * (bDrive ? 52. : 18.)
				+ Side * (bDrive ? FMath::FRandRange(-153.f,153.f) : 4.f);
			Launch(Flow*(1.-.54*T) + FMath::VRand()*(bDrive ? 26. : 5.),
				T*(bDrive ? .12f : .13f), FMath::FRandRange(.075f,.16f), .003f, I == 0);
		}
		SetActorTickEnabled(true);
		return;
	}
	if (bJet)
	{
		// Keep a short coherent core, then let the spray break up. Avoid
		// firing equally spaced strings of beads straight at the camera.
		const int32 Lobes = bExtract ? 4 : 5;
		for (int32 J = 0; J < Lobes; ++J)
		{
			const FVector Jet = Side * (J % 2 ? 1. : -1.) + Forward * FMath::FRandRange(-.24f, .23f)
				+ Up * FMath::FRandRange(-.67f, .38f);
			const float Speed = FMath::FRandRange(152.f, bExtract ? 236.f : 305.f);
			for (int32 K = 0; K < 15; ++K)
			{
				const float Delay = FMath::FRandRange(0.f, .15f);
				const float Pressure = FMath::Exp(-6.f*Delay);
				const FVector Flow = Jet * (Pressure*Speed) + FMath::VRand() * (40.-24.*Pressure);
				Launch(Flow, Delay, FMath::FRandRange(.10f,.175f), .005f, K == 0);
			}
		}
	}
	const bool bStrike = bHot || Cue == EWightCue::Flesh;
	const int32 Peak = bStone ? 19 : Cue == EWightCue::Block ? 61 : 37;
	const int32 Count = bStrike ? FMath::RoundToInt(Peak * (.19f + .81f * Strength)) : bJet ? 145 : 37;
	for (int32 I = 0; I < Count; ++I)
	{
		const FVector Bias = bHot ? Direction + .15 * Up : bJet ? .06 * Up : .55 * Direction;
		const FVector Scatter = bStrike ? FMath::VRand() * .79 : FMath::VRand();
		FVector Velocity = (Scatter + Bias) * FMath::FRandRange(86.f, bHot ? 620.f : 318.f);
		if (bStrike) { Velocity *= .52f + .48f * Strength; }
		if (bJet) { Velocity -= Forward * (.75*Velocity.Dot(Forward)); }
		const float Width = bHot ? FMath::FRandRange(.068f,.21f) : .042f + .083f*FMath::Square(FMath::FRand());
		const float Delay = bStrike && I == 0 ? 0.f : FMath::FRandRange(0.f, bJet ? .125f : .04f);
		Launch(Velocity, Delay, Width,
			bHot ? .012f : .003f, !bHot && Width > .095f && I % 5 == 0);
	}
	SetActorTickEnabled(true);
}

void AWightEffects::Advance(FSpray& Spray, UInstancedStaticMeshComponent& Batch, float Dt)
{
	if (Spray.Drops.IsEmpty()) { return; }
	const bool bHot = &Batch == Sparks.Get();
	const bool bWood = &Batch == Splinters.Get();
	const auto* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Eye = Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
	bool bActive = false;
	for (FDrop& Drop : Spray.Drops)
	{
		Drop.Age += Dt;
		const float T = FMath::Clamp(Drop.Age, 0.f, Drop.Life);
		const float Drag = bHot ? 3.7f : FMath::Clamp(.14f/Drop.Width, .9f, 5.5f);
		const float Friction = FMath::Exp(-Drag * T);
		const FVector Horizontal(Drop.Velocity.X, Drop.Velocity.Y, 0.);
		const FVector Position = Drop.Origin + Horizontal * ((1.f - Friction) / Drag)
			+ FVector(0., 0., T * (Drop.Velocity.Z - 490.f*T));
		if (Drop.Age < Drop.Life) { bActive = true; }
		else if (Drop.bPaint)
		{
			Stain(Position, 1.1f + 13.f * Drop.Width, false);
			Drop.bPaint = false;
		}
		const FVector Velocity = Horizontal * Friction + FVector(0., 0., Drop.Velocity.Z - 980.f*T);
		double Fade = FMath::SmoothStep(0.f, .055f, Drop.Life - T) * FMath::SmoothStep(0.f, .013f, T);
		if (Camera) { Fade *= FMath::SmoothStep(16., 46., FVector::Distance(Position, Eye)); }
		double Radius = FMath::Max(.001, Drop.Width * Fade);
		if (bWood)
		{
			FRotator Spin = Drop.Velocity.Rotation();
			Spin.Pitch += T * (420. + 2. * Drop.Velocity.Y);
			Spin.Roll += T * Drop.Velocity.X * 3.;
			const double HalfLength = FMath::Max(.001, Drop.Trail * Fade);
			Spray.Current.Emplace(Spin, Position, FVector(HalfLength, Radius, .48 * Radius) / 50.);
			continue;
		}
		double Length = Radius + Velocity.Size() * Drop.Trail * Fade * FMath::Exp(-5.f*T);
		if (!bHot)
		{
			// A stretched droplet narrows to conserve volume. Surface tension
			// rounds it off quickly once it has separated from the jet.
			const double Stretch = 1. + FMath::Min(3.2, Velocity.Size()*Drop.Trail*FMath::Exp(-15.f*T)/Drop.Width);
			Length = Radius * Stretch;
			Radius /= FMath::Sqrt(Stretch);
		}
		// UE's basic sphere has a 50 cm radius.
		Spray.Current.Emplace(Velocity.Rotation(), Position, FVector(Length, Radius, Radius) / 50.);
	}
	if (!bActive)
	{
		Batch.ClearInstances();
		Spray.Drops.Reset();
		Spray.Current.Reset();
		Spray.Previous.Reset();
		return;
	}
	if (Spray.Previous.Num() < Spray.Current.Num())
	{
		TArray<FTransform> Added;
		for (int32 I = Spray.Previous.Num(); I < Spray.Current.Num(); ++I) { Added.Add(Spray.Current[I]); }
		Batch.AddInstances(Added, false, false, false);
		Batch.SetHasPerInstancePrevTransforms(true);
		Spray.Previous.Append(Added);
	}
	Batch.BatchUpdateInstancesTransforms(0, Spray.Current, Spray.Previous);
	Swap(Spray.Current, Spray.Previous);
	Spray.Current.Reset();
}

void AWightEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(.08f, DeltaSeconds);
	Advance(Flecks, *Sparks, Dt);
	Advance(Liquid, *Blood, Dt);
	Advance(Chips, *Splinters, Dt);
	for (int32 I = Pools.Num() - 1; I >= 0; --I)
	{
		FPool& Pool = Pools[I];
		Pool.Age += Dt;
		if (Pool.Decal.IsValid())
		{
			const double Spread = .1 + .9 * FMath::SmoothStep(0.f, 4.2f, Pool.Age);
			Pool.Decal->SetWorldScale3D(FVector(1, Spread, Spread));
		}
		if (!Pool.Decal.IsValid() || Pool.Age >= 4.2f) { Pools.RemoveAtSwap(I); }
	}
	if (Pools.IsEmpty() && Liquid.Drops.IsEmpty() && Flecks.Drops.IsEmpty() && Chips.Drops.IsEmpty())
	{
		SetActorTickEnabled(false);
	}
}
