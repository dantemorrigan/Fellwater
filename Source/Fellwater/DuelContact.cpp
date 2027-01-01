#include "FellDuelist.h"
#include "FellFire.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "WightFX.h"
#include "WightRagdoll.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"

int32 UFellDuelist::Zone(FName Bone)
{
	if (Bone == TEXT("Head")) { return 0; }
	if (Bone == TEXT("RightArm") || Bone == TEXT("LeftArm") || Bone == TEXT("RightForeArm") ||
		Bone == TEXT("LeftForeArm") || Bone == TEXT("RightShoulder") || Bone == TEXT("LeftShoulder")) { return 2; }
	if (Bone==TEXT("Hips") || Bone==TEXT("Spine02") || Bone==TEXT("Spine01") || Bone==TEXT("Spine")) { return 1; }
	return 3;
}

float UFellDuelist::Armour() const
{
	return (Plates[0]+Plates[1]+Plates[2]+Plates[3])/223.f;
}

bool UFellDuelist::Sweep(FVector A, FVector B, FVector C, FVector D, FHitResult& Hit, bool bSteel) const
{
	if (bReleased && !bSteel) { return false; }
	const int32 Count = FMath::Clamp(FMath::CeilToInt(FMath::Max((C-A).Size(),(D-B).Size())/2.5),1,64);
	const bool Block = !bDropped && !IsDown() && (Foe->Move==EWightMove::Block && Foe->Time>.12f);
	for (int32 I=0; I<=Count; ++I)
	{
		const double T = double(I)/Count;
		const FVector Root = FMath::Lerp(A,C,T), Tip = FMath::Lerp(B,D,T);
		auto Test = [&](FVector From,FVector To,double Radius,FName Bone,EWightSurface Surface)
		{
			FVector Edge, Centre;
			FMath::SegmentDistToSegmentSafe(Root,Tip,From,To,Edge,Centre);
			if (FVector::DistSquared(Edge,Centre)>FMath::Square(Radius+1.35)) { return false; }
			const FVector Normal = (Edge-Centre).GetSafeNormal(UE_SMALL_NUMBER,Foe->GetActorForwardVector());
			Hit = FHitResult(Foe,Body,Edge,Normal);
			Hit.bBlockingHit = true;
			Hit.BoneName = Bone;
			Hit.ImpactPoint = Edge;
			Hit.ImpactNormal = Normal;
			Hit.Item = int32(Surface);
			Hit.Time = T;
			return true;
		};
		if (bSteel && Block && Test(Steel->GetComponentLocation(),Steel->GetComponentLocation()+Steel->GetUpVector()*107.,
			4.2,TEXT("RightForeArm"),EWightSurface::Guard)) { return true; }

		// Test the dressed pose of each physical link, including on the ground.
		for (const FLink& L : Links)
		{
			const FTransform Frame = L.Socket.Inverse()*Body->GetBoneTransform(L.Index);
			const double R = L.Shape->GetScaledCapsuleRadius();
			const FVector Extent = Frame.GetUnitAxis(EAxis::Z)*FMath::Max(.25,double(L.Shape->GetScaledCapsuleHalfHeight())-R*.62);
			const EWightSurface Surface = Plates[Zone(L.Bone)]>0.f ? EWightSurface::Armour : EWightSurface::Flesh;
			if (Test(Frame.GetLocation()-Extent,Frame.GetLocation()+Extent,R+1.,L.Bone,Surface)) { return true; }
		}
	}
	return false;
}

bool UFellDuelist::GuardBroken() const
{
	return bGuardBroken && Foe->Move == EWightMove::Flinch && Foe->Time < Flinch;
}

void UFellDuelist::Recoil(FVector Direction, float Strength, float Duration)
{
	bGuardBroken = bHighGuard = false;
	Foe->Enter(EWightMove::Flinch);
	Foe->Time = 0.f;
	Shock = Strength;
	const FVector Travel = Direction.GetSafeNormal2D();
	Deflection = Foe->GetActorQuat().UnrotateVector(Travel);
	Push = Travel*(69.+153.*Strength);
	StrideVelocity *= .32;
	Flinch = Duration;
	Delay = Duration+.16f;
	bConnected = true;
}

