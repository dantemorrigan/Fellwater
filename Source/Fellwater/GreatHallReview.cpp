#include "FellStory.h"

#if !UE_BUILD_SHIPPING
#include "Fellwater.h"
#include "FellEpilogue.h"
#include "FellSword.h"
#include "Components/PoseableMeshComponent.h"
#include "GreatHall.h"
#include "FellSwordReview.h"
#include "InputKeyEventArgs.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FFellStory::ReviewGreatHall(APlayerController& Pad, float Dt, bool& Use)
{
	if (Age < 4.f || bTravel || FScreenshotRequest::IsScreenshotRequested()) { return; }
	const bool GateAndCrypt = FParse::Param(FCommandLine::Get(),TEXT("GateAndCrypt"));
	auto Capture = [GateAndCrypt](const TCHAR* Name)
	{
		const bool Unified = GateAndCrypt || FParse::Param(FCommandLine::Get(),TEXT("RouteReview"));
		const FString Folder = Unified ? FFellSwordReview::ScreenshotFolder() : FPaths::ProjectSavedDir()/TEXT("Screenshots/GreatHall");
		const FString Path = Folder / (FString(Name)+TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Path),false,false);
	};
	const FVector Origin = Knight.GreatHall->ToWorld(FVector::ZeroVector);
	if (Knight.bHearth && !Epilogue->GateOpen())
	{
		if (!Frames.Contains(TEXT("AtKeep")))
		{
			Frames.Add(TEXT("AtKeep"));
			Knight.ConsumeMovementInputVector();
			auto* Movement = Knight.GetCharacterMovement();
			Movement->StopMovementImmediately();
			Knight.SetActorLocation(Epilogue->GateApproach()+FVector(-42,0,92),false,nullptr,ETeleportType::TeleportPhysics);
			Movement->SetMovementMode(MOVE_Walking);
			Movement->bForceNextFloorCheck = true;
			Knight.ResetFooting();
			Wait = 0.f;
		}
		Wait += Dt;
		const float GateTime = Epilogue->OpeningTime();
		Pad.SetControlRotation(FRotator::ZeroRotator);
		// Interrupt the push once after the bar lifts. The angle must stay
		// fixed until forward input is restored, even when both hands drop.
		if (GateAndCrypt && GateTime >= 1.24f && !Frames.Contains(TEXT("PausePush")))
		{
			Frames.Add(TEXT("PausePush"));
			Wait = 0.f;
			UE_LOG(LogTemp,Display,TEXT("GreatHallReview: released pressure t=%.3f"),GateTime);
		}
		const bool Resume = Frames.Contains(TEXT("PausePush"));
		if (Wait > (Resume ? .48f : 1.45f))
		{
			if (Resume && !Frames.Contains(TEXT("ResumePush")))
			{
				Frames.Add(TEXT("ResumePush"));
				UE_LOG(LogTemp,Display,TEXT("GreatHallReview: restoring pressure t=%.3f reach=%.3f"),GateTime,Epilogue->GateReach());
			}
			Knight.Move(FVector2D(1,0),false,false);
		}
		auto CheckHands = [&](float Time, const TCHAR* Name)
		{
			if (GateTime < Time || Frames.Contains(Name)) { return; }
			Frames.Add(Name);
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const auto* Glove = Knight.Sword->Scabbard.Hands[Index].Get();
				if (!Glove) { continue; }
				const FTransform& Wood = Epilogue->GateContact(Index == 1);
				const FVector Palm = Glove->GetComponentLocation();
				FVector2D Pixel = FVector2D::ZeroVector;
				const bool Projected = Pad.ProjectWorldLocationToScreen(Palm,Pixel);
				UE_LOG(LogTemp,Display,TEXT("GreatHallReview: %s %.3fs %s reach=%.3f woodX=%.2f cm projected=%d visible=%d px=%.1f %.1f"),
					Name,GateTime,Index ? TEXT("L") : TEXT("R"),Epilogue->GateReach(),
					Wood.InverseTransformPosition(Palm).X,int32(Projected),int32(Glove->IsVisible()),Pixel.X,Pixel.Y);
			}
			Capture(Name);
		};
		CheckHands(.49f,TEXT("GatePush"));
		CheckHands(1.92f,TEXT("Pressure"));
		CheckHands(2.49f,TEXT("GateSwing"));
		if (Wait > 18.f)
		{
			UE_LOG(LogTemp,Error,TEXT("GreatHallReview: gate stalled at %s, reach %.2f, t=%.2f"),
				*Knight.GetActorLocation().ToCompactString(),Epilogue->GateReach(),GateTime);
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
	if (Step == 0 && !Frames.Contains(TEXT("PassedGate")))
	{
		Frames.Add(TEXT("PassedGate"));
		Wait = 0.f;
	}

	struct FStop
	{
		FVector2D Goal;
		FVector Look;
		const TCHAR* Frame = nullptr;
	};
	static const TArray<FStop> Route = []
	{
		TArray<FStop> Points = {
			{{320,0},{4400,0,800},TEXT("Threshold")},
			{{1100,315},{2790,-660,1150},TEXT("Arcade")},
			{{1860,240},{0,0,480},TEXT("West")},
			{{2750,130},{3150,-450,1610},TEXT("Breach")},
			{{3150,0},{3600,0,24},TEXT("Seal")},
			{{3750,0},{4990,1200,401},TEXT("Ascent")},
			{{4710,0},{6410,0,463},TEXT("Crown")},
			{{6060,0},{6400,0,325},TEXT("King")},
			{{6210,-190},{6450,-265,249}},
			{{6342,-182},{6450,-265,238},TEXT("Lever")},
			{{6342,-182},{6450,-265,238},TEXT("Turn")},
			{{5860,-184},{3600,0,0},TEXT("Opening")},
			{{4500,185},{3600,0,-60},TEXT("Descent")},
			{{3910,197},{3600,240,-115}},
			{{3600,237},{3370,137,-101},TEXT("Well")}
		};
		for (int32 I=1; I<=24; ++I)
		{
			const double A = I*UE_DOUBLE_PI/12.;
			const FVector2D P(3600.-237.*FMath::Sin(A),237.*FMath::Cos(A));
			Points.Add(FStop{P,{P.X-214.*FMath::Cos(A),P.Y-214.*FMath::Sin(A),-35.*I-36.},
				I==11 ? TEXT("Spiral") : nullptr});
		}
		Points.Add(FStop{{3160,233},{1800,0,-650},TEXT("Gallery")});
		Points.Add(FStop{{2590,109},{2415,-192,-791},TEXT("Bones")});
		Points.Add(FStop{{1700,0},{385,-35,-604},TEXT("Catacombs")});
		Points.Add(FStop{{981,0},{385,-35,-630},TEXT("Gate")});
		Points.Add(FStop{{610,-35},{385,-35,-630},TEXT("Portal")});
		return Points;
	}();

	Wait += Dt;
	const bool LeverOnly = FParse::Param(FCommandLine::Get(),TEXT("LeverOnly"));
	if (Step==0 && Knight.GetCharacterMovement()->MovementMode==MOVE_None)
	{
		Knight.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	// Starting in the hall lets a lighting check use the lever checkpoint
	// without repeating the exterior gate or the full throne approach.
	const bool FromLever = LeverOnly || (GateAndCrypt && Knight.GetWorld()->URL.HasOption(TEXT("InsideKeep")));
	if (FromLever && Step==0)
	{
		Step = Route.IndexOfByPredicate([](const FStop& Stop){ return Stop.Frame && FName(Stop.Frame)==TEXT("Lever"); });
		Knight.SetActorLocation(Origin+FVector(6342,-182,204.2),false,nullptr,ETeleportType::TeleportPhysics);
		Knight.ResetFooting();
		Wait = 0.f;
		return;
	}
	const FVector Here = Knight.GetActorLocation()-Origin;
	if (Step == Route.Num() && Wait <= 12.f)
	{
		// One press, then wait outside the aperture. No further interaction
		// is sent. The player must cross the lit threshold under normal input.
		const float T = Knight.GreatHall->PortalTime();
		Pad.SetControlRotation(FRotator(13.,180.,0.));
		if (T > 1.82f && !Frames.Contains(TEXT("Runes")))
		{
			Frames.Add(TEXT("Runes"));
			Capture(TEXT("Runes"));
		}
		if (!Knight.GreatHall->PortalReady()) { return; }
		if (T > 4.35f && !Frames.Contains(TEXT("Opened")))
		{
			Frames.Add(TEXT("Opened"));
			Capture(TEXT("Opened"));
		}
		if (T > 5.1f) { Knight.Move(FVector2D(1,0),false,false); }
		return;
	}
	if (Release.IsValid())
	{
		Pad.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Release,IE_Released,0.f,false,FPlatformTime::Cycles64()));
		Release = FKey();
	}
	if (Wait > 12.f || !Route.IsValidIndex(Step))
	{
		UE_LOG(LogTemp,Error,TEXT("GreatHallReview: stalled at %d, %s"),Step,*Here.ToCompactString());
		FPlatformMisc::RequestExit(false);
		return;
	}
	const FStop& StopAt = Route[Step];
	if (StopAt.Frame && FName(StopAt.Frame)==TEXT("Turn"))
	{
		const float T = Knight.GreatHall->OpeningTime();
		if (T < 0.f) { return; }
		if (LeverOnly && T >= FGreatHall::LeverTime*.5f && !Frames.Contains(TEXT("Turn")))
		{
			Frames.Add(TEXT("Turn"));
			Capture(TEXT("Turn"));
			return;
		}
		if (T < FGreatHall::LeverTime) { return; }
		if (LeverOnly)
		{
			if (!Frames.Contains(TEXT("Seat")))
			{
				Frames.Add(TEXT("Seat"));
				Capture(TEXT("Seat"));
				return;
			}
			if (!Knight.GreatHall->IsOpen()) { return; }
			UE_LOG(LogTemp,Display,TEXT("GreatHallReview: opened at %s view %s"),*Here.ToCompactString(),
				*Pad.GetControlRotation().ToCompactString());
			FPlatformMisc::RequestExit(false);
			return;
		}
		Wait = 0.f;
		++Step;
		return;
	}
	const FRotator View = (Origin+StopAt.Look-Knight.GetPawnViewLocation()).Rotation();
	Pad.SetControlRotation(View);
	const FVector2D Delta = StopAt.Goal-FVector2D(Here);
	if (Delta.Size()>21.)
	{
		const double Effort = StopAt.Frame ? FMath::Clamp(Delta.Size()/69.,.26,1.) : 1.;
		Knight.Move(Delta.GetSafeNormal().GetRotated(-View.Yaw)*Effort,false,false);
		return;
	}
	const auto* Movement = Knight.GetCharacterMovement();
	if (StopAt.Frame)
	{
		if (!Movement->IsMovingOnGround() || Movement->Velocity.Size2D()>2.) { return; }
		const FName Name(StopAt.Frame);
		if (!Frames.Contains(Name))
		{
			Frames.Add(Name);
			if (Name==TEXT("Ascent"))
			{
				const FCollisionQueryParams Query(SCENE_QUERY_STAT(HallCollapse),false,&Knight);
				for (const double Y : {-1170.,1170.})
				{
					FHitResult Hit;
					const bool Blocked = Knight.GetWorld()->SweepSingleByChannel(Hit,Origin+FVector(4150,Y,120),Origin+FVector(5400,Y,676),
						FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(31.f),Query);
					UE_LOG(LogTemp,Display,TEXT("GreatHallReview: ascent Y=%.0f blocked=%d at %s"),
						Y,int32(Blocked),*Hit.ImpactPoint.ToCompactString());
				}
			}
			Wait = 0.f;
			return;
		}
		if (Wait < (Name==TEXT("Threshold") ? 1.9f : .65f)) { return; }
		if (Name==TEXT("Lever") && Knight.GreatHall->Prompt().IsEmpty()) { return; }
		if (Name==TEXT("Descent") && !Knight.GreatHall->IsOpen()) { return; }
		if (Name==TEXT("Portal") && !Knight.GreatHall->PortalSeen()) { return; }
		const double Z = Here.Z-Knight.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		UE_LOG(LogTemp,Display,TEXT("GreatHallReview: %s feet %.1f %.1f %.1f mechanism %.2fs frame %.2fms"),
			StopAt.Frame,Here.X,Here.Y,Z,Knight.GreatHall->OpeningTime(),Dt*1000.f);
		if (GateAndCrypt && Name==TEXT("Catacombs"))
		{
			FPlatformMisc::RequestExit(false);
			return;
		}
		if ((!GateAndCrypt && (Name==TEXT("Threshold") || Name==TEXT("Well"))) || Name==TEXT("Spiral") ||
			Name==TEXT("Gallery") || Name==TEXT("Bones") || Name==TEXT("Portal") || (LeverOnly && Name==TEXT("Lever")))
		{
			Capture(StopAt.Frame);
		}
		if (Name == TEXT("Gallery") || Name == TEXT("Bones") || Name == TEXT("Catacombs"))
		{
			const bool Down = Name == TEXT("Gallery") || Name == TEXT("Catacombs");
			if (Name == TEXT("Catacombs")) { Release = EKeys::Q; }
			Pad.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::Q,
				Down ? IE_Pressed : IE_Released,Down ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
		}
		Use = Name==TEXT("Lever") || Name==TEXT("Portal");
	}
	Wait = 0.f;
	++Step;
}
#endif
