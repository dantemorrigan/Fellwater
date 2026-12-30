#include "HearthReview.h"

#if !UE_BUILD_SHIPPING
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "FellGroundcover.h"
#include "FellMenu.h"
#include "FellMenuReview.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "WightReview.h"

bool FHearthReview::PlaceAtCliff(AFellwaterWalker& Walker, FVector& OutOrigin)
{
	auto* World = Walker.GetWorld();
	auto* Movement = Walker.GetCharacterMovement();
	const FCollisionShape Capsule = Walker.GetCapsuleComponent()->GetCollisionShape();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(RunCliff), false, &Walker);
	// East lip near the gate, then the south shoulder and rear of the keep.
	for (const FVector2D& Site : {FVector2D(46300,5200), FVector2D(50500,5400), FVector2D(55600,-5400)})
	{
		const FVector Forward(0.,FMath::Sign(Site.Y),0.);
		for (double Offset : {0., 105., -105., 210., -210., 315., -315.})
		{
			const FVector Top(Site.X + Offset, Site.Y, 13600.);
			FHitResult Floor;
			FVector Previous = FVector::ZeroVector;
			bool bClear = true;
			// Check the actual running lane and overhead clearance through the jump.
			for (int32 I = 0; I <= 6; ++I)
			{
				const FVector P = Top + Forward * (90. * I);
				if (!World->SweepSingleByChannel(Floor,P,P-FVector(0,0,1300),FQuat::Identity,ECC_Pawn,Capsule,Query)
					|| Floor.bStartPenetrating || !Movement->IsWalkable(Floor))
				{
					bClear = false;
					break;
				}
				const FVector Clearance = Floor.Location + FVector(0,0,12);
				if (I && World->SweepTestByChannel(Previous,Clearance,FQuat::Identity,ECC_Pawn,Capsule,Query))
				{
					bClear = false;
					break;
				}
				Previous = Clearance;
				if (!I) { OutOrigin = Floor.Location + FVector(0,0,2); }
			}
			if (!bClear || World->OverlapBlockingTestByChannel(OutOrigin,FQuat::Identity,ECC_Pawn,Capsule,Query)) { continue; }
			const FVector Launch = Floor.Location + FVector(0,0,85);
			if (World->SweepTestByChannel(Launch,Launch+Forward*780.,FQuat::Identity,ECC_Pawn,Capsule,Query)) { continue; }
			Walker.StopJumping();
			Movement->StopMovementImmediately();
			Walker.SetActorLocation(OutOrigin,false,nullptr,ETeleportType::TeleportPhysics);
			Walker.ResetFooting();
			Walker.Sword->ResetView();
			Walker.Head.LastPosition = OutOrigin;
			Walker.GetController()->SetControlRotation(FRotator(-32.,Forward.Y * 90.,0.));
			Movement->SetMovementMode(MOVE_Walking);
			UE_LOG(LogTemp, Display, TEXT("RunReview: cliff approach at %s"), *OutOrigin.ToCompactString());
			return true;
		}
	}
	return false;
}

