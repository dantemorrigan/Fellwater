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
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"

AFellWight* AFellWight::SpawnKnight(AFellwaterWalker& Player)
{
	auto* Actor = Player.GetWorld()->SpawnActor<AFellWight>(FVector(300,0,0),FRotator(0,180,0));
	if (!Actor) { return nullptr; }
	Actor->Target = &Player;
	Actor->Blocker->SetCapsuleHalfHeight(90);
	Actor->Blocker->SetRelativeLocation(FVector(0,0,91));
	Actor->Rival = NewObject<UFellDuelist>(Actor,TEXT("Mirror knight"));
	Actor->Rival->RegisterComponent();
	if (!Actor->Rival->Equip(*Actor))
	{
		UE_LOG(LogTemp,Error,TEXT("Duel: missing knight harness or weapon"));
		Actor->Destroy();
		return nullptr;
	}
	Actor->AddTickPrerequisiteActor(&Player);
	return Actor;
}

float AFellWight::PlateFraction() const { return Rival ? Rival->Armour() : 0.f; }
float AFellWight::BalanceFraction() const { return Rival ? Rival->Balance*.01f : 0.f; }
bool AFellWight::GuardBroken() const { return Rival && Rival->GuardBroken(); }
double AFellWight::StrikeLead() const { return Rival ? Rival->StrikeLead() : 1.; }
bool AFellWight::Down() const { return Rival && Rival->IsDown(); }
bool AFellWight::IsVerdict() const { return Rival && Rival->bVerdict; }
double AFellWight::FinishLength() const { return Rival ? (IsVerdict() ? 2.59 : 1.99) : FWightMotion::Duration(EWightMove::Finish); }
void AFellWight::FinishContact(bool bFinal) { if (Rival) { Rival->FinishContact(bFinal); } }

UFellDuelist::UFellDuelist()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool UFellDuelist::Equip(AFellWight& Owner)
{
	Foe = &Owner;
	Body = Foe->Body;
	Body->SetSkinnedAssetAndUpdate(LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Dale/Knight/SK_Harness.SK_Harness")));
	if (!Body->GetSkinnedAsset()) { return false; }
	Rig.Initialize(*Body,nullptr,false);
	const auto Part = [&](const TCHAR* Name, const TCHAR* Path)
	{
		auto* Mesh = NewObject<UStaticMeshComponent>(Foe,Name);
		Mesh->SetupAttachment(Foe->GetRootComponent());
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Path));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(true);
		Mesh->RegisterComponent();
		return Mesh;
	};
	Steel = Part(TEXT("Longsword"),TEXT("/Game/Dale/Knight/SM_Longsword.SM_Longsword"));
	Hands[0] = Part(TEXT("Strong hand"),TEXT("/Game/Dale/Knight/SM_Grip.SM_Grip"));
	Hands[1] = Part(TEXT("Support hand"),TEXT("/Game/Dale/Knight/SM_Grip.SM_Grip"));
	if (!Steel->GetStaticMesh() || !Hands[0]->GetStaticMesh()) { return false; }
	FWightFX::Preload(GetWorld());
	Pose(0.f);
	BuildSkeleton();
	return true;
}

FName UFellDuelist::Joint(FName Bone)
{
	if (Bone == TEXT("Chest")) { return TEXT("Spine"); }
	if (Bone == TEXT("Waist")) { return TEXT("Spine02"); }
	return Bone;
}

namespace
{
	bool Swinging(EWightMove Move)
	{
		return Move==EWightMove::Slash || Move==EWightMove::Chop || Move==EWightMove::DoubleCut;
	}
	// The return stroke hands off at the end of Forehand, in authored seconds.
	constexpr double DuelContactTimes[] = {.47,.39,.52,.91};
}

