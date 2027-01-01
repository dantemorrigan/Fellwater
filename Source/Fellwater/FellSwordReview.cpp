#include "FellSwordReview.h"

#include "AssetCompilingManager.h"
#include "Camera/CameraTypes.h"
#include "Components/PoseableMeshComponent.h"
#include "Containers/Ticker.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FellLevel.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "WightReview.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

FString FFellSwordReview::ScreenshotFolder()
{
	FString Run;
	FParse::Value(FCommandLine::Get(), TEXT("GripRun="), Run);
	Run = FPaths::MakeValidFileName(Run);
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
	return Run.IsEmpty() || Run == TEXT(".") || Run == TEXT("..") ? Root : Root / Run;
}

#if !UE_BUILD_SHIPPING
void FFellSwordReview::CheckPlayer(AFellwaterWalker& Walker, APlayerController& Player, FSwordInput& Input, float Dt)
{
	const double Before = FMath::Max(0., Time);
	Time = Before + FMath::Min(double(Dt), .06);
	auto At = [&](double T) { return Before < T && Time >= T; };
	auto Capture = [&](const TCHAR* File)
	{
		const FString Folder = FPaths::ProjectSavedDir() / TEXT("Screenshots/Playtest");
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Folder / File), false, false);
	};
	if (At(.06)) { Player.SetControlRotation(FRotator(-88., 4., 0.)); }
	if (At(.80))
	{
		const FVector Arm = Walker.Armour->GetBoneLocation(TEXT("RightHand")) - Walker.Armour->GetBoneLocation(TEXT("RightForeArm"));
		const FVector Rim = Walker.StrongHand->GetComponentQuat().RotateVector(FRotator(0., 6.1, 0.).Vector());
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(Arm.GetSafeNormal().Dot(Rim)));
		UE_LOG(LogTemp, Display, TEXT("Playtest: looking down, sword frame %.1f deg, right cuff to forearm %.1f deg"),
			Walker.Sword->PreviousFrame.Rotator().Pitch, Angle);
		Capture(TEXT("ValleyGrip.png"));
	}
	if (At(.98)) { Player.SetControlRotation(FRotator(-13., 4., 0.)); }
	Input.Draw = At(.98) || At(2.81);
	const bool Strafe = Time > 1. && Time < 2.62;
	if (Time > 1. && Time < 5.) { Walker.Move(FVector2D(0., Strafe ? 1. : 0.), false, At(3.03)); }
	if (At(2.58)) { Capture(TEXT("ValleyPath.png")); }
	if (At(3.21)) { Walker.StopJumping(); }
	if (At(4.51))
	{
		UE_LOG(LogTemp, Display, TEXT("Playtest: after sidestep and jump, grounded=%d speed=%.1f cm/s"),
			int32(Walker.GetCharacterMovement()->IsMovingOnGround()), Walker.GetVelocity().Size());
		Capture(TEXT("ValleyDraw.png"));
	}
	if (At(4.7)) { Player.SetControlRotation(FRotator(88., 4., 0.)); }
	FMinimalViewInfo View;
	Walker.CalcCamera(0.f, View);
	MinFov = FMath::Min(MinFov, View.FOV);
	MaxFov = FMath::Max(MaxFov, View.FOV);
	if (At(5.36))
	{
		const double Pitch = Walker.Sword->PreviousFrame.Rotator().Pitch;
		const bool Recovered = Walker.RecoverFooting();
		UE_LOG(LogTemp, Display, TEXT("Playtest: looking up, sword frame %.1f deg, FOV throughout draw %.2f..%.2f, Unstuck=%d"),
			Pitch, MinFov, MaxFov, int32(Recovered));
	}
	if (At(5.55)) { Walker.GoToView(TEXT("Brook")); }
	if (At(6.76)) { Capture(TEXT("ValleyBrook.png")); }
	if (At(7.))
	{
		Done = true;
		UGameplayStatics::OpenLevel(&Walker, FName(FellLevel::Chapel), true, TEXT("quiet?PlaytestReview"));
	}
}

void FFellSwordReview::RollFilm(bool bRoll)
{
	if (bRoll == bRolling) { return; }
	bRolling = bRoll;
	// The engine keeps its clock settings per task. Set them between frames,
	// a change made inside the world tick is dropped when that tick ends.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([bRoll](float)
	{
		FApp::SetFixedDeltaTime(1. / 60.);
		FApp::SetUseFixedTimeStep(bRoll);
		return false;
	}));
}

void FFellSwordReview::Observe(const AFellwaterWalker& Walker, const APlayerController& Player, float Dt)
{
	static const bool bMeasure = FParse::Param(FCommandLine::Get(), TEXT("WindupReview"));
	static const bool bCamera = FParse::Param(FCommandLine::Get(), TEXT("FilmReview"));
	if (!bMeasure || Time < 0.) { return; }
	// Sampling would cost the stationary frame rate check a little.
	static const bool ReadyOnly = FParse::Param(FCommandLine::Get(), TEXT("ReadyReview"));
	if (!Done && Time < (ReadyOnly ? 5. : 5.55)) { return; }
	Grips.Sample(Walker, Player, FilmFrame, Dt);
	FilmFrame = 0;
	if (!bCamera) { return; }

	// Leave the stationary frame rate check and the walk up to the opponent alone.
	const bool bClose = IsValid(Walker.Opponent) &&
		FVector::Dist2D(Walker.Opponent->GetActorLocation(), Walker.GetActorLocation()) < 320.;
	const bool bRoll = Done ? bClose : Time > 5.55;
	static const bool bLiveDuel = FParse::Param(FCommandLine::Get(), TEXT("LiveDuel"));
	RollFilm(bRoll && !(Done && bLiveDuel));
	if (!bRoll || FScreenshotRequest::IsScreenshotRequested()) { return; }
	FilmFrame = ++FilmLength;
	static const FString Folder = ScreenshotFolder() / TEXT("Film");
	FScreenshotRequest::RequestScreenshot(Folder / FString::Printf(TEXT("%05d.jpg"), FilmFrame), false, false);
}

