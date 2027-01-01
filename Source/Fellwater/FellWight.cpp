#include "FellWight.h"
#include "FellDuelist.h"
#include "FellFire.h"

#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "WightFX.h"
#include "WightRagdoll.h"
#include "WightSurface.h"

namespace
{
	constexpr const TCHAR* WightMeshPath = TEXT("/Game/Dale/Wight/SK_Wight.SK_Wight");

	// Both actors, the camera and contact events use the same clip clock.
	// Slow only the resisted part of the thrust, never the opening swing or fall.
	float FinishClipTime(float Elapsed)
	{
		if (Elapsed <= 2.55f) { return Elapsed; }
		struct FBeat { float Elapsed, Clip; };
		constexpr FBeat Beats[] = {
			{2.55f,2.55f}, {2.72f,2.59f}, {2.83f,2.66f}, {3.91f,2.97f},
			{4.39f,3.10f}, {4.82f,3.21f}, {5.f,3.30f}
		};
		for (int32 I = 1; I < UE_ARRAY_COUNT(Beats); ++I)
		{
			const FBeat& A = Beats[I-1];
			const FBeat& B = Beats[I];
			if (Elapsed <= B.Elapsed)
			{
				return FMath::Lerp(A.Clip, B.Clip, (Elapsed - A.Elapsed)/(B.Elapsed - A.Elapsed));
			}
		}
		return Elapsed - 1.70f;
	}

	// The narrow strip of meadow between the lambing fold and the beck.
	const FVector WightPatrol[] = { {456, 96, 0}, {755, 347, 0}, {1480, 305, 0}, {850, 190, 0} };
	constexpr EWightMove Sequence[] = {
		EWightMove::Stab, EWightMove::Feint, EWightMove::DoubleCut, EWightMove::Chop,
		EWightMove::Slash, EWightMove::Stab, EWightMove::DoubleCut, EWightMove::Slash, EWightMove::Feint
	};

	// Range allows a wind-up. Damage still needs a swept edge contact.
	struct FAttack
	{
		double Range;
		float First, Power;
		float Return = 0.f, ReturnPower = 0.f;

		float Last() const { return Return > 0.f ? Return : First; }
		bool Returning(float Time) const { return Return > 0.f && Time >= .5f * (First + Return); }
		float Contact(float Time) const { return Returning(Time) ? Return : First; }
	};

	FAttack AttackFor(EWightMove Move)
	{
		switch (Move)
		{
			case EWightMove::Stab: return {222., .47f, 25.f};
			case EWightMove::Slash: return {174., .62f, 29.f};
			case EWightMove::Chop: return {192., .88f, 35.f};
			case EWightMove::Feint: return {188., 1.08f, 28.f};
			case EWightMove::DoubleCut: return {181., .58f, 19.f, 1.27f, 22.f};
			default: return {};
		}
	}

	constexpr double CloseRange = 157.;
	constexpr double RunBraking = 1080.;
}

