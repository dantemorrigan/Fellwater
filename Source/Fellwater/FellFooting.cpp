#include "Fellwater.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "FellLeafContact.h"
#include "FellStory.h"
#include "FellSword.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"

void AFellwaterWalker::ResetFooting()
{
	Footing = {};
	Footing.LastGround = Footing.LastProbe = Footing.StalledAt = GetActorLocation();
}

bool AFellwaterWalker::HasFirmGround(const FVector& Center) const
{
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

bool AFellwaterWalker::HasWalkOut() const
{
	// Pushing into a wall is normal. Check whether the capsule has any way
	// out, allowing a step over a low stone, before intervening.
	const auto* Movement = GetCharacterMovement();
	const float Lift = .5f * Movement->MaxStepHeight;
	const FVector Start = GetActorLocation() + FVector(0,0,Lift);
	const auto* Body = GetCapsuleComponent();
	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Body->GetScaledCapsuleRadius() - 1.f,
		Body->GetScaledCapsuleHalfHeight() - Lift - 1.f);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(WalkOut), false, this);
	for (int32 I = 0; I < 12; ++I)
	{
		const FVector End = Start + FRotator(0,30. * I,0).Vector() * 108.;
		if (GetWorld()->SweepTestByChannel(Start, End, FQuat::Identity, ECC_Pawn, Capsule, Query)) { continue; }
		FHitResult Floor;
		if (GetWorld()->SweepSingleByChannel(Floor, End, End - FVector(0,0,130), FQuat::Identity, ECC_Pawn, Capsule, Query)
			&& Movement->IsWalkable(Floor)) { return true; }
	}
	return false;
}

bool AFellwaterWalker::CanRecover() const
{
	return !Footing.Safe.IsEmpty() && !bAtTitle && Health > 0 && !Sword->Executing() && (!Story || Story->CanMove());
}

bool AFellwaterWalker::RecoverFooting(bool bManual)
{
	if (!CanRecover()) { return false; }
	const FVector Here = GetActorLocation();
	// Prefer a few steps of run-up. Recheck every candidate because doors,
	// opponents and the meadow crater can all change after we leave.
	const bool bFall = !bManual && GetCharacterMovement()->IsFalling();
	const FVector Anchor = bFall ? Footing.LastGround : Here;
	int32 Index = INDEX_NONE;
	double Best = -1.;
	for (int32 I = Footing.Safe.Num() - 1; I >= 0; --I)
	{
		const FVector& Candidate = Footing.Safe[I];
		if (FVector::DistSquared(Here, Candidate) < FMath::Square(70.) || !HasFirmGround(Candidate)) { continue; }
		// Measure the retreat from the lip, not from mid-air. Shrubs have
		// no blocking collision, so also check the view between the leaves.
		const double Retreat = FVector::Dist2D(Anchor, Candidate);
		const double Target = bManual ? 650. : 350.;
		const FVector Look = bFall ? (Candidate - Here).GetSafeNormal2D() : GetControlRotation().Vector();
		const FVector Eye = Candidate + FVector(0,0,BaseEyeHeight);
		const auto* Brush = LeafContact.Get();
		const bool bOpen = !Brush || (!Brush->LeavesAtEye(Eye) && !Brush->LeavesAtEye(Eye + Look * 63.));
		const double Score = FMath::Min(Retreat, Target) + (bOpen ? 160. : 0.);
		if (Score <= Best) { continue; }
		Index = I;
		Best = Score;
		if (Retreat >= Target && bOpen) { break; }
	}
	if (Index == INDEX_NONE) { return false; }
	const FVector Spot = Footing.Safe[Index];
	StopJumping();
	ConsumeMovementInputVector();
	auto* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
	if (auto* Player = GetController<APlayerController>(); Player && Player->PlayerCameraManager)
	{
		Player->PlayerCameraManager->SetGameCameraCutThisFrame();
	}
	if (bFall && GetController())
	{
		// A held forward input should lead back inland after the catch.
		GetController()->SetControlRotation(FRotator(-9., (Spot - Here).Rotation().Yaw, 0.));
	}
	Movement->SetMovementMode(MOVE_Walking);
	Movement->bForceNextFloorCheck = true;
	Footing.Safe.SetNum(Index + 1, EAllowShrinking::No);
	Footing.LastGround = Footing.LastProbe = Footing.StalledAt = Spot;
	Footing.BlockedTime = Footing.AirTime = 0.f;
	Footing.Pause = .45f;
	bStickRun = false;
	Head = {};
	Head.LastPosition = Spot;
	Sword->ResetView();
	UE_LOG(LogTemp, Display, TEXT("Safe ground (%s): %s -> %s"), bManual ? TEXT("menu") : TEXT("automatic"),
		*Here.ToCompactString(), *Spot.ToCompactString());
	return true;
}

void AFellwaterWalker::UpdateFooting(float Dt)
{
	Footing.Pause = FMath::Max(0.f, Footing.Pause - Dt);
	const auto* Movement = GetCharacterMovement();
	if (Movement->MovementMode == MOVE_None || Sword->Executing() || (Story && !Story->CanMove())) { return; }
	const FVector Here = GetActorLocation();
	if (Movement->IsFalling())
	{
		Footing.AirTime += Dt;
		const double Drop = Footing.LastGround.Z - Here.Z;
		if (Drop > 200. || Footing.AirTime > 1.8f)
		{
			// A downhill jump can cover several metres. Let it land on
			// a walkable slope, but catch a free fall or an endless slide.
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(CliffLanding), false, this);
			FHitResult Below;
			if (Footing.AirTime > 1.8f || Drop > FVector::Dist2D(Here, Footing.LastGround)
				|| !GetWorld()->LineTraceSingleByChannel(Below, Here, Here - FVector(0,0,215), ECC_Pawn, Query)
				|| !Movement->IsWalkable(Below)) { RecoverFooting(false); }
		}
		return;
	}
	if (!Movement->IsMovingOnGround() || !Movement->CurrentFloor.IsWalkableFloor()) { return; }
	Footing.LastGround = Here;
	Footing.AirTime = 0.f;
	if (FVector::DistSquared2D(Here, Footing.LastProbe) > FMath::Square(95.) || Footing.Safe.IsEmpty())
	{
		Footing.LastProbe = Here;
		if (HasFirmGround(Here))
		{
			if (Footing.Safe.Num() >= 48) { Footing.Safe.RemoveAt(0, 1, EAllowShrinking::No); }
			Footing.Safe.Add(Here);
		}
	}
	if (GetLastMovementInputVector().SizeSquared2D() < .09 || Sword->IsLodged()
		|| FVector::DistSquared2D(Here, Footing.StalledAt) > FMath::Square(36.))
	{
		Footing.StalledAt = Here;
		Footing.BlockedTime = 0.f;
	}
	else
	{
		Footing.BlockedTime += Dt;
		if (Footing.BlockedTime <= 1.8f) { return; }
		Footing.BlockedTime = 0.f;
		if (!HasWalkOut()) { RecoverFooting(false); }
	}
}
