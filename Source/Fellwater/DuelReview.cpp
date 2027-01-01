#include "DuelReview.h"

#if !UE_BUILD_SHIPPING
#include "Fellwater.h"
#include "FellDuelist.h"
#include "WightRagdoll.h"
#include "Components/StaticMeshComponent.h"
#include "FellSword.h"
#include "FellWight.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FDuelReview::ReviewWeight(AFellwaterWalker& Player, AFellWight& Enemy, FSwordInput& Input, double Range, float Previous)
{
	Input.Imbue = Previous<.68f && Time>=.68f;
	if (Time<3.85f)
	{
		if (Time>1.7f) { Player.Move({-.13,Time<2.8f ? .8 : -.74},false,false); }
		return;
	}
	if (Enemy.Down())
	{
		KnockedDown = true;
		if (Range<310.) { Player.Move({-.72,0.},false,false); }
		return;
	}
	if (KnockedDown || Time>9.3f)
	{
		if (Time<11.7f)
		{
			Player.Move({FMath::Clamp((Range-218.)/110.,-.8,.5),Time<10.2f ? -.84 : .91},false,false);
		}
		if (Time>12.85f) { Input.Block = true; }
		return;
	}
	Player.Move({FMath::Clamp((Range-131.)/50.,-.65,1.),0.},false,false);
	if (Time>=Next && Range<173.)
	{
		Input.Heavy = Strike>=2;
		Input.Light = !Input.Heavy;
		Next = Time+(Input.Heavy ? 1.16f : .59f);
		++Strike;
	}
}

