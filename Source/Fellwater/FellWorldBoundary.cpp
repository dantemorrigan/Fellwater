#include "FellWorldBoundary.h"

#include "Fellwater.h"
#include "FellLevel.h"
#include "FellStory.h"
#include "FellSword.h"
#include "FellWight.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"

TConstArrayView<FVector2D> FFellWorldBoundary::Contour(FName Level)
{
	// Follow the outer scarps, enclosing both walls, the ford and the impact site.
	static const FVector2D Fellwater[] = {
		{-145,-118}, {-95,-147}, {75,-153}, {193,-126}, {277,-71}, {301,48},
		{247,119}, {177,182}, {72,211}, {-42,177}, {-103,125}, {-151,40}
	};
	// Include the slope below the village, the cross-country pasture, both
	// paths to Vespers, the castle courtyards and the way around the keep.
	static const FVector2D Hearth[] = {
		{-68,-62}, {1,-95}, {19,-114}, {46,-114}, {117,-103}, {195,-86}, {295,-105},
		{408,-87}, {500,-91}, {577,-69}, {598,-29}, {598,43}, {555,78}, {451,86},
		{371,102}, {263,90}, {157,103}, {62,90}, {-34,98}, {-68,50}
	};
	static const FVector2D Moonfall[] = {
		{-17,-12}, {-5,-20}, {19,-20}, {33,-16}, {39,-8},
		{39,10}, {28,19}, {8,20}, {-8,18}, {-17,10}
	};
	static const FVector2D Blackwater[] = {
		{-12,-12}, {-3,-17}, {18,-16}, {33,-18}, {52,-15}, {60,-12}, {65,-6},
		{65,9}, {55,16}, {34,14}, {17,17}, {0,16}, {-12,11}
	};
	// Same eastern wood. The western edge follows both sides of the lay-by,
	// across the shared seam at x=-2.5. The long drive is outside this on-foot area.
	static const FVector2D GreenForest[] = {
		{-3,-17}, {18,-16}, {33,-18}, {52,-15}, {60,-12}, {65,-6}, {65,9},
		{55,16}, {34,14}, {17,17}, {0,16}, {-3,25}, {-4,50}, {-7,55},
		{-14,55}, {-17,47}, {-18,7}, {-17,-17}, {-14,-25}, {-7,-25}
	};
	if (Level == TEXT("Fellwater")) { return Fellwater; }
	if (Level == TEXT("TitanCliff"))
	{
		// Follow both cirques and narrow to the last intact bridge pier.
		static const FVector2D Cliff[] = {
			{-84,-39},{24,-126},{168,-240},{330,-215},{577,-171},{756,-162},
			{811,-109},{821,-87},{880,-87},{880,-73},{821,-73},{805,-43},
			{709,75},{600,224},{507,267},{336,238},{161,153},{39,110},{-75,43}
		};
		return Cliff;
	}
	if (Level == TEXT("Hearth")) { return Hearth; }
	if (Level == TEXT("Moonfall")) { return Moonfall; }
	if (Level == TEXT("Blackwater")) { return Blackwater; }
	if (Level == TEXT("GreenForest")) { return GreenForest; }
	return {};
}

namespace
{
	constexpr double TrailInputThreshold = .05; // After the radial stick dead zone.

	// Positive on the playable side. The woods and lay-by make a concave loop.
	double TrailMargin(TConstArrayView<FVector2D> Loop, FVector2D Point, FVector2D* Nearest = nullptr)
	{
		double Best = DBL_MAX;
		bool bInside = false;
		FVector2D A = Loop.Last();
		for (const FVector2D& B : Loop)
		{
			if ((A.Y > Point.Y) != (B.Y > Point.Y) && Point.X < A.X + (Point.Y-A.Y)*(B.X-A.X)/(B.Y-A.Y))
			{
				bInside = !bInside;
			}
			const FVector2D Edge = FMath::ClosestPointOnSegment2D(Point, A, B);
			const double Distance = (Point-Edge).SizeSquared();
			if (Distance < Best)
			{
				Best = Distance;
				if (Nearest) { *Nearest = Edge; }
			}
			A = B;
		}
		return bInside ? FMath::Sqrt(Best) : -FMath::Sqrt(Best);
	}
}