AFellWight::AFellWight()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Ground")));
	Body = CreateDefaultSubobject<UWightMesh>(TEXT("Wight"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	Body->SetBoundsScale(2.f);
	Body->SetCastShadow(true);
	Body->SetCastContactShadow(true);
	Body->SetVisibleInRayTracing(true);
	Ragdoll = CreateDefaultSubobject<UWightRagdoll>(TEXT("Ragdoll"));

	Blocker = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Footprint"));
	Blocker->SetupAttachment(RootComponent);
	Blocker->InitCapsuleSize(32, 108);
	Blocker->SetRelativeLocation(FVector(0, 0, 110));
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Blocker->SetCollisionObjectType(ECC_Pawn);
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Blocker->SetGenerateOverlapEvents(false);
	Blocker->SetCanEverAffectNavigation(false);
	Blocker->CanCharacterStepUpOn = ECB_No;
}

TSharedPtr<FStreamableHandle> AFellWight::PreloadEncounter(UWorld* World)
{
	FWightFX::Preload(World);
	return UAssetManager::GetStreamableManager().RequestAsyncLoad(FSoftObjectPath(WightMeshPath));
}

AFellWight* AFellWight::Spawn(AFellwaterWalker& Player, TOptional<FVector> SpawnPoint)
{
	UWorld* World = Player.GetWorld();
	const FVector Facing = SpawnPoint.IsSet() ? Player.GetActorLocation() : WightPatrol[0];
	if (!SpawnPoint)
	{
		const FVector Mark = WightPatrol[UE_ARRAY_COUNT(WightPatrol) - 1];
		FHitResult Floor;
		const FVector Up(0, 0, 500);
		if (!World->LineTraceSingleByChannel(Floor, Mark + Up, Mark - Up, ECC_Visibility,
			FCollisionQueryParams(SCENE_QUERY_STAT(WightSpawn), false, &Player))) { return nullptr; }
		SpawnPoint = Floor.ImpactPoint;
	}
	const FVector Start = SpawnPoint.GetValue();
	AFellWight* Wight = World->SpawnActor<AFellWight>(Start, (Facing - Start).GetSafeNormal2D().Rotation());
	if (!Wight) { return nullptr; }
	Wight->Target = &Player;
	Wight->Body->SetSkinnedAssetAndUpdate(LoadObject<USkeletalMesh>(nullptr, WightMeshPath));
	if (!Wight->Motion.Initialize(*Wight->Body))
	{
		UE_LOG(LogTemp, Error, TEXT("Wight: unable to bind SK_Wight to its movement tracks"));
		Wight->Destroy();
		return nullptr;
	}
	Wight->Motion.Pose(Wight->Move, 0.f, 0.f, Wight->GetActorTransform());
	Wight->Skin = MakeShared<FWightSkin>();
	if (!Wight->Skin->Bind(*CastChecked<USkeletalMesh>(Wight->Body->GetSkinnedAsset())))
	{
		UE_LOG(LogTemp, Error, TEXT("Wight: SK_Wight LOD 0 requires CPU access for blade contact"));
		Wight->Destroy();
		return nullptr;
	}
	FWightFX::Preload(World);
	Wight->AddTickPrerequisiteActor(&Player);
	UE_LOG(LogTemp, Display, TEXT("Wight: patrol begins at %s"), *Start.ToString());
	return Wight;
}

bool AFellWight::Guarding() const
{
	return Move == EWightMove::Block && Time >= .13f && Time < .80f;
}

FVector AFellWight::Point(FName Bone) const
{
	return Rival ? Body->GetSocketLocation(Rival->Joint(Bone)) : Motion.Point(Bone);
}

FVector AFellWight::BoneLocal(FName Bone, const FVector& World) const
{
	if (Rival) { Bone = Rival->Joint(Bone); }
	return Body->GetSocketTransform(Bone).InverseTransformPosition(World);
}

FVector AFellWight::BoneWorld(FName Bone, const FVector& Local) const
{
	if (Rival) { Bone = Rival->Joint(Bone); }
	return Body->GetSocketTransform(Bone).TransformPosition(Local);
}

bool AFellWight::SweepBlade(const FVector& PrevBase, const FVector& PrevTip, const FVector& NextBase, const FVector& NextTip,
	FHitResult& OutHit, bool bCheckWeapon) const
{
	if (Rival) { return Rival->Sweep(PrevBase,PrevTip,NextBase,NextTip,OutHit,bCheckWeapon); }
	if (!Skin) { return false; }
	if (IsDead())
	{
		if (!bCheckWeapon || bDirected || !Ragdoll->IsReleased() ||
			Body->Bounds.GetBox().ComputeSquaredDistanceToPoint(PrevBase) > FMath::Square(170.)) { return false; }
		// AI ticks stop after death. The physics pose still changes while the
		// body rolls, so the sword must not reuse the last standing pose.
		const uint32 Pose = Body->GetBoneTransformRevisionNumber();
		if (LastCorpsePose != Pose)
		{
			LastCorpsePose = Pose;
			Skin->Invalidate();
		}
		return Skin->Sweep(*Body, true, PrevBase, PrevTip, NextBase, NextTip, OutHit);
	}
	const float Contact = AttackFor(Move).Contact(Time);
	const bool bIntercept = bCheckWeapon && (Guarding() || (Contact > 0 && FMath::Abs(Time - Contact) <= .16f));
	return Skin->Sweep(*Body, bIntercept, PrevBase, PrevTip, NextBase, NextTip, OutHit);
}

void AFellWight::StrikeCorpse(const FHitResult& Hit, FVector Momentum)
{
	if (Rival) { Rival->StrikeFallen(Hit,Momentum); return; }
	Ragdoll->Strike(Hit.BoneName, Hit.ImpactPoint, Momentum);
	const bool bFlesh = Hit.Item == int32(EWightSurface::Flesh);
	FWightFX::Emit(GetWorld(), bFlesh ? EWightCue::Flesh : EWightCue::Plate, Hit.ImpactPoint, Hit.ImpactNormal);
}

bool AFellWight::ClearPath(FVector From, FVector To, double Radius) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WightPath), false, this);
	Params.AddIgnoredActor(Target);
	if (Radius <= 0) { return !GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Params); }
	const FVector Hip(0, 0, 117);
	return !GetWorld()->SweepTestByChannel(From + Hip, To + Hip, FQuat::Identity,
		ECC_Visibility, FCollisionShape::MakeCapsule(float(Radius), 92.f), Params);
}

bool AFellWight::FindFooting(FVector& Ground) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WightFooting), false, this);
	Params.AddIgnoredActor(Target);
	FHitResult Floor;
	if (!GetWorld()->LineTraceSingleByChannel(Floor, Ground + FVector(0,0,25), Ground - FVector(0,0,30),
		ECC_Visibility, Params) || Floor.ImpactNormal.Z < .72) { return false; }
	Ground = Floor.ImpactPoint;
	return true;
}

void AFellWight::TurnTo(FVector Direction, float Degrees)
{
	if (Direction.IsNearlyZero()) { return; }
	const float Yaw = FMath::FixedTurn(float(GetActorRotation().Yaw), float(Direction.Rotation().Yaw), Degrees);
	SetActorRotation(FRotator(0, Yaw, 0));
}

