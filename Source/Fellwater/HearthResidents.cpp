#include "HearthResidents.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellDialogue.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HearthResidentsReview.h"
#include "Misc/CommandLine.h"
#include "Sound/SoundWave.h"

namespace HearthFolk
{
	const FVector Fence(4280,-1018,0);
	const FVector Pew(8521,-1572,294);
	// Cross to the stores at the fourth croft, then join the shepherds
	// empty-handed on the paddock side of the lamp.
	constexpr int32 Stores = 5;
	const FVector Lane[] = {
		{4032,-514,5.56}, {4240,-537,-3.65}, {4360,-501,-4.35}, {4424,-407,-7.04},
		{4445,-254,-6.29}, {4445,63,22.38}, {4375,-108,14.58}, {4290,-381,-4.01},
		{4252,-653,-7.02}, {4264,-877,-.55}
	};
	const FVector Centre(0,0,90);

	bool Ground(AActor& Residents, FVector& Feet)
	{
		auto* World = Residents.GetWorld();
		FCollisionQueryParams Query(SCENE_QUERY_STAT(HearthVerge), true, &Residents);
		if (auto* PC = World->GetFirstPlayerController(); PC && PC->GetPawn()) { Query.AddIgnoredActor(PC->GetPawn()); }
		FHitResult Floor;
		const FVector Lift(0,0,40);
		if (!World->LineTraceSingleByChannel(Floor, Feet + Lift, Feet - Lift, ECC_Pawn, Query) ||
			Floor.ImpactNormal.Z < .82 || FMath::Abs(Floor.ImpactPoint.Z - Feet.Z) > 15.) { return false; }
		Feet.Z = Floor.ImpactPoint.Z;
		return true;
	}
}

AHearthResidents::AHearthResidents()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Hearth")));
}

bool AHearthResidents::AimingAt(const FVector& Eye, const FVector& Direction, float Range) const
{
	if (IsHidden()) { return false; }
	// The sentries and the seated monk have no movement capsules. Check the
	// posed bodies without making their faces block the camera or footsteps.
	for (const auto* Body : TInlineComponentArray<UPoseableMeshComponent*>(this))
	{
		if (!Body->IsVisible()) { continue; }
		const float Cutoff = Body->CachedMaxDrawDistance;
		if (Cutoff > 0.f && FVector::DistSquared(Body->GetBounds().Origin, Eye) > FMath::Square(Cutoff)) { continue; }
		const FVector Hips = Body->GetBoneLocation(TEXT("Hips"));
		const double Along = (Hips - Eye).Dot(Direction);
		if (Along <= 0. || Along > Range + 90.) { continue; }
		const FVector Bottom = Hips - FVector(0, 0, Body == Abel.Body.Get() ? 26 : 69);
		const FVector Top = Body->GetBoneLocation(TEXT("Head")) + FVector(0, 0, 14);
		FVector Sight, Person;
		FMath::SegmentDistToSegmentSafe(Eye, Eye + Direction * Range, Bottom, Top, Sight, Person);
		const double Radius = FMath::Lerp(52., 31., FMath::SmoothStep(120., 270., Along));
		if (FVector::DistSquared(Sight, Person) > FMath::Square(Radius)) { continue; }
		FCollisionQueryParams Query(SCENE_QUERY_STAT(ResidentSight), false, this);
		if (auto* PC = GetWorld()->GetFirstPlayerController()) { Query.AddIgnoredActor(PC->GetPawn()); }
		if (!GetWorld()->LineTraceTestByChannel(Eye, Person, ECC_Visibility, Query)) { return true; }
	}
	return false;
}