void FFellSwordReview::Report()
{
	RollFilm(false);
	Grips.Report();
}
#endif

void FFellSwordReview::Tick(AFellwaterWalker& Walker, APlayerController& Player, FSwordInput& Input, float Dt)
{
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("PlaytestReview")))
	{
		CheckPlayer(Walker, Player, Input, Dt);
		return;
	}
#endif
	if (Time < 0 && (FAssetCompilingManager::Get().GetNumRemainingAssets() ||
		(GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs()))) { return; }

	const double Start = Time;
	Time += FMath::Min(.06, double(Dt));
	static const bool Windups = FParse::Param(FCommandLine::Get(), TEXT("WindupReview"));
	const auto At = [&](double T) { return Start < T && Time >= T; };
	const auto Press = [&](double T, FKey Key, double Duration = .09)
	{
		if (At(T) || At(T+Duration))
		{
			const bool Down = At(T);
			Player.InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), Key,
				Down ? IE_Pressed : IE_Released, Down ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		}
	};
	const auto Shot = [&](double T, const TCHAR* Name)
	{
		if (At(T) && (!RecordMix() || FCString::Strcmp(Name, TEXT("ImpactBind")) == 0))
		{
			const FString Path = ScreenshotFolder();
			if (FParse::Param(FCommandLine::Get(),TEXT("RouteReview")))
			{
				if (FParse::Param(FCommandLine::Get(),TEXT("RouteFixes")))
				{
					static const TSet<FName> Check = {TEXT("CutForehand"),TEXT("CutBackhand"),TEXT("ReturnRight"),
						TEXT("ReturnLeft"),TEXT("LowReturn"),TEXT("LightToHeavy"),TEXT("HeavyToLight")};
					if (!Check.Contains(FName(Name))) { return; }
				}
				static const TSet<FName> Select = {TEXT("LoadRight"),TEXT("CutForehand"),TEXT("ReturnRight"),
					TEXT("LoadLeft"),TEXT("CutBackhand"),TEXT("ReturnLeft"),TEXT("CutDescending"),
					TEXT("LowReturn"),TEXT("KnightBoots"),TEXT("KnightStride"),TEXT("KnightArmed"),TEXT("CarryRun"),TEXT("KnightGuard"),
					TEXT("SpellOpen"),TEXT("SpellReturn"),TEXT("LightToHeavy"),TEXT("HeavyToLight")};
				if (!Select.Contains(FName(Name))) { return; }
			}
			const FString File = RecordMix() ? TEXT("SwordMixWood.png") : FString(Name) + TEXT(".png");
			// A Slate capture resets the crop to the current viewport after a smaller display preview.
			FScreenshotRequest::RequestScreenshot(Path / File, Windups, false, false, FIntRect(), true);
		}
	};
	const auto Look = [&](double Pitch, double Yaw) { Player.SetControlRotation(FRotator(Pitch,Yaw,0)); };
	const auto StrikeWall = [&](double Begin)
	{
		if (At(Begin)) { Walker.GoToView(TEXT("Wall")); }
		const double T = Time - Begin;
		// Leave room for the forte between the guard and the wall.
		if (T >= .1 && T < .39) { Walker.Move(FVector2D(0,-1), false, false); }
		if (T >= 1.9 && T < 3.4) { Look(-47,-86); }
		Press(Begin + 2.27, EKeys::LeftMouseButton);
	};
	const auto Inspect = [&](FVector Position, double Pitch, double Yaw)
	{
		Walker.SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
		Walker.Head.LastPosition = Walker.GetActorLocation();
		Look(Pitch, Yaw);
		Walker.Sword->ResetView();
	};
	const auto CheckArm = [&](double T, const TCHAR* Name)
	{
		Shot(T, Name);
		if (!At(T)) { return; }
		const FRotator Facing(0, Player.GetControlRotation().Yaw, 0);
		const auto Joint = [&](FName Bone)
		{
			return Facing.UnrotateVector(Walker.Armour->GetBoneLocation(Bone) - Walker.GetActorLocation());
		};
		UE_LOG(LogTemp, Display, TEXT("SwordReview %s left shoulder %s elbow %s wrist %s"),
			Name, *Joint(TEXT("LeftArm")).ToString(), *Joint(TEXT("LeftForeArm")).ToString(),
			*Joint(TEXT("LeftHand")).ToString());
	};
	static const bool Spacing = FParse::Param(FCommandLine::Get(), TEXT("RangeReview"));
	if (Spacing)
	{
		if (Time < 0.) { return; }
		if (At(0.))
		{
			Walker.SpawnOpponent();
			SampleStart = FPlatformTime::Seconds();
		}
		const AFellWight* Enemy = Walker.Opponent;
		if (!IsValid(Enemy) || Time > 16. || (CounterAt >= 0. && Time > CounterAt + 4.))
		{
			UE_LOG(LogTemp, Display, TEXT("RangeReview end: %d views, %d frames, %d overlaps, %.1f FPS with captures, health %.1f/%.1f"),
				RangeShots.Num(), Frames, Contacts, Frames / FMath::Max(.01, FPlatformTime::Seconds() - SampleStart),
				Walker.Health, IsValid(Enemy) ? Enemy->GetHealth() : -1.f);
			Done = true;
			FPlatformMisc::RequestExit(false);
			return;
		}
		++Frames;
		const FVector To = Enemy->GetActorLocation() - Walker.GetActorLocation();
		const double Range = To.Size2D();
		const EWightMove Move = Enemy->GetMove();
		const double Clock = Enemy->GetMoveTime();
		const auto Capture = [&](const TCHAR* Name)
		{
			if (RangeShots.Contains(Name)) { return; }
			RangeShots.Add(Name);
			UE_LOG(LogTemp, Display, TEXT("RangeReview %s at %.1f cm, t=%.2f"), Name, Range, Time);
			Shot(Time, Name);
		};
		// Keep the camera centred at the same height. Wait for two different
		// attacks and a retreat before stepping in for a counter and backing out.
		Player.SetControlRotation((To + FVector(0,0,124.-73.)).Rotation());
		if (At(.85)) { Capture(TEXT("RangeFar")); }
		if (Move == EWightMove::Stab && Clock > .14) { Capture(TEXT("RangeThrust")); }
		if (RangeShots.Contains(TEXT("RangeThrust")) && Range > 247.) { Capture(TEXT("RangeReset")); }
		if (Move == EWightMove::Feint && Clock > .46) { Capture(TEXT("RangeMiddle")); }
		if (Move == EWightMove::Feint && Clock > 1.16 && CounterAt < 0.) { CounterAt = Time; }
		if (CounterAt >= 0.)
		{
			const double T = Time - CounterAt;
			const double In = FMath::Clamp((Range - 139.) / 26., -.75, 1.);
			Walker.Move({T < 2.65 ? In : -.8, 0}, false, false);
			if (T > .55) { Capture(TEXT("RangeNear")); }
			Input.Light = At(CounterAt + .74);
			Input.Heavy = At(CounterAt + 1.57);
		}
		if (Range < 225. && Walker.Sword->CrossesBody(*Enemy, Walker.Sword->Grip)) { ++Contacts; }
		return;
	}
	static const bool Glance = FParse::Param(FCommandLine::Get(), TEXT("GlanceReview"));
	if (Glance)
	{
		if (Time < 0.) { return; }
		if (At(0.)) { Walker.SpawnOpponent(); }
		AFellWight* Enemy = Walker.Opponent;
		if (!IsValid(Enemy) || Time >= 6.3)
		{
			UE_LOG(LogTemp, Display, TEXT("GlanceReview end, opponent=%d, frames=%d, overlaps=%d, impacts=%d, lodged=%d"),
				int32(IsValid(Enemy)), Frames, Seen, Contacts, int32(Lodged));
			Done = true;
			FPlatformMisc::RequestExit(false);
			return;
		}
		// Carry the resting blade across the chest, turn away, then attack
		// at the same distance without repositioning either actor.
		const FVector To = Enemy->GetActorLocation() - Walker.GetActorLocation();
		const double Reach = FMath::SmoothStep(.85, 1.6, Time) - FMath::SmoothStep(2., 2.65, Time);
		Look(-5. + 3.*Reach, To.Rotation().Yaw - 19.*Reach);
		if (To.Size2D() > 93.) { Walker.Move({1,0}, false, false); }
		Input.Light = At(2.75) || At(3.47);
		Input.Heavy = At(4.47);
		const UFellSword& Sword = *Walker.Sword;
		Lodged |= Sword.IsLodged();
		if (LastRecoil <= 0. && Sword.Recoil > 0.) { ++Contacts; }
		LastRecoil = Sword.Recoil;
		if (Time >= .85)
		{
			// The grip and opponent still have the last rendered pose, while
			// CharacterMovement may already have advanced the player capsule.
			const bool Overlap = Sword.CrossesBody(*Enemy, Sword.Grip);
			++Frames;
			Seen += int32(Overlap);
			if (Time < 2.75 || Overlap)
			{
				const FVector Hand = Sword.PreviousFrame.InverseTransformPosition(Sword.Grip.GetLocation());
				UE_LOG(LogTemp, Log, TEXT("GlanceReview t=%.3f contact=%d recoil=%.3f grip=%s range=%.1f"),
					Time, int32(Overlap), Sword.Recoil, *Hand.ToString(), To.Size2D());
			}
		}
		Shot(2.15, TEXT("GlanceSlide"));
		Shot(2.68, TEXT("GlanceClear"));
		Shot(3.31, TEXT("GlanceStrike"));
		return;
	}
	static const bool Storm = FParse::Param(FCommandLine::Get(), TEXT("StormReview"));
	static const bool Brook = FParse::Param(FCommandLine::Get(), TEXT("BrookReview"));
	if (Storm || Brook)
	{
		if (Time < 0.) { return; }
		UFellSword& Sword = *Walker.Sword;
		if (Brook && Time < 3.95)
		{
			if (At(0.)) { Walker.GoToView(TEXT("Ridge")); }
			Look(-43.,-51.);
			Shot(2.8, TEXT("StormShadow"));
			return;
		}
		if (Time < 3.95)
		{
			Shot(.48, TEXT("StormReady"));
			if (At(.60)) { Inspect(FVector(2218,1195,119),-8,99.73); }
			Press(1.32, EKeys::LeftMouseButton);
			if (Time > 2.07 && Time < 2.68)
			{
				Player.InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0),
					EKeys::Gamepad_RightX, Time < 2.58 ? .59f : 0.f, Dt, 1, FPlatformTime::Cycles64()));
			}
			if (At(2.05) || At(2.75) || At(3.85))
			{
				UE_LOG(LogTemp, Display, TEXT("Storm: lodged=%d yaw=%.2f grip=%s"), int32(Sword.IsLodged()),
					Player.GetControlRotation().Yaw, *Sword.Grip.GetLocation().ToString());
			}
			Shot(2.75, TEXT("StormTurn"));
			Press(2.97, EKeys::E);
			Walker.ReadControls(Player, Dt, Input);
			return;
		}
		if (At(3.95)) { Walker.GoToView(TEXT("Brook")); }
		if (Time >= 4.28 && Time < 5.) { Walker.Move({.777,-.629},false,false); }
		if (Time >= 5. && Time < 5.85) { Walker.Move({.629,.777},false,false); }
		if (Time >= 5.5 && Time < 8.3) { Look(-82,39); }
		Shot(6.09, TEXT("StormWade"));
		if (At(6.37)) { Walker.Move({0,0},false,true); }
		if (At(6.51)) { Walker.StopJumping(); }
		Shot(7.58, TEXT("StormLanding"));
		if (At(8.3))
		{
			if (Brook && !Storm)
			{
				Done = true;
				FPlatformMisc::RequestExit(false);
				return;
			}
			Walker.GoToView(TEXT("Wall"));
			Walker.SpawnOpponent();
		}
		// Exercise the other death path with two capped damage events
		// followed by the normal stagger timeout. The duel uses sword input.
		if (IsValid(Walker.Opponent) && Time < 14.3)
		{
			AFellWight& Enemy = *Walker.Opponent;
			if (At(9.48) || At(9.81)) { Enemy.TakeDamage(100.f, FDamageEvent(), &Player, &Walker); }
			const FVector Aim = Enemy.Point(TEXT("Chest")) - Walker.GetActorLocation() - FVector(0,0,73);
			Player.SetControlRotation(Aim.Rotation());
			Shot(9.35, TEXT("StormShade"));
			Shot(13.97, TEXT("StormDeath"));
		}
		if (At(14.31))
		{
			Walker.ClearDuel();
			Walker.GoToView(TEXT("Wall"));
			Walker.DuelReview = MakeShared<FWightReview>();
			Walker.Opponent = AFellWight::Spawn(Walker);
			Done = true;
		}
		return;
	}
	static const bool Scars = FParse::Param(FCommandLine::Get(), TEXT("ScarReview"));
	if (Scars)
	{
		if (Time < 0.) { return; }
		// Vary the lever and height. Inspect the struck flank after both
		// withdrawals, where the bark is hidden from the original viewpoint.
		if (At(0)) { Inspect(FVector(2218,1195,119),-8.,99.73); }
		Press(.71, EKeys::LeftMouseButton);
		Press(1.69, EKeys::E);
		if (At(2.6)) { Inspect(FVector(2224,1160,119),1.,99.73); }
		Press(3.22, EKeys::LeftMouseButton);
		Press(4.34, EKeys::E);
		if (At(5.1)) { Inspect(FVector(2141,1247,119),-13.,38.); }
		Shot(6.04, TEXT("ScarBark"));
		if (At(6.51)) { Inspect(FVector(2135,1280,119),-13.,13.); }
		Shot(7.5, TEXT("ScarSide"));
		if (At(8.15))
		{
			UE_LOG(LogTemp,Display,TEXT("ScarReview active cut decals %d"),Walker.Sword->Marks.Num());
			Done = true;
			FPlatformMisc::RequestExit(false);
		}
		Walker.ReadControls(Player, Dt, Input);
		return;
	}
	static const bool ContactReview = FParse::Param(FCommandLine::Get(), TEXT("ContactReview"));
	static const bool ChainReview = FParse::Param(FCommandLine::Get(), TEXT("ChainReview"));
	if (ContactReview || RecordMix())
	{
		if (ChainReview && !RecordMix() && Time < 0.)
		{
			// Use the meadow before the oak test for an unobstructed mixed link.
			Look(-4.,49.);
			Shot(-3.32, TEXT("ChainReady"));
			Press(-3.18, EKeys::W, .64);
			Shot(-2.76, TEXT("ChainWalk"));
			Press(-2.43, EKeys::LeftMouseButton);
			Press(-1.98, EKeys::RightMouseButton);
			Shot(-1.92, TEXT("ChainLight"));
			Shot(-1.59, TEXT("ChainLink"));
			Shot(-1.02, TEXT("ChainHeavy"));
			Walker.ReadControls(Player, Dt, Input);
			return;
		}
		if (Time < 0) { return; }
		UFellSword& Sword = *Walker.Sword;
		if (At(0))
		{
			if (RecordMix()) { BeginMix(Walker.GetWorld()); }
			// Same oak and camera height used for BarkDetail. Probe it once
			// for diagnostics. Only the simulated sword can register a strike.
			Inspect(FVector(2218,1195,119), -8, 99.73);
			const FVector Eye = Walker.GetActorLocation() + FVector(0,0,73);
			FHitResult Hit;
			Walker.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Player.GetControlRotation().Vector()*160.,
				ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(ContactReviewAim), false, &Walker));
			const auto* Surface = Cast<UStaticMeshComponent>(Hit.GetComponent());
			UE_LOG(LogTemp, Display, TEXT("ContactReview aimed at %s distance=%.1f cm"),
				Surface ? *GetNameSafe(Surface->GetStaticMesh()) : TEXT("none"), Hit.Distance);
			SampleStart = FPlatformTime::Seconds();
		}
		++Frames;
		if (Sword.Recoil > LastRecoil) { ++Contacts; }
		LastRecoil = Sword.Recoil;
		if (Sword.Cut != UFellSword::ECut::None) { Seen |= 1 << int32(Sword.Cut); }
		Shot(.84, TEXT("ImpactReady"));
		Press(1.03, EKeys::LeftMouseButton);
		Shot(1.43, TEXT("ImpactArc"));
		if (Time < 2.5 && Sword.IsLodged() && !Lodged)
		{
			Lodged = true;
			Shot(Time, TEXT("ImpactEdge"));
			UE_LOG(LogTemp, Display, TEXT("ContactReview lodged t=%.3f grip=%s"), Time, *Sword.Grip.GetLocation().ToString());
		}
		Shot(2.24, TEXT("ImpactBind"));
		Press(2.52, EKeys::E);
		Shot(2.77, TEXT("ImpactPull"));
		Shot(3.62, TEXT("ImpactClear"));
		if (At(3.73))
		{
			Pulled = Lodged && !Sword.IsLodged();
			UE_LOG(LogTemp, Display, TEXT("ContactReview after E lodged=%d recoil=%.2f"), int32(Sword.IsLodged()), Sword.Recoil);
		}
		// Turn away from the tree and aim at the ground. Do not call ResetView
		// here, as it could hide a failed release or interrupted recovery.
		if (Time >= 3.8 && Time < 4.6)
		{
			const double Turn = FMath::SmoothStep(3.8, 4.55, Time);
			Look(-8.-79.*Turn, 99.73-154.*Turn);
		}
		Press(4.78, EKeys::LeftMouseButton);
		CheckArm(5.28, TEXT("ImpactLow"));
		Press(6.03, EKeys::RightMouseButton);
		if (Time > 6.03 && Time < 7.4 && Sword.LastImpact == UFellSword::ECut::HighCut && Sword.Bind.Age < Dt)
		{
			Shot(Time, TEXT("ImpactHeavyContact"));
		}
		CheckArm(6.96, TEXT("ImpactHeavy"));
		Press(8.32, EKeys::R);
		CheckArm(9.06, TEXT("ImpactStow"));
		CheckArm(10., TEXT("ImpactSheathed"));
		if (At(10.))
		{
			Stowed = Sword.Draw < .01;
			UE_LOG(LogTemp, Display, TEXT("ContactReview stowed draw=%.3f right=%d left=%d"),
				Sword.Draw, int32(Sword.Right->IsVisible()), int32(Sword.Left->IsVisible()));
		}
		Press(10.23, EKeys::R);
		CheckArm(10.7, TEXT("ImpactReach"));
		CheckArm(11.28, TEXT("ImpactDraw"));
		if (Time > 10.23 && Stowed && Redraw < 0 && Sword.Draw >= .999) { Redraw = Time - 10.23; }
		CheckArm(12., TEXT("ImpactRearmed"));
		if (RecordMix())
		{
			// Interrupt a second stow with the attack-to-draw input.
			Press(12.15, EKeys::R);
			Press(13.1, EKeys::LeftMouseButton);
			StrikeWall(14.3);
		}
		if (ChainReview && Time >= 12.3)
		{
			const double Turn = FMath::SmoothStep(12.3,13.28,Time);
			Look(-87.+74.*Turn, -54.27+154.*Turn);
			Press(13.31, EKeys::W, .27);
			Shot(14.2,TEXT("ImpactClose"));
			if (At(14.28))
			{
				FHitResult Check;
				const FVector A = Sword.Grip.TransformPosition(FVector(0,0,14.1));
				const FVector B = Sword.Grip.TransformPosition(FVector(0,0,121.1));
				const bool Through = Walker.GetWorld()->LineTraceSingleByChannel(Check,A,B,ECC_Visibility,
					FCollisionQueryParams(SCENE_QUERY_STAT(BladeClearance),true,&Walker));
				UE_LOG(LogTemp,Display,TEXT("ContactReview close guard crosses surface=%d at %s"),int32(Through),*Walker.GetActorLocation().ToString());
			}
		}
		if (At(RecordMix() ? 18.2 : ChainReview ? 14.65 : 12.3))
		{
			int32 X, Y;
			Player.GetViewportSize(X,Y);
			UE_LOG(LogTemp, Display, TEXT("ContactReview complete %dx%d %.2f FPS lodged=%d released=%d contacts=%d cuts=%d stowed=%d redraw=%.3fs draw=%.3f right=%d left=%d"),
				X, Y, Frames/(FPlatformTime::Seconds()-SampleStart), int32(Lodged), int32(Pulled), Contacts, Seen,
				int32(Stowed), Redraw, Sword.Draw, int32(Sword.Right->IsVisible()), int32(Sword.Left->IsVisible()));
			Done = true;
			if (RecordMix() || ChainReview)
			{
				Walker.GoToView(TEXT("Wall"));
				Walker.DuelReview = MakeShared<FWightReview>();
				Walker.Opponent = AFellWight::Spawn(Walker);
				return;
			}
			if (!FParse::Param(FCommandLine::Get(),TEXT("KeepPlaying"))) { FPlatformMisc::RequestExit(false); }
		}
		Walker.ReadControls(Player, Dt, Input);
		return;
	}
	// Read the resident mip chain without loading assets or pinning any mips.
	const auto ReportTexture = [](const FString& Folder, const FString& Name)
	{
		const FString Path = Folder + Name + TEXT(".") + Name;
		if (const UTexture2D* Map = FindObject<UTexture2D>(nullptr, *Path))
		{
			const int32 Missing = FMath::Max(0, Map->GetNumMips() - Map->GetNumResidentMips());
			UE_LOG(LogTemp, Display, TEXT("SurfaceReview %s resident %d of %d"),
				*Name, Map->GetSizeX() >> Missing, Map->GetSizeX());
		}
	};

	if (Time < 0) { return; }
	const UFellSword& Sword = *Walker.Sword;
	if (Sword.Cut != UFellSword::ECut::None) { Seen |= 1 << int32(Sword.Cut); }
	if (Windups && Sword.Cut < UFellSword::ECut::Riposte)
	{
		// Use the stroke clock. Linked wind-ups run faster and can start late after contact.
		struct FLoad { double Time; const TCHAR* Name; const TCHAR* Crossing; FVector Direction; };
		static const FLoad Loads[] = {
			{.30, TEXT("LoadRight"), TEXT("CutForehand"), -FVector::RightVector},
			{.24, TEXT("LoadLeft"), TEXT("CutBackhand"), FVector::RightVector},
			{.44, TEXT("LoadCrown"), TEXT("CutDescending"), -FVector::UpVector},
			{.66, TEXT("LoadHigh"), TEXT("CutHigh"), -FVector::UpVector},
			{.46, TEXT("LoadLow"), TEXT("CutRising"), FVector::RightVector}
		};
		const FLoad& Load = Loads[int32(Sword.Cut)];
		if (Sword.Elapsed >= Load.Time && !RangeShots.Contains(FName(Load.Name)))
		{
			RangeShots.Add(FName(Load.Name));
			Shot(Time, Load.Name);
			FVector2D Upper, Lower;
			const bool Front = Player.ProjectWorldLocationToScreen(Sword.Right->GetComponentLocation(), Upper)
				&& Player.ProjectWorldLocationToScreen(Sword.Left->GetComponentLocation(), Lower);
			const double SpacingCm = FVector::Dist(Sword.Right->GetComponentLocation(), Sword.Left->GetComponentLocation());
			UE_LOG(LogTemp, Display, TEXT("WindupReview %s t=%.3f spacing=%.2f cm upper=%s lower=%s"), Load.Name, Sword.Elapsed, SpacingCm,
				Front ? *Upper.ToString() : TEXT("behind"), Front ? *Lower.ToString() : TEXT("behind"));
		}
		// A seated glove can still fold at the wrist. Measure both segments
		// in world space, including the simulated lag and the final arm solve.
		const auto WristAngle = [&](const UStaticMeshComponent& Hand, FName ElbowBone, FName HandBone)
		{
			const FVector Wrist = Walker.Armour->GetBoneLocation(HandBone);
			const FVector Cuff = Hand.GetComponentTransform().TransformPosition(FFellHarness::Cuff);
			MaxCuffGap = FMath::Max(MaxCuffGap, FVector::Dist(Cuff, Wrist));
			const FVector Forearm = (Wrist - Walker.Armour->GetBoneLocation(ElbowBone)).GetSafeNormal();
			const FVector Palm = (Hand.GetComponentLocation() - Wrist).GetSafeNormal();
			return FMath::RadiansToDegrees(FMath::Acos(Forearm.Dot(Palm)));
		};
		const double Right = WristAngle(*Sword.Right, TEXT("RightForeArm"), TEXT("RightHand"));
		const double Left = WristAngle(*Sword.Left, TEXT("LeftForeArm"), TEXT("LeftHand"));
		const FVector Axis = Sword.PreviousFrame.InverseTransformVectorNoScale(Sword.Grip.GetUnitAxis(EAxis::Z));
		const int32 Bit = 1 << int32(Sword.Cut);
		if (!(Crossings & Bit) && Sword.Elapsed > Load.Time && Axis.X > .75 && Axis.Dot(Load.Direction) >= 0.)
		{
			Crossings |= Bit;
			Shot(Time, Load.Crossing);
			UE_LOG(LogTemp, Display, TEXT("WindupReview %s t=%.3f wrist R=%.1f L=%.1f deg"), Load.Crossing, Sword.Elapsed, Right, Left);
		}
		if (Sword.Cut == UFellSword::ECut::Rising && !(Returns & Bit) && Sword.Elapsed >= .18)
		{
			Returns |= Bit;
			Shot(Time,TEXT("LowReturn"));
		}
		if (Sword.Cut <= UFellSword::ECut::Backhand && !(Returns & Bit)
			&& Sword.Elapsed >= (Bit == 1 ? .59 : .43) && !FScreenshotRequest::IsScreenshotRequested())
		{
			Returns |= Bit;
			Shot(Time,Bit == 1 ? TEXT("ReturnRight") : TEXT("ReturnLeft"));
			UE_LOG(LogTemp,Display,TEXT("WindupReview return %s t=%.3f"),Load.Name,Sword.Elapsed);
		}
		if (FMath::Max(Right, Left) > PeakWristAngle)
		{
			PeakWristAngle = FMath::Max(Right, Left);
			UE_LOG(LogTemp, Verbose, TEXT("Wrist peak %s t=%.3f R=%.1f L=%.1f"), Load.Name, Sword.Elapsed, Right, Left);
		}
		const FVector Tip = Sword.Blade->GetComponentTransform().TransformPosition(FVector(0,0,107));
		MaxTipGap = FMath::Max(MaxTipGap, FVector::Dist(Tip, Sword.Grip.TransformPosition(FVector(0,0,121.1))));
	}
	if (Sword.Recoil > LastRecoil) { ++Contacts; }
	LastRecoil = Sword.Recoil;
	if (At(0)) { SampleStart = FPlatformTime::Seconds(); }
	++Frames;
	if (At(5.0))
	{
		int32 X,Y;
		Player.GetViewportSize(X,Y);
		UE_LOG(LogTemp, Display, TEXT("SwordReview %dx%d idle %.2f FPS"), X,Y,Frames/(FPlatformTime::Seconds()-SampleStart));
	}