FVector AFellWight::Travel(FVector Destination, float Dt, bool bRun, double Reach)
{
	const FVector Delta = Destination - GetActorLocation();
	const FVector Ahead = Delta.GetSafeNormal2D();
	TurnTo(Ahead, (bRun ? 275.f : 180.f) * Dt);
	if (GetActorForwardVector().Dot(Ahead) < .55) { return FVector::ZeroVector; }
	const double Range = Delta.Size2D();
	if (bRun)
	{
		// Start braking early enough to reach a walking pace at the duel circle.
		const double Limit = FMath::Sqrt(FMath::Square(FWightMotion::WalkSpeed) + 2.*RunBraking*FMath::Max(0., Range-303.));
		return Ahead * FMath::Min(FWightMotion::RunSpeed, Limit);
	}
	// Approach on an arc, square up for the last footfall. No circling on patrol.
	const double Side = Reach > 0. ? FMath::SmoothStep(8., 34., Range-Reach) *
		(1. - FMath::SmoothStep(291., 317., Range)) : 0.;
	const FVector Across = FVector::CrossProduct(FVector::UpVector, Ahead);
	return Ahead * FMath::Lerp(FWightMotion::WalkSpeed, 39., Side) +
		Across * (FWightMotion::SideSpeed * Side * (Attack % 2 ? -1. : 1.));
}

void AFellWight::Advance(const FVector& Desired, float Dt)
{
	const bool Braking = GroundVelocity.Dot(Desired - GroundVelocity) < 0.;
	const double Rate = Braking ? (GroundVelocity.Size2D() > 125. ? RunBraking : 570.) :
		(Desired.Size2D() > 150. ? 790. : 450.);
	const FVector NextVelocity = GroundVelocity + (Desired-GroundVelocity).GetClampedToMaxSize(Rate*Dt);
	const FVector Step = (GroundVelocity + NextVelocity) * (.5*Dt);
	if (!Step.IsNearlyZero())
	{
		const FVector Here = GetActorLocation();
		const FVector Player = Target->GetActorLocation();
		// Check the integrated step, including the last few centimetres of coast.
		// Shed speed when sliding around a wall, never carry it through the wall.
		for (double Angle : {0., 50., -50., 82., -82.})
		{
			const FQuat Pivot(FVector::UpVector, FMath::DegreesToRadians(Angle));
			const double Fraction = Angle == 0. ? 1. : .65;
			FVector Next = Here + Pivot.RotateVector(Step) * Fraction;
			if (FVector::Dist2D(Next, Player) < FMath::Min(65., FVector::Dist2D(Here, Player)) ||
				!FindFooting(Next) || !ClearPath(Here, Next, 27.)) { continue; }
			SetActorLocation(Next);
			GroundVelocity = Pivot.RotateVector(NextVelocity) * Fraction;
			Enter(GroundVelocity.Size2D() > 150. ? EWightMove::Run : EWightMove::Walk);
			return;
		}
		if (RetreatTime > 0.f) { RetreatCooldown = 1.35f; RetreatTime = 0.f; }
	}
	GroundVelocity = FVector::ZeroVector;
	Enter(EWightMove::Idle);
}