void AHearthResidents::Place(FHearthNeighbour& Person, const TCHAR* Model, FVector Feet, float Yaw, ERowanMove First)
{
	const bool Seated = First == ERowanMove::Vigil;
	if (!Seated) { HearthFolk::Ground(*this, Feet); }
	auto* Space = NewObject<UCapsuleComponent>(this);
	Space->SetupAttachment(GetRootComponent());
	Space->SetWorldLocationAndRotation(Feet + HearthFolk::Centre, FRotator(0,Yaw,0));
	Space->InitCapsuleSize(30,83);
	Space->SetGenerateOverlapEvents(false);
	Space->SetCanEverAffectNavigation(false);
	Space->SetCollisionEnabled(Seated ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	Space->SetCollisionObjectType(ECC_Pawn);
	Space->SetCollisionResponseToAllChannels(ECR_Ignore);
	Space->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Space->RegisterComponent();
	auto* Body = NewObject<UPoseableMeshComponent>(this);
	Body->SetupAttachment(Space);
	Body->SetRelativeLocation(-HearthFolk::Centre);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->SetReceivesDecals(false);
	Body->SetBoundsScale(Seated ? 1.6f : 1.15f);
	Body->SetCullDistance(4500);
	Body->SetSkinnedAssetAndUpdate(LoadObject<USkeletalMesh>(nullptr, Model));
	Body->RegisterComponent();
	Body->SetComponentTickEnabled(false);
	if (!Person.Motion.Initialize(*Body, First))
	{
		UE_LOG(LogTemp, Error, TEXT("Hearth residents: could not initialize %s"), Model);
		Body->DestroyComponent();
		Space->DestroyComponent();
		return;
	}
	Person.Space = Space;
	Person.Body = Body;
	Person.Motion.Pose(First, 0, 0);
	if (First == ERowanMove::Idle)
	{
		// The centres of the standing boot contacts sit 9 cm forward,
		// 19 cm either side of the pivot. Sample each side of the bank.
		auto Height = [&](double Side)
		{
			FVector Sole = Feet + Space->GetComponentQuat().RotateVector(FVector(9., Side, 0.));
			return HearthFolk::Ground(*this, Sole) ? FMath::Clamp(Sole.Z - Feet.Z - .18, -3., 3.) : 0.;
		};
		Person.Motion.FitStandingBoots(Height(-19.), Height(19.));
		Person.Motion.Pose(First, 0, 0);
	}
}

void AHearthResidents::BeginPlay()
{
	Super::BeginPlay();
	using namespace HearthFolk;
	Place(Rowan, TEXT("/Game/Dale/Rowan/SK_Rowan.SK_Rowan"), {4208,-1007,-6.58}, 8, ERowanMove::Idle);
	Place(Bram, TEXT("/Game/Dale/Residents/SK_Bram.SK_Bram"), {4352,-1026,-1.88}, 159, ERowanMove::Idle);
	Place(Ellis, TEXT("/Game/Dale/Residents/SK_Ellis.SK_Ellis"), Lane[0], -6, ERowanMove::Cradle);
	Place(Abel, TEXT("/Game/Dale/Residents/SK_Abel.SK_Abel"), Pew, -90, ERowanMove::Vigil);
	Watch.Create(*this);
	if (Rowan.Body.IsValid())
	{
		auto* Murmur = NewObject<UAudioComponent>(this);
		Murmur->SetupAttachment(Rowan.Space.Get());
		Murmur->SetRelativeLocation(FVector(13,0,64));
		Murmur->SetAutoActivate(false);
		Murmur->SetSound(LoadObject<USoundWave>(nullptr, TEXT("/Game/Dale/Audio/Dialogue/RowanGreeting.RowanGreeting")));
		Murmur->SetVolumeMultiplier(.52f);
		FSoundAttenuationSettings Local;
		Local.AttenuationShapeExtents = FVector(170,0,0);
		Local.FalloffDistance = 610;
		Murmur->AdjustAttenuation(Local);
		Murmur->RegisterComponent();
		Voice = Murmur;
		Rowan.Motion.BeginLine(TEXT("RowanGreeting"));
	}
	if (Ellis.Body.IsValid())
	{
		auto* Load = NewObject<UStaticMeshComponent>(this);
		Load->SetupAttachment(GetRootComponent());
		Load->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Load->SetCanEverAffectNavigation(false);
		Load->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Hearth/Supplies/RopeChest.RopeChest")));
		Load->SetWorldScale3D(FVector(.67));
		Load->SetCullDistance(4500);
		Load->RegisterComponent();
		Crate = Load;
		FitCrate();
		SetUpDelivery();
	}
	if (Abel.Body.IsValid())
	{
		auto* Bounce = NewObject<UPointLightComponent>(this);
		Bounce->SetupAttachment(GetRootComponent());
		Bounce->SetWorldLocation(Pew + FVector(60,-112,156));
		Bounce->SetIntensityUnits(ELightUnits::Candelas);
		Bounce->SetIntensity(1.8f);
		Bounce->SetSpecularScale(.15f);
		Bounce->SetSourceRadius(26);
		Bounce->SetLightColor(FLinearColor(.75f,.83f,1.f), false);
		Bounce->SetCastShadows(false);
		Bounce->SetAttenuationRadius(187);
		Bounce->SetVolumetricScatteringIntensity(0);
		Bounce->SetMaxDrawDistance(1800);
		Bounce->RegisterComponent();
	}
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("HearthResidentsReview"))) { Review = MakeShared<FHearthResidentsReview>(); }
#endif
}