// Consume only the continuing outward command. Releasing the stick, sliding
// along the edge or changing course by 30 degrees restores normal movement.
bool FFellWorldBoundary::HeldOutward(const FVector& Direction)
{
	if (Held.IsZero()) { return false; }
	if (Direction.SizeSquared2D() > FMath::Square(TrailInputThreshold))
	{
		const FVector2D Aim = FVector2D(Direction).GetSafeNormal();
		if (FVector2D::DotProduct(Aim, Held) > .8660254 && FVector2D::DotProduct(Aim, Outward) > .01)
		{
			return true;
		}
	}
	Held = FVector2D::ZeroVector;
	return false;
}

// Query the survey components directly. Overhanging firs, walls and even the
// player cannot mask a missing floor. The valley keeps its component on impact.
bool FFellWorldBoundary::SurfaceAt(const FVector2D& XY, FHitResult& Hit) const
{
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(WorldBoundaryFloor), true);
	for (const auto& Weak : Ground)
	{
		auto* Mesh = Weak.Get();
		if (!Mesh || !Mesh->IsQueryCollisionEnabled()) { continue; }
		const FBox Bounds = Mesh->Bounds.GetBox();
		if (Mesh->LineTraceComponent(Hit, FVector(XY, Bounds.Max.Z+10.), FVector(XY, Bounds.Min.Z-10.), Query))
		{
			return true;
		}
	}
	return false;
}

static bool CanStepAway(const AFellwaterWalker& Walker, const FVector& Here)
{
	float Radius, HalfHeight;
	Walker.GetCapsuleComponent()->GetScaledCapsuleSize(Radius, HalfHeight);
	const float Lift = .5f * Walker.GetCharacterMovement()->MaxStepHeight;
	const FVector Start = Here + FVector(0,0,Lift);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius-5.f, HalfHeight-Lift-4.f);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(WorldBoundaryExit), false, &Walker);
	for (int32 I = 0; I < 12; ++I)
	{
		const FVector End = Start + FRotator(0, I*30., 0).Vector()*45.;
		if (!Walker.GetWorld()->SweepTestByChannel(Start, End, FQuat::Identity, ECC_Pawn, Body, Query))
		{
			return true;
		}
	}
	return false;
}

bool FFellWorldBoundary::Trapped(const AFellwaterWalker& Walker, float Dt)
{
	const FVector Here = Walker.GetActorLocation();
	const bool bFalling = Walker.GetCharacterMovement()->IsFalling();
	const bool bChanged = bFalling != bWasFalling;
	bWasFalling = bFalling;
	if (bChanged || Walker.bPushingGate || Walker.Opponent || Walker.Sword->IsLodged() ||
		(!bFalling && Walker.GetLastMovementInputVector().SizeSquared2D() < .04) ||
		FVector::DistSquared(Here, StillPoint) > FMath::Square(10.))
	{
		StillPoint = Here;
		Stalled = 0.f;
		return false;
	}
	if (Stalled >= 2.5f) { return true; }
	Stalled += FMath::Min(Dt,.125f);
	if (Stalled < 2.5f) { return false; }

	// A capsule wedged between two steep faces can remain in falling mode
	// without moving, even with no input. A jump crosses the 10 cm band
	// quickly. On firm ground, allow pushing a wall with a way out.
	if (bFalling || !CanStepAway(Walker, Here)) { return true; }
	Stalled = 0.f;
	return false;
}