void AFellWight::Enter(EWightMove Next)
{
	if (Move == Next) { return; }
	Move = Next;
	if (Move != EWightMove::Walk && Move != EWightMove::Run)
	{
		RetreatTime = 0;
		GroundVelocity = FVector::ZeroVector;
	}
	Time = 0;
	bConnected = false;
	bParried = false;
	if (IsDead()) { Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	if (Move == EWightMove::Alert)
	{
		FWightFX::Emit(GetWorld(), EWightCue::Notice, Point(TEXT("Head")), GetActorForwardVector());
		UE_LOG(LogTemp, Display, TEXT("Wight: spotted player"));
	}
}

FVector AFellWight::Decide(float Dt)
{
	const FVector Here = GetActorLocation();
	const FVector Player = Target->GetActorLocation();
	const FVector Approach = (Player - Here).GetSafeNormal2D();
	const double Range = FVector::Dist2D(Player, Here);
	const double Facing = FVector::DotProduct(Approach, GetActorForwardVector());
	const bool bSeen = Range < 2100. && ClearPath(Here + FVector(0,0,175), Player + FVector(0,0,42), 0);
	if (bSeen)
	{
		Lost = 0;
		LastSeen = Player;
		const bool bHeard = Range < 260. || (Range < 870. && Target->GetVelocity().Size2D() > 320.);
		if (!bAlert && (bHeard || (Range < 680. && Facing > .15)))
		{
			bAlert = true;
			Pause = 0;
			Enter(EWightMove::Alert);
		}
	}
	else if (bAlert) { Lost += Dt; }

	Pause = FMath::Max(0.f, Pause - Dt);
	RetreatCooldown = FMath::Max(0.f, RetreatCooldown - Dt);
	const FAttack Swing = AttackFor(Move);
	if (Swing.First || Move == EWightMove::Alert || Move == EWightMove::Block || Move == EWightMove::Flinch)
	{
		// At close quarters the recovery can become a backward step once
		// the blade has passed. Never cancel the damaging part of a swing.
		const bool Crowded = bSeen && Range < CloseRange && RetreatCooldown <= 0.f;
		const bool CanLeave = (Swing.First && Time > Swing.Last() + .29f) || (Move == EWightMove::Block && Time > .42f);
		if (Time < FWightMotion::Duration(Move) && !(Crowded && CanLeave))
		{
			// Telegraph and commit. A side-step during the actual swing must work.
			if (bSeen && (!Swing.First || Time < Swing.First - .24f)) { TurnTo(Approach, 185.f * Dt); }
			return FVector::ZeroVector;
		}
		if (Swing.First && bSeen && Range >= CloseRange && Range < 204. && Attack % 3 != 2)
		{
			Enter(EWightMove::Block);
			return FVector::ZeroVector;
		}
		const bool ResetDistance = Swing.First || Move == EWightMove::Block;
		if (Move == EWightMove::Flinch) { Pause = .45f; }
		Enter(EWightMove::Idle);
		if (ResetDistance && bSeen && Range < 245.) { RetreatTime = .86f; }
	}
	if (Lost > 2.8f || Range > 2400.) { bAlert = false; }
	if (!bAlert)
	{
		if (Pause <= 0 && FVector::Dist2D(Here, WightPatrol[Waypoint]) < 12.)
		{
			Waypoint = (Waypoint + 1) % UE_ARRAY_COUNT(WightPatrol);
			Pause = 2.5f;
		}
		return Pause > 0 ? FVector::ZeroVector : Travel(WightPatrol[Waypoint], Dt, false);
	}
	if (bSeen && Range < CloseRange && RetreatTime <= 0.f && RetreatCooldown <= 0.f && Pause <= 0.f)
	{
		RetreatTime = .72f;
	}
	if (RetreatTime > 0.f)
	{
		RetreatTime = FMath::Max(0.f, RetreatTime - Dt);
		if (bSeen && Range < 253. && RetreatTime > 0.f)
		{
			TurnTo(Approach, 210.f * Dt);
			const double Side = FMath::SmoothStep(CloseRange, 212., Range);
			return -Approach * FMath::Lerp(121.6, 52., Side) +
				GetActorRightVector() * (FWightMotion::SideSpeed * Side * (Attack % 2 ? -1. : 1.));
		}
		RetreatTime = 0.f;
		RetreatCooldown = 1.35f;
		Pause = .32f;
	}
	if (Pause > 0.f)
	{
		if (bSeen) { TurnTo(Approach, 165.f * Dt); }
		return FVector::ZeroVector;
	}
	const EWightMove Next = Range < CloseRange ? EWightMove::Slash : Sequence[Attack];
	const double Reach = AttackFor(Next).Range;
	if ((!bSeen || Range > Reach) && FVector::Dist2D(Here, LastSeen) > 25.)
	{
		const bool Chase = FVector::Dist2D(Here, LastSeen) > (Move == EWightMove::Run ? 315. : 332.);
		return Travel(LastSeen, Dt, Chase, bSeen ? Reach : 0.);
	}
	TurnTo(Approach, 210.f * Dt);
	if (GroundVelocity.IsNearlyZero() && bSeen && Facing > .90 && FMath::Abs(Player.Z - Here.Z - 90.) < 90.)
	{
		Enter(Next);
		Attack = (Attack + 1) % UE_ARRAY_COUNT(Sequence);
	}
	return FVector::ZeroVector;
}

void AFellWight::Strike(float Previous, float Start, float End)
{
	const UCapsuleComponent* PlayerShape = Target->GetCapsuleComponent();
	const FVector Centre = PlayerShape->GetComponentLocation();
	const double Radius = PlayerShape->GetScaledCapsuleRadius();
	const FVector Axis(0, 0, PlayerShape->GetScaledCapsuleHalfHeight() - Radius);
	UFellSword* Sword = Target->FindComponentByClass<UFellSword>();
	const auto ContactAt = [&](const FVector& A, const FVector& B, double Fraction)
	{
		FVector OnBlade, OnBody;
		FMath::SegmentDistToSegmentSafe(A, B, Centre - Axis, Centre + Axis, OnBlade, OnBody);
		const bool bBody = FVector::DistSquared(OnBlade, OnBody) <= FMath::Square(Radius + 3.);
		if (!bBody && (!Sword || !Sword->CanParry())) { return false; }
		if (!ClearPath(A, OnBlade, 0)) { return false; }
		if (Sword && Sword->CheckGuard(A, B, OnBlade, Fraction))
		{
			FWightFX::Emit(GetWorld(), EWightCue::Block, OnBlade, -GetActorForwardVector());
			Motion.Hit(TEXT("Blade"), OnBlade, -GetActorForwardVector(), 0.f, .75f);
			UE_LOG(LogTemp, Display, TEXT("Wight: player parried blade at %.4f s, step %.4f s"),
				FMath::Lerp(double(Previous), double(Time), Fraction), Time - Previous);
			Enter(EWightMove::Flinch);
			bParried = true;
			return true;
		}
		if (!bBody) { return false; }
		bConnected = true;
		const FVector Incoming = (Centre - GetActorLocation()).GetSafeNormal2D();
		FHitResult Hit(Target, Target->GetCapsuleComponent(), OnBlade, -Incoming);
		const FAttack Swing = AttackFor(Move);
		const float Power = Swing.Returning(Time) ? Swing.ReturnPower : Swing.Power;
		const float Damage = UGameplayStatics::ApplyPointDamage(Target, Power, Incoming, Hit,
			nullptr, this, UDamageType::StaticClass());
		UE_LOG(LogTemp, Display, TEXT("Wight: blade contact %.4f s, %.1f damage, step %.4f s"),
			FMath::Lerp(double(Previous), double(Time), Fraction), Damage, Time - Previous);
		FWightFX::Emit(GetWorld(), Damage > 0 ? EWightCue::Plate : EWightCue::Block, OnBlade, -Incoming);
		if (Damage <= 0) { Enter(EWightMove::Flinch); }
		return true;
	};

	// A long frame can skip the entire crossing of the thrust. Split at each
	// authored key, then sample the turning arm rather than shortening the blade
	// along a chord between the two rendered tips.
	const double FirstFrame = double(Previous) * FWightMotion::MotionHz;
	const double FrameSpan = (double(Time) - Previous) * FWightMotion::MotionHz;
	const double Last = double(End) * FWightMotion::MotionHz;
	double Frame = double(Start) * FWightMotion::MotionHz;
	FVector A, B;
	Motion.StrikeBlade(Frame, A, B);
	while (Frame < Last)
	{
		const double Next = FMath::Min(FMath::FloorToInt(Frame) + 1., Last);
		FVector NextGuard, NextTip;
		Motion.StrikeBlade(Next, NextGuard, NextTip);
		const double Sweep = FMath::Max(FVector::Dist(A, NextGuard), FVector::Dist(B, NextTip));
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Sweep / 3.), 1, 96);
		for (int32 I = 1; I <= Steps; ++I)
		{
			const double At = FMath::Lerp(Frame, Next, double(I) / Steps);
			if (I == Steps) { A = NextGuard; B = NextTip; }
			else { Motion.StrikeBlade(At, A, B); }
			if (ContactAt(A, B, (At - FirstFrame) / FrameSpan)) { return; }
		}
		Frame = Next;
	}
}