void AHearthResidents::AtFence(float Dt, const FVector& Viewer)
{
	if (!Rowan.Body.IsValid() || !Bram.Body.IsValid()) { return; }
	Exchange = FMath::Fmod(Exchange + Dt, 27.f);
	// Let the listener answer with a gesture. Play the question only once,
	// when the player can hear it and no story line is in progress.
	if (!HeardGreeting && Voice.IsValid() && FVector::Dist(Viewer, HearthFolk::Fence) < 510. &&
		!GetWorld()->GetSubsystem<UFellDialogue>()->IsSpeaking())
	{
		HeardGreeting = true;
		Exchange = 0.f;
		Voice->Play();
	}
	const bool Question = Exchange < 5.05f;
	const bool Reply = Exchange > 5.45f && Exchange < 8.1f;
	const bool Nod = Exchange > 8.1f && Exchange < 9.75f;
	const bool Notice = !Question && FVector::Dist(Viewer, Rowan.Motion.Eyes()) < 200.;
	const bool Listen = Job == EJob::AtFence && Exchange > 12.f && Exchange < 15.f;
	Rowan.Motion.LookAt(Notice ? Viewer : Listen ? Ellis.Motion.Eyes() : Bram.Motion.Eyes());
	Rowan.Motion.Pose(Question ? ERowanMove::Speak : Nod ? ERowanMove::Relieved : ERowanMove::Idle,
		Nod ? Exchange - 8.1f : Exchange, Dt);
	Bram.Motion.Pose(Reply ? ERowanMove::Speak : Exchange > 18.f && Exchange < 22.f ? ERowanMove::Wary : ERowanMove::Idle,
		Reply ? Exchange - 5.45f : Time + 1.25f, Dt);
}

void AHearthResidents::FitCrate()
{
	if (!Crate.IsValid()) { return; }
	const FVector Left = Ellis.Body->GetBoneLocation(TEXT("LeftHand"));
	const FVector Right = Ellis.Body->GetBoneLocation(TEXT("RightHand"));
	const FQuat Grip = FRotationMatrix::MakeFromYZ(Right - Left, FVector::UpVector).ToQuat();
	// RopeChest pivots at the base. The palms cup the two short sides.
	Crate->SetWorldLocationAndRotation((Left + Right) * .5 + Grip.RotateVector(FVector(8.575,0,-14.9)),
		Grip * FRotator(0,-90,0).Quaternion());
}

void AHearthResidents::SetUpDelivery()
{
	using namespace HearthFolk;
	UStaticMesh* Chest = Crate->GetStaticMesh();
	if (!Chest) { return; }
	// Use the existing stack by the barrels. The released grip is 51 cm
	// in front of the body and its lower rim sits 83 cm above the soles.
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("HearthSupplies")) || It->GetStaticMeshComponent()->GetStaticMesh() != Chest ||
			FVector::Dist2D(It->GetActorLocation(), Lane[Stores]) > 85.) { continue; }
		FVector Feet = Lane[Stores];
		if (!Ground(*this, Feet)) { break; }
		const FBox Box = Chest->GetBoundingBox();
		const FVector Base = It->GetActorTransform().TransformPosition(FVector(0,0,Box.Max.Z));
		Delivery = Feet + FVector(0,51,83.4);
		auto* Shelf = NewObject<UStaticMeshComponent>(this);
		Shelf->SetupAttachment(GetRootComponent());
		Shelf->SetStaticMesh(Chest);
		Shelf->SetWorldScale3D(FVector(1.1,1.1,(Delivery.Z - Base.Z) / Box.Max.Z));
		Shelf->SetWorldLocationAndRotation(Base, FRotator(0,2,0));
		Shelf->SetCanEverAffectNavigation(false);
		Shelf->SetCollisionProfileName(TEXT("BlockAll"));
		Shelf->SetCullDistance(8100);
		Shelf->RegisterComponent();
		return;
	}
	UE_LOG(LogTemp, Warning, TEXT("Hearth residents: fourth croft stores unavailable"));
}