bool FFellWorldBoundary::Recover(AFellwaterWalker& Walker, const FVector2D& Search, double Inset)
{
	const FVector Here = Walker.GetActorLocation();
	auto& Safe = Walker.Footing.Safe;
	// Keep the last known approach to a door, bank or crest. A location on
	// the other side of the obstacle can be closer, but was never visited.
	int32 NearestSafe = INDEX_NONE;
	for (int32 I = Safe.Num()-1; I >= 0; --I)
	{
		const FVector& Point = Safe[I];
		// Prefer a clear view within a few strides of the last safe step.
		// In dense cover, keep that step instead of retreating across the map.
		if (NearestSafe != INDEX_NONE && FVector::DistSquared(Point, Safe[NearestSafe]) > FMath::Square(550.)) { break; }
		if (FVector::DistSquared(Point, Here) < FMath::Square(95.) ||
			TrailMargin(Outline, FVector2D(Point)*.01) < Inset || !Walker.HasFirmGround(Point) ||
			!CanStepAway(Walker, Point)) { continue; }
		if (Walker.HasOpenView(Point)) { return Walker.ReturnToFooting(I); }
		if (NearestSafe == INDEX_NONE) { NearestSafe = I; }
	}
	if (NearestSafe != INDEX_NONE) { return Walker.ReturnToFooting(NearestSafe); }

	// When a viewpoint has no history or the bed has changed, stay on
	// this hillside if possible. The origin is a last resort on each map.
	const auto* Capsule = Walker.GetCapsuleComponent();
	auto Place = [&](const FVector& Point)
	{
		const int32 Index = Safe.Add(Point);
		if (Walker.ReturnToFooting(Index)) { return true; }
		Safe.Pop(EAllowShrinking::No);
		return false;
	};
	TOptional<FVector> UnderCover;
	auto TryGround = [&](FVector2D XY)
	{
		if (UnderCover && FVector2D::DistSquared(XY, FVector2D(*UnderCover)*.01) > FMath::Square(5.5)) { return false; }
		if (TrailMargin(Outline, XY) < Inset) { return false; }
		FHitResult Hit;
		if (!SurfaceAt(XY*100., Hit) || !Walker.GetCharacterMovement()->IsWalkable(Hit)) { return false; }
		const double Rise = Capsule->GetScaledCapsuleRadius() * (1./Hit.ImpactNormal.Z - 1.);
		const FVector Point = Hit.ImpactPoint + FVector(0,0,Capsule->GetScaledCapsuleHalfHeight()+Rise+2.2);
		if (FVector::DistSquared(Point, Here) < FMath::Square(95.) ||
			!Walker.HasFirmGround(Point) || !CanStepAway(Walker, Point)) { return false; }
		if (Walker.HasOpenView(Point)) { return Place(Point); }
		if (!UnderCover) { UnderCover = Point; }
		return false;
	};
	for (const FVector2D Center : {Search, FVector2D::ZeroVector})
	{
		if (TryGround(Center)) { return true; }
		for (double Radius : {1.5, 3., 5., 8., 12., 18., 26.})
		{
			for (int32 I = 0; I < 12; ++I)
			{
				if (TryGround(Center + FVector2D(Radius, 0).GetRotated(I*30.))) { return true; }
			}
		}
		if (UnderCover && Place(*UnderCover)) { return true; }
		UnderCover.Reset();
	}
	return false;
}