void FDuelReview::Tick(AFellwaterWalker& Player, APlayerController& Pad, FSwordInput& Input, float Dt)
{
	if (Done) { return; }
	if (Folder.IsEmpty())
	{
		FString Run;
		WeightReview = FParse::Param(FCommandLine::Get(),TEXT("WeightReview"));
		FParse::Value(FCommandLine::Get(),TEXT("GripRun="),Run);
		Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots")/FPaths::MakeValidFileName(Run.IsEmpty()?TEXT("DuelFilm"):Run));
		IFileManager::Get().MakeDirectory(*Folder,true);
	}
	auto* Enemy = Player.Opponent.Get();
	if (!IsValid(Enemy))
	{
		UE_LOG(LogTemp,Error,TEXT("DuelReview: missing fighter in bout %d"),Round);
		Grips.Report();
		Done = true;
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (Frame) { Grips.Sample(Player,Pad,LastFilm,Dt); }
	LastFilm = 0;
	const float Previous = Time;
	Time += Dt;
	const auto At = [&](float Beat){return Previous<Beat && Time>=Beat;};
	if (Time>=Record && !FScreenshotRequest::IsScreenshotRequested())
	{
		Record = Time+(WeightReview ? .047f : (Player.Sword->IsAttacking() || Player.Sword->Executing() ? .035f : .085f));
		LastFilm = ++Frame;
		FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("%05d.jpg"),Frame),false,false);
		UE_LOG(LogTemp,Log,TEXT("DuelFilm %d round %d t %.3f hp %.0f range %.1f move %d %.3f chestZ %.1f"),
			Frame,Round,Time,Enemy->GetHealth(),FVector::Dist2D(Player.GetActorLocation(),Enemy->GetActorLocation()),
			int32(Enemy->GetMove()),Enemy->GetMoveTime(),Enemy->Point(TEXT("Chest")).Z);
		if (WeightReview)
		{
			if (const auto* Knight = Enemy->FindComponentByClass<UFellDuelist>())
			{
				for (int32 I=0; I<2; ++I)
				{
					const FTransform Fist = Knight->Hands[I]->GetComponentTransform();
					const FVector Wrist = Knight->Body->GetSocketLocation(I ? TEXT("LeftHand") : TEXT("RightHand"));
					const FVector Elbow = Knight->Body->GetSocketLocation(I ? TEXT("LeftForeArm") : TEXT("RightForeArm"));
					const FVector Shoulder = Knight->Body->GetSocketLocation(I ? TEXT("LeftArm") : TEXT("RightArm"));
					const double Angle = FMath::Acos((Wrist-Elbow).GetSafeNormal().Dot((Fist.GetLocation()-Wrist).GetSafeNormal()));
					UE_LOG(LogTemp,Log,TEXT("DuelCuff %d side %d gap_mm %.3f wrist %.1f elbow_drop %.2f"),
						Frame,I,FVector::Dist(Wrist,Fist.TransformPosition(FFellHarness::Cuff))*10.,
						FMath::RadiansToDegrees(Angle),Shoulder.Z-Elbow.Z);
				}
			}
			UE_LOG(LogTemp,Log,TEXT("DuelWeight %d at %.4f yaw %.2f down %d heat %.3f hips %s chest %s right %s left %s stamina %.1f lessons %u"),
				Frame,Time,Enemy->GetActorRotation().Yaw,int32(Enemy->Down()),Player.Sword->Heat(),
				*Enemy->Point(TEXT("Hips")).ToString(),*Enemy->Point(TEXT("Chest")).ToString(),
				*Enemy->Point(TEXT("RightFoot")).ToString(),*Enemy->Point(TEXT("LeftFoot")).ToString(),
				Player.Stamina,uint32(Player.DuelLessons));
		}
	}
	if (Player.ResultTime>1.75f || Time>39.f || (WeightReview && Time>13.65f))
	{
		UE_LOG(LogTemp,Display,TEXT("DuelReview: bout %d ended %.2f player %.1f enemy %.1f film %d"),Round,Time,Player.Health,Enemy->GetHealth(),Frame);
		const int32 Last = FParse::Param(FCommandLine::Get(),TEXT("KnightOnly")) ? 1 : 2;
		if (WeightReview || Round>=Last || Time>39.f || Player.Health<=0)
		{
			Grips.Report();
			Done = true;
			FPlatformMisc::RequestExit(false);
			return;
		}
		++Round;
		Player.ClearDuel();
		Player.GoToView(TEXT("Duel"));
		Player.PlayerPlate = 1.f;
		Player.Stamina = 100.f;
		Player.BreathDelay = 0.f;
		Player.bExhausted = false;
		Player.BoutTime = Player.ResultTime = Record = Time = Next = 0.f;
		Strike = 0;
		Counter = false;
		Player.Opponent = Round==1 ? AFellWight::SpawnKnight(Player) : AFellWight::Spawn(Player,FVector(236,0,0));
		return;
	}
	if (Player.Health<=0 || Enemy->IsDead() || Player.Sword->Executing()) { return; }
	if (At(.28f)) { Player.ToggleLock(); }
	if (WeightReview)
	{
		ReviewWeight(Player,*Enemy,Input,FVector::Dist2D(Player.GetActorLocation(),Enemy->GetActorLocation()),Previous);
		return;
	}
	if (Round==1)
	{
		Input.Draw = At(.12f) || At(1.85f);
		Input.MagicPressed = At(3.52f) || At(4.19f);
		Input.MagicHeld = Time>=3.52f && Time<3.99f;
		if (Time<4.72f) { return; }
	}
	const double Range = FVector::Dist2D(Player.GetActorLocation(),Enemy->GetActorLocation());
	if (Enemy->GetMove()==EWightMove::Stagger)
	{
		if (!Player.Sword->TryExecute(*Enemy)) { Player.Move({FMath::Clamp((Range-119.)/35.,-.67,1.),0.},false,false); }
		return;
	}
	if (Enemy->Down()) { Next = Time+.28f; return; }
	if (Round==0 && !Counter && Time<6.f)
	{
		if (!Player.Sword->HasCounter()) { Input.Block = Time>1.55f; return; }
		Counter = Input.Light = true;
		Next = Time+.53f;
	}
	if (Round==1 && Player.Sword->Heat()<=0 && Player.Sword->Recharge()<=0) { Input.Imbue = true; }
	Player.Move({FMath::Clamp((Range-131.)/50.,-.65,1.),Time<1.45 ? .36 : 0.},false,false);
	if (Time<Next || Range>175.) { return; }
	if (Round==2 && Time>1.4f && Time<5.4f) { return; }
	Input.Heavy = Round==2 || (Round==0 ? Strike%6==3 || Strike%6==4 : Strike%6==2 || Strike%6==3);
	Input.Light = !Input.Heavy;
	Next = Time+(Input.Heavy ? 1.06f : .59f);
	++Strike;
}
#endif