double UFellDuelist::StrikeLead() const
{
	if (!Swinging(Foe->Move) || bConnected || !Foe->Target || Foe->Target->Health <= 0.f) { return 1.; }
	const FVector Toward = Foe->Target->GetActorLocation() - Foe->GetActorLocation();
	if (Toward.SizeSquared2D() > FMath::Square(210.) || Toward.GetSafeNormal2D().Dot(Foe->GetActorForwardVector()) < .72) { return 1.; }
	return DuelContactTimes[Stroke] - Foe->Time;
}

void UFellDuelist::Pose(float Dt)
{
	const EWightMove State = Foe->Move;
	const double T = Foe->Time;
	const bool Swing = Swinging(State);
	const bool Weak = State == EWightMove::Stagger || State == EWightMove::Finish;
	const bool Cover = State == EWightMove::Block;
	GuardWeight = FMath::Lerp(GuardWeight,Cover ? 1. : 0.,1.-FMath::Exp(-14.*Dt));
	const double Clock = GetWorld()->GetTimeSeconds();
	const double Pace = Speed.Size2D();
	Gait = FMath::Lerp(Gait,FMath::Min(1.85,Pace/140.),1.-FMath::Exp(-9.*Dt));
	const double Side = FMath::Abs(Speed.GetSafeNormal2D().Dot(Foe->GetActorRightVector()));
	Steps += Dt*FFellHarness::DuelCadence(Pace,Side);
	double Twist;
	const int32 GuardPose = bHighGuard ? -3 : -2;
	FTransform Local = UFellSword::DuelStroke(Swing ? Stroke : Cover ? GuardPose : -1,T,Twist);
	Local.AddToTranslation(Rig.DuelCarry()+FVector(0,0,163.+.65*FMath::Sin(Clock*2.1)));
	if (Weak)
	{
		Local = FTransform(FRotator(-118,37,0).Quaternion()*FQuat(FVector::UpVector,1.3),FVector(29,6,107));
		Twist = -9;
	}
	else if (Rig.RiseCrouch>0.)
	{
		// Bring the blade alongside the knee instead of pulling both hands
		// immediately back up to shoulder level from the floor.
		Local.BlendWith(FTransform(FRotator(-42.,21.,64.),FVector(32.,19.,76.)),Rig.RiseCrouch);
		Twist = FMath::Lerp(Twist,13.,Rig.RiseCrouch);
	}
	Local.AddToTranslation(FVector(-10.*Shock,Deflection.Y*Shock*19.,-11.*Shock));
	const double Rate = Swing ? FMath::Lerp(14.,53.,FMath::SmoothStep(0.,.19,T)) :
		State==EWightMove::Flinch ? 16. : Cover ? 13. : 9.;
	const double Follow = Dt <= 0 ? 1. : 1.-FMath::Exp(-Rate*Dt);
	Grip.BlendWith(Local,Follow);
	Turn = FMath::Lerp(Turn,Twist+Shock*Deflection.Y*31.,Follow);
	// The player rig puts the cuirass behind the eyes. Centre it on the AI footprint.
	FTransform Base = Foe->GetActorTransform();
	Base.AddToTranslation(Foe->GetActorForwardVector()*20.);
	FTransform Hilt = Grip*Base;
	const FTransform Wrap = FFellHarness::TurnWrap(Hilt,Base,Swing,Dt,PalmTurn);
	FTransform Right = FFellHarness::GrippingHand(Wrap,Base,false);
	FTransform Left = FFellHarness::GrippingHand(Wrap,Base,true);
	Rig.Pose(Dt,Base,Steps,Gait,Speed,false,Turn,0.,GuardWeight,0.,Right,Left,true,false);
	const FVector Correction = Base.TransformVectorNoScale(Rig.DuelGripOffset);
	Hilt.AddToTranslation(Correction);
	Right.AddToTranslation(Correction);
	Left.AddToTranslation(Correction);
	if (Rig.DuelFootfall()!=INDEX_NONE && Fallen<0.f && Dt>0.f)
	{
		const FVector Boot = Body->GetSocketLocation(Rig.DuelFootfall()==0 ? TEXT("RightFoot") : TEXT("LeftFoot"));
		FWightFX::Emit(GetWorld(),EWightCue::Step,Boot,FVector::UpVector,float(.38+.20*Gait));
	}
	if (!bDropped)
	{
		Steel->SetWorldTransform(FTransform(FVector(0,0,14.1))*Hilt);
		SteelToFist = Steel->GetComponentTransform().GetRelativeTransform(Right);
	}
	if (!bHandOff) { Hands[0]->SetWorldTransform(Right); }
	Hands[1]->SetWorldTransform(Left);
	HandToArm[0] = Right.GetRelativeTransform(Body->GetSocketTransform(TEXT("RightForeArm")));
	HandToArm[1] = Left.GetRelativeTransform(Body->GetSocketTransform(TEXT("LeftForeArm")));
}