float AFellWight::TakeDamage(float Amount, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer)
{
	if (Rival) { return Rival->Receive(Amount,Event); }
	if (bDirected || Amount <= 0 || IsDead()) { return 0; }
	FName Bone(TEXT("Waist"));
	FVector Location = Point(Bone);
	FVector Normal = GetActorForwardVector();
	FVector Direction = Causer ? (GetActorLocation() - Causer->GetActorLocation()).GetSafeNormal2D() : -Normal;
	EWightSurface Surface = EWightSurface::Flesh;
	if (Event.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Hit = static_cast<const FPointDamageEvent&>(Event);
		Location = Hit.HitInfo.ImpactPoint;
		Normal = Hit.HitInfo.ImpactNormal;
		Direction = Hit.ShotDirection;
		if (!Hit.HitInfo.BoneName.IsNone()) { Bone = Hit.HitInfo.BoneName; }
		if (Hit.HitInfo.GetComponent() == Body && Hit.HitInfo.Item >= 0 && Hit.HitInfo.Item <= int32(EWightSurface::Guard))
		{
			Surface = EWightSurface(Hit.HitInfo.Item);
		}
	}
	// Carry flecks along the edge on a glancing hit and out of the surface on a thrust.
	const FVector Tangent = FVector::VectorPlaneProject(Direction, Normal);
	const FVector Spray = (Normal + .85 * Tangent).GetSafeNormal();
	const float Strength = FWightFX::BladeStrength(Amount);
	const bool Burning = Event.IsOfType(FFellBurnDamage::BurnID);
	const bool Steel = !Burning && Event.IsOfType(FPointDamageEvent::ClassID) &&
		static_cast<const FPointDamageEvent&>(Event).HitInfo.GetComponent() == Body && Causer == Target;
	const UFellSword* Weapon = Steel && Target ? Target->FindComponentByClass<UFellSword>() : nullptr;
	const bool Heavy = Weapon && Weapon->IsHeavyBlow();
	if (Surface == EWightSurface::Guard)
	{
		Motion.Hit(Bone, Location, Direction, 0.f, Strength);
		FWightFX::Wound(*Body, Bone, Location, Normal, Direction, Amount, true);
		FWightFX::Emit(GetWorld(), EWightCue::Block, Location, Spray, Strength);
		// A forceful bind can turn the incoming edge aside without inflicting damage.
		if (Heavy && Amount >= 19.f && AttackFor(Move).First && !bConnected)
		{
			Enter(EWightMove::Flinch);
			bParried = true;
		}
		UE_LOG(LogTemp, Display, TEXT("Wight: blade-to-blade intercept"));
		return 0;
	}
	const bool Lingering = Burning && static_cast<const FFellBurnDamage&>(Event).bLingering;
	if (Lingering && Health <= 0) { return 0; }
	const bool Plate = Surface == EWightSurface::Armour;
	const bool Head = Bone == TEXT("Head") || Bone == TEXT("Jaw") || Bone == TEXT("EyeL") || Bone == TEXT("EyeR");
	const float Damage = Burning ? Amount : FMath::Min(9.f + Amount * .52f, 49.f) * (Head ? 1.5f : 1.f) * (Plate ? .90f : 1.12f);
	const float Applied = Super::TakeDamage(Damage, Event, InstigatorController, Causer);
	if (Applied <= 0) { return 0; }

	if (!Lingering && !Ragdoll->IsReleased())
	{
		Motion.Hit(Bone, Location, Direction, Applied, Burning ? FMath::Clamp(Applied / 48.f, .08f, 1.f) : Strength);
	}
	if (!Burning)
	{
		FWightFX::Emit(GetWorld(), Plate ? EWightCue::Plate : EWightCue::Flesh, Location, Spray, Strength);
		FWightFX::Wound(*Body, Bone, Location, Normal, Direction, Amount, Plate);
		UE_LOG(LogTemp, Display, TEXT("Wight: %s contact %s at %s"), Plate ? TEXT("armour") : TEXT("flesh"),
			*Bone.ToString(), *Location.ToString());
	}
	Health = FMath::Max(0.f, Health - Applied);
	bAlert = true;
	Lost = 0;
	if (Target) { LastSeen = Target->GetActorLocation(); }
	const bool Down = Ragdoll->IsReleased() || Motion.Rising();
	if (Steel && !Down && Amount >= 5.f)
	{
		ChainHits = ChainTime > 0.f ? ChainHits + 1 : 1;
		ChainTime = 1.28f;
	}
	if (Ragdoll->IsReleased() && !Lingering)
	{
		Ragdoll->Strike(Bone, Location, Direction * FMath::Min(3600.f, Amount * 100.f));
	}
	if (Health <= 0)
	{
		// Don't snap a fallen body upright to offer a standing execution.
		Enter(Down || Move == EWightMove::Stagger ? EWightMove::Death : EWightMove::Stagger);
		if (Ragdoll->IsReleased()) { Ragdoll->DropBlade(); }
		else if (Move == EWightMove::Death)
		{
			const FVector Push = Direction.GetSafeNormal()*FMath::Clamp(Amount*55., 1100., 3300.);
			Ragdoll->Release(*Body, Motion, Push - GetActorForwardVector()*900., Bone, Location);
		}
	}
	else if (!Down && !Lingering)
	{
		const FVector Away = Target ? (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D() : -GetActorForwardVector();
		const FVector Push = (Away + .61 * Direction.GetSafeNormal2D()).GetSafeNormal2D();
		const float Contact = AttackFor(Move).Contact(Time);
		const bool Chain = Steel && ChainHits >= 2 && ChainTime > 0.f;
		const bool BreakBalance = Heavy && (Amount >= 34.f || (Chain && Amount >= 21.f));
		if (BalanceTime <= 0.f && (BreakBalance || (Chain && ChainHits >= 3 && Amount >= 26.f)))
		{
			Enter(EWightMove::Flinch);
			Time = ChainTime = 0.f;
			RecoilStep = FVector::ZeroVector;
			const FVector Impulse = Push * (3400. + 1850. * Strength) + FVector(0,0,420. + 370. * Direction.Z);
			Ragdoll->Release(*Body, Motion, Impulse, Bone, Location, true);
			UE_LOG(LogTemp, Display, TEXT("Wight: knockdown on %s, %.1f HP, chain %d"), *Bone.ToString(), Health, ChainHits);
		}
		else if (!Contact || FMath::Abs(Time - Contact) > .14f || (Steel && (Heavy || Head || Chain)))
		{
			Enter(EWightMove::Flinch);
			if (Steel && Amount >= 8.f)
			{
				Time = 0.f;
				RecoilStep = Push * (5. + Strength * (Heavy ? 19. : 10.) + (Chain ? 4. : 0.));
				Motion.Brace(RecoilStep);
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Wight: received %.1f, health %.1f, stagger=%d"), Applied, Health, int32(Move == EWightMove::Stagger));
	return Applied;
}

bool AFellWight::CanFinish() const
{
	if (Move != EWightMove::Stagger || !IsValid(Target)) { return false; }
	if (Rival) { return Rival->WithinReach(); }
	const FVector Delta = GetActorLocation() - Target->GetActorLocation();
	const FVector Look = Target->GetControlRotation().Vector().GetSafeNormal2D();
	const FVector Line = Delta.GetSafeNormal2D();
	// Check reach at the first touch. The four neck joints stay unpinned.
	const FVector Face = Delta + 50. * GetActorForwardVector();
	const double Side = Face.Dot(FVector::CrossProduct(FVector::UpVector, Look));
	return Delta.Size2D() >= 88. && Delta.Size2D() <= 120. && FMath::Abs(Delta.Z + 90.) < 16. &&
		Look.Dot(Line) > .96 && -GetActorForwardVector().Dot(Line) > .93 &&
		FMath::Abs(Side) < 19. && Face.Dot(Look) < 71. &&
		ClearPath(Target->GetActorLocation() - FVector(0,0,90), GetActorLocation(), 10.);
}

bool AFellWight::TryExecute(AFellwaterWalker& Knight)
{
	if (Target != &Knight || !CanFinish()) { return false; }
	if (Rival) { Rival->BeginFinish(); }
	Enter(EWightMove::Finish);
	bMaskPierced = false;
	FinishElapsed = 0;
	// From here the player samples the moving victim's joints for both hand
	// targets. Evaluate the victim first so both poses share one contact frame.
	RemoveTickPrerequisiteActor(&Knight);
	Knight.AddTickPrerequisiteActor(this);
	UE_LOG(LogTemp, Display, TEXT("Wight: execution started"));
	return true;
}

void AFellWight::PierceMask()
{
	if (bMaskPierced || Move != EWightMove::Finish) { return; }
	bMaskPierced = true;
	const FTransform Face = Body->GetSocketTransform(TEXT("Head"));
	const FVector Front = (FacePoint({1,0,0}) - Face.GetLocation()).GetSafeNormal();
	const FVector Entry = FacePoint({10,-2.5,.5});
	// The thrust tracks a point inside the cheek. Centre the first stain
	// on the curved outer shell, then scatter the smaller satellite marks.
	const FVector Cheek = Entry + Front*1.9;
	const FVector Right = (FacePoint({0,1,0}) - Face.GetLocation()).GetSafeNormal();
	FWightFX::Emit(GetWorld(), EWightCue::Pierce, Cheek, Front);
	const FRotator IntoMask = Face.InverseTransformVectorNoScale(-Front).Rotation();
	FWightFX::Spatter(*Body, TEXT("Head"), Face.InverseTransformPosition(Cheek), IntoMask, 9.f, 85.f);
	for (int32 I = 0; I < 8; ++I)
	{
		const FVector P = Cheek + Right*FMath::FRandRange(-3.8, 3.) + FVector::UpVector*FMath::FRandRange(-5., 1.8);
		FWightFX::Spatter(*Body, TEXT("Head"), Face.InverseTransformPosition(P), IntoMask,
			FMath::FRandRange(.65f, 2.8f), 85.f);
	}
}

void AFellWight::Events(float Previous)
{
	// The chapel wight is posed before the player enters. Its first breath
	// belongs to the reveal, not to the patrol's repeating idle cues.
	if (bDirected && Move == EWightMove::Idle) { return; }
	const auto At = [&](float T) { return Previous < T && Time >= T; };
	const auto Cue = [&](EWightCue Effect, FName Bone)
	{
		FWightFX::Emit(GetWorld(), Effect, Point(Bone), GetActorForwardVector());
	};
	if (Move == EWightMove::Finish)
	{
		if (At(28.f/60.f))
		{
			Ragdoll->Sever(*Body, Motion);
			Cue(EWightCue::Sever, TEXT("Stump"));
		}
		if (At(.58f)) { Cue(EWightCue::Scream, TEXT("Head")); }
		if (At(1.02f)) { Cue(EWightCue::Knee, TEXT("Stump")); }
		if (At(1.58f)) { Cue(EWightCue::Catch, TEXT("Head")); }
		if (At(1.84f)) { Cue(EWightCue::Squeeze, TEXT("Head")); }
		const auto AtWound = [&](float Beat, EWightCue Effect)
		{
			if (!bMaskPierced || !At(Beat)) { return; }
			const FVector Entry = FacePoint({10,-2.5,.5});
			FWightFX::Emit(GetWorld(), Effect, Entry, (Entry - Point(TEXT("Head"))).GetSafeNormal());
		};
		AtWound(2.65f, EWightCue::Drive);
		AtWound(2.79f, EWightCue::Drip);
		AtWound(2.97f, EWightCue::Drip);
		AtWound(3.10f, EWightCue::Strain);
		AtWound(3.30f, EWightCue::Extract);
		if (At(3.54f))
		{
			Cue(EWightCue::Shove, TEXT("Chest"));
			const FVector Away = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
			Ragdoll->Release(*Body, Motion, Away*4750. + FVector(0,0,790), TEXT("Head"), Point(TEXT("Head")));
		}
		return;
	}
	if (!Motion.Footfall().IsNone()) { Cue(EWightCue::Step, Motion.Footfall()); }
	const FAttack Swing = AttackFor(Move);
	if (!Swing.Returning(Previous) && Swing.Returning(Time)) { bConnected = false; }
	const float Contact = Swing.Contact(Time);
	if (Contact && At(Contact - .25f)) { Cue(EWightCue::Swing, TEXT("Blade")); }
	if (bDirected) { return; }
	Breath -= Time - Previous;
	if (Breath <= 0 && Move != EWightMove::Alert)
	{
		Cue(EWightCue::Breath, TEXT("Head"));
		Breath = bAlert ? 3.9f : 5.8f;
	}
}

void AFellWight::PoseReveal()
{
	// Layer the first glance over the breathing clip. Motion.Pose rebuilds
	// bone space every frame, so these offsets never accumulate.
	const double T = FMath::Abs(RevealSeconds);
	const double Hunch = 1. - FMath::SmoothStep(1.12, 2.86, T);
	const double Glance = FMath::Sign(RevealSeconds) * FMath::SmoothStep(.93, 1.82, T)
		* (1. - FMath::SmoothStep(1.82, 2.82, T));
	const auto Bend = [&](FName Bone, double Pitch, double Yaw)
	{
		const int32 Index = Body->GetBoneIndex(Bone);
		if (Index == INDEX_NONE) { return; }
		const FQuat Frame = GetActorQuat().Inverse() * Body->GetBoneQuaternion(Bone);
		const FQuat Offset = Frame.Inverse() * FRotator(Pitch, Yaw, 0.).Quaternion() * Frame;
		FTransform& Local = Body->BoneSpaceTransforms[Index];
		Local.SetRotation((Local.GetRotation() * Offset).GetNormalized());
	};
	Bend(TEXT("Waist"), -11. * Hunch, 0.);
	Bend(TEXT("Chest"), -13. * Hunch, 8. * Glance);
	Bend(TEXT("Neck1"), -7. * Hunch, 20. * Glance);
	Bend(TEXT("Neck3"), 0., 18. * Glance);
	Bend(TEXT("Head"), -8. * Hunch + 14. * FMath::Abs(Glance), 20. * Glance);
	Body->RefreshBoneTransforms();
}

void AFellWight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsValid(Target) || DeltaSeconds <= 0) { return; }
	if (Rival) { Rival->Fight(FMath::Min(DeltaSeconds,.1f)); return; }
	const float Dt = FMath::Min(DeltaSeconds, .1f);
	ChainTime = FMath::Max(0.f, ChainTime - Dt);
	BalanceTime = FMath::Max(0.f, BalanceTime - Dt);
	if (!bDirected && !IsDead() && Ragdoll->IsReleased())
	{
		// Chaos writes after this tick. Invalidate now so the next cut sees
		// that moving pose, and keep only a low obstacle over the fallen hips.
		Skin->Invalidate();
		Blocker->SetCapsuleHalfHeight(42.f);
		Blocker->SetWorldLocation(Point(TEXT("Pelvis")) + FVector(0,0,20));
		FTransform Base;
		if (!Ragdoll->FindRiseBase(*Target, Base)) { return; }
		Motion.BeginRise(Base);
		Ragdoll->Recover();
		const FBox FallenBounds = Body->LocalPoseBounds.TransformBy(Body->GetComponentTransform());
		SetActorLocationAndRotation(Base.GetLocation(), Base.GetRotation());
		Body->LocalPoseBounds = (FallenBounds + FBox::BuildAABB(Base.GetLocation() + FVector(0,0,125),
			FVector(130,130,150))).TransformBy(Body->GetComponentTransform().Inverse());
		Enter(EWightMove::Idle);
		UE_LOG(LogTemp, Display, TEXT("Wight: recovering at %s"), *Base.GetLocation().ToCompactString());
	}
	if (!bDirected && !IsDead() && Motion.Rising())
	{
		Motion.Pose(EWightMove::Idle, 0.f, Dt, GetActorTransform());
		const float Height = FMath::Clamp(float(Point(TEXT("Chest")).Z - GetActorLocation().Z) * .61f, 42.f, 108.f);
		const float HalfHeight = Motion.Rising() ? Height : 108.f;
		Blocker->SetCapsuleHalfHeight(HalfHeight);
		Blocker->SetRelativeLocation(FVector(0,0,HalfHeight + 2.f));
		Skin->Invalidate();
		if (!Motion.Rising())
		{
			Body->LocalPoseBounds.Init();
			Body->UpdateBounds();
			Pause = .22f;
			BalanceTime = 2.1f;
			UE_LOG(LogTemp, Display, TEXT("Wight: back on feet, %.1f HP"), Health);
		}
		return;
	}
	if (!bDirected && Move == EWightMove::Stagger)
	{
		if (Time >= FWightMotion::Duration(Move))
		{
			Enter(EWightMove::Death);
			Ragdoll->Release(*Body, Motion, -GetActorForwardVector()*2100., TEXT("Chest"), Point(TEXT("Chest")));
		}
	}
	else if (!bDirected && !IsDead())
	{
		if (Move == EWightMove::Flinch && !RecoilStep.IsZero())
		{
			const float Fraction = FMath::SmoothStep(0.f, .26f, Time + Dt) - FMath::SmoothStep(0.f, .26f, Time);
			FVector Next = GetActorLocation() + RecoilStep * Fraction;
			if (Fraction > 0.f && FindFooting(Next) && ClearPath(GetActorLocation(), Next, 27.) &&
				FVector::DistSquared2D(Next, Target->GetActorLocation()) > 65.*65.)
			{
				SetActorLocation(Next);
			}
			else { RecoilStep = FVector::ZeroVector; }
		}
		const FVector Desired = Decide(Dt);
		if (Move == EWightMove::Idle || Move == EWightMove::Walk || Move == EWightMove::Run)
		{
			Advance(Desired, Dt);
		}
	}
	const float Previous = Time;
	if (Move == EWightMove::Finish)
	{
		FinishElapsed += Dt;
		Time = FinishClipTime(FinishElapsed);
	}
	else { Time += Dt; }
	if (Move == EWightMove::Death)
	{
		// The post-physics component keeps updating independently of the AI.
		if (Time >= FWightMotion::Duration(Move)) { SetActorTickEnabled(false); }
		return;
	}
	if (Move != EWightMove::Finish || Previous < 3.54f)
	{
		float PoseTime = Time;
		if (Move == EWightMove::Finish)
		{
			// Sample the exact release poses even when a long frame straddles a cut.
			constexpr float Cut = 28.f/60.f;
			PoseTime = Previous < Cut ? FMath::Min(Time, Cut) : FMath::Min(Time, 3.54f);
		}
		Motion.Pose(Move, PoseTime, Dt, GetActorTransform());
		if (bDirected && FMath::Abs(RevealSeconds) < 2.86) { PoseReveal(); }
	}
	Events(Previous);
	if (IsDead())
	{
		if (Time >= FWightMotion::Duration(Move))
		{
			if (Move == EWightMove::Finish) { Target->RemoveTickPrerequisiteActor(this); }
			UE_LOG(LogTemp, Display, TEXT("Wight: execution camera released"));
			SetActorTickEnabled(false);
		}
		return;
	}
	Skin->Invalidate();
	// Animation moves the armour after the knight has finished this frame's cut.
	if (UFellSword* Sword = Target->FindComponentByClass<UFellSword>()) { Sword->SeparateFrom(*this); }
	const float Contact = AttackFor(Move).Contact(Time);
	// The point is already level with the player's chest while drawing back a
	// thrust. Only the forward extension of the blade can inflict damage.
	const float Windup = Move == EWightMove::Stab ? .16f : .19f;
	if (Contact && !bConnected && Time >= Contact - Windup && Previous <= Contact + .16f)
	{
		Strike(Previous, FMath::Max(Previous, Contact - Windup), FMath::Min(Time, Contact + .16f));
	}
}