bool FHearthReview::Tick(AFellwaterWalker& Walker, FSwordInput& Input)
{
	if (FScreenshotRequest::IsScreenshotRequested()) { return false; }
	const double Now = FPlatformTime::Seconds();
	if (Frames++ == 0 && Stage != EStage::TemporalA && Stage != EStage::TemporalB) { Start = Now; }
	const double Elapsed = Now - Start;
	auto Capture = [&](const TCHAR* Name, EStage Next)
	{
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
		FScreenshotRequest::RequestScreenshot(Folder / Name, false, false);
		UE_LOG(LogTemp, Display, TEXT("HearthReview: %s at %.3f"), Name, Now);
		Stage = Next;
		Start = Now;
		Frames = 0;
	};

	switch (Stage)
	{
	case EStage::Lane:
		if (Elapsed > 2.) { Capture(bGrassReview ? TEXT("GrassLane.png") : TEXT("LeafLane.png"), EStage::MoonlitOak); }
		break;
	case EStage::MoonlitOak:
		Walker.GetController()->SetControlRotation(FRotator(28., FMath::Lerp(2.,107.,FMath::SmoothStep(0.,2.5,Elapsed)), 0.));
		if (Elapsed > 3.5)
		{
			UE_LOG(LogTemp, Display, TEXT("%s: pan %.1f game FPS"), bGrassReview ? TEXT("GrassReview") : TEXT("LeafReview"), (Frames-1)/Elapsed);
			Capture(bGrassReview ? TEXT("GrassMoon.png") : TEXT("LeafMoon.png"), EStage::Woodland);
		}
		break;
	case EStage::Woodland:
	case EStage::GrassSlope:
	case EStage::LowBough:
	{
		const bool bLane = Stage == EStage::Woodland;
		const bool bSlope = Stage == EStage::GrassSlope;
		if (Frames == 1)
		{
			// The roadside fill at 84.72 m, then a low spruce at the east gate.
			const FVector Point = bSlope ? FVector(2450,-11000,2100) :
				bLane ? FVector(7200,400,258) : FVector(46528,5387,12959);
			auto* Player = Walker.GetController<APlayerController>();
			const FRotator Look = bSlope ? FRotator(-29.,-110.,0.) :
				bLane ? FRotator(25.,-11.,0.) : FRotator(-5.,105.,0.);
			Walker.SetActorLocationAndRotation(Point,FRotator(0.,Look.Yaw,0.),false,nullptr,ETeleportType::TeleportPhysics);
			Walker.Head = {};
			Walker.Head.LastPosition = Point;
			Walker.ResetFooting();
			Player->SetControlRotation(Look);
			Player->PlayerCameraManager->SetGameCameraCutThisFrame();
			Walker.Sword->ResetView();
			Walker.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			if (Walker.Sword->IsSheathed()) { Input.Draw = true; }
		}
		if (Elapsed < (bSlope ? 4. : 2.) || Frames < (bSlope ? 80 : 24)) { break; }
		if (bSlope)
		{
			UE_LOG(LogTemp, Display, TEXT("GrassReview: slope %s, %.1f FPS"), *Walker.GetActorLocation().ToString(), (Frames-1)/Elapsed);
			AFellGroundcover::ReviewRoots(*Walker.GetWorld());
			Capture(TEXT("GrassSlope.png"), EStage::Ascent);
		}
		else if (bLane && bGrassReview) { Capture(TEXT("GrassWoodland.png"), EStage::GrassSlope); }
		else if (bLane) { Capture(TEXT("LeafWoodland.png"), EStage::LowBough); }
		else
		{
			Input.Light = true;
			Stage = EStage::CutLeaves;
			Frames = 0;
		}
		break;
	}
	case EStage::Corpse:
		if (Frames == 1)
		{
			Walker.GetController<APlayerController>()->SetViewTarget(&Walker);
			if (SideView.IsValid()) { SideView->Destroy(); }
			if (!Walker.GoToView(TEXT("Crossroads")))
			{
				UE_LOG(LogTemp, Error, TEXT("GrassReview: missing Crossroads camera"));
				Stage = EStage::Done;
				break;
			}
			Walker.Sword->ReviewTreeContact();
			Walker.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			BodyReview = MakeShared<FWightReview>();
			if (Walker.Sword->IsSheathed()) { Input.Draw = true; }
		}
		if (Elapsed > 1.5 && BodyReview->MeasureCorpse(Walker,*Walker.GetController<APlayerController>(),
			Walker.GetWorld()->GetDeltaSeconds())) { Stage = EStage::Done; }
		break;
	case EStage::CutLeaves:
		if (Elapsed > .65) { Capture(TEXT("LeafStrike.png"), EStage::FallenLeaves); }
		break;
	case EStage::FallenLeaves:
		Walker.GetController()->SetControlRotation(FRotator(-5.-47.*FMath::SmoothStep(0.,1.25,Elapsed),105.,0.));
		if (Elapsed > 2. && !ViewIndex)
		{
			++ViewIndex;
			Capture(TEXT("LeafFloor.png"), EStage::FallenLeaves);
		}
		else if (ViewIndex && Elapsed > 3.)
		{
			UE_LOG(LogTemp, Display, TEXT("LeafReview: sword lodged=%d, grounded=%d"),
				int32(Walker.Sword->IsLodged()), int32(Walker.GetCharacterMovement()->IsMovingOnGround()));
			EndFlashCheck();
			Stage = EStage::Done;
		}
		break;
	case EStage::RunReady:
		Walker.GetController()->SetControlRotation(FRotator(-88.,18.,0.));
		if (Frames == 1 && !Walker.Sword->IsSheathed()) { Input.Draw = true; }
		if (Elapsed > 2. && Walker.Sword->IsSheathed()) { Capture(TEXT("RunReady.png"), EStage::RunLeft); }
		break;
	case EStage::RunLeft:
	case EStage::RunRight:
	case EStage::RunProfile:
	case EStage::RunDraw:
	case EStage::RunCarry:
	case EStage::RunLow:
	{
		const FVector Position = Walker.GetActorLocation();
		const double Speed = Walker.GetVelocity().Size2D();
		const double Yaw = FMath::Lerp(18., -20., FMath::SmoothStep(1030.,1370.,Position.X));
		const bool bDrawn = Stage == EStage::RunCarry || Stage == EStage::RunLow;
		auto* Player = Walker.GetController<APlayerController>();
		Player->SetControlRotation(FRotator(Stage == EStage::RunCarry || Stage == EStage::RunDraw ? -8. : -88., Yaw, 0.));
		if (Position.X > 2220. || Elapsed > 6.)
		{
			UE_LOG(LogTemp, Error, TEXT("RunReview: route ended early, stage %d speed %.1f"), int32(Stage), Speed);
			Stage = EStage::RunTracks;
			Frames = 0;
			break;
		}
		Walker.Move(FVector2D(1.,0.), true, false);
		const double Steps = Walker.Head.Steps;
		const double Advance = FMath::Fmod(2. + Steps - LastSteps, 2.);
		if (FMath::FloorToInt(Steps) != FMath::FloorToInt(LastSteps))
		{
			Footfalls.Add(Position - FVector(0,0,90));
		}
		LastSteps = Steps;
		if (Stage == EStage::RunDraw)
		{
			if (Frames == 1)
			{
				Player->SetViewTarget(&Walker);
				Input.Draw = true;
			}
			if (Elapsed > FFellScabbard::Duration && !Walker.Sword->IsSheathed() && Walker.Head.Gait > 1.77)
			{
				Stage = EStage::RunCarry;
				Frames = 0;
			}
			break;
		}
		if (Stage == EStage::RunProfile)
		{
			const FVector Eye = Position + FRotator(0,Yaw,0).RotateVector(FVector(0,228,-17));
			const FRotator Aim(0,Yaw-90.,0);
			if (Frames == 1)
			{
				SideView = Walker.GetWorld()->SpawnActor<ACameraActor>(Eye, Aim);
				if (SideView.IsValid())
				{
					auto* Lens = SideView->GetCameraComponent();
					Lens->SetFieldOfView(62.f);
					Lens->PostProcessSettings.bOverride_AutoExposureBias = true;
					Lens->PostProcessSettings.AutoExposureBias = 1.5f;
					Player->SetViewTarget(SideView.Get());
				}
			}
			else if (SideView.IsValid()) { SideView->SetActorLocationAndRotation(Eye,Aim); }
		}
		if (Speed < 495. || Walker.Head.Gait < 1.77 || !Walker.GetCharacterMovement()->IsMovingOnGround()) { break; }
		SampleSteps += Advance;
		auto Measure = [&](int32 Side, FName Upper, FName Lower, FName Hand)
		{
			const FVector Elbow = Walker.Armour->GetBoneLocation(Lower);
			const FVector A = (Elbow - Walker.Armour->GetBoneLocation(Upper)).GetSafeNormal();
			const FVector B = (Walker.Armour->GetBoneLocation(Hand) - Elbow).GetSafeNormal();
			const double Flex = FMath::RadiansToDegrees(FMath::Acos(A.Dot(B)));
			MinFlex[Side] = FMath::Min(MinFlex[Side],Flex);
			MaxFlex[Side] = FMath::Max(MaxFlex[Side],Flex);
		};
		Measure(0,TEXT("LeftArm"),TEXT("LeftForeArm"),TEXT("LeftHand"));
		Measure(1,TEXT("RightArm"),TEXT("RightForeArm"),TEXT("RightHand"));
		const double Swing = FMath::Cos(Steps * UE_DOUBLE_PI + .38);
		if (Stage == EStage::RunLeft && Swing > .92) { Capture(TEXT("RunLeft.png"), EStage::RunRight); }
		else if (Stage == EStage::RunRight && Swing < -.92) { Capture(TEXT("RunRight.png"), EStage::RunProfile); }
		else if (Stage == EStage::RunCarry && SampleSteps >= 2.) { Capture(TEXT("RunCarry.png"), EStage::RunLow); }
		else if ((Stage == EStage::RunProfile && Frames >= 6 && SampleSteps >= 2.1) || (Stage == EStage::RunLow && Elapsed > .36))
		{
			UE_LOG(LogTemp, Display, TEXT("RunReview: %s %.2f steps, %.1f cm/s elbow flex L %.1f-%.1f R %.1f-%.1f at %s"),
				bDrawn ? TEXT("drawn") : TEXT("stowed"), SampleSteps, Speed, MinFlex[0], MaxFlex[0], MinFlex[1], MaxFlex[1],
				*Position.ToCompactString());
			if (bDrawn) { Capture(TEXT("RunLow.png"), EStage::RunTracks); break; }
			SampleSteps = 0.;
			for (int32 I=0; I<2; ++I) { MinFlex[I]=180.; MaxFlex[I]=0.; }
			Capture(TEXT("RunProfile.png"), EStage::RunDraw);
		}
		break;
	}
	case EStage::RunAway:
		// Leave the render radius long enough to discard the decals, then
		// return to the first steps and inspect the retained track.
		if (Frames == 1)
		{
			Origin = Walker.GetActorLocation();
			if (!Walker.CanRecover() || Walker.Opponent) { UE_LOG(LogTemp, Error, TEXT("RunReview: no manual recovery")); break; }
			Walker.OpenMenu(*Walker.GetController<APlayerController>(), false);
			FTSTicker::GetCoreTicker().AddTicker(TEXT("ReviewSafeGround"), .5f, [Weak = TWeakObjectPtr<AFellwaterWalker>(&Walker), Step = 0](float) mutable
			{
				if (!Weak.IsValid() || !Weak->Menu) { return false; }
				const auto Menu = Weak->Menu;
				auto Key = [&](FKey Button) { Menu->OnKeyDown(FGeometry(), FKeyEvent(Button, FModifierKeysState(), 0, false, 0, 0)); };
				if (Step++ == 0) { Key(EKeys::Home); Key(EKeys::Down); Key(EKeys::Down); return true; }
				if (Step == 2)
				{
					FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots/RunMenu.png")), true, false);
					return true;
				}
				Key(EKeys::Enter);
				if (Weak->Menu) { Weak->CloseMenu(); }
				return false;
			});
		}
		if (Frames == 2)
		{
			if (FVector::Dist2D(Origin, Walker.GetActorLocation()) < 350.) { UE_LOG(LogTemp, Error, TEXT("RunReview: menu recovery failed")); }
			Walker.GoToView(TEXT("Ascent"));
			Start = Now;
		}
		if (Frames > 2 && Elapsed > 1.2)
		{
			Walker.GoToView(TEXT("Village"));
			Stage = EStage::RunFirst;
			Frames = 0;
		}
		break;
	case EStage::RunTracks:
	case EStage::RunFirst:
	case EStage::RunChain:
	{
		if (!SideView.IsValid() || Footfalls.Num() < 4) { Stage = EStage::Done; break; }
		if (Walker.GetVelocity().Size2D() > 1.) { Start = Now; break; }
		const FVector End = Walker.GetActorLocation() - FVector(0,0,90);
		const bool bWide = Stage == EStage::RunChain;
		const bool bFirst = Stage == EStage::RunFirst;
		FVector Target = Footfalls[1];
		if (bWide) { Target = Footfalls[Footfalls.Num()/2]; }
		else if (!bFirst)
		{
			for (const FVector& Foot : Footfalls)
			{
				if (FMath::Abs(FVector::Dist2D(End,Foot)-500.) < FMath::Abs(FVector::Dist2D(End,Target)-500.)) { Target = Foot; }
			}
		}
		const double Yaw = bWide ? -90. : (Target.X < 1200. ? -72. : -110.);
		const FVector Eye = Target + FRotator(0,Yaw,0).RotateVector(bWide ? FVector(0,0,1810) : FVector(-72,0,143));
		SideView->SetActorLocationAndRotation(Eye,FRotator(bWide ? -90. : -63.,Yaw,0));
		SideView->GetCameraComponent()->SetFieldOfView(bWide ? 72.f : 55.f);
		Walker.GetController<APlayerController>()->SetViewTarget(SideView.Get());
		if (Elapsed < 1.25 || Frames < 25) { break; }
		UE_LOG(LogTemp, Display, TEXT("RunReview: trail target %s behind %.1f cm, runner %s"),
			*Target.ToCompactString(), FVector::Dist2D(Target, End), *End.ToCompactString());
		if (bWide) { Capture(TEXT("RunChain.png"), EStage::RunCliff); }
		else if (bFirst) { Capture(TEXT("RunFirst.png"), EStage::RunChain); }
		else { Capture(TEXT("RunTracks.png"), EStage::RunAway); }
		break;
	}
	case EStage::RunCliff:
	{
		if (Frames == 1)
		{
			Walker.GetController<APlayerController>()->SetViewTarget(&Walker);
			if (SideView.IsValid()) { SideView->Destroy(); }
			if (!PlaceAtCliff(Walker,Origin))
			{
				UE_LOG(LogTemp, Error, TEXT("RunReview: no clear cliff approach"));
				Stage = EStage::Done;
			}
			break;
		}
		if (Elapsed < .5) { break; }
		const FVector Here = Walker.GetActorLocation();
		auto* Movement = Walker.GetCharacterMovement();
		if (Elapsed > 9.)
		{
			UE_LOG(LogTemp, Error, TEXT("RunReview: cliff timeout, launch %.1f low %.1f at %s grounded=%d"),
				TakeoffZ,LowestZ,*Here.ToCompactString(),int32(Movement->IsMovingOnGround()));
			Stage = EStage::Done;
			break;
		}
		if (TakeoffZ == 0.)
		{
			const bool bJump = FVector::Dist2D(Here,Origin) >= 530. && Movement->IsMovingOnGround();
			if (bJump)
			{
				TakeoffZ = LowestZ = Here.Z;
				UE_LOG(LogTemp, Display, TEXT("RunReview: jumping from %s at %.1f cm/s"),
					*Here.ToCompactString(),Walker.GetVelocity().Size2D());
			}
			Walker.Move(FVector2D(1.,0.),true,bJump);
			break;
		}
		Walker.StopJumping();
		LowestZ = FMath::Min(LowestZ,Here.Z);
		// Let horizontal momentum carry the jump. Never steer after the drop.
		if (TakeoffZ - LowestZ < 200.) { break; }
		if (Here.Z - LowestZ > 90.)
		{
			UE_LOG(LogTemp, Error, TEXT("RunReview: unexpected return %.1f cm above cliff landing"), Here.Z-LowestZ);
			Stage = EStage::Done;
			break;
		}
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(RunReturn),false,&Walker);
		const bool bStable = Movement->IsMovingOnGround() && Movement->CurrentFloor.IsWalkableFloor()
			&& Walker.GetVelocity().Size() < 5.
			&& !Walker.GetWorld()->OverlapBlockingTestByChannel(Here,FQuat::Identity,ECC_Pawn,
				Walker.GetCapsuleComponent()->GetCollisionShape(),Query);
		StableFrames = bStable ? StableFrames+1 : 0;
		if (StableFrames >= 58)
		{
			UE_LOG(LogTemp, Display, TEXT("RunReview: cliff drop %.1f cm, landed at %s, clear and grounded %d frames"),
				TakeoffZ-LowestZ, *Here.ToCompactString(),StableFrames);
			Capture(TEXT("RunLanded.png"), EStage::Done);
		}
		break;
	}
	case EStage::StepBack:
		// Face away from the moon and put the shadow on the open road.
		Walker.GetController()->SetControlRotation(FRotator(-49., -73., 0.));
		if (Elapsed < 1.5 || Frames < 24) { return false; }
		if (Walker.GetCharacterMovement()->MovementMode == MOVE_None) { Origin = Walker.GetActorLocation(); }
		if (FVector::Dist2D(Origin, Walker.GetActorLocation()) < 125. && Elapsed < 5.)
		{
			Walker.Move(FVector2D(-1., 0.), false, false);
			return false;
		}
		Stage = EStage::Standing;
		Frames = 0;
		break;
	case EStage::Standing:
	case EStage::Stowed:
	{
		if (Stage == EStage::Stowed && Frames == 1)
		{
			Walker.GetController<APlayerController>()->SetViewTarget(&Walker);
			if (SideView.IsValid()) { SideView->Destroy(); }
			Walker.GetController()->SetControlRotation(FRotator(-49., -73., 0.));
			Input.Draw = true;
		}
		if (Elapsed < 2.4 || Frames < 30 || !Walker.Sword->IsSheathed())
		{
			if (Elapsed < 6.) { return false; }
			UE_LOG(LogTemp, Error, TEXT("ShadowReview: sword did not settle"));
			return true;
		}
		const auto Joint = [&](FName Name)
		{
			const FRotator Facing(0., Walker.GetControlRotation().Yaw, 0.);
			return Facing.UnrotateVector(Walker.Armour->GetBoneLocation(Name) - Walker.GetActorLocation());
		};
		const FVector Left = Joint(TEXT("LeftForeArm")) - Joint(TEXT("LeftArm"));
		const FVector Right = Joint(TEXT("RightForeArm")) - Joint(TEXT("RightArm"));
		UE_LOG(LogTemp, Display, TEXT("ShadowReview: upper arms L %s R %s, grounded=%d, %.1f FPS"),
			*Left.ToString(), *Right.ToString(), int32(Walker.GetCharacterMovement()->IsMovingOnGround()), (Frames-1)/Elapsed);
		if (Stage == EStage::Standing) { Capture(TEXT("HearthShadow.png"), EStage::Drawn); }
		else { Capture(TEXT("HearthStowed.png"), EStage::Belt); }
		break;
	}
	case EStage::Drawn:
		if (Frames == 1) { Input.Draw = true; }
		if (Elapsed < 2.2 || Frames < 26) { return false; }
		if (Walker.Sword->IsSheathed()) { UE_LOG(LogTemp, Error, TEXT("ShadowReview: draw failed")); }
		Capture(TEXT("HearthDrawn.png"), EStage::Hangers);
		break;
	case EStage::Hangers:
		// Inspect both anchors while the left arm is clear of the scabbard.
		if (Frames == 1)
		{
			const FRotator Facing(0., 172., 0.);
			Walker.GetController()->SetControlRotation(Facing);
			const FVector Eye = Walker.GetActorLocation() + Facing.RotateVector(FVector(7.,-87.,19.));
			const FVector Aim = Facing.RotateVector(FVector(-28.,63.,-15.));
			SideView = Walker.GetWorld()->SpawnActor<ACameraActor>(Eye, Aim.Rotation());
			if (SideView.IsValid())
			{
				SideView->GetCameraComponent()->SetFieldOfView(50.f);
				Walker.GetController<APlayerController>()->SetViewTarget(SideView.Get());
			}
		}
		if (Elapsed < 1.25 || Frames < 24) { return false; }
		Capture(TEXT("HearthHangers.png"), EStage::Stowed);
		break;
	case EStage::Belt:
		Walker.GetController()->SetControlRotation(FRotator(-88.,172.,0.));
		if (Elapsed < 1.2 || Frames < 24) { return false; }
		Capture(TEXT("HearthBelt.png"), EStage::Done);
		break;
	case EStage::Done:
		FPlatformMisc::RequestExit(false);
		return true;
	case EStage::Village:
	case EStage::Ascent:
	case EStage::Gate:
		if (bGrassReview && Stage == EStage::Ascent && Frames == 1 && !Walker.GoToView(TEXT("Ascent")))
		{
			UE_LOG(LogTemp, Error, TEXT("GrassReview: missing Ascent camera"));
			Stage = EStage::Done;
			break;
		}
		if (Elapsed < 3. || Frames < 24) { return false; }
		Origin = Walker.GetActorLocation();
		UE_LOG(LogTemp, Display, TEXT("HearthReview: at %s, %.1f FPS"), *Origin.ToString(), (Frames - 1) / Elapsed);
		if (Stage == EStage::Village) { Capture(TEXT("Hearth.png"), EStage::TemporalA); }
		else if (Stage == EStage::Ascent) { Capture(TEXT("HearthAscent.png"), EStage::WalkAscent); }
		else { Capture(TEXT("HearthGate.png"), EStage::Masonry); }
		break;
	case EStage::Masonry:
	case EStage::Valley:
		if (Frames == 1)
		{
			const bool bClose = Stage == EStage::Masonry;
			const FVector Eye = bClose ? FVector(46500,140,13072) : FVector(46500,0,13072);
			const FRotator Aim = bClose ? FRotator(12,42,0) : FRotator(-15,179,0);
			if (bClose)
			{
				SideView = Walker.GetWorld()->SpawnActor<ACameraActor>(Eye, Aim);
				if (!SideView.IsValid())
				{
					UE_LOG(LogTemp, Error, TEXT("HearthReview: could not place the Blackspire camera"));
					Stage = EStage::Done;
					break;
				}
				Walker.GetController<APlayerController>()->SetViewTarget(SideView.Get());
			}
			else if (SideView.IsValid()) { SideView->SetActorLocationAndRotation(Eye,Aim); }
		}
		if (Elapsed < 2.5 || Frames < 30) { return false; }
		if (Stage == EStage::Masonry) { Capture(TEXT("BlackspireStone.png"), EStage::Valley); }
		else { Capture(TEXT("BlackspireVale.png"), EStage::Survey); }
		break;
	case EStage::Survey:
	{
		struct FLook { const TCHAR* File; FVector Eye; FRotator Aim; bool bGrassView = false; };
		static const FLook SurveyViews[] = {
			{TEXT("BlackspireBreach.png"), {46100,350,13080}, {12,24,0}, true},
			{TEXT("HearthWest.png"), {45600,-3200,14300}, {-22,-130,0}},
			{TEXT("HearthEast.png"), {45600,3200,14300}, {-22,130,0}},
			{TEXT("HearthBack.png"), {59000,0,15100}, {-21,0,0}},
			{TEXT("HearthNorth.png"), {25100,21800,14500}, {-28,-102,0}},
			{TEXT("HearthSouth.png"), {18200,-22800,14200}, {-27,61,0}},
			{TEXT("HearthVillageEdge.png"), {-15100,0,7400}, {-17,0,0}},
			{TEXT("HearthCastleSlope.png"), {45100,1100,16600}, {-19,-176,0}, true},
			{TEXT("HearthFarRidge.png"), {11000,-45700,16100}, {-26,66,0}, true},
		};
		if (!SideView.IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("HearthReview: lost survey camera"));
			Stage = EStage::Done;
			break;
		}
		const FLook& View = SurveyViews[ViewIndex];
		if (Frames == 1) { SideView->SetActorLocationAndRotation(View.Eye, View.Aim); }
		if (Elapsed < 2. || Frames < 80) { return false; }
		UE_LOG(LogTemp, Display, TEXT("HearthReview: %s %.1f FPS"), View.File, (Frames - 1) / Elapsed);
		do { ++ViewIndex; }
		while (bGrassReview && ViewIndex < int32(UE_ARRAY_COUNT(SurveyViews)) && !SurveyViews[ViewIndex].bGrassView);
		const EStage Next = bGrassReview ? EStage::Corpse : EStage::Footfall;
		Capture(View.File, ViewIndex == int32(UE_ARRAY_COUNT(SurveyViews)) ? Next : EStage::Survey);
		break;
	}
	case EStage::Footfall:
	{
		if (Frames == 1)
		{
			Walker.GoToView(TEXT("Village"));
			Walker.GetController<APlayerController>()->SetViewTarget(SideView.Get());
			Walker.GetController()->SetControlRotation(FRotator(0.,-90.,0.));
		}
		const FVector Feet = Walker.GetActorLocation() - FVector(0,0,90);
		if (SideView.IsValid())
		{
			SideView->SetActorLocationAndRotation(Feet+FVector(106,-22,72),FRotator(-29,174,0));
		}
		if (Elapsed < 1.65) { Walker.Move(FVector2D(1.,0.), false, false); return false; }
		bPreviousPad = Walker.bPadInput;
		Capture(TEXT("HearthFootfall.png"), EStage::Sprint);
		break;
	}
	case EStage::Sprint:
	{
		Walker.bPadInput = true;
		const FVector Feet = Walker.GetActorLocation() - FVector(0,0,90);
		if (SideView.IsValid())
		{
			SideView->SetActorLocationAndRotation(Feet+FVector(72,-28,81),FRotator(-43,166,0));
		}
		if (Elapsed < 1.15) { Walker.Move(FVector2D(1.,0.), true, false); return false; }
		Walker.bPadInput = bPreviousPad;
		Capture(TEXT("HearthSprint.png"), EStage::Return);
		break;
	}
	case EStage::TemporalA:
	case EStage::TemporalB:
		// Keep the viewpoint locked and measure between requests, including any screenshot readback.
		if (Elapsed < 1.) { return false; }
		if (Stage == EStage::TemporalA) { Capture(TEXT("HearthTemporalA.png"), EStage::TemporalB); }
		else { Capture(TEXT("HearthTemporalB.png"), EStage::WalkVillage); }
		break;
	case EStage::WalkVillage:
	case EStage::WalkAscent:
	{
		if (Elapsed < 1.25)
		{
			Walker.Move(FVector2D(1., 0.), false, false);
			return false;
		}
		const bool bVillage = Stage == EStage::WalkVillage;
		const TCHAR* View = bVillage ? TEXT("Village") : TEXT("Ascent");
		const double Distance = FVector::Dist2D(Origin, Walker.GetActorLocation());
		const bool bGrounded = Walker.GetCharacterMovement()->IsMovingOnGround();
		UE_LOG(LogTemp, Display, TEXT("HearthReview: %s walked %.0f cm, grounded=%d"), View, Distance, int32(bGrounded));
		if (Distance < 80. || !bGrounded) { UE_LOG(LogTemp, Error, TEXT("HearthReview: check collision at %s"), View); }
		if (!Walker.GoToView(bVillage ? TEXT("Ascent") : TEXT("Gate")))
		{
			if (bGrassReview)
			{
				UE_LOG(LogTemp, Error, TEXT("GrassReview: missing Gate camera"));
				Stage = EStage::Done;
				break;
			}
			Walker.GoToView(TEXT("Village"));
			return true;
		}
		Stage = bVillage ? EStage::Ascent : EStage::Gate;
		Frames = 0;
		break;
	}
	case EStage::Return:
		Walker.GetController<APlayerController>()->SetViewTarget(&Walker);
		if (SideView.IsValid()) { SideView->Destroy(); }
		Walker.Sword->ReviewTreeContact();
		Walker.GoToView(TEXT("Village"));
		UE_LOG(LogTemp, Display, TEXT("HearthReview: returned to Village"));
		if (FParse::Param(FCommandLine::Get(),TEXT("ExitAfterReview"))) { FPlatformMisc::RequestExit(false); }
		return true;
	}
	return false;
}
#endif