void UFellDuelist::Advance(FVector Velocity, float Dt)
{
	const FVector Here = Foe->GetActorLocation();
	const FVector FromPlayer = Here-Foe->Target->GetActorLocation();
	// Voluntary movement brakes into the next step. Impact momentum is
	// independent so a cut can interrupt a lunge without reversing it instantly.
	const double Accel = Swinging(Foe->Move) ? 1180. : Velocity.IsNearlyZero() ? 930. : 760.;
	StrideVelocity += (Velocity-StrideVelocity).GetClampedToMaxSize(Accel*Dt);
	const double Catch = FMath::Exp(-7.25*Dt);
	FVector Next = Here+StrideVelocity*Dt+Push*((1.-Catch)/7.25);
	const double Radius = FVector::Dist2D(Next,Foe->Target->GetActorLocation());
	if (Radius < 91. && Radius < FromPlayer.Size2D())
	{
		Next += FromPlayer.GetSafeNormal2D()*(FMath::Min(91.,FromPlayer.Size2D())-Radius);
	}
	Next = Next.GetClampedToMaxSize2D(782.);
	Next.Z = 0.;
	Speed = (Next-Here)/Dt;
	Foe->SetActorLocation(Next);
	Push *= Catch;
}

void UFellDuelist::Think(float Dt)
{
	const FVector Delta = Foe->Target->GetActorLocation()-Foe->GetActorLocation();
	const FVector Toward = Delta.GetSafeNormal2D();
	const double Range = Delta.Size2D();
	const float Time = Foe->Time;
	const auto Move = Foe->Move;
	const bool Swing = Swinging(Move);
	const bool Defend = Move == EWightMove::Block;
	Delay = FMath::Max(0.f,Delay-Dt);
	GuardDelay = FMath::Max(0.f,GuardDelay-Dt);
	Unhurt += Dt;
	if (Unhurt>1.3f) { Balance = FMath::Min(100.f,Balance+17.f*Dt); }
	if (!Swing || Time < DuelContactTimes[Stroke]-.25)
	{
		Foe->TurnTo(Toward,Dt*(Move == EWightMove::Flinch ? 73.f : 220.f));
	}
	FVector Desired = FVector::ZeroVector;
	if (Move == EWightMove::Flinch && Time < Flinch)
	{
		Advance(Desired,Dt);
		return;
	}
	if (Swing)
	{
		const float T = float(DuelContactTimes[Stroke]);
		const double Step = FMath::SmoothStep(T-.33f,T-.14f,Time)*(1.f-FMath::SmoothStep(T-.14f,T+.06f,Time));
		Desired = Foe->GetActorForwardVector()*(FMath::Clamp((Range-126.)*3.,0.,130.)*Step);
		if (Move == EWightMove::DoubleCut && Time >= .66f && Stroke == 0)
		{
			Stroke = 1;
			Foe->Time = 0.f;
			bConnected = false;
		}
		else if (Time >= T+(Stroke==3 ? .69f : .48f))
		{
			Foe->Enter(EWightMove::Block);
			Delay = .61f;
		}
		Advance(Desired,Dt);
		return;
	}
	const auto* Weapon = Foe->Target->Sword.Get();
	// React to the visible lift, not the button press. A committed swing or
	// a recent stagger leaves the knight unable to raise the sword in time.
	const bool Overhead = Weapon->RaisingHighCut();
	if (!Defend && Range < 213. && GuardDelay<=0 && Weapon->IsAttacking() && Unhurt>.88f && (Bouts>0 || Overhead))
	{
		Foe->Enter(EWightMove::Block);
		GuardDelay = 2.8f;
		Delay = .61f;
	}
	if (Foe->Move == EWightMove::Block && Overhead && Range < 213.)
	{
		bHighGuard = true;
		Delay = FMath::Max(Delay,.44f);
	}
	if (Foe->Move == EWightMove::Block && Delay>0.f)
	{
		if (!bHighGuard) { Desired = Foe->GetActorRightVector()*(Bouts%2 ? 38. : -38.); }
		if (Range<155.) { Desired -= Toward*78.; }
	}
	else if (Delay<=0 && Range<194. && Toward.Dot(Foe->GetActorForwardVector())>.88)
	{
		const bool Heavy = Bouts%4==2 || (Bouts>0 && Weapon->CanParry() && Bouts%2==0);
		const bool Double = !Heavy && Bouts%3==1;
		Stroke = Heavy ? 3 : Bouts%5==4 ? 2 : 0;
		Foe->Enter(Heavy ? EWightMove::Chop : Double ? EWightMove::DoubleCut : EWightMove::Slash);
		++Bouts;
		bConnected = false;
	}
	else
	{
		if (Delay<=0 || Range < 340.)
		{
			const double Approach = FMath::Clamp((Range-162.)*3.,-109.,235.);
			const double Circle = 1.-FMath::SmoothStep(192.,330.,Range);
			Desired = Toward*Approach + Foe->GetActorRightVector()*(Circle*(Bouts%2 ? -42. : 42.));
		}
		Foe->Enter(Desired.IsNearlyZero() ? EWightMove::Idle : Desired.Size2D()>180. ? EWightMove::Run : EWightMove::Walk);
	}
	if (Foe->Move != EWightMove::Block) { bHighGuard = false; }
	Advance(Desired,Dt);
}

