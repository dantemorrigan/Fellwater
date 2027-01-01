#include "DuelReview.h"

#if !UE_BUILD_SHIPPING
#include "Fellwater.h"
#include "FellDuelist.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "WightRagdoll.h"
#include "Components/StaticMeshComponent.h"
#include "FellSword.h"
#include "FellWight.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FDuelReview::ArmView(const AFellwaterWalker& Player, FMinimalViewInfo& View) const
{
	const FRotator Facing(0,Player.GetControlRotation().Yaw,0);
	const FVector Centre = Player.GetActorLocation()+FVector(0,0,54);
	View.Location = Centre+Facing.RotateVector(FVector(69,244,38));
	View.Rotation = (Centre-View.Location).Rotation();
	View.FOV = 58.f;
}

void FDuelReview::SetOutside(AFellwaterWalker& Player, bool Side)
{
	if (Side == Outside) { return; }
	Outside = Side;
	TInlineComponentArray<UStaticMeshComponent*> Parts(&Player);
	for (auto* Part : Parts)
	{
		if (Part->GetFName()==TEXT("Helm shadow")) { Part->SetHiddenInGame(!Outside); }
	}
	if (auto* Pad = Player.GetController<APlayerController>(); Pad && Pad->PlayerCameraManager)
	{
		Pad->PlayerCameraManager->SetGameCameraCutThisFrame();
	}
}

