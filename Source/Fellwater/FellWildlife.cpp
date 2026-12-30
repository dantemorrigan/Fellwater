#include "FellWildlife.h"
#include "FellLeafContact.h"

#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogFellWildlife, Log, All);

AFellWildlife::AFellWildlife()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Habitat")));
}

UInstancedStaticMeshComponent* AFellWildlife::MakeBatch(UStaticMesh* Mesh)
{
	auto* Batch = NewObject<UInstancedStaticMeshComponent>(this);
	Batch->SetupAttachment(GetRootComponent());
	Batch->SetMobility(EComponentMobility::Movable);
	Batch->SetCanEverAffectNavigation(false);
	Batch->SetCollisionProfileName(TEXT("NoCollision"));
	Batch->SetGenerateOverlapEvents(false);
	Batch->SetCastShadow(false);
	Batch->SetVisibleInRayTracing(false);
	Batch->SetReceivesDecals(false);
	Batch->SetStaticMesh(Mesh);
	Batch->RegisterComponent();
	return Batch;
}

void AFellWildlife::FFrames::Submit(UInstancedStaticMeshComponent& Batch, bool bRestart)
{
	// Preserve the previous pose of each wing and leaf for temporal upscaling.
	if (Previous.IsEmpty())
	{
		Batch.AddInstances(Current, false, false, false);
		Batch.SetHasPerInstancePrevTransforms(true);
	}
	else
	{
		Batch.BatchUpdateInstancesTransforms(0, Current, bRestart ? Current : Previous);
	}
	Swap(Current, Previous);
	Current.Reset();
}

void AFellWildlife::BeginPlay()
{
	Super::BeginPlay();
	const bool bLeaf = Group == EFellGroup::Leaves;
	const bool bButterfly = Group == EFellGroup::Butterflies;
	UStaticMesh* Mesh = bLeaf ? LeafMesh.Get() : (bButterfly ? BodyMesh.Get() : MidgeMesh.Get());
	if (GetNetMode() == NM_DedicatedServer || !Mesh || (bButterfly && !WingMesh))
	{
		SetActorTickEnabled(false);
		return;
	}

	Range = bLeaf ? 3100.0 : (bButterfly ? 2100.0 : 1100.0);
	bProfile = FParse::Param(FCommandLine::Get(), TEXT("FellProfile"));
	Bodies = MakeBatch(Mesh);
	if (bButterfly)
	{
		Wings = MakeBatch(WingMesh);
	}

	Random.Initialize(Seed);
	Members.SetNum(FMath::Clamp(Count, 1, 32));
	for (FMember& Member : Members)
	{
		Member.Phase = Random.FRand() * UE_TWO_PI;
		Member.Speed = Random.FRandRange(0.75f, 1.28f);
		Member.Scale = Random.FRandRange(bButterfly ? 1.0f : 0.78f, bButterfly ? 1.32f : 1.17f);
		if (bLeaf)
		{
			BeginFall(Member);
			Member.Age = Random.FRand() * (Member.FallTime + Member.RestTime);
		}
		else
		{
			const double Offset = Radius * (bButterfly ? 0.24 : 0.74) * FMath::Sqrt(Random.FRand());
			Member.Origin = FVector(Offset * FMath::Cos(Member.Phase), Offset * FMath::Sin(Member.Phase),
				Random.FRandRange(-10.0f, 10.0f));
		}
	}
}

void AFellWildlife::BeginFall(FMember& Leaf)
{
	const double Angle = Random.FRand() * UE_TWO_PI;
	const double Reach = Radius * Random.FRandRange(0.3f, 1.0f);
	Leaf.Origin = FVector(Reach * FMath::Cos(Angle), Reach * FMath::Sin(Angle), Radius * Random.FRandRange(-0.25f, 0.25f));
	Leaf.Age = 0.0;
	Leaf.RestTime = Random.FRandRange(2.2f, 5.4f);
	const FVector Wind = GetActorTransform().InverseTransformVectorNoScale(FVector(1.0, 0.36, 0.0));
	Leaf.Landing = Leaf.Origin + Wind * Random.FRandRange(75.0f, 198.0f);
	const FVector Start = GetActorTransform().TransformPosition(Leaf.Landing);
	TArray<FHitResult> Hits;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(FellLeafLanding), true, this);
	// One downwind probe per fall. A card in the crown can hide the floor
	// from a single-hit trace, even through a transparent part of the card.
	GetWorld()->LineTraceMultiByObjectType(Hits, Start, Start - FVector::UpVector * 2500.0,
		FCollisionObjectQueryParams(ECC_WorldStatic), Query);
	const FHitResult* Floor = Hits.FindByPredicate(AFellLeafContact::CanSettle);
	if (!Floor)
	{
		// Skip this release and retry after the normal rest interval.
		Leaf.FallTime = 0.0;
		return;
	}
	Leaf.Landing = GetActorTransform().InverseTransformPosition(Floor->ImpactPoint + Floor->ImpactNormal * 0.35);
	const FVector Normal = GetActorTransform().InverseTransformVectorNoScale(Floor->ImpactNormal);
	Leaf.FallTime = FMath::Max(1.0, (Leaf.Origin.Z - Leaf.Landing.Z) / (78.0 * Leaf.Speed));
	// Finish the last turn along the incoming heading. An unrelated
	// landing yaw can switch the shortest rotation halfway through.
	const double LastSwing = Leaf.FallTime * Leaf.Speed * 2.75 + Leaf.Phase;
	const FVector Heading = FRotator(0.0, 41.0 * LastSwing + Random.FRandRange(-16.0f, 16.0f), 0.0).Vector();
	Leaf.RestRotation = FRotationMatrix::MakeFromZX(Normal, Heading).ToQuat();
}

