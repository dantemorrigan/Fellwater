#include "FellSpawn.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "FellLevel.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "GreatHall.h"

TOptional<FVector> FindWightSpawn(const AFellwaterWalker& Player, const AFellWight* Existing)
{
	const UWorld* World = Player.GetWorld();
	const FVector Feet = Player.GetActorLocation() - FVector(0, 0, Player.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	const double Yaw = Player.GetControlRotation().Yaw;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WightSpawnPoint), false, &Player);
	if (IsValid(Existing)) { Params.AddIgnoredActor(Existing); }

	// Stay within sight and alert range. Prefer the centre of the view, then either side.
	for (double Angle : {0., 15., -15., 28., -28.})
	{
		const FVector Forward = FRotator(0, Yaw + Angle, 0).Vector();
		for (double Distance : {550., 420., 310.})
		{
			const FVector Probe = Feet + Forward * Distance;
			const FVector Up(0, 0, 160);
			FHitResult Floor;
			if (!World->LineTraceSingleByChannel(Floor, Probe + Up, Probe - Up, ECC_Visibility, Params)
				|| Floor.bStartPenetrating || Floor.ImpactNormal.Z < .9) { continue; }

			// A flat wall cap or a boulder is not walkable pasture.
			const auto* Ground = Cast<UStaticMeshComponent>(Floor.GetComponent());
			// The hall's flagstones support encounters but take stone impacts, not soil.
			if (!Ground || (!FellLevel::IsTerrain(Ground) && !Ground->ComponentHasTag(TEXT("GreatHallFloor")))) { continue; }

			const FVector Spot = Floor.ImpactPoint;
			if (Ground->ComponentHasTag(TEXT("GreatHallFloor")) && FGreatHall::AboveHatch(Spot)) { continue; }
			if (World->OverlapBlockingTestByChannel(Spot + FVector(0, 0, 110), FQuat::Identity,
				ECC_Pawn, FCollisionShape::MakeCapsule(32.f, 108.f), Params)) { continue; }

			// Match AFellWight::ClearPath so walls and trunks block the initial approach.
			const FVector Hip(0, 0, 117);
			if (!World->SweepTestByChannel(Spot + Hip, Feet + Hip, FQuat::Identity,
				ECC_Visibility, FCollisionShape::MakeCapsule(27.f, 92.f), Params)) { return Spot; }
		}
	}
	return {};
}