void UFellDuelist::StrikeFallen(const FHitResult& Hit, FVector Momentum)
{
	Impulse(Hit.BoneName,Hit.ImpactPoint,(Momentum*.24).GetClampedToMaxSize(1120.));
	FWightFX::Emit(GetWorld(),Hit.Item==int32(EWightSurface::Flesh) ? EWightCue::Flesh : EWightCue::Plate,
		Hit.ImpactPoint,Hit.ImpactNormal);
}

float UFellDuelist::Receive(float Amount, const FDamageEvent& Event)
{
	if (Foe->IsDead() || Amount<=0 || !Event.IsOfType(FPointDamageEvent::ClassID)) { return 0.f; }
	const auto& Point = static_cast<const FPointDamageEvent&>(Event);
	const auto& Hit = Point.HitInfo;
	const bool Fire = Event.IsOfType(FFellBurnDamage::BurnID);
	const bool Burn = Fire && static_cast<const FFellBurnDamage&>(Event).bLingering;
	if (Burn && Foe->Health<=0) { return 0.f; }
	const FName Bone = Joint(Hit.BoneName);
	const bool Heavy = !Fire && Foe->Target->Sword->IsHeavyBlow();
	const bool Charged = !Fire && Foe->Target->Sword->Charged();
	const FVector Away = (Foe->GetActorLocation()-Foe->Target->GetActorLocation()).GetSafeNormal2D();
	const FVector Force = (Point.ShotDirection*.62+Away*.91).GetSafeNormal();
	const FVector At = Hit.ImpactPoint;
	const float Strength = FWightFX::BladeStrength(Amount);
	if (!Fire && Hit.Item==int32(EWightSurface::Guard))
	{
		Balance = FMath::Max(0.f,Balance-(Charged ? 100.f : Heavy ? 43.f : 19.f));
		Unhurt = 0.f;
		FWightFX::Emit(GetWorld(),EWightCue::Block,At,Hit.ImpactNormal,Strength);
		Impulse(Bone,At,Force*1020.);
		if (Balance<=0)
		{
			const bool Kit = Foe->Target->IsKitDuel();
			Recoil(Force,.78f,Kit ? 1.12f : .92f);
			bGuardBroken = Kit;
			if (Kit) { GuardDelay = 2.8f; }
		}
		UE_LOG(LogTemp,Display,TEXT("Duel: steel intercept, balance %.0f charged=%d broken=%d health=%.1f"),
			Balance,int32(Charged),int32(bGuardBroken),Foe->Health);
		return 0.f;
	}
	const int32 Slot = Zone(Bone);
	float& Plate = Plates[Slot];
	const bool Covered = Plate>0;
	if (!Fire)
	{
		Plate = FMath::Max(0.f,Plate-((Charged ? 51.f : Heavy ? 34.f : 11.f)+Strength*14.f));
		FWightFX::Emit(GetWorld(),Covered ? EWightCue::Plate : EWightCue::Flesh,At,Hit.ImpactNormal,.43f+.57f*Strength);
		// Physical links include the lip of a plate. Reach the recessed steel
		// without projecting through the whole limb.
		FWightFX::Wound(*Body,Bone,At,Hit.ImpactNormal,Point.ShotDirection,Amount,Covered,6.f);
		if (Covered && Plate<=0)
		{
			FWightFX::Emit(GetWorld(),EWightCue::Block,At,Hit.ImpactNormal,1.f);
			const FVector Tear = Hit.ImpactNormal.Cross(Point.ShotDirection).GetSafeNormal();
			FWightFX::Wound(*Body,Bone,At,Hit.ImpactNormal,Tear,112.f,true,7.f);
			UE_LOG(LogTemp,Display,TEXT("Duel: plate breached zone %d"),Slot);
		}
	}
	const float Damage = Fire ? Amount : (Heavy ? 16.f+19.f*Strength : 8.f+14.f*Strength)
		* (Covered ? .69f : 1.18f)*(Slot==0 ? 1.34f : 1.f);
	Foe->Health = FMath::Max(0.f,Foe->Health-Damage);
	if (!Burn)
	{
		Unhurt = 0.f;
		const float Strain = (Charged ? 86.f : Heavy ? 63.f : Fire ? 28.f : 23.f)+Strength*12.f+(Slot==3 ? 18.f : 0.f);
		Balance = FMath::Max(0.f,Balance-Strain);
		Impulse(Bone,At,Force*((Heavy ? 1900. : 650.)+1300.*Strength));
	}
	if (Foe->Health<=0)
	{
		if (IsDown() || Foe->Move==EWightMove::Stagger || Foe->Target->IsKitDuel())
		{
			if (!Foe->Target->IsKitDuel() && !Fire && Heavy && !Covered && Slot==0) { Sever(TEXT("Head")); }
			Foe->Enter(EWightMove::Death);
			Release(Force*3140.,Bone,At);
		}
		else
		{
			Speed = StrideVelocity = Push = FVector::ZeroVector;
			Shock = .61f;
			Foe->Enter(EWightMove::Stagger);
		}
	}
	else if (!Burn && !IsDown())
	{
		const bool Knock = Balance<=0 && Cooldown<=0 && (Heavy || Slot==3 || Strength>.75f);
		const bool Interrupt = Foe->Move==EWightMove::Slash || Foe->Move==EWightMove::DoubleCut || Foe->Move==EWightMove::Chop;
		Recoil(Force,Heavy ? .98f : .39f+.29f*Strength,Heavy ? .77f : .36f+.13f*Strength);
		if (Interrupt) { UE_LOG(LogTemp,Display,TEXT("Duel: attack interrupted at %s"),*Bone.ToString()); }
		if (Knock)
		{
			Fallen = 0.f;
			RiseTime = -1.f;
			Cooldown = 5.5f;
			bLanded = false;
			Speed = StrideVelocity = Push = FVector::ZeroVector;
			Gait = 0.;
			Foe->Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			// Carry the mass through the hips. Most of the torque comes from
			// the upper-body hit while the boots still have purchase.
			const FVector Travel = Force.GetSafeNormal2D();
			Impulse(TEXT("Spine"),At,Travel*4910.+FVector(0,0,640.));
			Links[0].Shape->AddImpulse(Travel*1760.);
			UE_LOG(LogTemp,Display,TEXT("Duel Chaos: knocked off feet, motors released"));
		}
	}
	UE_LOG(LogTemp,Display,TEXT("Duel: %s %s damage %.1f, health %.1f, zone %d plate %.0f, balance %.0f, stagger=%d"),
		*Bone.ToString(),Burn ? TEXT("burn") : Heavy ? TEXT("heavy") : TEXT("hit"),Damage,Foe->Health,Slot,Plate,Balance,int32(Foe->Move==EWightMove::Stagger));
	return Damage;
}

