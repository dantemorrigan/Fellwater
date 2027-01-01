#include "FellSword.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

namespace
{
	struct FDuelKey
	{
		double Frame, X, Y, Z, QX, QY, QZ, QW, Turn;
		FTransform Pose() const { return FTransform(FQuat(QX,QY,QZ,QW).GetNormalized(),FVector(X,Y,Z)); }
	};
	#include "DuelActions.inl"

	FTransform SampleDuel(TConstArrayView<FDuelKey> Keys, double Seconds, double& Twist)
	{
		int32 I=1;
		const double Frame = Seconds*100.;
		while (I+1<Keys.Num() && Keys[I].Frame<Frame) { ++I; }
		const FDuelKey& A = Keys[I-1];
		const FDuelKey& B = Keys[I];
		const double Blend = FMath::Clamp((Frame-A.Frame)/(B.Frame-A.Frame),0.,1.);
		Twist = FMath::Lerp(A.Turn,B.Turn,Blend);
		FTransform Result;
		Result.Blend(A.Pose(),B.Pose(),Blend);
		return Result;
	}
}

void UFellSword::DuelFinish(AFellWight& Target,double Seconds,const FTransform& Base)
{
	const bool Hot = Target.IsVerdict();
	const TConstArrayView<FDuelKey> Keys = Hot ? MakeArrayView(Verdict) : MakeArrayView(Vigil);
	const auto Ease = [Seconds](double A,double B){return FMath::SmoothStep(A,B,Seconds);};
	const auto Crossed = [&](double Beat){return Finish.Seconds<Beat && Seconds>=Beat;};
	const double Slice = Hot ? .52 : .67;
	if (Crossed(Slice-.21)) { Play(SwingA,.79f,.91f); }
	if (Hot && Crossed(1.21)) { Play(CutSound,.91f,.92f); }
	FTransform Local = SampleDuel(Keys,Seconds,Twist);
	// Correct the authored arc to the opponent's actual height and reach. Freeze the
	// contact point on separation, otherwise the sword would chase the flying helm.
	if (Finish.Seconds < Slice)
	{
		Finish.Head = Base.InverseTransformPosition(Target.Point(Hot ? TEXT("RightHand") : TEXT("Head")));
		if (!Hot) { Finish.Head.Z -= 3.; }
	}
	if (Finish.Seconds < 1.42) { Finish.Mark = Base.InverseTransformPosition(Target.Point(TEXT("Spine01"))); }
	const auto Aim = [&](double Beat,FVector Joint,double Weight)
	{
		if (Weight<=0.) { return; }
		double Unused;
		const FTransform Contact = SampleDuel(Keys,Beat,Unused);
		const FVector Axis = Contact.GetUnitAxis(EAxis::Z);
		const FQuat Adjust = FQuat::FindBetweenNormals(Axis,(Joint-Contact.GetLocation()).GetSafeNormal());
		Local.SetRotation(FQuat::Slerp(FQuat::Identity,Adjust,Weight)*Local.GetRotation());
	};
	Aim(Slice,Finish.Head,Ease(Slice-.23,Slice-.04)*(1.-Ease(Slice+.04,Slice+.30)));
	if (Hot) { Aim(1.42,Finish.Mark,Ease(.98,1.31)*(1.-Ease(1.68,2.05))); }
	Grip.Blend(Finish.EntryGrip,Local*Base,Ease(0.,.21));
	Walker->GetController()->SetControlRotation(FQuat::Slerp(Finish.EntryLook.Quaternion(),
		FRotator(-9,Finish.Yaw,0).Quaternion(),Ease(0.,.29)).Rotator());
	if (Crossed(Slice) || (Hot && Crossed(1.42)))
	{
		const bool Final = !Hot || Seconds>=1.42;
		Target.FinishContact(Final);
		Walker->Pulse(Final ? .93f : .47f,.81f,.17f);
		Squeeze[0] = Squeeze[1] = 1.;
		Kick = 1.62;
	}
	Kick *= FMath::Exp(-12.*(Seconds-Finish.Seconds));
	Finish.Seconds = Seconds;
}

void AFellwaterWalker::SpendStamina(float Cost)
{
	Stamina = FMath::Max(0.f,Stamina-Cost);
	BreathDelay = .72f;
	if (Stamina<=0.f)
	{
		bExhausted = true;
		Pulse(.24f,.11f,.16f);
	}
}

void AFellwaterWalker::ToggleLock()
{
	bLocked = !bLocked && IsValid(Opponent) && !Opponent->IsDead() &&
		FVector::DistSquared2D(GetActorLocation(),Opponent->GetActorLocation())<FMath::Square(2000.);
	SightLost = 0.f;
	if (bArena && bLocked) { DuelLessons |= LearnLock; }
	UE_LOG(LogTemp,Display,TEXT("Duel: lock %s"),bLocked ? TEXT("acquired") : TEXT("released"));
}

void AFellwaterWalker::TrackOpponent(APlayerController& Player, float Dt)
{
	if (!IsValid(Opponent) || Opponent->IsDead() || Sword->Executing() || Health<=0.f)
	{
		bLocked = false;
		return;
	}
	const FVector Eye = GetPawnViewLocation();
	const FVector Focus = Opponent->Point(TEXT("Chest"))+FVector(0,0,6.);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KnightLock),false,this);
	Params.AddIgnoredActor(Opponent);
	if (GetWorld()->LineTraceTestByChannel(Eye,Focus,ECC_Visibility,Params)) { SightLost += Dt; }
	else { SightLost = 0.f; }
	if (SightLost>.52f || FVector::DistSquared(Eye,Focus)>FMath::Square(2250.))
	{
		bLocked = false;
		return;
	}
	FRotator Aim = (Focus-Eye).Rotation();
	Aim.Pitch = FMath::Clamp(Aim.Pitch,-45.,18.);
	const FRotator View = Player.GetControlRotation().GetNormalized();
	const FRotator Delta = (Aim-View).GetNormalized();
	const double Turn = 1.-FMath::Exp(-13.*Dt);
	const double Pan = FMath::Clamp(Delta.Yaw*Turn,-325.*Dt,325.*Dt);
	const double Tilt = FMath::Clamp(Delta.Pitch*Turn*.68,-140.*Dt,140.*Dt);
	Player.SetControlRotation(FRotator(View.Pitch+Tilt,View.Yaw+Pan,0.));
}
