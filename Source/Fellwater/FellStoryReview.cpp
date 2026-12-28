#include "FellStory.h"

#include "FellChapel.h"
#include "FellCubeMotion.h"
#include "FellStorm.h"
#include "Fellwater.h"
#include "Components/PoseableMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "UnrealClient.h"

#if !UE_BUILD_SHIPPING
#include "Components/StaticMeshComponent.h"
#include "FellFire.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"

struct FFellMeadowReview
{
	TArray<double> Frames;
	double Last = 0., GPU = 0.;
	int32 Pass = -1;
	float NextFoot = .22f;
	double ActionStart = 0.;
	int32 ActionFrames = 0;
	FBox HandTravel{ForceInit};
	TOptional<FVector> GripStart;
	double Drift = 0.;

	void MeasureSupport(AFellwaterWalker& Knight, const UPoseableMeshComponent& Hand, const FTransform& Cube, double Time)
	{
		const FTransform& Wrist = Hand.GetComponentTransform();
		if (Time >= 1.5 && Time < 3.76)
		{
			const FVector Pivot = Cube.InverseTransformPositionNoScale(Wrist.GetLocation());
			if (!GripStart) { GripStart = Pivot; }
			Drift = FMath::Max(Drift,FVector::Distance(Pivot,GripStart.GetValue()));
		}
		if (Time < 4.9) { return; }
		if (Time < 8.7)
		{
			FMinimalViewInfo View;
			Knight.CalcCamera(0,View);
			HandTravel += View.Rotation.UnrotateVector(Wrist.GetLocation()-View.Location);
		}
		else if (HandTravel.IsValid)
		{
			const FVector Span = HandTravel.GetSize();
			UE_LOG(LogTemp,Display,TEXT("HandReview: held wrist drift %.2f mm, free palm travel X %.2f Y %.2f Z %.2f cm"),
				10.*Drift,Span.X,Span.Y,Span.Z);
			HandTravel.Init();
		}
	}

	// Sample the deformed glove, independently of the contact targets in the animation.
	static void MeasureGlove(UPoseableMeshComponent& Hand, const FTransform& Cube)
	{
		auto* Mesh = Hand.GetSkeletalMeshRenderData();
		if (!Mesh || Mesh->LODRenderData.IsEmpty()) { return; }
		const auto& LOD = Mesh->LODRenderData[0];
		const auto* Weights = Hand.GetSkinWeightBuffer(0);
		if (!Weights || !Weights->GetNeedsCPUAccess() || !LOD.StaticVertexBuffers.PositionVertexBuffer.GetAllowCPUAccess()) { return; }
		TArray<FMatrix44f> Bones;
		TArray<FVector3f> Vertices;
		Hand.GetCurrentRefToLocalMatrices(Bones,0);
		Hand.ComputeSkinnedPositions(&Hand,Vertices,Bones,LOD,*Weights);
		double Gap = DBL_MAX;
		for (const FVector3f& Vertex : Vertices)
		{
			const FVector World = Hand.GetComponentTransform().TransformPosition(FVector(Vertex));
			const FVector Local = Cube.InverseTransformPosition(World);
			Gap = FMath::Min(Gap,Local.GetAbsMax()-50.);
		}
		const double Mm = 10.*Cube.GetScale3D().X;
		UE_LOG(LogTemp,Display,TEXT("Cube: grip gap %.2f mm"),Gap*Mm);
	}

	void MeasureAction(const TCHAR* Name, float Time, float Begin, float End)
	{
		if (Time < Begin) { return; }
		if (Time < End)
		{
			if (ActionFrames++ == 0) { ActionStart = FPlatformTime::Seconds(); }
		}
		else if (ActionFrames)
		{
			const double Elapsed = FPlatformTime::Seconds() - ActionStart;
			UE_LOG(LogTemp,Display,TEXT("%s with captures, %d frames in %.2f s, %.1f FPS, %.2f ms/frame"),
				Name,ActionFrames,Elapsed,ActionFrames/Elapsed,1000.*Elapsed/ActionFrames);
			ActionFrames = 0;
		}
	}