bool UFellDuelist::WithinReach() const
{
	const FVector To = Foe->GetActorLocation()-Foe->Target->GetActorLocation();
	return To.Size2D()>=76. && To.Size2D()<=153. &&
		To.GetSafeNormal2D().Dot(Foe->Target->GetControlRotation().Vector().GetSafeNormal2D())>.88 &&
		Foe->ClearPath(Foe->Target->GetActorLocation()-FVector(0,0,90),Foe->GetActorLocation(),10.);
}

void UFellDuelist::BeginFinish()
{
	bVerdict = Foe->Target->Sword->Heat()>.02;
	UE_LOG(LogTemp,Display,TEXT("Duel: execution %s"),bVerdict ? TEXT("Iron verdict") : TEXT("Last vigil"));
}

void UFellDuelist::FinishContact(bool bFinal)
{
	if (bReleased) { return; }
	if (!bFinal)
	{
		Sever(TEXT("RightHand"));
		Shock = .74f;
		return;
	}
	const FVector Front = Foe->GetActorForwardVector();
	const FVector Where = Foe->Point(bVerdict ? TEXT("Spine01") : TEXT("Head"));
	if (bVerdict)
	{
		FWightFX::Emit(GetWorld(),EWightCue::Pierce,Where,Front);
		FWightFX::Wound(*Body,TEXT("Spine01"),Where,Front,-Front,120.f,false);
	}
	else { Sever(TEXT("Head")); }
	Release(-Front*5610.+FVector(0,0,930),TEXT("Spine"),Where);
}