void UFellDuelist::Attack(float Dt)
{
	const double HitAt = DuelContactTimes[Stroke];
	const double Time = Foe->Time;
	if (Time >= HitAt-.22 && Time-Dt < HitAt-.22)
	{
		FWightFX::Emit(GetWorld(),EWightCue::Swing,Steel->GetComponentLocation(),Foe->GetActorForwardVector());
	}
	if (bConnected || Time<HitAt-.17 || Time-Dt>HitAt+.18) { return; }
	auto& Player = *Foe->Target;
	const FVector Centre = Player.GetActorLocation();
	const FVector Axis(0,0,58);
	const FVector Incoming = (Centre-Foe->GetActorLocation()).GetSafeNormal2D();
	const FTransform Current = FTransform(FVector(0,0,-14.1))*Steel->GetComponentTransform();
	const int32 Count = FMath::Clamp(FMath::CeilToInt((Current.GetRotation().AngularDistance(Before.GetRotation())*121.+
		FVector::Dist(Current.GetLocation(),Before.GetLocation()))/2.4),1,96);
	for (int32 I=1; I<=Count; ++I)
	{
		const double Fraction = double(I)/Count;
		FTransform Hilt;
		Hilt.Blend(Before,Current,Fraction);
		const FVector A = Hilt.TransformPosition({0,0,14.1}), B = Hilt.TransformPosition({0,0,121.1});
		FVector OnBlade, OnBody;
		if (Player.Sword->CheckGuard(A,B,OnBlade,Fraction))
		{
			FWightFX::Emit(GetWorld(),EWightCue::Block,OnBlade,-Incoming);
			Player.Pulse(.30f,.73f,.105f);
			Impulse(TEXT("RightForeArm"),OnBlade,-Incoming*1040.);
			Recoil(-Incoming,.49f,.64f);
			Foe->bParried = true;
			UE_LOG(LogTemp,Display,TEXT("Duel: parried at %.3f"),Time);
			return;
		}
		FMath::SegmentDistToSegmentSafe(A,B,Centre-Axis,Centre+Axis,OnBlade,OnBody);
		if (FVector::DistSquared(OnBlade,OnBody)>35.*35.) { continue; }
		bConnected = true;
		FHitResult Hit(&Player,Player.GetCapsuleComponent(),OnBlade,-Incoming);
		const float Damage = Stroke==3 ? 36.f : Foe->Move==EWightMove::DoubleCut ? 17.f : 23.f;
		UGameplayStatics::ApplyPointDamage(&Player,Damage,Incoming,Hit,nullptr,Foe,UDamageType::StaticClass());
		FWightFX::Emit(GetWorld(),Player.PlayerPlate>0 ? EWightCue::Plate : EWightCue::Flesh,OnBlade,-Incoming);
		UE_LOG(LogTemp,Display,TEXT("Duel: incoming contact, player %.1f"),Player.Health);
		return;
	}
}