#if !UE_BUILD_SHIPPING
	static const bool PitchReview = FParse::Param(FCommandLine::Get(), TEXT("PitchReview"));
	if (PitchReview)
	{
		const auto Ease = [&](double T) { return FMath::SmoothStep(T, T + 1.4, Time); };
		const double Yaw = Player.GetControlRotation().Yaw;
		Look(88. * (Ease(9.8) - Ease(11.7) - Ease(5.75) + Ease(7.65)), Yaw);
		const auto Pose = [&](double T, const TCHAR* Name)
		{
			if (!At(T)) { return; }
			Shot(T, Name);
			FMinimalViewInfo View;
			Walker.CalcCamera(0.f, View);
			const FVector Axis = Sword.Grip.GetUnitAxis(EAxis::Z);
			const auto Lean = [&](double Turn)
			{
				const double Forward = Axis.Dot(FRotator(0., Yaw + Turn, 0.).Vector());
				return FMath::RadiansToDegrees(FMath::Atan2(Forward, Axis.Z));
			};
			const auto Lengths = [&](FName Arm, FName Forearm, FName Hand)
			{
				const FVector Elbow = Walker.Armour->GetBoneLocation(Forearm);
				return FVector2D(FVector::Dist(Elbow, Walker.Armour->GetBoneLocation(Arm)),
					FVector::Dist(Elbow, Walker.Armour->GetBoneLocation(Hand)));
			};
			const FVector2D R = Lengths(TEXT("RightArm"), TEXT("RightForeArm"), TEXT("RightHand"));
			const FVector2D L = Lengths(TEXT("LeftArm"), TEXT("LeftForeArm"), TEXT("LeftHand"));
			UE_LOG(LogTemp, Display, TEXT("PitchReview %s view=%.2f FOV=%.2f forward=%.2f torso=%.2f arm cm R=%.2f/%.2f L=%.2f/%.2f"),
				Name, View.Rotation.GetNormalized().Pitch, View.FOV, Lean(0.), Lean(Sword.Twist), R.X, R.Y, L.X, L.Y);
		};
		Pose(5.12, TEXT("KnightReady"));
		Pose(6.35, TEXT("DownMid"));
		Pose(7.53, TEXT("LookDown"));
		Pose(9.56, TEXT("DownReturn"));
		Pose(10.5, TEXT("UpMid"));
		Pose(11.57, TEXT("LookUp"));
		Pose(13.75, TEXT("UpReturn"));
		if (At(14.))
		{
			if (Windups) { Report(); }
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
#endif
	Shot(5.12, TEXT("KnightReady"));
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("ReadyReview")) && FParse::Param(FCommandLine::Get(), TEXT("IdleOnly")))
	{
		if (At(5.85))
		{
			if (Windups) { Report(); }
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
#endif
	// Give the full arc room on the meadow side of the wall.
	if (Time >= 5.20 && Time < 12.35) { Look(-5,49); }
	if (Time >= 5.20 && Time < 5.58) { Walker.Move(FVector2D(0,1), false, false); }
	Press(5.65, EKeys::Gamepad_RightTrigger);
	Press(6.11, EKeys::Gamepad_RightTrigger);
	Press(6.74, EKeys::Gamepad_RightTrigger);
	Shot(6.14, TEXT("KnightCut"));
	Press(8.46, EKeys::Gamepad_RightShoulder);
	Press(9.28, EKeys::Gamepad_RightShoulder);
	Shot(9.12, TEXT("KnightWindup"));
	Press(11.38, EKeys::Gamepad_LeftTrigger, .85);
	Shot(11.96, TEXT("KnightGuard"));
	if (At(12.02))
	{
		// Probe the actual damage handler without spawning an enemy or changing the level.
		const FTransform& Eyes = Sword.PreviousFrame;
		const FVector Forward = Eyes.GetUnitAxis(EAxis::X);
		const auto Strike = [&](FVector Target, FVector Direction)
		{
			FHitResult Hit;
			Hit.Location = Hit.ImpactPoint = Target;
			return Walker.TakeDamage(1.f, FPointDamageEvent(1.f, Hit, Direction, nullptr), nullptr, nullptr);
		};
		const float Below = Strike(Eyes.TransformPosition(FVector(0,0,-42)), -Forward);
		const float Behind = Strike(Eyes.GetLocation(), Forward);
		const float Centre = Strike(Eyes.GetLocation(), -Forward);
		UE_LOG(LogTemp, Display, TEXT("SwordReview guard=%.2f damage centre=%.0f below=%.0f behind=%.0f"),
			Sword.Guard, Centre, Below, Behind);
	}
#if !UE_BUILD_SHIPPING
	static const bool ReadyOnly = FParse::Param(FCommandLine::Get(), TEXT("ReadyReview"));
	if (ReadyOnly)
	{
		// Capture the natural return from guard before the full review stows the sword.
		Walker.ReadControls(Player, Dt, Input);
		Shot(13.12, TEXT("KnightReturn"));
		if (At(13.35))
		{
			FMinimalViewInfo View;
			Walker.CalcCamera(0.f, View);
			UE_LOG(LogTemp, Display, TEXT("ReadyReview FOV=%.2f crossing mask=%d/31 wrist peak=%.1f cuff gap=%.2f cm"),
				View.FOV, Crossings, PeakWristAngle, MaxCuffGap);
			if (Windups) { Report(); }
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
#endif
	Press(12.51, EKeys::Gamepad_FaceButton_Left);
	if (Time >= 13.3 && Time < 15.1) { Look(-88,4); }
	Shot(14.27, TEXT("KnightBoots"));
	if (At(14.29)) { UE_LOG(LogTemp, Display, TEXT("SwordReview stowed=%.2f"), Sword.Draw); }
	Press(14.32, EKeys::W, .65);
	Shot(14.72, TEXT("KnightStride"));
	if (At(15.12)) { Look(-9,4); }
	Press(15.18, EKeys::Gamepad_FaceButton_Left);
	if (At(16.3)) { UE_LOG(LogTemp, Display, TEXT("SwordReview drawn=%.2f"), Sword.Draw); }
	if (Time >= 16.04 && Time < 16.5) { Look(-88,4); }
	CheckArm(16.42, TEXT("KnightArmed"));
#if !UE_BUILD_SHIPPING
	if (Windups && Time >= 12.4 && Time < 16.5)
	{
		FMinimalViewInfo View;
		Walker.CalcCamera(0.f, View);
		MinFov = FMath::Min(MinFov, View.FOV);
		MaxFov = FMath::Max(MaxFov, View.FOV);
		if (At(16.42))
		{
			UE_LOG(LogTemp, Display, TEXT("WindupReview low carry pitch=%.1f, sheathe and draw FOV %.2f..%.2f"),
				Sword.PreviousFrame.Rotator().Pitch, MinFov, MaxFov);
		}
	}
#endif

	// Approach the same side of the drystone wall as the traversal profile.
	StrikeWall(16.5);
	Shot(19.32, TEXT("KnightContact"));
	// Compare foliage against the light, then inspect the fork of the tree at (22,13) m.
	static const bool Surfaces = FParse::Param(FCommandLine::Get(), TEXT("SurfaceReview"));
	if (Surfaces)
	{
		if (At(20.2)) { Walker.GoToView(TEXT("Glade")); }
		Shot(23.8, TEXT("GladeDetail"));
		if (At(24.1)) { Inspect(FVector(2218,1195,119), 4, 99); }
		Shot(28.8, TEXT("BarkDetail"));
		if (At(28.8))
		{
			for (const TCHAR* Key : {TEXT("diff"), TEXT("nor_dx"), TEXT("leaves_diff"), TEXT("branch_diff")})
			{
				ReportTexture(TEXT("/Game/Dale/Broadleaf/"), FString::Printf(TEXT("tree_small_02_%s_1k"), Key));
			}
		}
		// Two of the enlarged stones from dale.stonework, with the sword drawn.
		if (At(29.2)) { Inspect(FVector(905,1010,96), -52, -90); }
		Shot(32.1, TEXT("BankStones"));
		if (At(32.4)) { Inspect(FVector(1973,1135,113), -71, -90); }
		CheckArm(35.4, TEXT("BankDetail"));
		if (At(35.4))
		{
			for (const TCHAR* Suffix : {TEXT("A"), TEXT("N"), TEXT("R")})
			{
				ReportTexture(TEXT("/Game/Megascans/3D_Assets/MossyStonesPack/"),
					FString::Printf(TEXT("T_MossyStonesPack_%s"), Suffix));
			}
		}
		// Keep looking at the ground while stowing and taking the grip again.
		if (At(35.8)) { Inspect(FVector(758,1116,219), -88, 57); }
		Press(36.6, EKeys::Gamepad_FaceButton_Left);
		Press(37.65, EKeys::Gamepad_FaceButton_Left);
		CheckArm(38.8, TEXT("BankGrip"));
		Press(39., EKeys::W, .75);
		CheckArm(39.48, TEXT("BankStep"));
	}
	if (Windups)
	{
		// Carry the sword at both paces. Free the left hand for a spell from the
		// two-handed grip, then again beside the sheathed sword.
		if (At(20.2)) { Walker.GoToView(TEXT("Wall")); }
		Press(20.7, EKeys::W, 2.9);
		Press(22.1, EKeys::LeftShift, 1.5);
		Shot(21.73, TEXT("CarryWalk"));
		Shot(23.41, TEXT("CarryRun"));
		Press(25., EKeys::Q, 1.9);
		Shot(25.19, TEXT("SpellLift"));
		Shot(25.6, TEXT("SpellOpen"));
		Shot(26.86, TEXT("SpellCharged"));
		Press(27.2, EKeys::LeftMouseButton);
		Shot(27.42, TEXT("SpellThrow"));
		Press(28.3, EKeys::Q);
		Shot(28.61, TEXT("SpellReturn"));
		Press(29.6, EKeys::R);
		Press(31.5, EKeys::Q);
		Shot(32.2, TEXT("SpellSheathed"));
		Press(32.4, EKeys::Q);
		Press(33., EKeys::R);
	}
	static const bool Mixed = Windups && !Surfaces && FParse::Param(FCommandLine::Get(),TEXT("MixedReview"));
	if (Mixed && Time >= 35.)
	{
		if (At(35.)) { Walker.GoToView(TEXT("Wall")); }
		Look(-5,49);
		Press(35.5, EKeys::Gamepad_RightTrigger);
		Press(35.98, EKeys::Gamepad_RightShoulder);
		Press(36.86, EKeys::Gamepad_RightTrigger);
		Shot(36.40, TEXT("LightToHeavy"));
		Shot(37.38, TEXT("HeavyToLight"));
	}
	if (At(Surfaces ? 40.1 : Mixed ? 41.5 : Windups ? 35. : 20.2))
	{
		if (Windups)
		{
			UE_LOG(LogTemp, Display, TEXT("WindupReview poses=%d/5 peak cuff gap=%.2f cm, rendered vs swept tip=%.3f cm"),
				RangeShots.Num(), MaxCuffGap, MaxTipGap);
			UE_LOG(LogTemp, Display, TEXT("WindupReview crossing mask=%d/31, peak wrist angle=%.1f deg"), Crossings, PeakWristAngle);
		}
		UE_LOG(LogTemp, Display, TEXT("SwordReview complete, stroke mask=%d/31 contacts=%d"), Seen, Contacts);
		Walker.GoToView(TEXT("Wall"));
		Done = true;
		if (Windups && ChainReview)
		{
			// Finish against a moving opponent. The duel reports and ends the review.
			Walker.DuelReview = MakeShared<FWightReview>();
			Walker.Opponent = AFellWight::Spawn(Walker);
			return;
		}
#if !UE_BUILD_SHIPPING
		if (Windups) { Report(); }
#endif
		if (!FParse::Param(FCommandLine::Get(),TEXT("KeepPlaying")))
		{
			FPlatformMisc::RequestExit(false);
		}
	}
	Walker.ReadControls(Player, Dt, Input);
}