void FFellWorldBoundary::Tick(AFellwaterWalker& Walker, float Dt)
{
	const FVector Here = Walker.GetActorLocation();
	if (!bInitialized)
	{
		bInitialized = true;
		Outline = Contour(FName(*UGameplayStatics::GetCurrentLevelName(Walker.GetWorld(), true)));
		if (Outline.IsEmpty()) { return; }
		TakeoffZ = Here.Z;
		for (TActorIterator<AStaticMeshActor> It(Walker.GetWorld()); It; ++It)
		{
			auto* Part = It->GetStaticMeshComponent();
			if (FellLevel::IsTerrain(Part)) { Ground.Add(Part); }
		}
	}
	if (Outline.IsEmpty()) { return; }

	const auto* Movement = Walker.GetCharacterMovement();
	if (Walker.Footing.Pause > 0.f) { Held = FVector2D::ZeroVector; }
	RecentReturn = FMath::Max(0.f, RecentReturn-Dt);
	Retry = FMath::Max(0.f, Retry-Dt);
	const bool bFalling = Movement->IsFalling();
	if (!bFalling) { TakeoffZ = Here.Z; }
	if (Walker.bAtTitle || Walker.Health <= 0.f || Walker.Sword->Executing() ||
		(Walker.Story && !Walker.Story->CanMove()) || (!bFalling && !Movement->IsMovingOnGround()))
	{
		Stalled = Blend = 0.f;
		bReturning = false;
		return;
	}

	const FVector2D XY = FVector2D(Here)*.01;
	FVector2D Nearest = XY;
	const double Margin = TrailMargin(Outline, XY, &Nearest);
	const double Down = -Movement->Velocity.Z;
	const auto* Settings = Walker.GetWorld()->GetWorldSettings();
	const bool bUrgent = bFalling && Down > 0. && Settings->AreWorldBoundsChecksEnabled()
		&& Here.Z - FMath::Max(.5, double(Dt)*2.)*Down < Settings->KillZ + 100.;

	// Even the long jump below Blackspire is legitimate when there is terrain
	// below. Sample either side of a triangle edge before treating it as a hole.
	bool bVoid = false;
	if (bUrgent || (bFalling && Down > 650. && Here.Z < TakeoffZ-300.))
	{
		bVoid = true;
		for (const FVector2D Offset : {FVector2D(0,0), FVector2D(6,3), FVector2D(-6,-3)})
		{
			FHitResult Floor;
			if (SurfaceAt(FVector2D(Here)+Offset, Floor) && Floor.ImpactPoint.Z < Here.Z)
			{
				bVoid = false;
				break;
			}
		}
	}

	// Allow a jump skimming the perimeter to land back on its original side.
	// The bed of the glacial gorge is scenery, hundreds of metres below the bridge.
	if (Walker.Cliff && bFalling && Here.X > 81200. && Here.Z < 18400.) { bVoid = true; }
	const bool bOutside = Margin < -.03 && (!bFalling || Down > 370. || Margin < -2.);
	bReturning = bOutside || bVoid || Trapped(Walker, Dt);
	if (!bReturning || Retry > 0.f)
	{
		Blend = FMath::Max(0.f, Blend-Dt/.26f);
		return;
	}
	Blend = bUrgent ? 1.f : FMath::Min(1.f, Blend+Dt/.18f);
	if (Blend < 1.f) { return; }

	const double Inset = RecentReturn > 0.f ? 5. : 2.;
	const FVector2D Normal = (XY-Nearest).GetSafeNormal();
	const FVector2D Search = Margin < 0. ? Nearest - Normal*(Inset+.25) : XY;
	// ReturnToFooting clears the pawn's input. Capture the command, not velocity
	// from a slope, a jump or a collision, before requesting the move.
	const FVector Input = Walker.GetLastMovementInputVector();
	if (Recover(Walker, Search, Inset))
	{
		if (bOutside || !Walker.Opponent)
		{
			// A held direction can also lead straight back into a narrow gap.
			// Leave sideways movement, a new press and jumping available.
			Walker.Footing.Pause = 0.f;
			Outward = bOutside ? Normal : FVector2D(Here-Walker.GetActorLocation()).GetSafeNormal();
			Held = Input.SizeSquared2D() > FMath::Square(TrailInputThreshold) ?
				FVector2D(Input).GetSafeNormal() : FVector2D::ZeroVector;
			if (FVector2D::DotProduct(Held, Outward) <= .01) { Held = FVector2D::ZeroVector; }
		}
		bReturning = false;
		RecentReturn = 5.f;
		Stalled = 0.f;
		TakeoffZ = Walker.GetActorLocation().Z;
	}
	else
	{
		// Leave input live and avoid hammering collision queries if streaming
		// temporarily leaves no valid destination.
		Retry = 1.f;
	}
}
