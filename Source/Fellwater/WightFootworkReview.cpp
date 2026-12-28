#include "WightFootworkReview.h"

#include "FellSword.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FWightFootworkReview::Tick(AFellwaterWalker& Walker, APlayerController& Player, FSwordInput& Input, float Dt)
{
	if (bDone) { return; }
	Input.Draw = Time == 0.; // Sheathe the player's sword to keep both boots visible.
	const double Step = FMath::Min(.1f, Dt);
	Time += Step;
	if (Time < 2.5) { return; }
	if (!Frames)
	{
		Start = FPlatformTime::Seconds();
		Walker.SpawnOpponent();
	}
	++Frames;
	const AFellWight* Wight = Walker.Opponent;
	const EWightMove Move = IsValid(Wight) ? Wight->GetMove() : EWightMove::Count;
	const bool Finished = Shots.Contains(TEXT("DoubleCut")) && Move != EWightMove::DoubleCut;
	if (!IsValid(Wight) || Time > 27.5 || Finished || Walker.Health <= 0.f)
	{
		bDone = true;
		const bool Complete = Finished && IsValid(Wight) && bSteppedAway && FeintHits == 1 && DoubleHits == 2
			&& Shots.Contains(TEXT("Left")) && Shots.Contains(TEXT("Right"))
			&& Shots.Contains(TEXT("Brake")) && Shots.Contains(TEXT("Accelerate")) && Shots.Contains(TEXT("Stop")) && Shots.Contains(TEXT("Feint"));
		UE_LOG(LogTemp, Display, TEXT("WightFootwork %s enemy=%d retreat=%d attack=%d backstep=%d double finished=%d, player HP=%.0f, %d shots, %d frames, %.2f FPS including captures"),
			Complete ? TEXT("complete") : TEXT("incomplete"), int32(IsValid(Wight)), int32(bSteppedAway), int32(bAttacked),
			int32(bBackstep), int32(Finished), Walker.Health, Shots.Num(), Frames, Frames / FMath::Max(.001, FPlatformTime::Seconds() - Start));
		FPlatformMisc::RequestExit(false);
		return;
	}

	const FVector Root = Wight->GetActorLocation();
	const float Clock = Wight->GetMoveTime();
	const FVector To = Root - Walker.GetActorLocation();
	const double Range = To.Size2D();
	Player.SetControlRotation((To + FVector(0,0,113.-73.)).Rotation());
	// The wight ticks after the player. This displacement belongs to the preceding tick.
	const FVector Velocity = PreviousDt > 0. ? (Root - Previous) / PreviousDt : FVector::ZeroVector;
	const double Speed = Velocity.Size2D();
	const double Forward = Velocity.Dot(Wight->GetActorForwardVector());
	const double Side = Velocity.Dot(Wight->GetActorRightVector());
	LeftTime = Side < -25. ? LeftTime + PreviousDt : 0.;
	RightTime = Side > 25. ? RightTime + PreviousDt : 0.;
	Previous = Root;
	PreviousDt = Step;

	const auto Capture = [&](const TCHAR* Name)
	{
		if (Shots.Contains(Name) || FScreenshotRequest::IsScreenshotRequested()) { return; }
		Shots.Add(Name);
		const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
		FScreenshotRequest::RequestScreenshot(Directory / (FString(TEXT("Footwork")) + Name + TEXT(".png")), false, false);
		UE_LOG(LogTemp, Display, TEXT("WightFootwork %s t=%.2f action=%.2f s range=%.1f cm forward=%.1f side=%.1f cm/s"), Name, Time, Clock, Range, Forward, Side);
	};
	if (Time >= NextSample && Speed > 1.)
	{
		UE_LOG(LogTemp, Log, TEXT("WightFootwork t=%.2f range=%.1f cm speed=%.1f forward=%.1f side=%.1f cm/s"), Time, Range, Speed, Forward, Side);
		NextSample = Time + .12;
	}
	if (!bRan && Speed > 90.) { Capture(TEXT("Start")); }
	if (Speed > 300.) { bRan = true; }
	if (bRan && SprintStart < 0. && Speed < 235.) { Capture(TEXT("Brake")); }
	if (LeftTime >= .22) { Capture(TEXT("Left")); }
	if (RightTime >= .22) { Capture(TEXT("Right")); }

	// Open the distance once during the first walking approach. Leave the
	// second approach, attack and recovery entirely to the opponent.
	if (SprintStart < 0. && Range < 265. && Speed < 130.) { SprintStart = Time; }
	if (SprintStart >= 0. && !bSteppedAway)
	{
		if (Range >= 445. || Time - SprintStart >= 1.4) { bSteppedAway = true; }
		else { Walker.Move({-1.,0.}, true, false); }
	}
	if (SprintStart >= 0. && Speed > 195.) { Capture(TEXT("Accelerate")); }
	if (Move == EWightMove::Stab) { bAttacked = true; }
	if (bAttacked && Forward < -15.) { bBackstep = true; }
	Settled = bBackstep && Speed < 1. ? Settled + Step : 0.;
	if (Settled > .12) { Capture(TEXT("Stop")); }
	if (Move == EWightMove::Feint && Clock >= .96f) { Capture(TEXT("Feint")); }
	if (Move == EWightMove::DoubleCut && Clock >= 1.18f) { Capture(TEXT("DoubleCut")); }
	if (Walker.Health < LastHealth)
	{
		if (Move == EWightMove::Feint) { ++FeintHits; }
		if (Move == EWightMove::DoubleCut) { ++DoubleHits; }
		const TCHAR* Name = Move == EWightMove::DoubleCut ? TEXT("DoubleCut") : Move == EWightMove::Feint ? TEXT("Feint") : TEXT("Stab");
		UE_LOG(LogTemp, Display, TEXT("WightFootwork %s hit at %.2f s, range=%.1f cm, HP %.0f -> %.0f"), Name, Clock, Range, LastHealth, Walker.Health);
		LastHealth = Walker.Health;
	}
}
