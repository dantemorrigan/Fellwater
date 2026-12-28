#include "HearthReview.h"

#if !UE_BUILD_SHIPPING
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/World.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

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
		if (Elapsed < 3. || Frames < 24) { return false; }
		Origin = Walker.GetActorLocation();
		UE_LOG(LogTemp, Display, TEXT("HearthReview: at %s, %.1f FPS"), *Origin.ToString(), (Frames - 1) / Elapsed);
		if (Stage == EStage::Village) { Capture(TEXT("Hearth.png"), EStage::TemporalA); }
		else if (Stage == EStage::Ascent) { Capture(TEXT("HearthAscent.png"), EStage::WalkAscent); }
		else { Capture(TEXT("HearthGate.png"), EStage::Return); }
		break;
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
			Walker.GoToView(TEXT("Village"));
			return true;
		}
		Stage = bVillage ? EStage::Ascent : EStage::Gate;
		Frames = 0;
		break;
	}
	case EStage::Return:
		Walker.GoToView(TEXT("Village"));
		UE_LOG(LogTemp, Display, TEXT("HearthReview: returned to Village"));
		return true;
	}
	return false;
}
#endif