	void Feet(UPoseableMeshComponent& Armour, float Time)
	{
		if (Time < NextFoot) { return; }
		NextFoot += .1f;
		UE_LOG(LogTemp,Display,TEXT("Turn %.2f R %s L %s"),Time,
			*Armour.GetBoneLocation(TEXT("RightFoot")).ToCompactString(),
			*Armour.GetBoneLocation(TEXT("LeftFoot")).ToCompactString());
	}

	bool Measure(AFellwaterWalker& Knight, APlayerController& Pad, FVector Start, double Yaw, float Clock)
	{
		auto* Profile = IConsoleManager::Get().FindConsoleVariable(TEXT("fell.GrassOptimization"));
		if (!Profile || Clock >= 12.f) { return true; }
		const int32 Mode = Clock >= 6.f ? 1 : 0;
		const float T = Clock - 6.f*Mode;
		if (Pass != Mode)
		{
			Pass = Mode;
			Profile->Set(Mode, ECVF_SetByCode);
			Knight.GetCharacterMovement()->StopMovementImmediately();
			Knight.SetActorLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
			Knight.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		Pad.SetControlRotation(FRotator(-63,Yaw,0));
		if (T >= 3.f && T < 5.25f) { Knight.AddMovementInput(FRotator(0,Yaw,0).Vector()); }
		const double Now = FPlatformTime::Seconds();
		if ((T >= 1.1f && T < 2.88f) || (T >= 3.22f && T < 5.24f))
		{
			Frames.Add((Now-Last)*1000.);
			GPU += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		}
		else if (Frames.Num())
		{
			Frames.Sort();
			double Sum = 0.;
			for (double Frame : Frames) { Sum += Frame; }
			const int32 N = Frames.Num();
			UE_LOG(LogTemp,Display,TEXT("Meadow: profile %d %s %d frames %.2f FPS, %.2f ms GPU, %.2f ms P95, distance %.0f cm"),
				Mode,T < 3 ? TEXT("down") : TEXT("walk"),N,1000.*N/Sum,GPU/N,Frames[FMath::FloorToInt(.95*N)],
				FVector::Dist2D(Start,Knight.GetActorLocation()));
			GPU = 0.;
			Frames.Reset();
		}
		Last = Now;
		return false;
	}
};
#endif

void FFellStory::Review(APlayerController& Pad,float Dt)
{
#if !UE_BUILD_SHIPPING
	if (Age >= 4) { Wait += Dt; }
	auto Button = [&](FKey Key, bool Down)
	{
		Pad.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Key,
			Down ? IE_Pressed : IE_Released,Down ? 1.f : 0.f,true,FPlatformTime::Cycles64()));
	};
	if (Release.IsValid()) { Button(Release,false); Release = FKey(); }
	auto Tap = [&](FKey Key) { Button(Key,true); Release = Key; };
	auto Next = [&]() { ++Step; Wait = 0; };
	const bool HandReview = FParse::Param(FCommandLine::Get(),TEXT("HandReview"));
	const bool Gestures = !HandReview && FParse::Param(FCommandLine::Get(),TEXT("GestureReview"));
	const bool CubeOnly = !HandReview && FParse::Param(FCommandLine::Get(),TEXT("CubeReview"));
	// A new story starts after each map's warmup, so both legs have their own timeout.
	if (HandReview && Age > 40.f)
	{
		UE_LOG(LogTemp,Error,TEXT("HandReview: timed out in %s at step %d, cube %.2f sword %.2f torch %.2f door %.1f"),
			Storm ? TEXT("valley") : TEXT("chapel"),Step,Inspect,Steel,Flame,House ? House->Swing() : 0.f);
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (CubeOnly && House)
	{
		if (Age > .5f)
		{
			UE_LOG(LogTemp,Display,TEXT("Cube: arrived in Moonfall after automatic activation"));
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
	auto Shot = [&](const TCHAR* Name)
	{
		if (Gestures && Step < 4) { return; }
		FString FrameName(Name);
		if (CubeOnly && !FrameName.StartsWith(TEXT("Cube"))) { return; }
		if (HandReview)
		{
			if (!FrameName.StartsWith(TEXT("Hand"))) { return; }
			const auto& Sword = *Knight.Sword;
			// Sample the last completed pose. TransformPosition includes the mirrored palm scale.
			auto WristGap = [&](int32 Side)
			{
				const auto* Hand = Sword.Scabbard.Hands[Side].Get();
				const USceneComponent* Glove = Side ? Sword.Left.Get() : Sword.Right.Get();
				if (Hand && Hand->IsVisible()) { Glove = Hand; }
				if (Side && Sword.Glove && Sword.Glove->IsVisible()) { Glove = Sword.Glove.Get(); }
				const FVector Rim = Glove->GetComponentTransform().TransformPosition(FFellHarness::Cuff);
				const FVector Wrist = Knight.Armour->GetBoneLocation(Side ? TEXT("LeftHand") : TEXT("RightHand"));
				return 10.*FVector::Distance(Rim,Wrist);
			};
			UE_LOG(LogTemp,Display,TEXT("HandReview: %s cuff to wrist R %.2f L %.2f mm, charge %.2f"),
				Name,WristGap(0),WristGap(1),Sword.Fire->Charge());
		}
		else if (FParse::Param(FCommandLine::Get(),TEXT("InterfaceReview")))
		{
			if (FrameName != TEXT("StoryStrike.png") && FrameName != TEXT("StoryCube.png") && FrameName != TEXT("StoryEnd.png")) { return; }
			FrameName = TEXT("Interface") + FrameName;
		}
		const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots")/FrameName);
		FScreenshotRequest::RequestScreenshot(File,false,false,false,FIntRect(),true);
	};
	auto Place = [&](FVector Point, FVector Offset, double Floor)
	{
		FVector At = Point+Offset;
		At.Z = Floor+92;
		Knight.GetCharacterMovement()->StopMovementImmediately();
		Knight.SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
		Knight.Head.LastPosition = At;
		Pad.SetControlRotation((Point-Knight.GetPawnViewLocation()).Rotation());
	};
	auto Frame = [&](float Clock,float At,const TCHAR* Name)
	{
		if (Clock >= At && !Frames.Contains(Name)) { Frames.Add(Name); Shot(Name); }
	};
	Frame(Age,1.76f,Storm ? TEXT("StoryFieldWake.png") : TEXT("StoryHillWake.png"));
	Frame(Age,2.86f,Storm ? TEXT("StoryFieldRise.png") : TEXT("StoryHillRise.png"));
	Frame(Weather,9.2f,TEXT("StoryRain.png"));
	Frame(Age,2.16f,Storm ? TEXT("StoryFieldHand.png") : TEXT("StoryHillHand.png"));
	if (Age < 4) { return; }
	if (CubeOnly || (HandReview && Storm))
	{
		if (!MeadowReview) { MeadowReview = MakeShared<FFellMeadowReview>(); }
		MeadowReview->MeasureAction(TEXT("Cube: lift"),Inspect,FellCubeMotion::Contact,FellCubeMotion::InspectReady+.15f);
		auto* Glove = Knight.Sword->Scabbard.Hands[1].Get();
		if (HandReview && Glove) { MeadowReview->MeasureSupport(Knight,*Glove,Storm->GetCube()->GetComponentTransform(),Inspect); }
		const TCHAR* Contact = HandReview ? TEXT("HandCubeContact.png") : TEXT("CubeContact.png");
		if (Glove && Inspect >= .91f && !Frames.Contains(Contact))
		{
			MeadowReview->MeasureGlove(*Glove,Storm->GetCube()->GetComponentTransform());
		}
		Frame(Inspect,.91f,Contact);
		Frame(Inspect,2.12f,HandReview ? TEXT("HandCubeCradle.png") : TEXT("CubeCradle.png"));
		Frame(Inspect,4.02f,HandReview ? TEXT("HandCubeRelease.png") : TEXT("CubeRelease.png"));
		Frame(Inspect,4.76f,HandReview ? TEXT("HandCubeOpen.png") : TEXT("CubeHover.png"));
		if (CubeOnly)
		{
			Frame(Inspect,.58f,TEXT("CubeReach.png"));
			Frame(Inspect,1.55f,TEXT("CubeScoop.png"));
			Frame(Inspect,3.62f,TEXT("CubeBalance.png"));
			Frame(Inspect,4.27f,TEXT("CubeRise.png"));
			Frame(StarHold,.72f,TEXT("CubeGlow.png"));
			Frame(Burn,FellCubeMotion::Ignition,TEXT("CubeActive.png"));
		}
	}
	else if (HandReview)
	{
		if (!MeadowReview) { MeadowReview = MakeShared<FFellMeadowReview>(); }
		if (Flame < 0) { MeadowReview->MeasureAction(TEXT("HandReview: sword"),Steel,.18f,3.65f); }
		else { MeadowReview->MeasureAction(TEXT("HandReview: torch"),Flame,0.f,FellKindle::Lower); }
		Frame(Steel,.86f,TEXT("HandSwordContact.png"));
		Frame(Steel,2.69f,TEXT("HandSwordGrip.png"));
		if (Step == 5) { Frame(float(Knight.Sword->Fire->Charge()),.99f,TEXT("HandCast.png")); }
		Frame(Flame,1.85f,TEXT("HandWick.png"));
		Frame(Flame,3.61f,TEXT("HandReturn.png"));
	}
	else
	{
		Frame(Inspect,1.24f,TEXT("StoryLift.png"));
		Frame(Inspect,2.2f,TEXT("StoryPalm.png"));
		Frame(Inspect,2.9f,TEXT("StoryCradle.png"));
		Frame(Inspect,4.8f,TEXT("StoryRotate.png"));
		Frame(Burn,FellCubeMotion::Ignition,TEXT("StoryActive.png"));
		Frame(Burn,3.91f,TEXT("StoryPull.png"));
	}
	if (House && Steel >= .82f && Steel < 5.16f)
	{
		const FTransform Held = Steel < 3.65f ? House->SwordGrip() : Knight.Sword->Grip;
		FHitResult Obstacle;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(StoryBlade),true,&Knight);
		if (Knight.GetWorld()->LineTraceSingleByChannel(Obstacle,Held.TransformPosition({0,0,14.1}),
			Held.TransformPosition({0,0,121.1}),ECC_Visibility,Query) && !Frames.Contains(TEXT("BladeContact")))
		{
			Frames.Add(TEXT("BladeContact"));
			UE_LOG(LogTemp,Warning,TEXT("Story: pickup contact at %.3f with %s"),Steel,*GetNameSafe(Obstacle.GetComponent()));
		}
	}
	Frame(Steel,.84f,TEXT("StoryGrip.png"));
	Frame(Steel,1.56f,TEXT("StoryClear.png"));
	Frame(Steel,2.69f,TEXT("StoryGuard.png"));
	Frame(Steel,3.69f,TEXT("StoryBelt.png"));
	Frame(Flame,1.85f,TEXT("StoryKindle.png"));
	if (Gestures)
	{
		Frame(Flame,.68f,TEXT("StoryOffer.png"));
		Frame(Flame,1.29f,TEXT("StoryRoll.png"));
		Frame(Flame,2.35f,TEXT("StoryWick.png"));
		Frame(Flame,2.73f,TEXT("StoryRecoil.png"));
		Frame(Flame,3.61f,TEXT("StoryReturnPalm.png"));
	}
	if (End >= 0)
	{
		if (Step == 12 && End > 4.3f) { Shot(TEXT("StoryEnd.png")); Next(); }
		if (Step == 13 && End > 5.1f)
		{
			if (FParse::Param(FCommandLine::Get(),TEXT("ExitAfterReview"))) { FPlatformMisc::RequestExit(false); return; }
			Tap(EKeys::Gamepad_FaceButton_Bottom);
			Next();
		}
		return;
	}
	if (Storm)
	{
		if (Step == 0)
		{
			if (CubeOnly || HandReview)
			{
				Place(Storm->Target(),FVector(-230,0,0),-30);
				Weather = 8.f;
				Next();
				return;
			}
			if (!MeadowReview) { MeadowReview = MakeShared<FFellMeadowReview>(); }
			if (Wait < 1.75f)
			{
				Pad.SetControlRotation(FRotator(-87,Entry.Yaw+92.*FMath::SmoothStep(.22f,1.38f,Wait),0));
				MeadowReview->Feet(*Knight.Armour,Wait);
				Frame(Wait,.67f,TEXT("StoryTurn.png"));
				return;
			}
			if (FParse::Param(FCommandLine::Get(),TEXT("GrassReview")) &&
				!MeadowReview->Measure(Knight,Pad,Start,Entry.Yaw,Wait-1.75f)) { return; }
			Place(Storm->Target(),FVector(-230,0,0),-30);
			Next();
		}
		else if (Step == 1 && Weather > 10.7f)
		{
			Pad.SetControlRotation((Storm->Target()-Knight.GetPawnViewLocation()).Rotation());
			const double Gap = FVector::Dist2D(Storm->Target(),Knight.GetActorLocation());
			if (Gap > 96.) { Knight.Move(FVector2D(1,0),false,false); }
			else
			{
				UE_LOG(LogTemp,Display,TEXT("Story: walked to cube, %.1f cm from center"),Gap);
				Next();
			}
		}
		else if (Step == 2)
		{
			Frame(Wait,.5f,TEXT("StoryStrike.png"));
			if (Wait > 1) { Tap(EKeys::Gamepad_FaceButton_Top); Next(); }
		}
		else if (Step == 3 && Inspect > (HandReview ? 8.8f : 5.f))
		{
			const float Turn = FMath::SmoothStep(0.f,1.f,Inspect-(HandReview ? 8.8f : 5.f));
			Spin = FRotator(FMath::Lerp(-15.f,4.f,Turn),FMath::Lerp(115.f,5.f,Turn),0);
			if (Turn >= 1.f) { Next(); }
		}
		else if (Step == 4)
		{
			// Interrupt one brief look, then keep the star in view without pressing Use.
			if (CubeOnly)
			{
				const float Away = FMath::SmoothStep(.18f,.43f,Wait) - FMath::SmoothStep(.70f,1.02f,Wait);
				Spin.Yaw = 5.f + 35.f*Away;
				Frame(Wait,.59f,TEXT("CubeLookAway.png"));
			}
			if ((!CubeOnly || Wait > 1.02f) && StarHold > .26f)
			{
				Shot(CubeOnly ? TEXT("CubeStar.png") : TEXT("StoryCube.png"));
				Next();
			}
		}
		else if (Step == 5 && HandReview && Burn < 0.f)
		{
			// Resume the scripted look if mouse movement interrupted the hold.
			Spin = FRotator(4.f,5.f,0.f);
		}
		else if (Step == 5 && Burn > 2.34f) { Shot(TEXT("StoryBlack.png")); Next(); }
		return;
	}
	const FRotator Yaw(0,-20,0);
	const FVector Axis = Yaw.Vector();
	switch (Step)
	{
	case 0: Place(House->Sword(),-Axis*72,198); Next(); break;
	case 1: if (Wait > .85f) { Tap(EKeys::Gamepad_FaceButton_Top); Next(); } break;
	case 2: if (Steel > 2.35f) { Shot(TEXT("StorySword.png")); Next(); } break;
	case 3: if (Steel > 5.5f) { Place(House->Torch(),Axis*80,184); Next(); } break;
	case 4: Frame(Wait,.74f,TEXT("StoryEmber.png")); if (Wait > 1.2f) { Button(EKeys::Gamepad_LeftShoulder,true); Next(); } break;
	case 5:
		if (HandReview ? Knight.Sword->Fire->Charge() >= 1. : Wait > 1.23f)
		{
			Button(EKeys::Gamepad_LeftShoulder,false);
			Tap(EKeys::Gamepad_FaceButton_Top);
			Next();
		}
		break;
	case 6: if (Flame > FellKindle::Done+.05f) { Shot(TEXT("StoryTorch.png")); Next(); } break;
	case 7: if (Wait > .9f) { Place(House->Door(),-Axis*154,198); Next(); } break;
	case 8:
		if (Wait > .4f) { Shot(TEXT("StoryClosedDoor.png")); Next(); }
		break;
	case 9:
		if (Wait > .6f || bDoorShot)
		{
			Pad.SetControlRotation(FRotator(-23,-20,0));
			if (Gestures || !bDoorShot || Wait > .55f) { Knight.Move(FVector2D(1,0),false,false); }
			if (HandReview)
			{
				if (Frames.Contains(TEXT("HandDoorPress.png")) && House->Swing() > 4.f && !FScreenshotRequest::IsScreenshotRequested())
				{
					UE_LOG(LogTemp,Display,TEXT("HandReview: complete, door opened %.1f degrees"),House->Swing());
					FPlatformMisc::RequestExit(false);
					return;
				}
				if (House->Pushing() && House->Reach() >= .999f)
				{
					if (!Frames.Contains(TEXT("HandDoorContact.png"))) { Frame(House->Flatten(),.03f,TEXT("HandDoorContact.png")); }
					else { Frame(House->Flatten(),.93f,TEXT("HandDoorPress.png")); }
				}
				break;
			}
			if (Gestures)
			{
				Frame(House->Reach(),.60f,TEXT("StoryRaise.png"));
				Frame(House->Flatten(),.03f,TEXT("StoryTips.png"));
				Frame(House->Flatten(),.93f,TEXT("StoryFlat.png"));
				Frame(House->Swing(),28.f,TEXT("StorySwing.png"));
				Frame(House->Swing(),53.f,TEXT("StoryThrough.png"));
			}
			if (House->Swing() > 4 && !bDoorShot)
			{
				Shot(TEXT("StoryPush.png"));
				bDoorShot = true;
				Wait = 0;
			}
		}
		if (Gestures && FVector::DotProduct(Knight.GetActorLocation()-House->Door(),Axis) > 147.)
		{
			UE_LOG(LogTemp,Display,TEXT("Story: crossed threshold at %.1f degrees"),House->Swing());
			// Test the opposite side before entering the final room.
			Place(House->Door(),Yaw.RotateVector(FVector(74,118,0)),198);
			Step = 14;
			Wait = 0;
			break;
		}
		if (bScene)
		{
			UE_LOG(LogTemp,Display,TEXT("Story: passed door, angle %.1f"),House->Swing());
			Next();
		}
		break;
	case 10: if (Wait > 3.25f) { Shot(TEXT("StoryWight.png")); Next(); } break;
	case 11: if (Execution > .7) { Shot(TEXT("StoryFinish.png")); Next(); } break;
	case 12: Frame(Execution,2.66f,TEXT("StoryDrive.png"));
		Frame(Execution,2.96f,TEXT("StoryHold.png"));
		Frame(Execution,3.32f,TEXT("StoryRelease.png"));
		Frame(Wait,6.3f,TEXT("StoryStow.png")); break;
	case 14:
		Pad.SetControlRotation(FRotator(-18,160+FMath::Max(0.f,House->Swing()),0));
		if (Wait > .45f) { Knight.Move(FVector2D(1,0),false,false); }
		if (House->Swing() < 0 || Wait > 4)
		{
			UE_LOG(LogTemp,Display,TEXT("Story: reverse pressure ended at %.1f degrees"),House->Swing());
			FPlatformMisc::RequestExit(false);
		}
		break;
	}
#endif
}