void AFellWildlife::AnimateLeaf(FMember& Leaf, double Step, double Fade)
{
	Leaf.Age += Step;
	if (Leaf.Age >= Leaf.FallTime + Leaf.RestTime)
	{
		const double Overflow = Leaf.Age - Leaf.FallTime - Leaf.RestTime;
		BeginFall(Leaf);
		Leaf.Age = Overflow;
		// A new leaf in the crown must not inherit a motion vector
		// from the last one on the ground. Preserve the neighbouring leaves.
		const int32 Slot = BodyFrames.Current.Num();
		if (BodyFrames.Previous.IsValidIndex(Slot))
		{
			BodyFrames.Previous[Slot] = FTransform(FQuat::Identity, Leaf.Origin, FVector(.0001));
		}
	}
	if (Leaf.FallTime <= 0.)
	{
		BodyFrames.Current.Emplace(FQuat::Identity, Leaf.Origin, FVector(.0001));
		return;
	}
	// Flatten over the last half second and brake just above the surface.
	const double Remaining = FMath::Max(0.0, Leaf.FallTime - Leaf.Age);
	const double Brake = FMath::Min(1.0, Remaining / .22);
	const double U = 1.0 - Remaining / Leaf.FallTime * Brake * (2.0 - Brake);
	const double Swing = Leaf.Age * Leaf.Speed * 2.75 + Leaf.Phase;
	const double Envelope = FMath::Sin(UE_DOUBLE_PI * U);
	FVector Position = FMath::Lerp(Leaf.Origin, Leaf.Landing, U * (0.82 + 0.18 * U));
	Position += Envelope * FVector(18.0 * FMath::Sin(Swing * 0.68), 29.0 * FMath::Cos(Swing), 5.0 * FMath::Sin(2.0 * Swing));
	const FRotator Flutter(33.0 * FMath::Sin(Swing), 41.0 * Swing, 53.0 * FMath::Cos(Swing * 1.4));
	const FQuat Rotation = FQuat::Slerp(Flutter.Quaternion(), Leaf.RestRotation, 1.0 - FMath::SmoothStep(0.0, 0.48, Remaining));
	const double Birth = FMath::SmoothStep(0.0, 0.20, Leaf.Age);
	const double Decay = FMath::SmoothStep(0.0, 0.6, Leaf.FallTime + Leaf.RestTime - Leaf.Age);
	BodyFrames.Current.Emplace(Rotation, Position, FVector(FMath::Max(0.001, Fade * Leaf.Scale * Birth * Decay)));
}

