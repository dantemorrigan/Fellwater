#include "Fellwater.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "FellLeafContact.h"
#include "FellStory.h"
#include "FellSword.h"
#include "GreatHall.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

// Both normal steps and a recovery without history can add a position.
static void LimitFootingHistory(TArray<FVector>& Safe)
{
	constexpr int32 Limit = 48;
	if (Safe.Num() > Limit) { Safe.RemoveAt(0, Safe.Num() - Limit, EAllowShrinking::No); }
}

void AFellwaterWalker::ResetFooting()
{
	Footing = {};
	Boundary = {};
	Footing.LastProbe = GetActorLocation();
	bPushingGate = false;
}

bool AFellwaterWalker::HasFirmGround(const FVector& Center) const
{
	if (GreatHall && FGreatHall::AboveHatch(Center)) { return false; }
	const auto* Capsule = GetCapsuleComponent();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(SafeFooting), false, this);
	if (GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Pawn, Capsule->GetCollisionShape(), Query))
	{
		return false;
	}
	// Don't save a perch balanced on a root, a narrow lip or a cliff edge.
	const double Height = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Samples[] = {{0,0,0},{65,0,0},{-65,0,0},{0,65,0},{0,-65,0}};
	for (const FVector& Offset : Samples)
	{
		const FVector Start = Center + Offset;
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByChannel(Floor, Start, Start - FVector(0,0,Height + 55.), ECC_Pawn, Query)
			|| !GetCharacterMovement()->IsWalkable(Floor) || Floor.Distance < Height - 48.
			|| (Offset.IsZero() && FMath::Abs(Floor.Distance - Height) > 22.)) { return false; }
	}
	return true;
}

bool AFellwaterWalker::HasOpenView(const FVector& Center) const
{
	// The trunk can clear the capsule while a spruce bough covers the lens.
	const FVector Eye = Center + FVector(0,0,BaseEyeHeight);
	const FVector Ahead = Eye + GetControlRotation().Vector() * 63.;
	const auto* Brush = LeafContact.Get();
	if (Brush && (Brush->LeavesAtEye(Eye) || Brush->LeavesAtEye(Ahead))) { return false; }
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(FootingView), false, this);
	return !GetWorld()->SweepTestByChannel(Eye, Ahead, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(14.f), Query);
}

bool AFellwaterWalker::CanRecover() const
{
	return !Footing.Safe.IsEmpty() && !bAtTitle && Health > 0 && !Sword->Executing() && (!Story || Story->CanMove());
}

bool AFellwaterWalker::RecoverFooting()
{
	if (!CanRecover()) { return false; }
	const FVector Here = GetActorLocation();
	// Prefer a few steps of run-up. Recheck every candidate because doors,
	// opponents and the meadow crater can all change after we leave.
	constexpr double Target = 650.;
	int32 Index = INDEX_NONE;
	double Best = -1.;
	for (int32 I = Footing.Safe.Num() - 1; I >= 0; --I)
	{
		const FVector& Candidate = Footing.Safe[I];
		if (FVector::DistSquared(Here, Candidate) < FMath::Square(70.) || !HasFirmGround(Candidate)) { continue; }
		const double Retreat = FVector::Dist2D(Here, Candidate);
		const bool bOpen = HasOpenView(Candidate);
		const double Score = FMath::Min(Retreat, Target) + (bOpen ? 160. : 0.);
		if (Score <= Best) { continue; }
		Index = I;
		Best = Score;
		if (Retreat >= Target && bOpen) { break; }
	}
	return ReturnToFooting(Index);
}

bool AFellwaterWalker::ReturnToFooting(int32 Index)
{
	if (!Footing.Safe.IsValidIndex(Index)) { return false; }
	const FVector Here = GetActorLocation();
	const FVector Spot = Footing.Safe[Index];
	StopJumping();
	ConsumeMovementInputVector();
	auto* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	if (!SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics)) { return false; }
	if (auto* Player = GetController<APlayerController>(); Player && Player->PlayerCameraManager)
	{
		Player->PlayerCameraManager->SetGameCameraCutThisFrame();
	}
	Movement->SetMovementMode(MOVE_Walking);
	Movement->bForceNextFloorCheck = true;
	Footing.Safe.SetNum(Index + 1, EAllowShrinking::No);
	LimitFootingHistory(Footing.Safe);
	Footing.LastProbe = Spot;
	bPushingGate = false;
	Footing.Pause = .45f;
	Head = {};
	Head.LastPosition = Spot;
	Sword->ResetView();
	UE_LOG(LogTemp, Display, TEXT("Unstuck: %s -> %s"), *Here.ToCompactString(), *Spot.ToCompactString());
	return true;
}

void AFellwaterWalker::UpdateFooting(float Dt)
{
	Footing.Pause = FMath::Max(0.f, Footing.Pause - Dt);
	const auto* Movement = GetCharacterMovement();
	if (Boundary.Returning() || !Movement->IsMovingOnGround() || !Movement->CurrentFloor.IsWalkableFloor()
		|| Sword->Executing() || (Story && !Story->CanMove())) { return; }
	const FVector Here = GetActorLocation();
	if (FVector::DistSquared2D(Here, Footing.LastProbe) > FMath::Square(95.) || Footing.Safe.IsEmpty())
	{
		Footing.LastProbe = Here;
		if (HasFirmGround(Here))
		{
			Footing.Safe.Add(Here);
			LimitFootingHistory(Footing.Safe);
		}
	}
}