void AHearthResidents::Carry(float Dt, const FVector& Viewer)
{
	using namespace HearthFolk;
	auto* Space = Ellis.Space.Get();
	if (!Space || !Crate.IsValid()) { return; }
	const FVector Here = Space->GetComponentLocation() - Centre;
	if (Job == EJob::Waiting)
	{
		if (Delivery.IsZero() || FVector::Dist2D(Here, Viewer) > 1650.)
		{
			Ellis.Motion.Pose(ERowanMove::Cradle, Time, Dt);
			FitCrate();
			return;
		}
		Job = EJob::Carrying;
	}
	if (Job == EJob::SettingDown)
	{
		Rest += Dt;
		if (Rest < .32f)
		{
			Ellis.Motion.Pose(ERowanMove::Cradle, Time, Dt);
			FitCrate();
		}
		else if (Rest < 1.52f)
		{
			Ellis.Motion.Pose(ERowanMove::SetDown, 0.f, Dt);
			FitCrate();
		}
		else
		{
			if (Rest - Dt < 1.52f)
			{
				UE_LOG(LogTemp, Display, TEXT("Hearth residents: delivered, grip offset %.2f cm"),
					FVector::Dist(Crate->GetComponentLocation(), Delivery));
				Crate->SetWorldLocationAndRotation(Delivery, FRotator::ZeroRotator);
				Crate->SetCollisionProfileName(TEXT("BlockAll"));
				Crate->SetCullDistance(8100);
			}
			Ellis.Motion.Pose(ERowanMove::Idle, Time, Dt);
			if (Rest >= 2.6f) { Job = EJob::Returning; }
		}
		return;
	}
	if (Job == EJob::AtFence)
	{
		const bool Reply = Exchange > 12.f && Exchange < 15.f;
		Ellis.Motion.Pose(Reply ? ERowanMove::Speak : ERowanMove::Idle, Reply ? Exchange - 12.f : Time, Dt);
		return;
	}

	const bool Loaded = Job == EJob::Carrying;
	const FVector To = Lane[Waypoint] - Here;
	const FVector Forward = To.GetSafeNormal2D();
	const float Heading = Space->GetComponentRotation().Yaw;
	const float Yaw = FMath::FixedTurn(Heading, float(Forward.Rotation().Yaw), Dt * (Loaded ? 122.f : 174.f));
	Space->SetWorldRotation(FRotator(0,Yaw,0));
	bool Walk = Space->GetForwardVector().Dot(Forward) > .92;
	auto* PC = GetWorld()->GetFirstPlayerController();
	if (Walk && PC && PC->GetPawn())
	{
		const FVector Player = PC->GetPawn()->GetActorLocation();
		if (FVector::Dist(Player, Here + Centre + Forward * 74.) < 84.) { Walk = false; }
	}
	const bool Arriving = Waypoint == Stores || Waypoint == UE_ARRAY_COUNT(Lane) - 1;
	const float Pace = Loaded ? 111.f : 131.f;
	const float Desired = Arriving ? FMath::Clamp(float(To.Size2D()) * 3.f, 12.f, Pace) : Pace;
	Speed = FMath::FInterpConstantTo(Speed, Walk ? Desired : 0.f, Dt, 425.f);
	if (Speed > 0.f)
	{
		const double Step = FMath::Min(double(Speed * Dt), To.Size2D());
		FVector Target = Here + Forward * Step;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ResidentsLane), false, this);
		const bool Blocked = !Ground(*this, Target) || GetWorld()->SweepTestByChannel(Here + Centre,
			Target + Centre, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(30,77), Query);
		if (!Blocked)
		{
			Space->SetWorldLocation(Target + Centre);
			Stride += Step / 131.;
			if (To.Size2D() - Step < .25)
			{
				if (Arriving)
				{
					Speed = Stride = 0.f;
					Job = Loaded ? EJob::SettingDown : EJob::AtFence;
				}
				++Waypoint;
			}
		}
		else { Speed = 0.f; }
	}
	const ERowanMove Moving = Loaded ? ERowanMove::Portage : ERowanMove::Walk;
	const ERowanMove Standing = Loaded ? ERowanMove::Cradle : ERowanMove::Idle;
	Ellis.Motion.Pose(Speed > 0 ? Moving : Standing, Speed > 0 ? Stride : Time, Dt);
	if (Loaded) { FitCrate(); }
}

void AHearthResidents::Tick(float Dt)
{
	Super::Tick(Dt);
#if !UE_BUILD_SHIPPING
	if (Review && Review->Tick(*this)) { Review.Reset(); }
	if (IsHidden() || (Review && Review->WarmingUp())) { return; }
#endif
	auto* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->PlayerCameraManager) { return; }
	const FVector Viewer = Player->PlayerCameraManager->GetCameraLocation();
	using namespace HearthFolk;
	Time += Dt;
	// Interpolate the authored poses at render cadence through their entire
	// visible range. Keep the carrier, its capsule and the crate on one clock.
	if (FVector::DistSquared(Viewer, Fence) < FMath::Square(4700.))
	{
		AtFence(Dt, Viewer);
	}
	if (Ellis.Space.IsValid() && FVector::DistSquared(Viewer, Ellis.Space->GetComponentLocation()) < FMath::Square(4700.))
	{
		Carry(FMath::Min(Dt, .1f), Viewer);
	}
	if (FVector::DistSquared(Viewer, Pew) < FMath::Square(4700.))
	{
		Abel.Motion.Pose(ERowanMove::Vigil, Time, Dt);
	}
	Watch.Tick(Viewer, Dt);
}

#if !UE_BUILD_SHIPPING
void AHearthResidents::SetResidentsVisible(bool Visible)
{
	SetActorHiddenInGame(!Visible);
	SetActorEnableCollision(Visible);
}

FVector AHearthResidents::CarrierPosition() const
{
	return Ellis.Space.IsValid() ? Ellis.Space->GetComponentLocation() - HearthFolk::Centre : HearthFolk::Lane[0];
}
#endif