void FDuelReview::ReviewKit(AFellwaterWalker& Player, AFellWight& Enemy, FSwordInput& Input, float Previous)
{
	const double Range = FVector::Dist2D(Player.GetActorLocation(),Enemy.GetActorLocation());
	const auto Capture = [&](const TCHAR* Beat)
	{
		if (FScreenshotRequest::IsScreenshotRequested()) { return; }
		LastFilm = ++Frame;
		FScreenshotRequest::RequestScreenshot(Folder/FString::Printf(TEXT("%05d.jpg"),Frame),false,false);
		UE_LOG(LogTemp,Display,TEXT("KitReview: film %d %s t=%.3f range=%.1f stamina=%.1f hp=%.1f enemy=%.1f move=%d balance=%.2f charged=%d broken=%d"),
			Frame,Beat,Time,Range,Player.Stamina,Player.Health,Enemy.GetHealth(),int32(Enemy.GetMove()),
			Enemy.BalanceFraction(),int32(Player.Sword->Charged()),int32(Enemy.GuardBroken()));
	};
	if (Ward)
	{
		using ECut = UFellSword::ECut;
		const UFellSword& Sword = *Player.Sword;
		if (Previous < .19f && Time >= .19f) { Player.ToggleLock(); }
		Player.Move({FMath::Clamp((Range-130.)/42.,-.6,1.),0.},false,false);
		if (!Counter)
		{
			// Hold well before the first attack. Only a fresh tap can meet
			// the next swing. Let the first successful guard expire unused.
			if (Time < .93f)
			{
				Input.Block = Time >= .14f;
				if (Frame == 0 && Time >= .31f) { Capture(TEXT("centre guard")); }
				if (Previous < .84f && Time >= .84f)
				{
					UE_LOG(LogTemp,Display,TEXT("Ward: held=%d active=%d"),int32(Player.bGuardDown),int32(Sword.CanParry()));
				}
				return;
			}
			if (Sword.HasCounter())
			{
				if (CounterStart < 0.f) { CounterStart = Time; }
				if (Frame == 1) { Capture(TEXT("clash")); }
				if (Time > CounterStart+.65f)
				{
					Counter = Input.Light = true;
					Next = Time+.82f;
				}
				return;
			}
			const double Lead = Enemy.StrikeLead();
			if (Lead < (CounterStart < 0.f ? .205 : .105) && Lead > .01 && Time >= Next)
			{
				Input.Block = true;
				Next = Time+.58f;
				UE_LOG(LogTemp,Display,TEXT("Ward: tap at %.3f lead %.3f move %d"),Time,Lead,int32(Enemy.GetMove()));
			}
			return;
		}
		if (Frame == 2 && Sword.Cut == ECut::Riposte && Sword.Elapsed >= .214) { Capture(TEXT("counter raised")); }
		else if (Frame == 3 && Sword.Cut == ECut::Riposte && Sword.Elapsed >= .421) { Capture(TEXT("counter drive")); }
		else if (Frame == 4 && Sword.Cut == ECut::Backhand && Sword.Elapsed >= .395) { Capture(TEXT("left load")); }
		else if (Frame == 5 && Sword.Cut == ECut::Forehand && Sword.Elapsed >= .42) { Capture(TEXT("right load")); }
		if (Time < Next || Strike >= 4 || Sword.Queued != ECut::None || Player.bExhausted) { return; }
		const FVector2D Directions[] = {{0,-1},{0,1},{1,0},{-1,0}};
		Input.Direction = Directions[Strike];
		Input.Heavy = Strike == 1 || Strike == 3;
		Input.Light = !Input.Heavy;
		UE_LOG(LogTemp,Display,TEXT("Ward: input %d move %.0f %.0f heavy %d"),Strike,Input.Direction.X,Input.Direction.Y,int32(Input.Heavy));
		++Strike;
		Next = Time+(Input.Heavy ? 1.19f : .95f);
		return;
	}
	if (Edges)
	{
		// Compare both overheads in profile. Sample the return through the
		// player's eyes just before and during the change of cutting plane.
		using ECut = UFellSword::ECut;
		const UFellSword& Sword = *Player.Sword;
		const ECut Cut = Sword.Recoil > 0. ? Sword.LastImpact : Sword.Cut;
		if (Previous < .24f && Time >= .24f) { Player.ToggleLock(); }
		if (Time < .24f) { return; }
		Player.Move({FMath::Clamp((Range-118.)/45.,-.7,1.),0.},false,false);
		constexpr ECut Sequence[] = {ECut::Forehand,ECut::Backhand,ECut::Descending,ECut::HighCut,ECut::Rising};
		constexpr double BufferAt[] = {.85, .81, .91, 1.30};
		const bool Ready = Strike == 0 ? Range <= 305. : Strike < int32(UE_ARRAY_COUNT(Sequence)) &&
			((Cut == Sequence[Strike-1] && Sword.Elapsed >= BufferAt[Strike-1]) ||
			 (Sword.LastImpact == Sequence[Strike-1] && Sword.Recoil > .08));
		if (Ready && Sword.Queued == ECut::None)
		{
			Input.Heavy = Sequence[Strike] >= ECut::HighCut;
			Input.Light = !Input.Heavy;
			++Strike;
		}
		SetOutside(Player,Cut == ECut::Forehand || Cut == ECut::Descending || Cut == ECut::HighCut);
		if (Frame == 0 && Cut == ECut::Forehand && Sword.Elapsed >= .650) { Capture(TEXT("slice drive")); }
		else if (Frame == 1 && Cut == ECut::Backhand && Sword.Elapsed >= .565) { Capture(TEXT("return drive")); }
		else if (Frame == 2 && Cut == ECut::Backhand && (Sword.Elapsed >= .690 || Sword.Recoil > 0.)) { Capture(TEXT("return edge")); }
		else if (Frame == 3 && Cut == ECut::Descending && Sword.Elapsed >= .506) { Capture(TEXT("drop loaded")); }
		else if (Frame == 4 && Cut == ECut::HighCut && Sword.Elapsed >= .802) { Capture(TEXT("chop loaded")); }
		else if (Frame == 5 && Cut == ECut::Rising && Sword.Elapsed >= .625) { Capture(TEXT("thrust drive")); }
		return;
	}
	if (!ArmReview && Frame==0 && Time>=.19f) { Capture(TEXT("stance")); }
	// Exercise the same press filter as live controls. Hold through expiry,
	// then release before the attack and tap once on an incoming blade.
	if (Time>=.24f && Time<.91f) { Input.Block = true; }
	if (Time<1.68f)
	{
		auto* Pad = Player.GetController<APlayerController>();
		FRotator Look = Pad->GetControlRotation();
		Look.Pitch = -84.*FMath::SmoothStep(.28f,.70f,Time)+142.*FMath::SmoothStep(.89f,1.32f,Time)
			-58.*FMath::SmoothStep(1.46f,1.68f,Time);
		Pad->SetControlRotation(Look);
		if (!ArmReview && Frame==1 && Time>=.83f)
		{
			Capture(TEXT("look down"));
			UE_LOG(LogTemp,Display,TEXT("KitReview: held=%d canParry=%d counter=%d"),int32(Player.bGuardDown),
				int32(Player.Sword->CanParry()),int32(Player.Sword->HasCounter()));
		}
		if (!ArmReview && Frame==2 && Time>=1.42f) { Capture(TEXT("look up")); }
	}
	if (Previous<1.01f && Time>=1.01f)
	{
		StepStart = Player.GetActorLocation();
		const bool Started = Player.TryDuelStep({0.,1.});
		UE_LOG(LogTemp,Display,TEXT("KitReview: step t=%.3f started=%d stamina=%.1f"),Time,int32(Started),Player.Stamina);
	}
	if (Time<1.68f) { return; }
	if (Previous<1.68f)
	{
		Player.ToggleLock();
		UE_LOG(LogTemp,Display,TEXT("KitReview: step distance=%.1f cm speed=%.1f stamina=%.1f"),
			FVector::Dist2D(Player.GetActorLocation(),StepStart),Player.GetVelocity().Size2D(),Player.Stamina);
	}
	Player.Move({FMath::Clamp((Range-129.)/45.,-.7,1.),0.},false,false);
	if (ChargeStart<0.f)
	{
		if (Range>320.) { return; }
		ChargeStart = Time;
		Input.Heavy = true;
		UE_LOG(LogTemp,Display,TEXT("KitReview: heavy pressed t=%.3f range=%.1f"),Time,Range);
	}
	const float Elapsed = Time-ChargeStart;
	Input.HeavyHeld = Elapsed<1.07f;
	if (ArmReview)
	{
		// Observe the same strike first from the side, then through the
		// player's eyes. Use stroke time so a weapon bind cannot skip a pose.
		const UFellSword& Sword = *Player.Sword;
		const bool Chop = Sword.Cut == UFellSword::ECut::HighCut;
		const bool Slice = Sword.Cut == UFellSword::ECut::Forehand;
		const bool Backhand = Sword.Cut == UFellSword::ECut::Backhand;
		const bool Riposte = Sword.Cut == UFellSword::ECut::Riposte;
		const bool Side = Links ? (Riposte && Sword.Elapsed<.47) || (Backhand && Sword.Elapsed<.45)
			: (Chop && Sword.Elapsed>=.38 && Sword.Elapsed<.68) || (Slice && Sword.Elapsed>=.15 && Sword.Elapsed<.37);
		SetOutside(Player,Side);
		if (Links)
		{
			if (Frame==0 && Chop && Sword.Elapsed>=.79) { Capture(TEXT("chop loaded")); }
			else if (Frame==1 && Slice && Sword.Elapsed>=.465) { Capture(TEXT("slice loaded")); }
			else if (Frame==2 && Slice && Sword.Elapsed>=.655) { Capture(TEXT("slice drive")); }
			else if (Frame==3 && Riposte && Sword.Elapsed>=.345) { Capture(TEXT("counter side")); }
			else if (Frame==4 && Backhand && Sword.Elapsed>=.39) { Capture(TEXT("return side")); }
			else if (Frame==5 && Backhand && Sword.Elapsed>=.595) { Capture(TEXT("return drive")); }
		}
		else if (Frame==0 && Chop && Sword.Elapsed>=.645) { Capture(TEXT("chop side")); }
		else if (Frame==1 && Chop && Sword.Elapsed>=.79) { Capture(TEXT("chop loaded")); }
		else if (Frame==2 && Chop && Sword.Elapsed>=1.025) { Capture(TEXT("chop drive")); }
		else if (Frame==3 && Slice && Sword.Elapsed>=.345) { Capture(TEXT("slice side")); }
		else if (Frame==4 && Slice && Sword.Elapsed>=.465) { Capture(TEXT("slice loaded")); }
		else if (Frame==5 && Slice && Sword.Elapsed>=.655) { Capture(TEXT("slice drive")); }
	}
	else if (Frame==3 && Elapsed>=1.18f) { Capture(TEXT("lift")); }
	if (Previous<ChargeStart+1.33f && Time>=ChargeStart+1.33f)
	{
		Input.Light = true;
		UE_LOG(LogTemp,Display,TEXT("KitReview: light buffered t=%.3f range=%.1f charged=%d move=%d"),
			Time,Range,int32(Player.Sword->Charged()),int32(Enemy.GetMove()));
	}
	if (!ArmReview && Frame==4 && Elapsed>=2.42f) { Capture(TEXT("follow-up")); }
	if (Elapsed<2.46f) { return; }

	if (!Counter && Elapsed<8.f)
	{
		if (Player.Sword->IsAttacking()) { return; }
		if (!Player.Sword->HasCounter())
		{
			const double Lead = Enemy.StrikeLead();
			if (Lead <= .16 && Lead > .035 && Time >= Next)
			{
				Input.Block = true;
				Next = Time+.55f;
				UE_LOG(LogTemp,Display,TEXT("KitReview: tap t=%.3f move=%.3f lead=%.3f"),Time,Enemy.GetMoveTime(),Lead);
			}
			return;
		}
		Counter = Input.Light = true;
		CounterStart = Time;
		Next = Time+.80f;
		UE_LOG(LogTemp,Display,TEXT("KitReview: counter input t=%.3f range=%.1f stamina=%.1f"),Time,Range,Player.Stamina);
	}
	if (!ArmReview && Frame==5 && ((Counter && Time>=CounterStart+.35f) || (!Counter && Elapsed>=8.f)))
	{
		Capture(Counter ? TEXT("counter") : TEXT("guard timeout"));
	}
	if (Time<Next || Range>173. || Enemy.Down() || Player.bExhausted) { return; }
	// Lead with the paired heavy inputs while the knight can still take
	// a thrust. A knockdown can otherwise end the fight on the chop.
	if (Strike%5==0 && Player.Stamina<=29.f) { return; }
	Input.Heavy = Strike%5<2;
	Input.Light = !Input.Heavy;
	Next = Time+(Input.Heavy ? 1.31f : .92f);
	++Strike;
}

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
		Ward = FParse::Param(FCommandLine::Get(),TEXT("WardReview"));
		ArmReview = Player.IsKitDuel() && FParse::Param(FCommandLine::Get(),TEXT("KitArms"));
		Links = ArmReview && FParse::Param(FCommandLine::Get(),TEXT("KitLinks"));
		Edges = ArmReview && FParse::Param(FCommandLine::Get(),TEXT("KitEdges"));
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
	const bool Kit = Player.IsKitDuel() || Ward;
	if (Kit || Frame) { Grips.Sample(Player,Pad,LastFilm,Dt); }
	LastFilm = 0;
	const float Previous = Time;
	Time += Dt;
	const auto At = [&](float Beat){return Previous<Beat && Time>=Beat;};
	if (!Kit && Time>=Record && !FScreenshotRequest::IsScreenshotRequested())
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
	if (Player.ResultTime>1.75f || Time>(Ward ? 14.f : Edges ? 8.5f : Kit ? 26.f : WeightReview ? 13.65f : 39.f))
	{
		UE_LOG(LogTemp,Display,TEXT("DuelReview: bout %d ended %.2f player %.1f enemy %.1f film %d"),Round,Time,Player.Health,Enemy->GetHealth(),Frame);
		const int32 Last = FParse::Param(FCommandLine::Get(),TEXT("KnightOnly")) ? 1 : 2;
		if (Kit || WeightReview || Round>=Last || Time>39.f || Player.Health<=0)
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
	if (!Kit && At(.28f)) { Player.ToggleLock(); }
	if (Kit)
	{
		ReviewKit(Player,*Enemy,Input,Previous);
		return;
	}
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
		if (!Player.Sword->HasCounter())
		{
			const double Lead = Enemy->StrikeLead();
			Input.Block = Lead <= .16 && Lead > .02 && Time >= Next;
			if (Input.Block) { Next = Time+.55f; }
			return;
		}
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