void AFellWildlife::AnimateInsect(FMember& Insect, double Step, double Fade)
{
	const double Phase = Insect.Phase;
	const double T = Time * Insect.Speed + Phase;
	const FVector Scale(Fade * Insect.Scale);
	if (Group == EFellGroup::Midges)
	{
		const double Gust = 9.0 * FMath::Sin(Time * 1.37);
		const FVector Drift(Gust + Radius * 0.19 * FMath::Sin(2.5 * T), Gust * 0.36 + Radius * 0.18 * FMath::Cos(3.7 * T),
			7.0 * FMath::Sin(4.2 * T) + 2.3 * FMath::Cos(8.3 * T));
		BodyFrames.Current.Emplace(FQuat(FVector::UpVector, -3.7 * T), Insect.Origin + Drift, Scale);
		return;
	}

	// Vary the speed along each arc so a butterfly can hover, then dart ahead.
	const double Path = T + 0.65 * FMath::Sin(1.35 * T + Phase);
	const double Turn = 1.46 * Path + Phase;
	const double Beat = FMath::Sin(UE_TWO_PI * Time * (7.1 + Insect.Speed) + Phase);
	const double Lift = 14.0 * FMath::Sin(2.2 * T) + 7.0 * FMath::Cos(3.4 * Path) - 0.35 * Beat;
	const FVector Position = Insect.Origin + FVector(Radius * 0.66 * FMath::Sin(Path), Radius * 0.53 * FMath::Sin(Turn), Lift);
	// When a butterfly nearly hovers the path tangent can reverse in a
	// single frame. Let the body bank and turn into the departing arc.
	const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(0.7738 * FMath::Cos(Turn), 0.66 * FMath::Cos(Path)));
	if (Time <= Step) { Insect.Heading = Yaw; }
	const double Error = FMath::FindDeltaAngleDegrees(Insect.Heading, Yaw);
	const double Change = FMath::Clamp(Error * (1.0 - FMath::Exp(-15.0 * Step)), -360.0 * Step, 360.0 * Step);
	Insect.Heading = FRotator::NormalizeAxis(Insect.Heading + Change);
	const double Bank = FMath::Clamp(Error * .75, -24.0, 24.0);
	const FQuat Pose = FRotator(8.0 * FMath::Cos(2.2 * T), Insect.Heading, Bank).Quaternion();
	BodyFrames.Current.Emplace(Pose, Position, Scale);
	// The exported wing extends to negative local Y. Bias its stroke above the body.
	const double Stroke = -FMath::DegreesToRadians(24.0 + (39.0 + 14.0 * FMath::Sin(2.1 * T)) * Beat);
	WingFrames.Current.Emplace(Pose * FQuat(FVector::ForwardVector, Stroke), Position, Scale);
	WingFrames.Current.Emplace(Pose * FQuat(FVector::ForwardVector, UE_DOUBLE_PI - Stroke), Position, Scale);
}

void AFellWildlife::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->PlayerCameraManager)
	{
		return;
	}
	FVector Eye;
	FRotator Gaze;
	Player->PlayerCameraManager->GetCameraViewPoint(Eye, Gaze);
	const FVector Offset = GetActorLocation() - Eye;
	const double Distance = Offset.Size();
	const double Margin = Radius + (Group == EFellGroup::Leaves ? 700.0 : 60.0);
	const bool bOutOfView = Distance >= Range || FVector::DotProduct(Offset, Gaze.Vector()) < 0.3 * Distance - Margin;
	if (bOutOfView != bSleeping)
	{
		SetActorHiddenInGame(bOutOfView);
	}
	// At a run the viewer covers two metres during a distant check.
	// Shorten the interval on approach even when the group is still behind us.
	const float Interval = !bOutOfView ? 0.f : (Distance > Range + 300. ? .4f : .05f);
	if (GetActorTickInterval() != Interval) { SetActorTickInterval(Interval); }
	const bool bRestart = bSleeping;
	bSleeping = bOutOfView;
	if (bSleeping)
	{
		return;
	}
	const double Step = FMath::Min(0.05, double(DeltaSeconds));
	Time += Step;
	const double Fade = FMath::Max(0.001, 1.0 - FMath::SmoothStep(0.74 * Range, Range, Distance));
	for (FMember& Member : Members)
	{
		if (Group == EFellGroup::Leaves)
		{
			AnimateLeaf(Member, Step, Fade);
		}
		else
		{
			AnimateInsect(Member, Step, Fade);
		}
	}
	BodyFrames.Submit(*Bodies, bRestart);
	if (Wings)
	{
		WingFrames.Submit(*Wings, bRestart);
	}
	if (bProfile && Time > 0.25)
	{
		LogMotion();
	}
}

void AFellWildlife::LogMotion()
{
	static TSet<EFellGroup> Reported;
	if (Reported.Contains(Group))
	{
		bProfile = false;
		return;
	}
	if (!Bodies->WasRecentlyRendered())
	{
		return;
	}
	double MaxStep = 0.0;
	for (int32 Index = 0; Index < Bodies->GetInstanceCount(); ++Index)
	{
		FTransform Now, Before;
		if (Bodies->GetInstanceTransform(Index, Now) && Bodies->GetInstancePrevTransform(Index, Before))
		{
			MaxStep = FMath::Max(MaxStep, FVector::Dist(Now.GetLocation(), Before.GetLocation()));
		}
	}
	if (MaxStep > 0.001)
	{
		UE_LOG(LogFellWildlife, Display, TEXT("%s rendered: bodies=%d wings=%d maxStep=%.3f cm"),
			*UEnum::GetValueAsString(Group), Bodies->GetInstanceCount(), Wings ? Wings->GetInstanceCount() : 0, MaxStep);
		Reported.Add(Group);
		bProfile = false;
	}
}
