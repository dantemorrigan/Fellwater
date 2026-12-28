#include "FellFinale.h"

#include "FellSword.h"
#include "FellWight.h"
#include "Fellwater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "WightFX.h"

void FFellFinale::Init(APawn* Pawn, FVector MonsterLocation)
{
	AFellwaterWalker* Knight = CastChecked<AFellwaterWalker>(Pawn);
	Sword = Knight->FindComponentByClass<UFellSword>();
	Origin = MonsterLocation;
	AFellWight* Wight = AFellWight::Spawn(*Knight, Origin);
	if (!Wight) { return; }
	Creature = Wight;
	Wight->bDirected = true;
	StartYaw = (Origin - Knight->GetActorLocation()).Rotation().Yaw;
	Wight->SetActorRotation(FRotator(0., StartYaw, 0.));
}

double FFellFinale::ExecutionTime() const
{
	return Creature.IsValid() ? Creature->ExecutionTime() : -1.;
}

bool FFellFinale::Update(float Delta, bool Started)
{
	AFellWight* Wight = Creature.Get();
	UFellSword* Weapon = Sword.Get();
	if (!Wight || !Weapon || (!Started && !bStarted)) { return false; }
	AFellwaterWalker* Knight = Wight->Target;
	AController* Controller = Knight->GetController();
	if (!Controller) { return false; }
	constexpr double StrikeRange = 118.;
	constexpr double ContactRange = 102.;
	if (Wight->GetMove() == EWightMove::Finish)
	{
		// Carry the last step into the wind-up, braking before the blade hits.
		// Keep the later camera mark on the final position of the victim.
		const double Stroke = ExecutionTime();
		if (Stroke >= 0.)
		{
			if (Stroke >= .35) { return false; } // Sword swing cue.
			const double Remaining = FMath::Square(FMath::Max(0., 1. - Stroke / .22));
			const double Range = FMath::Lerp(ContactRange, StrikeRange, Remaining);
			const FVector ToKnight = Knight->GetActorLocation() - Origin;
			Wight->SetActorLocation(Origin + ToKnight.GetSafeNormal2D() * (ToKnight.Size2D() - Range));
			return false;
		}
		// Advance releases the execution grip on its last frame. Changing
		// bDrawn before then would snap the blade straight into the scabbard.
		if (Weapon->Executing()) { return false; }
		Weapon->bDrawn = false;
		if (Weapon->IsSheathed()) { Settling += FMath::Min(.1f, Delta); }
		const double Lower = FMath::SmoothStep(0., .59, 1. - Weapon->Draw);
		const double Lift = FMath::SmoothStep(.03, .78, Settling);
		FRotator Look = Controller->GetControlRotation();
		Look.Pitch = FMath::Lerp(FMath::Lerp(-21., -57., Lower), -32., Lift);
		Controller->SetControlRotation(Look);
		return Settling >= .96;
	}
	if (!bStarted)
	{
		if (Knight->GetCharacterMovement()->IsFalling()) { return false; }
		bStarted = true;
		EntryLook = Knight->GetControlRotation();
		Knight->StopJumping();
		Knight->ConsumeMovementInputVector();
		Knight->GetCharacterMovement()->StopMovementImmediately();
		Weapon->ResetView();
		Weapon->bDrawn = false;
		FWightFX::Emit(Wight->GetWorld(), EWightCue::Breath, Wight->Point(TEXT("Head")), Wight->GetActorForwardVector());
		UE_LOG(LogTemp, Display, TEXT("Moonfall: the wight turns"));
	}
	const double Before = Time;
	Time += FMath::Min(.1f, Delta);
	const auto Ease = [this](double A, double B) { return FMath::SmoothStep(A, B, Time); };
	const FVector ToKnight = Knight->GetActorLocation() - Origin;
	const double Turn = FMath::FindDeltaAngleDegrees(StartYaw, ToKnight.Rotation().Yaw);
	Wight->SetActorRotation(FRotator(0., StartYaw + Turn * Ease(1.72, 3.14), 0.));
	Wight->RevealSeconds = FMath::Sign(Turn) * Time;
	if (Before < 2.35 && Time >= 2.35) { Wight->Enter(EWightMove::Alert); }
	constexpr double Approach = 3.75;
	constexpr double Strike = 5.86;
	if (Time >= Strike - FFellScabbard::Duration - .21) { Weapon->bDrawn = true; }

	// The nave is level. End on the existing paired animation's contact mark,
	// measuring stride from the actual approach distance along the aisle.
	if (Time >= Approach)
	{
		const double Phase = FMath::Min(1., (Time - Approach) / (Strike - Approach));
		const double Progress = Phase * (.40 + .60 * Phase);
		const double Distance = ToKnight.Size2D() - StrikeRange;
		Wight->SetActorLocation(Origin + ToKnight.GetSafeNormal2D() * (Progress * Distance));
		Wight->Enter(Progress > .42 ? EWightMove::Run : EWightMove::Walk);
	}
	const FVector Eye = Knight->GetActorLocation() + FVector(0,0,Knight->BaseEyeHeight);
	const FVector Focus = Wight->GetActorLocation() + FVector(0,0,136. + 29. * Ease(1.1, 3.) - 22. * Ease(5.1, Strike));
	Controller->SetControlRotation(FQuat::Slerp(EntryLook.Quaternion(), (Focus - Eye).Rotation().Quaternion(),
		Ease(0., 1.1)).Rotator());
	if (Time >= Strike)
	{
		Wight->Enter(EWightMove::Stagger);
		if (Weapon->TryExecute(*Wight)) { Weapon->Finish.Mark.X -= StrikeRange - ContactRange; }
	}
	return false;
}