void UFellDuelist::Fight(float Dt)
{
	// Ease only the attacking knight into contact. Player input, camera,
	// parry expiry and physics keep their normal clock, even across travel.
	if (Foe->Target->bArena && Swinging(Foe->Move))
	{
		const double Lead = StrikeLead();
		const double Focus = (1. - FMath::SmoothStep(.24,.36,Lead)) * FMath::SmoothStep(-.10,-.01,Lead);
		Dt *= float(1. - .32 * Focus);
	}
	// Sample before moving the actor. A lunge travels as well as turning.
	Before = FTransform(FVector(0,0,-14.1))*Steel->GetComponentTransform();
	Foe->Time += Dt;
	if (bReleased)
	{
		if (Foe->Move==EWightMove::Finish && Foe->Time>=Foe->FinishLength())
		{
			Foe->Target->RemoveTickPrerequisiteActor(Foe);
			Foe->Enter(EWightMove::Death);
		}
		return;
	}
	Shock *= FMath::Exp(-4.8f*Dt);
	Cooldown = FMath::Max(0.f,Cooldown-Dt);
	// Finish the winning stroke. Freezing the actor would also switch off
	// the motors and let the victor collapse behind the defeat prompt.
	if (Foe->Target->Health <= 0.f)
	{
		Speed = FVector::ZeroVector;
		if (Swinging(Foe->Move) && Foe->Time > DuelContactTimes[Stroke]+.37) { Foe->Enter(EWightMove::Idle); }
		Pose(Dt);
		Drive(Dt);
		return;
	}
	if (Fallen>=0.f)
	{
		if (!Recover(Dt)) { return; }
	}
	else if (Foe->Move == EWightMove::Stagger || Foe->Move == EWightMove::Finish)
	{
		Foe->TurnTo(Foe->Target->GetActorLocation()-Foe->GetActorLocation(),194.f*Dt);
		if (Foe->Move==EWightMove::Stagger && Foe->Time>=FWightMotion::Duration(EWightMove::Stagger))
		{
			Foe->Enter(EWightMove::Death);
			Release(-Foe->GetActorForwardVector()*2680.,TEXT("Spine"),Foe->Point(TEXT("Chest")));
			return;
		}
	}
	else { Think(Dt); }
	Pose(Dt);
	Drive(Dt);
	if (Foe->IsDead()) { return; }
	Foe->Target->Sword->SeparateFrom(*Foe);
	if (Swinging(Foe->Move)) { Attack(Dt); }
}
