#include "FellStory.h"

#include "FellChapel.h"
#include "FellEpilogue.h"
#include "FellForest.h"
#include "FellSedan.h"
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
#include "Containers/Ticker.h"
#include "Misc/App.h"
#include "FellFire.h"
#include "FellBayReview.h"
#include "HearthReview.h"
#include "GreatHall.h"
#include "FellMenuReview.h"
#include "FellLevel.h"
#include "FellSettings.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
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
		const double Finish = FParse::Param(FCommandLine::Get(),TEXT("PolishReview")) ? 5.65 : 8.7;
		if (Time < Finish)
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
// Record the same slow pan with the player's settings, then without
// interpolation, instance occlusion and finally with native TAA. No saves.
bool FFellStory::ReviewVillage(APlayerController& Pad)
{
	if (!Knight.Settings || GIsEditor) { return false; }
	if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
	constexpr int32 Period = 52;
	const int32 Pass = VillageFrame/Period;
	const int32 Tick = VillageFrame++%Period;
	const FName Tag(TEXT("Fellwater.VillageReview"));
	auto& Console = IConsoleManager::Get();
	if (Tick == 0 && Pass > 0)
	{
		Knight.Settings->SetPlaying(false);
		if (Pass == 2)
		{
			if (auto* Cull = Console.FindConsoleVariable(TEXT("r.InstanceCulling.OcclusionCull")))
			{
				Cull->Set(0,ECVF_SetByTemp,Tag);
			}
		}
		if (Pass == 3)
		{
			Console.UnsetAllConsoleVariablesWithTag(Tag,ECVF_SetByTemp);
			auto Native = *Knight.Settings;
			Native.Rows[FFellSettings::Upscaler].Value = 0;
			Native.Rows[FFellSettings::RenderScale].Value = 10;
			Native.Rows[FFellSettings::AntiAliasing].Value = 2;
			Native.ApplyVideo();
		}
		if (Pass == 4)
		{
			Knight.Settings->ApplyVideo();
			Knight.Settings->SetPlaying(true);
			return false;
		}
	}
	if (Tick == 28)
	{
		for (const TCHAR* Key : { TEXT("r.AntiAliasingMethod"), TEXT("r.NGX.DLSS.Enable"), TEXT("r.ScreenPercentage"),
			TEXT("r.FidelityFX.FI.Enabled"), TEXT("r.InstanceCulling.OcclusionCull"), TEXT("r.Shadow.Virtual.Enable"),
			TEXT("r.Nanite"), TEXT("r.RayTracing.Shadows"), TEXT("r.MipMapLODBias"), TEXT("r.EyeAdaptationQuality") })
		{
			if (auto* Value = Console.FindConsoleVariable(Key))
			{
				UE_LOG(LogTemp,Display,TEXT("VillageReview %d %s %s"),Pass,Key,*Value->GetString());
			}
		}
	}
	const double Yaw = 7. * (FMath::SmoothStep(31.,39.,double(Tick))-FMath::SmoothStep(39.,47.,double(Tick)));
	Pad.SetControlRotation(Entry+FRotator(0.,Yaw,0.));
	if ((Pass == 0 && Tick < 4) || Tick >= 28)
	{
		const FString File = FPaths::ProjectSavedDir()/FString::Printf(TEXT("Screenshots/VillageReview/P%d_%02d.png"),Pass,Tick);
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File),false,false);
	}
	return true;
}
#endif

void FFellStory::Review(APlayerController& Pad,float Dt,bool& Use)
{
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(),TEXT("NightTrailReview")))
	{
		ReviewNightTrail(Pad,Dt,Use);
		return;
	}
	const bool HallReview = FParse::Param(FCommandLine::Get(),TEXT("GreatHallReview"));
	if (Knight.GreatHall && (HallReview || Frames.Contains(TEXT("PassedGate"))))
	{
		ReviewGreatHall(Pad,Dt,Use);
		return;
	}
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
	const bool EdgeReview = FParse::Param(FCommandLine::Get(),TEXT("BoundaryReview"));
	const bool Prologue = FParse::Param(FCommandLine::Get(),TEXT("PrologueReview"));
	const bool Polish = FParse::Param(FCommandLine::Get(),TEXT("PolishReview")) || (Prologue && Knight.bHearth);
	const bool Closeups = Polish && (Prologue || FParse::Param(FCommandLine::Get(),TEXT("Closeups")));
	const bool DoorReview = Closeups && FParse::Param(FCommandLine::Get(),TEXT("DoorReview"));
	const bool Threshold = DoorReview && FParse::Param(FCommandLine::Get(),TEXT("ThresholdReview"));
	const bool Canopy = Threshold && FParse::Param(FCommandLine::Get(),TEXT("CanopyReview"));
	const bool Playtest = Polish || FParse::Param(FCommandLine::Get(),TEXT("PlaytestReview"));
	const bool Journey = Playtest || FParse::Param(FCommandLine::Get(),TEXT("JourneyReview"));
	const bool Handoff = Journey && FParse::Param(FCommandLine::Get(),TEXT("HandoffReview"));
	const bool Exchange = Playtest || Handoff || (Journey && FParse::Param(FCommandLine::Get(),TEXT("ExchangeReview")));
	const bool Cabin = Exchange || (Journey && FParse::Param(FCommandLine::Get(),TEXT("CabinReview")));
	const bool Mirrors = Cabin || (Journey && FParse::Param(FCommandLine::Get(),TEXT("MirrorReview")));
	const bool Bay = Mirrors || (Journey && FParse::Param(FCommandLine::Get(),TEXT("BayReview")));
	const bool Control = Mirrors || (Bay && FParse::Param(FCommandLine::Get(),TEXT("BayControl")));
	const bool TrailReview = Exchange || (Journey && FParse::Param(FCommandLine::Get(),TEXT("TrailReview")));
	const bool DriverHands = Cabin && TrailReview;
	const bool CheckMix = DriverHands && FParse::Param(FCommandLine::Get(),TEXT("JourneyMix"));
	const bool ApproachReview = TrailReview && FParse::Param(FCommandLine::Get(),TEXT("ApproachReview"));
	const bool TurnOnly = Handoff || ((ApproachReview || Exchange) && FParse::Param(FCommandLine::Get(),TEXT("TurnOnly")));
	const bool ChangesOnly = Journey && FParse::Param(FCommandLine::Get(),TEXT("JourneyChanges"));
	const bool Gestures = !HandReview && FParse::Param(FCommandLine::Get(),TEXT("GestureReview"));
	const bool CubeOnly = !HandReview && FParse::Param(FCommandLine::Get(),TEXT("CubeReview"));
	// Each map starts its own clock after warmup.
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
	auto Shot = [&](const TCHAR* Name, const TCHAR* DetailMesh = nullptr)
	{
		if (Gestures && Step < 4) { return; }
		FString FrameName(Name);
		if (Handoff)
		{
			static const TSet<FName> Samples = {TEXT("Offer.png"), TEXT("CubeApproach.png"), TEXT("CubeGrip.png"),
				TEXT("CubeLift.png"), TEXT("TurnPalm.png"), TEXT("Cradle.png")};
			if (!Forest || !Samples.Contains(FName(Name))) { return; }
			FrameName = TEXT("Handoff/") + FrameName;
			UE_LOG(LogTemp,Display,TEXT("Handoff: %s at clip %.3f s"),Name,Forest->TakeTime(Dt));
		}
		else if (FParse::Param(FCommandLine::Get(),TEXT("RouteReview")))
		{
			static const TSet<FName> Samples = {TEXT("StoryGrip.png"), TEXT("StoryBelt.png"), TEXT("StoryKindle.png"),
				TEXT("StoryRaise.png"), TEXT("StoryFlat.png"), TEXT("StorySwing.png")};
			if (!Samples.Contains(FName(Name))) { return; }
			FrameName = TEXT("Route35/") + FrameName;
		}
		else if (HallReview) { FrameName = TEXT("GreatHall/") + FrameName; }
		else if (Canopy) { FrameName = TEXT("OakReview/") + FrameName; }
		else if (Threshold) { FrameName = TEXT("Threshold/") + FrameName; }
		else if (DoorReview) { FrameName = TEXT("DoorReview/") + FrameName; }
		else if (EdgeReview) { FrameName = TEXT("Boundary/") + FrameName; }
		else if (Prologue) { FrameName = TEXT("Prologue/") + FrameName; }
		else if (Journey)
		{
			if (!Polish && FrameName.StartsWith(TEXT("Story")) && FrameName != TEXT("StoryStrike.png") &&
				FrameName != TEXT("StoryCube.png") && FrameName != TEXT("StoryTorch.png") &&
				FrameName != TEXT("StoryFinish.png") && FrameName != TEXT("StoryEnd.png")) { return; }
			const TCHAR* Folder = Closeups ? TEXT("Polish/Closeups/") : Polish ? TEXT("Polish/") : Playtest ? TEXT("Playtest/") : Exchange && TurnOnly ? TEXT("PalmReview/") : Exchange ? TEXT("ExchangeReview/") : DriverHands ? TEXT("DriverHands/") : Cabin ? TEXT("CabinReview/") : Mirrors ? TEXT("MirrorReview/") :
				Control ? TEXT("BayControl/") : Bay ? TEXT("BayReview/") : TurnOnly ? TEXT("TurnOnly/") : ApproachReview ? TEXT("ApproachReview/") : TrailReview ? TEXT("TrailReview/") : ChangesOnly ? TEXT("JourneyChanges/") : TEXT("Journey/");
			FrameName = FString(Folder)+FrameName;
		}
		if (CubeOnly && !FrameName.StartsWith(TEXT("Cube"))) { return; }
		if (HandReview || (DoorReview && ((House && House->Reach() > 0.f) || (Epilogue && Epilogue->GateReach() > 0.f))))
		{
			if (HandReview && !FrameName.StartsWith(TEXT("Hand"))) { return; }
			const auto& Sword = *Knight.Sword;
			// Sample the last completed pose. TransformPosition includes the mirrored palm scale.
			auto WristGap = [&](int32 Side)
			{
				const auto* Hand = Sword.Scabbard.Hands[Side].Get();
				const USceneComponent* Glove = Side ? Sword.Left.Get() : Sword.Right.Get();
				if (Hand && Hand->IsVisible()) { Glove = Hand; }
				if (Side && Sword.Glove && Sword.Glove->IsVisible()) { Glove = Sword.Glove.Get(); }
				if (DoorReview)
				{
					const FTransform Board = House ? House->HandContact(Side ? -1. : 1.) : Epilogue->GateContact(Side != 0);
					const FTransform& Pose = Glove->GetComponentTransform();
					const FVector Back = Pose.TransformVector(FVector::RightVector).GetSafeNormal();
					if (Threshold && Epilogue)
					{
						const FVector Gap = Board.InverseTransformPosition(Pose.GetLocation());
						UE_LOG(LogTemp,Display,TEXT("Threshold,%s,%s,%.3f,%.3f,%.2f,%.2f,%.2f,%.3f"),
							Name,Side ? TEXT("L") : TEXT("R"),Epilogue->GateReach(),Epilogue->OpeningTime(),
							Gap.X,Gap.Y,Gap.Z,Back.Dot(Board.GetUnitAxis(EAxis::X)));
					}
					UE_LOG(LogTemp,Display,TEXT("DoorReview %s %s back.X=%.3f origin.X=%.2f cm"),
						Name,Side ? TEXT("left") : TEXT("right"),Back.Dot(Board.GetUnitAxis(EAxis::X)),
						Board.InverseTransformPosition(Pose.GetLocation()).X);
				}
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
		// Crop the native frame around the last completed pose. Moving the
		// camera to inspect the hand would also move the eye-relative props.
		FIntRect Crop{};
		if (DetailMesh && Sedan)
		{
			const auto* Mesh = Sedan->Find(DetailMesh);
			FVector2D Centre;
			if (Mesh && Mesh->IsVisible() && Pad.ProjectWorldLocationToScreen(Mesh->Bounds.Origin,Centre))
			{
				int32 W, H;
				Pad.GetViewportSize(W,H);
				const int32 Size = FMath::Min(W,2*H/3);
				const int32 X = FMath::Clamp(FMath::RoundToInt32(Centre.X)-Size/2,0,W-Size);
				const int32 Y = FMath::Clamp(FMath::RoundToInt32(Centre.Y)-Size/2,0,H-Size);
				Crop = FIntRect(X,Y,X+Size,Y+Size);
			}
			else { UE_LOG(LogTemp,Warning,TEXT("DriverHands: cannot frame %s for %s"),DetailMesh,Name); }
		}
		const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots")/FrameName);
		FScreenshotRequest::RequestScreenshot(File,false,false,false,Crop,true);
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
	auto Frame = [&](float Clock,float At,const TCHAR* Name, const TCHAR* DetailMesh = nullptr)
	{
		if (Clock >= At && !Frames.Contains(Name)) { Frames.Add(Name); Shot(Name,DetailMesh); }
	};
	const float Limit = Threshold ? 50.f : Prologue ? (Sedan ? 38.f : Knight.bHearth ? 19.f : 80.f) : (Sedan ? 182.f : Knight.bHearth ? 30.f : 85.f);
	if (Age > (EdgeReview ? 22.f : Limit))
	{
		UE_LOG(LogTemp,Error,TEXT("Journey: timeout %s step %d at %s"),*Knight.GetWorld()->GetMapName(),
			Step,*Knight.GetActorLocation().ToCompactString());
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (Knight.bGreatHall)
	{
		// Long journey checks use checkpoints. GreatHallReview walks the route.
		if (Step == 0 && Wait > 1.f)
		{
			Shot(TEXT("StoryHall.png"));
			Place(FGreatHall::Pivot,FVector(-4,72,0),112.);
			Knight.ResetFooting();
			Knight.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			Next();
		}
		else if (Step == 1 && Wait > 1.f)
		{
			Shot(TEXT("StoryLever.png"));
			Use = true;
			Next();
		}
		else if (Step == 2 && Knight.GreatHall->IsOpen())
		{
			Place(FGreatHall::Portal,FVector(220,0,0),-840.);
			Knight.ResetFooting();
			Knight.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			Next();
		}
		else if (Step == 3 && Knight.GreatHall->PortalSeen() && Wait > 1.3f)
		{
			Shot(TEXT("StoryPortal.png"));
			Use = true;
			Next();
		}
		else if (Step == 4 && Knight.GreatHall->PortalReady())
		{
			Pad.SetControlRotation(FRotator(0,180.,0));
			Knight.Move(FVector2D(1,0),false,false);
		}
		else if (End >= 0)
		{
			Frame(End,2.4f,TEXT("Cut.png"));
			Frame(End,4.3f,TEXT("StoryEnd.png"));
			if (Step == 4 && End > 5.1f)
			{
				if (Playtest || (!Bay && FParse::Param(FCommandLine::Get(),TEXT("ExitAfterReview")))) { FPlatformMisc::RequestExit(false); return; }
				Tap(EKeys::Gamepad_FaceButton_Bottom);
				Next();
			}
		}
		return;
	}
	if (Threshold && House)
	{
		if (Age > .7f) { Travel(FName(FellLevel::Hearth)); }
		return;
	}
	if (Threshold && Storm)
	{
		Frame(Burn,2.55f,TEXT("Focus.png"));
		Frame(Burn,3.65f,TEXT("Pull.png"));
		Frame(Burn,4.10f,TEXT("DrawnIn.png"));
		Frame(Burn,4.38f,TEXT("Face.png"));
		Frame(Burn,4.63f,TEXT("Inside.png"));
	}
	if (DoorReview && Sedan)
	{
		if (!Forest)
		{
			if (Age < 5.6f)
			{
				Sedan->ReviewLook(Age < 2.9f ? 125. : 103.,Age < 2.9f ? -15. : -46.);
				Frame(Age,2.65f,TEXT("Passenger.png"));
				Frame(Age,4.85f,TEXT("Sleeve.png"));
			}
			else if (Step == 0) { Sedan->ReviewLook(0.); Sedan->ReviewStation(90.); Next(); }
			else if (Step == 1 && Wait > .8f && Sedan->Parked()) { Tap(EKeys::E); Next(); }
			return;
		}
		if (Step == 2)
		{
			Knight.SetActorLocation(FVector(350,0,Knight.GetActorLocation().Z+25.),false,nullptr,ETeleportType::TeleportPhysics);
			Knight.Head.LastPosition = Knight.GetActorLocation();
			Next();
		}
		Pad.SetControlRotation((FVector(680,0,385)-Knight.GetPawnViewLocation()).Rotation());
		Frame(Wait,1.6f,TEXT("Arch.png"));
		if (Wait > 2.f) { Travel(FName(FellLevel::Chapel)); }
		return;
	}
	if ((Closeups || Prologue || EdgeReview) && Sedan && !Forest)
	{
		if (Step == 0) { Sedan->ReviewStation(90.); Next(); }
		if (Step == 1 && Age > .75f && Sedan->Parked()) { Tap(EKeys::E); Step = 8; Wait = 0.f; }
		return;
	}
	if (EdgeReview && Forest)
	{
		// Walk down the open road at the parking checkpoint, keeping the same
		// input held after recovery. Reverse it once to confirm free movement.
		if (Step == 8)
		{
			Place(FVector(-960,-2100,145),FVector::ZeroVector,47.);
			Knight.ResetFooting();
			Knight.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			Pad.SetControlRotation(FRotator(-9.,-90.,0.));
			Next();
		}
		const FVector Here = Knight.GetActorLocation();
		if (Step == 9)
		{
			if (Wait >= .45f && Wait-Dt < .45f) { Tap(EKeys::E); }
			Frame(Wait,1.98f,TEXT("Road.png"));
			if (Wait >= 2.14f) { Button(EKeys::W,true); Next(); }
		}
		else if (Step == 10)
		{
			if (Knight.Boundary.Returning()) { Frame(Wait,0.f,TEXT("LeavingRoad.png")); }
			else if (Frames.Contains(TEXT("LeavingRoad.png")))
			{
				Start = Here;
				Next();
			}
		}
		else if (Step == 11 && Wait > 1.25f)
		{
			Frame(Wait,1.f,TEXT("Returned.png"));
			const double Drift = FVector::Dist2D(Here,Start);
			UE_LOG(LogTemp,Display,TEXT("Boundary: returned to %s, held drift %.2f cm, light=%d, crows=%.2f"),
				*Here.ToCompactString(),Drift,int32(Forest->IsFlashlightOn()),Forest->CrowTime());
			if (Drift > 8. || Here.Y < -2310. || Forest->CrowTime() >= 0.f || !CanMove()) { UE_LOG(LogTemp,Error,TEXT("Boundary: road recovery failed")); }
			Button(EKeys::W,false);
			Button(EKeys::S,true);
			Next();
		}
		else if (Step == 12 && Wait > .64f)
		{
			Button(EKeys::S,false);
			UE_LOG(LogTemp,Display,TEXT("Boundary: walked back %.2f cm"),Here.Y-Start.Y);
			if (Here.Y-Start.Y < 30.) { UE_LOG(LogTemp,Error,TEXT("Boundary: could not walk back")); }
			Travel(FName(FellLevel::Hearth));
		}
		return;
	}
	if (EdgeReview && Knight.bHearth)
	{
		auto* Movement = Knight.GetCharacterMovement();
		const FVector Here = Knight.GetActorLocation();
		if (Step == 0)
		{
			if (!FHearthReview::PlaceAtCliff(Knight,Start))
			{
				UE_LOG(LogTemp,Error,TEXT("Boundary: no clear approach to the cliff"));
				FPlatformMisc::RequestExit(false);
			}
			Next();
		}
		else if (Step == 1)
		{
			Frame(Wait,.66f,TEXT("Shoulder.png"));
			if (Wait >= .9f) { Button(EKeys::LeftShift,true); Button(EKeys::W,true); Next(); }
		}
		else if (Step == 2 && FVector::Dist2D(Here,Start) >= 530. && Movement->IsMovingOnGround())
		{
			Tap(EKeys::SpaceBar);
			Next();
		}
		else if (Step == 3 && Movement->IsFalling())
		{
			Button(EKeys::W,false);
			Button(EKeys::LeftShift,false);
			Next();
		}
		else if (Step == 4)
		{
			Frame(Wait,.27f,TEXT("OverLip.png"));
			if (Knight.Boundary.Returning()) { UE_LOG(LogTemp,Error,TEXT("Boundary: interrupted valid jump")); }
			if (Wait > .45f && Movement->IsMovingOnGround() && Knight.CanRecover())
			{
				UE_LOG(LogTemp,Display,TEXT("Boundary: landing at %s, descent %.2f cm"),*Here.ToCompactString(),Start.Z-Here.Z);
				Next();
			}
		}
		else if (Step == 5)
		{
			Frame(Wait,.52f,TEXT("LowerShelf.png"));
			if (Wait > .87f)
			{
				// Inject a fall through terrain separately from the valid jump.
				Knight.SetActorLocation(Here-FVector(0,0,1250),false,nullptr,ETeleportType::TeleportPhysics);
				Movement->SetMovementMode(MOVE_Falling);
				Movement->Velocity = FVector(0,0,-860);
				Next();
			}
		}
		else if (Step == 6 && Wait > 1.f)
		{
			const bool Safe = CanMove() && Movement->IsMovingOnGround() && Knight.HasFirmGround(Here);
			UE_LOG(LogTemp,Display,TEXT("Boundary: recovered from below terrain at %s, safe=%d, open view=%d"),
				*Here.ToCompactString(),int32(Safe),int32(Knight.HasOpenView(Here)));
			if (!Safe) { UE_LOG(LogTemp,Error,TEXT("Boundary: no firm ground after recovery")); }
			Frame(Wait,1.f,TEXT("SafeFooting.png"));
			Next();
		}
		else if (Step == 7 && Wait > .42f) { FPlatformMisc::RequestExit(false); }
		return;
	}
	if (Prologue && Forest)
	{
		// Use the same input path as play, including a pause mid-press. Skip the
		// drive and long walk, keeping the changes in light and the bend trigger.
		if (Step == 8) { Next(); }
		if (Age < 4.f) { return; }
		if (!FApp::HasFocus()) { Wait = FMath::Max(0.f, Wait-Dt); return; }
		auto Cross = [&](float T) { return Wait >= T && Wait-Dt < T; };
		auto Press = [&](FKey Key, float At, float Duration)
		{
			if (Cross(At)) { Button(Key,true); }
			if (Cross(At+Duration)) { Button(Key,false); }
		};
		auto CheckLamp = [&](float At,const TCHAR* Name,bool InHand,bool Lit)
		{
			if (!Cross(At)) { return; }
			const float Power = Forest->LightPower();
			UE_LOG(LogTemp,Display,TEXT("Prologue: %s held=%d light=%.3f control=%d prompt=%s"),Name,
				int32(Forest->HasFlashlight()),Power,int32(Forest->CanControlLight()),*Forest->Prompt().ToString());
			if (Forest->HasFlashlight() != InHand || Forest->IsFlashlightOn() != Lit || FMath::Abs(Power-float(Lit)) > .01f)
			{
				UE_LOG(LogTemp,Error,TEXT("Prologue: unexpected flashlight state at %.3f s"),Wait);
			}
			Frame(Wait,At,Name);
		};
		Frame(Wait,1.1f,TEXT("FootControls.png"));
		if (Wait >= 1.25f && Wait < 1.98f)
		{
			Pad.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::Gamepad_RightX,
				Wait < 1.79f ? .56f : 0.f,Dt,1,FPlatformTime::Cycles64()));
		}
		Frame(Wait,1.39f,TEXT("StickControls.png"));
		Frame(Wait,1.87f,TEXT("MoveOnly.png"));
		Press(EKeys::W,2.07f,.39f);
		CheckLamp(3.51f,TEXT("DrawHint.png"),false,false);
		if (Wait > 3.55f && Wait < 10.52f)
		{
			const float Down = FMath::SmoothStep(3.55f,4.17f,Wait)-FMath::SmoothStep(4.9f,5.55f,Wait)
				+FMath::SmoothStep(8.06f,8.78f,Wait);
			Pad.SetControlRotation(FRotator(-7.-79.*Down,91.,0.));
		}
		Press(EKeys::E,4.18f,.14f);
		Frame(Wait,4.52f,TEXT("Unclip.png"));
		CheckLamp(5.95f,TEXT("LampControls.png"),true,true);
		Press(EKeys::E,6.08f,.28f);
		if (Cross(6.23f))
		{
			Knight.OpenMenu(Pad,false);
			TWeakObjectPtr<AFellwaterWalker> Owner(&Knight);
			FTSTicker::GetCoreTicker().AddTicker(TEXT("ResumeTrail"),.45f,[Owner](float)
			{
				if (Owner.IsValid()) { Owner->CloseMenu(); }
				return false;
			});
		}
		CheckLamp(6.8f,TEXT("ResumeLight.png"),true,true);
		const FKey Y = EKeys::Gamepad_FaceButton_Top;
		Press(Y,6.98f,.14f);
		CheckLamp(7.42f,TEXT("LampDark.png"),true,false);
		Press(EKeys::E,7.56f,.14f);
		CheckLamp(7.97f,TEXT("LampRelit.png"),true,true);
		Press(Y,8.19f,.65f);
		Frame(Wait,8.99f,TEXT("Lowering.png"));
		Frame(Wait,9.43f,TEXT("Clipping.png"));
		CheckLamp(10.31f,TEXT("BackOnBelt.png"),false,false);
		if (Cross(10.55f)) { Place(FVector(1170,89,150),FVector::ZeroVector,30.); Pad.SetControlRotation(FRotator(-7.,6.,0.)); }
		Press(Y,13.88f,.14f);
		CheckLamp(15.61f,TEXT("LampAfterCrows.png"),true,true);
		Press(EKeys::E,15.78f,.13f);
		if (Cross(16.27f)) { Place(FVector(5390,130,340),FVector::ZeroVector,236.); Pad.SetControlRotation(FRotator(-4.,-29.,0.)); }
		CheckLamp(16.81f,TEXT("UnlitBend.png"),true,false);
		Press(Y,17.04f,.14f);
		Press(EKeys::E,17.44f,.58f);
		CheckLamp(18.2f,TEXT("StoryLight.png"),true,true);
		if (Wait > 18.4f)
		{
			if (Forest->RustleTime() < 0.f || Forest->CanControlLight()) { UE_LOG(LogTemp,Error,TEXT("Prologue: missing light lock at the bend")); }
			Travel(FName(FellLevel::Valley));
		}
		return;
	}
	if (Prologue && Storm)
	{
		if (Age < 4.f) { return; }
		// Leave the story clock and storm untouched. Look over the armour, walk
		// downhill, explore the meadow, then turn back toward the stream.
		const float T = Wait;
		const float Down = FMath::SmoothStep(.9f,2.1f,T)-FMath::SmoothStep(5.45f,6.65f,T);
		const double Across = FMath::SmoothStep(12.f,18.f,T)-FMath::SmoothStep(30.f,39.f,T);
		const double BankYaw = (Storm->Target()-Knight.GetPawnViewLocation()).Rotation().Yaw;
		const double Yaw = FMath::Lerp(Entry.Yaw,BankYaw,double(FMath::SmoothStep(6.35f,9.8f,T))) + 116.*Across;
		Pad.SetControlRotation(FRotator(-7.-78.*Down+7.*Across,Yaw,0.));
		if (T > 3.9f && T < 10.8f && FVector::Dist2D(Start,Knight.GetActorLocation()) < 1450.)
		{
			Knight.Move(FVector2D(1,0),T > 7.2f && T < 9.45f,false);
		}
		Frame(T,2.95f,TEXT("Armour.png"));
		Frame(T,8.45f,TEXT("Explore.png"));
		Frame(T,23.4f,TEXT("Meadow.png"));
		Frame(T,44.52f,TEXT("BeforeClouds.png"));
		if (T >= 44.5f && T-Dt < 44.5f)
		{
			UE_LOG(LogTemp,Display,TEXT("Prologue: clear %.3f s, distance %.1f cm, grounded=%d, control=%d, weather %.3f"),
				FieldSeconds,FVector::Dist2D(Start,Knight.GetActorLocation()),int32(Knight.GetCharacterMovement()->IsMovingOnGround()),int32(CanMove()),Weather);
			if (!CanMove() || Weather >= 0.f || Storm->GetCube()->IsVisible()) { UE_LOG(LogTemp,Error,TEXT("Prologue: early storm or lost control")); }
		}
		Frame(Weather,3.13f,TEXT("FirstGust.png"));
		Frame(Weather,9.1f,TEXT("StormFront.png"));
		Frame(Weather,10.035f,TEXT("Lightning.png"));
		Frame(Weather,11.5f,TEXT("StrikeBank.png"));
		if (Weather > 11.95f)
		{
			UE_LOG(LogTemp,Display,TEXT("Prologue: strike %.3f s, cube visible=%d, control=%d"),FieldSeconds+10.f,
				int32(Storm->GetCube()->IsVisible()),int32(CanMove()));
			if (FieldSeconds < 45.f || FieldSeconds > 60.f+Dt+.05f || !Storm->GetCube()->IsVisible() || !CanMove())
			{
				UE_LOG(LogTemp,Error,TEXT("Prologue: storm or control state out of range"));
			}
			Travel(FName(FellLevel::Hearth));
		}
		return;
	}
	if (Bay && Sedan && !TurnOnly && !(DriverHands && Forest))
	{
		const bool Second = Control || Knight.GetWorld()->URL.HasOption(TEXT("ReturnPass"));
		if (!BayReview) { BayReview = MakeShared<FFellBayReview>(Second); }
		if (!Forest)
		{
			// Keep screenshots out of the measured braking and pull-off windows.
			if (Cabin && Age < (Exchange ? 8.f : 6.f))
			{
				auto Crossed = [this,Dt](float At) { return Age-Dt < At && Age >= At; };
				if (Crossed(2.1f)) { Button(EKeys::D,true); }
				if (Crossed(3.2f)) { Button(EKeys::D,false); Button(EKeys::A,true); }
				if (Crossed(4.4f)) { Button(EKeys::A,false); }
				if (Exchange && Age > 5.2f)
				{
					const float Stick = Age < 6.35f ? .72f : 0.f;
					Pad.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
						EKeys::Gamepad_LeftX,Stick,Dt,1,FPlatformTime::Cycles64()));
					Frame(Age,5.84f,TEXT("Stick.png"));
					Frame(Age,7.84f,TEXT("Centred.png"));
				}
				if (Playtest && Age > 4.6f)
				{
					Sedan->ReviewLook(Age < 6.4f ? 91. : 125.,Age < 6.4f ? -31. : -15.);
					Frame(Age,6.1f,TEXT("Passenger.png"));
					Frame(Age,7.55f,TEXT("RearSeat.png"));
				}
				else { Sedan->ReviewLook(0., Age < 4.6f ? -19. : 0.); }
				if (DriverHands)
				{
					Frame(Age,1.9f,TEXT("Wheel.png"));
					Frame(Age,2.82f,TEXT("RightGrip.png"),TEXT("R_Skin"));
					Frame(Age,3.96f,TEXT("LeftGrip.png"),TEXT("L_Skin"));
				}
				Frame(Age,2.51f,TEXT("TurnRight.png"));
				Frame(Age,3.65f,TEXT("TurnLeft.png"));
				Frame(Age,5.28f,TEXT("Mirrors.png"));
				return;
			}
			if (Mirrors) { Frame(Age,3.6f,TEXT("Mirrors.png")); }
			else if (Second)
			{
				if (Age < 2.8f) { Sedan->ReviewLook(-78.,-27.); Frame(Age,2.42f,TEXT("DriverLeft.png")); }
				else if (Age < 3.6f) { Sedan->ReviewLook(0.,-61.); Frame(Age,3.33f,TEXT("Lap.png")); }
				else if (Age < 4.45f) { Sedan->ReviewLook(94.,-39.); Frame(Age,4.21f,TEXT("DriverRight.png")); }
				else if (Age < 5.3f) { Sedan->ReviewLook(125.,-15.); Frame(Age,5.05f,TEXT("Bench.png")); }
				else { Sedan->ReviewLook(0.); }
			}
			if (Age < 6.f) { return; }
			if (Step == 0) { Sedan->ReviewLook(0.); Sedan->ReviewStation(Playtest || (DriverHands && !Exchange) ? 90. : 73.); Next(); }
			const double Time = Sedan->ReviewClock();
			if (Time < 76.)
			{
				if (Mirrors) { Frame(Time,74.f,TEXT("Approach.png")); }
				return;
			}
			if (Cabin && Step == 3)
			{
				const float T = Sedan->AnimationTime();
				Frame(T,.55f,TEXT("Reach.png"));
				Frame(T,.94f,TEXT("Grip.png"));
				if (DriverHands) { Frame(T,1.06f,TEXT("KeyDetail.png"),TEXT("R_Skin")); }
				Frame(T,1.18f,TEXT("Ignition.png"));
				Frame(T,1.45f,TEXT("Release.png"));
				Frame(T,1.70f,TEXT("Return.png"));
			}
			BayReview->Sample(Time < 84. ? TEXT("Brake") : Time < 90. ? TEXT("PullOff") :
				Step <= 2 ? TEXT("Idle") : Cabin ? TEXT("KeyWithShots") : TEXT("Key"),Sedan->ReviewCaptures());
			if (Step == 1 && Sedan->Parked()) { Next(); }
			if (Step == 2 && Wait > 2.1f) { Tap(EKeys::E); Next(); }
			return;
		}
		if (Step == 3) { Next(); }
		if (Step == 4)
		{
			BayReview->Sample(TEXT("Outside"),Sedan->ReviewCaptures());
			if (Wait < 2.2f) { return; }
			Next();
		}
		if (Step == 5)
		{
			Pad.SetControlRotation(FRotator(-6.,90.,0.));
			if (Knight.GetActorLocation().Y < 320. && Wait < 4.f) { Knight.Move(FVector2D(1.,0.),false,false); return; }
			Next();
		}
		if (Step == 6)
		{
			// Rear left of the parked car with the path entering the forest on the right.
			Pad.SetControlRotation(FRotator(-10.,-58.,0.));
			BayReview->Sample(TEXT("Rear"),Sedan->ReviewCaptures());
			if (Wait < 3.35f) { return; }
			BayReview->Finish();
			if (!Second) { Travel(FName(FellLevel::Approach)); return; }
			Shot(TEXT("Parking.png"));
			Next();
		}
		if (Cabin && Step == 8)
		{
			Pad.SetControlRotation((FVector(-478.,-100.,116.)-Knight.GetPawnViewLocation()).Rotation());
			Frame(Wait,.63f,TEXT("Enamel.png"));
			if (Wait > 1.14f) { FPlatformMisc::RequestExit(false); }
			return;
		}
		if (Step == 7)
		{
			if (Wait < .3f) { return; }
			if (Cabin)
			{
				// Walk round the parked car to inspect paint on the lit flank.
				const FVector Here = Knight.GetActorLocation();
				if (Here.X < -75. && Wait < 5.f)
				{
					const FVector Target = Here.X < -265. ? FVector(-235.,330.,Here.Z) : FVector(-20.,100.,Here.Z);
					Pad.SetControlRotation((Target-Here).Rotation());
					Knight.Move(FVector2D(1.,0.),false,false);
					return;
				}
				Next();
				return;
			}
			if (Mirrors) { FPlatformMisc::RequestExit(false); return; }
			MarkTurnReview();
			if (Wait < .9f) { Pad.SetControlRotation(FRotator(-86.,-58.,0.)); }
			Frame(Wait,.84f,TEXT("Standing.png"));
			// Feed real axis events into the regular controller path in opposite directions.
			const float Pan = Wait > 1.f && Wait < 2.18f ? .81f : 0.f;
			Pad.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
				EKeys::Gamepad_RightX,Pan,Dt,1,FPlatformTime::Cycles64()));
			if (Wait > 2.68f && Wait < 3.87f)
			{
				Pad.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),
					EKeys::MouseX,-60.f*Dt,Dt,1,FPlatformTime::Cycles64()));
			}
			for (const float Check : {.89f,2.5f,4.38f})
			{
				if (Wait >= Check && Wait-Dt < Check)
				{
					UE_LOG(LogTemp,Display,TEXT("BayReview: turn at %.2fs yaw %.1f position %s"),
						Wait,Pad.GetControlRotation().Yaw,*Knight.GetActorLocation().ToCompactString());
				}
			}
			Frame(Wait,1.71f,TEXT("PivotRight.png"));
			Frame(Wait,3.56f,TEXT("PivotLeft.png"));
			Frame(Wait,4.43f,TEXT("Planted.png"));
			if (Wait > 4.9f) { Travel(FName(FellLevel::Hearth)); }
			return;
		}
		return;
	}
	if (TrailReview && Storm && !Polish)
	{
		Frame(Age,3.8f,TEXT("Valley.png"));
		if (Exchange) { Frame(Age,9.3f,TEXT("Awake.png")); }
		if (Age > (CheckMix || Exchange ? 10.6f : 4.6f) && FParse::Param(FCommandLine::Get(),TEXT("ExitAfterReview"))) { FPlatformMisc::RequestExit(false); }
		return;
	}
	if (TrailReview && Sedan && !Forest)
	{
		if (TurnOnly)
		{
			if (Step == 0) { Sedan->ReviewStation(90.); Next(); }
			if (Step == 1 && Age > .75f && Sedan->Parked()) { Tap(EKeys::E); Step = 8; Wait = 0.f; }
			return;
		}
		if (ApproachReview)
		{
			if (Step == 0 && Age > 1.6f) { Sedan->ReviewStation(39.); Next(); }
			Frame(Age,3.27f,TEXT("Drive.png"));
			if (Step == 1 && Age > 4.f) { Button(EKeys::D,true); Next(); }
			Frame(Age,4.76f,TEXT("Steer.png"));
			if (Step == 2 && Age > 5.4f) { Button(EKeys::D,false); Next(); }
			Frame(Age,6.1f,TEXT("Release.png"));
			if (Step == 3 && Age > 7.4f) { Sedan->ReviewStation(90.); Next(); }
			if (Step == 4 && Wait > 1.2f && Sedan->Parked()) { Tap(EKeys::E); Step = 8; }
			Frame(Sedan->AnimationTime(),1.08f,TEXT("Key.png"));
			return;
		}
		// Sample both shoulders at the reported gaps. Only the drive is
		// indexed: from ignition to the cube the pawn walks under collision.
		if (Step == 0 && Age > 1.35f) { Sedan->ReviewStation(Sedan->PassingTime()-5.65); Next(); }
		const float ToStag = Sedan->PassingTime()-Sedan->ReviewClock();
		if (Step == 1)
		{
			Frame(-ToStag,-3.74f,TEXT("VergeApproach.png"));
			Frame(-ToStag,-2.42f,TEXT("Stag.png"));
			Frame(-ToStag,-1.82f,TEXT("Pass.png"));
			Frame(-ToStag,-1.28f,TEXT("SideGlass.png"));
			if (ToStag < -.91f)
			{
				if (FParse::Param(FCommandLine::Get(),TEXT("SkipBanks"))) { Sedan->ReviewStation(90.); Step = 4; Wait = 0.f; }
				else { Sedan->ReviewStation(23.35); Next(); }
			}
		}
		if (Step == 2)
		{
			const float T = Sedan->ReviewClock();
			auto Pan = [T](float Start)
			{
				return FMath::SmoothStep(Start,Start+1.48f,T)-FMath::SmoothStep(Start+2.88f,Start+4.28f,T);
			};
			Sedan->ReviewLook(62.*(Pan(30.f)-Pan(23.4f)));
			Frame(T,25.6f,TEXT("LeftVerge.png"));
			Frame(T,32.5f,TEXT("RightVerge.png"));
			if (T > 34.5f) { Sedan->ReviewStation(61.); Next(); }
		}
		if (Step == 3)
		{
			Sedan->ReviewLook(62.*(FMath::SmoothStep(0.f,1.34f,Wait)-2.*FMath::SmoothStep(2.21f,4.65f,Wait)+FMath::SmoothStep(5.4f,6.67f,Wait)));
			Frame(Wait,1.91f,TEXT("EastBank.png"));
			Frame(Wait,5.1f,TEXT("WestBank.png"));
			if (Wait > 6.76f) { Sedan->ReviewStation(90.); Next(); }
		}
		if (Step == 4 && Wait > 1.38f && Sedan->Parked()) { Tap(EKeys::E); Step = 8; }
		return;
	}
	if (Sedan && !Forest)
	{
		Frame(Age,.09f,TEXT("StartBlack.png"));
		Frame(Age,1.13f,TEXT("Reveal.png"));
		Frame(Age,2.7f,TEXT("Driver.png"));
		if (Step == 0 && Age > 3.f) { Button(EKeys::D,true); Next(); }
		if (Step == 1 && Age > 5.f) { Button(EKeys::D,false); Next(); }
		if (Step == 2 && Age > 6.f) { Button(EKeys::A,true); Next(); }
		if (Step == 3 && Age > 7.5f) { Button(EKeys::A,false); Tap(EKeys::Gamepad_FaceButton_Top); Next(); }
		Frame(Age,3.43f,TEXT("Steering.png"));
		Frame(Age,8.7f,TEXT("DriverPad.png"));
		Frame(Age,10.08f,TEXT("Glass.png"));
		auto LookAside = [&](float Begin)
		{
			return FMath::SmoothStep(Begin,Begin+1.6f,Age)-FMath::SmoothStep(Begin+3.3f,Begin+5.f,Age);
		};
		const float Passing = Sedan->PassingTime();
		Sedan->ReviewLook(58.*(LookAside(30.f)-LookAside(23.f)));
		Frame(Age,25.6f,TEXT("LeftVerge.png"));
		Frame(Age,32.5f,TEXT("RightVerge.png"));
		Frame(Age,Passing-10.4f,TEXT("CrossingSign.png"));
		Frame(Age,Passing-3.78f,TEXT("VergeApproach.png"));
		Frame(Age,Passing-2.42f,TEXT("Stag.png"));
		Frame(Age,Passing-1.82f,TEXT("Pass.png"));
		Frame(Age,Passing-1.28f,TEXT("SideGlass.png"));
		Frame(Age,Passing+5.f,TEXT("RidgeRoad.png"));
		Frame(Age,49.5f,TEXT("LongBend.png"));
		Frame(Age,50.21f,TEXT("LongBendNear.png"));
		Frame(Age,72.f,TEXT("Braking.png"));
		Frame(Age,82.f,TEXT("Shoulder.png"));
		if (Step == 4 && Age > 76.f) { Button(EKeys::S,true); Next(); }
		if (Step == 5 && Age > 77.1f) { Button(EKeys::S,false); Next(); }
		if (Step == 6 && Sedan->Parked()) { Next(); }
		if (Step == 7)
		{
			Frame(Wait,.53f,TEXT("Parked.png"));
			if (Wait > 1.2f) { Tap(EKeys::E); Next(); }
		}
		Frame(Sedan->AnimationTime(),.91f,TEXT("KeyGrip.png"));
		Frame(Sedan->AnimationTime(),1.17f,TEXT("Ignition.png"));
		Frame(Sedan->AnimationTime(),1.39f,TEXT("KeyRelease.png"));
		Frame(Sedan->AnimationTime(),1.69f,TEXT("Withdraw.png"));
		Frame(Sedan->AnimationTime(),1.97f,TEXT("ExitDim.png"));
		Frame(Sedan->AnimationTime(),2.38f,TEXT("ExitBlack.png"));
		return;
	}
	if (Forest)
	{
		if (DriverHands && BayReview)
		{
			BayReview->Finish();
			BayReview.Reset();
			Step = 8; // Continue the normal trail immediately after leaving the car.
		}
		if (Exchange && TurnOnly && !Handoff && Step == 8)
		{
			// Two stops on the lit side of the parked car, then the last bend.
			Place(FVector(-478.,-100.,116.),FVector(493.,96.,0.),42.);
			Step = 24;
			Wait = 0.f;
		}
		if (Exchange && TurnOnly && Step == 24)
		{
			Pad.SetControlRotation((FVector(-478.,-100.,116.)-Knight.GetPawnViewLocation()).Rotation());
			Frame(Wait,1.1f,TEXT("Sedan.png"));
			if (Wait < 1.5f) { return; }
			Place(FVector(-391.,24.,96.),FVector(145.,-38.,0.),48.);
			Next();
		}
		if (Exchange && TurnOnly && Step == 25)
		{
			Pad.SetControlRotation((FVector(-391.,24.,96.)-Knight.GetPawnViewLocation()).Rotation());
			Frame(Wait,.93f,TEXT("Arch.png"));
			if (Wait < 1.34f) { return; }
			Step = 8;
		}
		if (TurnOnly && Step == 8)
		{
			// Isolate the final rise for checking the obstructed sight line.
			Place(FVector(4600.,130.,337.),FVector(-480.,-204.,0.),150.);
			Frames.Add(TEXT("Sedan.png"));
			Step = 15;
		}
		if (TurnOnly && !Exchange && Forest->OffersCube() && FParse::Param(FCommandLine::Get(),TEXT("ExitAfterReview")))
		{
			FPlatformMisc::RequestExit(false);
			return;
		}
		if (Step == 8 && !Frames.Contains(TEXT("Trailhead.png")))
		{
			UE_LOG(LogTemp,Display,TEXT("Journey: on foot at %.2f s"),Age);
			Step = 20;
			Wait = 0.f;
		}
		const FVector2D Here(Knight.GetActorLocation());
		const FVector SedanCenter(-478.,-100.,116.);
		if (Step == 20)
		{
			Frame(Wait,.32f,TEXT("ExitReveal.png"));
			Frame(Wait,.84f,TEXT("Trailhead.png"));
			if (Wait < 1.) { return; }
			Pad.SetControlRotation(DriverHands ? FRotator(-88.,Pad.GetControlRotation().Yaw,0.) : FRotator(-83.,0.,0.));
			if (DriverHands)
			{
				Frame(Wait,1.3f,TEXT("LeftRest.png"),TEXT("L_Skin"));
				Frame(Wait,1.8f,TEXT("RightRest.png"),TEXT("R_Skin"));
			}
			Frame(Wait,1.55f,TEXT("Jacket.png"));
			if (Closeups && Wait < 3.32f)
			{
				if (Wait >= 2.f && Wait-Dt < 2.f) { Knight.Move(FVector2D::ZeroVector,false,true); }
				Frame(Wait,2.17f,TEXT("TravelerRise.png"));
				Frame(Wait,2.38f,TEXT("TravelerApex.png"));
				Frame(Wait,2.66f,TEXT("TravelerReach.png"));
				Frame(Wait,2.97f,TEXT("TravelerLand.png"));
				return;
			}
			if (Wait < 2.f) { return; }
			Step = 22;
		}
		if (Step == 22)
		{
			// Walk around the boot, keeping the parked collision active.
			if (Here.Y < 307.)
			{
				const FVector2D ToRear = FVector2D(-665.,339.)-Here;
				Pad.SetControlRotation(FRotator(-6.,FMath::RadiansToDegrees(FMath::Atan2(ToRear.Y,ToRear.X)),0.));
				Knight.Move(FVector2D(1.,0.),false,false);
				return;
			}
			Next();
		}
		if (Step == 23)
		{
			Pad.SetControlRotation((SedanCenter-Knight.GetPawnViewLocation()).Rotation());
			Frame(Wait,.72f,TEXT("Rear.png"));
			if (Wait < 1.f) { return; }
			Step = 0;
		}
		const FVector2D Route[] = {{-435,300},{-282,237},{-160,13},{120,-12},{400,-32},{800,18},{1200,95},{1570,170},
			{1900,126},{2220,-32},{2520,-190},{2860,-245},{3020,-256},{3400,-180},{3800,-153},
			{4200,-50},{4600,130},{5000,205},{5460,115}};
		if (Here.X > 12. && !Frames.Contains(TEXT("Sedan.png")))
		{
			if (Step != 21) { Step = 21; Wait = 0.f; }
			Pad.SetControlRotation((SedanCenter-Knight.GetPawnViewLocation()).Rotation());
			Frame(Wait,.75f,TEXT("Sedan.png"));
			if (Frames.Contains(TEXT("Sedan.png"))) { Step = 3; }
			return;
		}
		if (TrailReview && !DriverHands && Here.X >= 5000. && !Frames.Contains(TEXT("BeamCheck")))
		{
			// Stop and light the future entrance before the audio trigger.
			if (!Frames.Contains(TEXT("StopOnTrail"))) { Frames.Add(TEXT("StopOnTrail")); Wait = 0.f; }
			const FVector Bank(6100.,-550.,551.);
			FRotator Aim = (Bank-Knight.GetPawnViewLocation()).Rotation();
			Aim.Yaw += 36.*FMath::Sin(FMath::Clamp(Wait/1.62f,0.f,1.f)*UE_PI);
			Pad.SetControlRotation(Aim);
			Frame(Wait,.78f,TEXT("LookAround.png"));
			Frame(Wait,2.27f,TEXT("BeforeSound.png"));
			if (Wait < 2.75f) { return; }
			Frames.Add(TEXT("BeamCheck"));
			UE_LOG(LogTemp,Display,TEXT("Blackwater: looked into bank from %s, sound %.2f, appearance %.2f"),
				*Here.ToString(), Forest->RustleTime(), Forest->EncounterTime());
		}
		if (Forest->CanMove())
		{
			if (Step < UE_ARRAY_COUNT(Route)-1 && Here.X > Route[Step].X-32) { ++Step; }
			const FVector2D Towards = Route[Step]-Here;
			FRotator Look(-3.,FMath::RadiansToDegrees(FMath::Atan2(Towards.Y,Towards.X)),0.);
			if (DriverHands)
			{
				// Opposite steps, with both wrists free, then watch the belt draw.
				if (Here.X > 320. && Here.X < 740.) { Look.Pitch = -88.; }
				Frame(Here.X,490.f,TEXT("WalkHands.png"));
				Frame(Here.X,580.f,TEXT("WalkSwing.png"));
				const float Crows = Forest->CrowTime();
				Look.Pitch -= 83.*(FMath::SmoothStep(3.28f,3.76f,Crows)-FMath::SmoothStep(4.05f,4.54f,Crows));
				Frame(Crows,3.99f,TEXT("Belt.png"));
				Frame(Crows,6.2f,TEXT("LampDetail.png"),TEXT("SkinFlashlight"));
			}
			Pad.SetControlRotation(Look);
			Knight.Move(FVector2D(1.,0.),false,false);
		}
		Frame(Forest->CrowTime(),.55f,TEXT("Crows.png"));
		Frame(Forest->CrowTime(),3.23f,TEXT("Dark.png"));
		if (Forest->WantsLight() && Forest->CrowTime() > 3.8f && !Frames.Contains(TEXT("DrawLight")))
		{
			Frames.Add(TEXT("DrawLight"));
			Tap(EKeys::E);
		}
		Frame(Forest->CrowTime(),5.48f,TEXT("Flashlight.png"));
		Frame(Forest->CrowTime(),4.58f,TEXT("Unclip.png"));
		if (TrailReview)
		{
			Frame(Here.X,3140.f,TEXT("Footfall.png"));
			Frame(Here.X,3185.f,TEXT("Swing.png"));
			Frame(Here.X,3960.f,TEXT("Windfall.png"));
			Frame(Here.X,4880.f,TEXT("Ridge.png"));
			if (Forest->RustleTime() >= 0.f && Forest->EncounterTime() < 0.f)
			{
				FRotator Listen = (FVector(6100.,-550.,551.)-Knight.GetPawnViewLocation()).Rotation();
				Listen.Yaw -= 12.*(1.-FMath::SmoothStep(0.f,1.93f,Forest->RustleTime()));
				Pad.SetControlRotation(Listen);
			}
			Frame(Forest->RustleTime(),2.1f,TEXT("SoundOnly.png"));
			Frame(Forest->EncounterTime(),10.6f,TEXT("Stance.png"));
		}
		if (ApproachReview)
		{
			Frame(Forest->EncounterTime(),.32f,TEXT("Hidden.png"));
			Frame(Forest->EncounterTime(),3.47f,TEXT("Thicket.png"));
			Frame(Forest->EncounterTime(),4.33f,TEXT("Branch.png"));
			Frame(Forest->EncounterTime(),5.08f,TEXT("Glimpse.png"));
			Frame(Forest->EncounterTime(),6.85f,TEXT("Emerging.png"));
		}
		Frame(Forest->EncounterTime(),4.88f,TEXT("Silhouette.png"));
		Frame(Forest->EncounterTime(),5.78f,TEXT("Fear.png"));
		Frame(Forest->EncounterTime(),8.7f,TEXT("Visitor.png"));
		Frame(Forest->EncounterTime(),12.8f,TEXT("Close.png"));
		if (Exchange)
		{
			Frame(Forest->EncounterTime(),14.2f,TEXT("Gather.png"));
			Frame(Forest->EncounterTime(),15.68f,TEXT("Palm.png"));
			Frame(Forest->EncounterTime(),16.12f,TEXT("Sparks.png"));
			Frame(Forest->EncounterTime(),16.58f,TEXT("Condense.png"));
			Frame(Forest->EncounterTime(),17.12f,TEXT("Present.png"));
		}
		Frame(Forest->EncounterTime(),17.68f,TEXT("Offer.png"));
		if (DriverHands)
		{
			// Forest ticks after Review, before this frame is rendered.
			const float Take = Forest->TakeTime(Dt);
			if (Exchange) { Frame(Take,.32f,TEXT("Hesitate.png")); }
			Frame(Take,Handoff ? .48f : .40f,TEXT("CubeApproach.png"));
			Frame(Take,.56f,TEXT("CubeTouch.png"));
			Frame(Take,.70f,TEXT("CubeGrip.png"));
			Frame(Take,.89f,TEXT("CubeLift.png"));
			if (Handoff)
			{
				Frame(Take,1.15f,TEXT("TurnPalm.png"));
				Frame(Take,1.49f,TEXT("Cradle.png"));
			}
			Frame(Take,1.19f,TEXT("CubeDetail.png"),TEXT("SkinReach"));
		}
		else { Frame(Forest->TakeTime(),.64f,TEXT("Acceptance.png")); }
		Frame(Forest->TakeTime(),1.02f,TEXT("Lift.png"));
		Frame(Forest->TakeTime(),1.94f,TEXT("ForestPull.png"));
		if (DriverHands && !CheckMix && !Handoff && (!Exchange || TurnOnly) && Forest->TakeTime() >= 2.25f && FParse::Param(FCommandLine::Get(),TEXT("ExitAfterReview")))
		{
			FPlatformMisc::RequestExit(false);
			return;
		}
		if (Forest->OffersCube() && Forest->EncounterTime() > 17.98f && !Frames.Contains(TEXT("TakeCube")))
		{
			Frames.Add(TEXT("TakeCube"));
			Tap(EKeys::Gamepad_FaceButton_Top);
		}
		return;
	}
	if (Epilogue && House)
	{
		if (Step != 30) { Wait = 0.f; Step = 30; }
		if (!Epilogue->Locked())
		{
			if (Frames.Contains(TEXT("ExitFallback"))) { return; }
			const FVector To = House->ExitApproach()-Knight.GetActorLocation();
			Pad.SetControlRotation(FRotator(-7,To.Rotation().Yaw,0));
			if (Wait > .42f) { Knight.Move(FVector2D(1,0),false,false); }
			if (Wait > 8.f)
			{
				UE_LOG(LogTemp,Warning,TEXT("Journey: Moonfall exit fallback at %s"),*Knight.GetActorLocation().ToCompactString());
				Frames.Add(TEXT("ExitFallback"));
				Place(House->ExitApproach(),FVector::ZeroVector,167);
				Pad.SetControlRotation(FRotator(-7,160,0));
			}
			return;
		}
		Frame(Epilogue->InspectTime(),4.9f,Polish ? TEXT("ReturningMirror.png") : TEXT("Return.png"));
		if (Epilogue->InspectTime() > 5.4f) { Epilogue->AlignStar(); }
		return;
	}
	// Optional development pass for the prologue, world teardown and
	// two-handed push. Skip the previously verified middle chapters.
	if (ChangesOnly && Storm)
	{
		Frame(Age,4.9f,TEXT("Knight.png"));
		if (Age > 5.7f)
		{
			UE_LOG(LogTemp,Display,TEXT("Journey: Valley loaded. Skipping to the gate approach for review."));
			Travel(FName(FellLevel::Hearth));
		}
		return;
	}
	if (Knight.bHearth)
	{
		if (Threshold && !Frames.Contains(TEXT("CroftDone")))
		{
			struct FStop { FVector Position; double Pitch, Yaw; const TCHAR* File; };
			static const FStop Stops[] = {
				{{0,0,805},-9,7,TEXT("Village.png")},
				{{1900,180,350},5,22,TEXT("Lane.png")},
				{{4050,-651,35},-24,-2,TEXT("Setts.png")},
				{{4500,-550,65},10,73,TEXT("Gables.png")},
				{{6900,390,200},10,44,TEXT("Storeys.png")},
				{{8710,-1845,299},6,-90,TEXT("Sanctuary.png")},
				{{8760,-1945,312},-9,-85,TEXT("ColdWax.png")},
				{{9400,-460,224},12,-24,TEXT("Watch.png")},
				{{13465,-768,374},-10,74,TEXT("Dray.png")},
				{{15386,-97,529},-57,-76,TEXT("Wood.png")},
				{{22000,-2510,2290},-15,-42,TEXT("Wreck.png")},
				{{46250,-11,12915},-24,-3,TEXT("SillStones.png")},
				{{4921,-262,55},-7,98,TEXT("Croft.png")}
			};
			// Keep the same overlook and lane views on either side of a continuous
			// walk. Turn with the road so the ridge stays above the cottages.
			if (Canopy && Step == 0 && Frames.Contains(Stops[0].File))
			{
				const double Bend = FMath::SmoothStep(0.f,1.4f,Wait)-FMath::SmoothStep(4.f,6.f,Wait);
				Pad.SetControlRotation(FRotator(-9.+5.*Bend,7.+13.*Bend,0.));
				const int32 Index = FMath::FloorToInt(Wait/.4f);
				if (Index > VillageFrame)
				{
					VillageFrame = Index;
					Shot(*FString::Printf(TEXT("Descent%02d.png"),Index));
					UE_LOG(LogTemp,Display,TEXT("Oak walk %d t=%.3f %s grounded=%d"),Index,Wait,
						*Knight.GetActorLocation().ToCompactString(),int32(Knight.GetCharacterMovement()->IsMovingOnGround()));
				}
				if (Wait >= 6.f) { Button(EKeys::W,false); VillageFrame = 0; Next(); }
				return;
			}
			if (Canopy && Step == 8) { FPlatformMisc::RequestExit(false); return; }
			if (Step < int32(UE_ARRAY_COUNT(Stops)))
			{
				const auto& Stop = Stops[Step];
				if (!VillageFrame++)
				{
					Place(Stop.Position,FVector::ZeroVector,Stop.Position.Z);
					Knight.ResetFooting();
					Knight.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
					Knight.GetCharacterMovement()->bForceNextFloorCheck = true;
					Pad.SetControlRotation(FRotator(Stop.Pitch,Stop.Yaw,0));
				}
				if (Wait > (Step == 0 ? 2.2f : 1.14f))
				{
					Shot(Stop.File);
					UE_LOG(LogTemp,Display,TEXT("Threshold: %s %s grounded=%d dt=%.2f ms"),Stop.File,
						*Knight.GetActorLocation().ToCompactString(),int32(Knight.GetCharacterMovement()->IsMovingOnGround()),Dt*1000);
					VillageFrame = 0;
					if (Canopy && Step == 0)
					{
						Frames.Add(Stop.File);
						Wait = 0.f;
						Button(EKeys::W,true);
						return;
					}
					Next();
					if (Step == UE_ARRAY_COUNT(Stops)) { Button(EKeys::W,true); }
				}
			}
			else if (Step == UE_ARRAY_COUNT(Stops))
			{
				Frame(Epilogue->GateReach(),.61f,TEXT("Lift.png"));
				Frame(Epilogue->GateReach(),.86f,TEXT("Meet.png"));
				Frame(Epilogue->OpeningTime(),.05f,TEXT("Contact.png"));
				Frame(Epilogue->OpeningTime(),.7f,TEXT("Locked.png"));
				if (Wait > 4.6f || Epilogue->OpeningTime() > .88f) { Button(EKeys::W,false); Next(); }
			}
			else
			{
				Frame(Wait,.12f,TEXT("Peel.png"));
				Frame(Wait,.5f,TEXT("Free.png"));
				if (Wait > .8f) { Frames.Add(TEXT("CroftDone")); Step = 0; Age = 4; Wait = 0; }
			}
			return;
		}
		if (DoorReview && Step == 0 && !Frames.Contains(TEXT("AtKeep")) &&
			FParse::Param(FCommandLine::Get(),TEXT("VillageReview")) && ReviewVillage(Pad)) { return; }
		if (Step == 0 && !Frames.Contains(TEXT("AtKeep")))
		{
			// Start the review at the last measured stop on the centreline.
			// The player still has to walk the final metres and push both leaves.
			Frames.Add(TEXT("AtKeep"));
			const FVector Ground = Epilogue->GateApproach();
			Knight.ConsumeMovementInputVector();
			Place(Ground,FVector(-42.,Threshold ? -212. : 0.,0.),Ground.Z);
			auto* Movement = Knight.GetCharacterMovement();
			Movement->SetMovementMode(MOVE_Walking);
			Movement->bForceNextFloorCheck = true;
			Knight.ResetFooting();
			Pad.SetControlRotation(FRotator(-2.,0.,0.));
			UE_LOG(LogTemp,Display,TEXT("Journey: gate checkpoint at %s"),*Knight.GetActorLocation().ToCompactString());
		}
		Frame(Age,5.1f,TEXT("Hearth.png"));
		if (Step == 0 && Age > 5.4f && Knight.GetCharacterMovement()->IsMovingOnGround()) { Next(); }
		if (Step == 1)
		{
			if (Bay)
			{
				Pad.SetControlRotation(FRotator(-2.-15.*(1.-FMath::SmoothStep(.38f,.72f,Wait)),0.,0.));
				Frame(Wait,.28f,TEXT("Sill.png"));
			}
			Frame(Wait,Bay ? .86f : .5f,TEXT("OpenPrompt.png"));
			if (Wait > 1.f) { Button(EKeys::W,true); Next(); }
		}
		if (DoorReview && Step == 2)
		{
			Frame(Epilogue->GateReach(),.55f,TEXT("GateReach.png"));
			Frame(Epilogue->GateReach(),.74f,TEXT("GateTurn.png"));
			Frame(Epilogue->GateReach(),.90f,TEXT("GateMeet.png"));
		}
		// Ease off once before the latch, then push through with both palms.
		if (Closeups && Step == 2 && Epilogue->OpeningTime() > .45f && !Frames.Contains(TEXT("FirstPush.png")))
		{
			Frame(Epilogue->OpeningTime(),.45f,TEXT("FirstPush.png"));
			Button(EKeys::W,false);
			Next();
		}
		if (Closeups && Step == 3)
		{
			Pad.SetControlRotation(FRotator(-2.,0.,0.));
			Frame(Wait,.17f,TEXT("EasePressure.png"));
			Frame(Wait,.54f,TEXT("GateReleased.png"));
			if (Wait > .84f)
			{
				UE_LOG(LogTemp,Display,TEXT("Polish: release before the bar, clock %.2f"),Epilogue->OpeningTime());
				if (Threshold)
				{
					const FVector Ground = Epilogue->GateApproach();
					Place(Ground,FVector(0.,165.,0.),Ground.Z);
					Knight.ResetFooting();
					Pad.SetControlRotation(FRotator(-5.,0.,0.));
				}
				Button(EKeys::W,true);
				Step = 2;
			}
			return;
		}
		// Look aside only on the uninterrupted press. The first release restores
		// free movement, so a sideways W would walk away from the seam.
		if (Bay && Epilogue->OpeningTime() > 0.f && (!Closeups || Frames.Contains(TEXT("FirstPush.png"))))
		{
			const float T = Epilogue->OpeningTime();
			const double Down = FMath::SmoothStep(1.35f,1.60f,T)*(1.f-FMath::SmoothStep(1.85f,2.12f,T));
			const double Side = Playtest ? 78.*(FMath::SmoothStep(.12f,.50f,T)-FMath::SmoothStep(1.08f,1.42f,T)) : 0.;
			Pad.SetControlRotation(FRotator(-2.-55.*Down,Side,0.));
			if (Playtest) { Frame(T,.88f,TEXT("GateLook.png")); }
			if (Polish) { Frame(T,.10f,TEXT("PalmStart.png")); Frame(T,1.16f,TEXT("PalmLoad.png")); }
			Frame(T,1.76f,TEXT("MovingSill.png"));
		}
		Frame(Epilogue->OpeningTime(),1.28f,TEXT("Brace.png"));
		Frame(Epilogue->OpeningTime(),2.20f,TEXT("Doors.png"));
		if (!Epilogue->GateOpen()) { return; }
		Button(EKeys::W,false);
		if (DoorReview || Prologue)
		{
			UE_LOG(LogTemp,Display,TEXT("Prologue: gate reopened after release at %.3f s"),Age-4.f);
			if (DoorReview && FParse::Param(FCommandLine::Get(),TEXT("SwordReview")))
			{
				// This dedicated route leaves Story here and starts the valley sword check.
				End = 0.f;
				Travel(FName(FellLevel::Valley));
				return;
			}
			FPlatformMisc::RequestExit(false);
			return;
		}
		Frames.Add(TEXT("PassedGate"));
		Step = 0;
		Wait = 0.f;
		return;
	}
	Frame(Age,1.76f,Storm ? TEXT("StoryFieldWake.png") : TEXT("StoryHillWake.png"));
	Frame(Age,2.86f,Storm ? TEXT("StoryFieldRise.png") : TEXT("StoryHillRise.png"));
	Frame(Weather,9.2f,TEXT("StoryRain.png"));
	Frame(Age,2.16f,Storm ? TEXT("StoryFieldHand.png") : TEXT("StoryHillHand.png"));
	if (Age < 4) { return; }
	if (CubeOnly || ((HandReview || Polish) && Storm))
	{
		if (!MeadowReview) { MeadowReview = MakeShared<FFellMeadowReview>(); }
		MeadowReview->MeasureAction(TEXT("Cube: lift"),Inspect,FellCubeMotion::Contact,FellCubeMotion::InspectReady+.15f);
		auto* Glove = Knight.Sword->Scabbard.Hands[1].Get();
		if ((HandReview || Polish) && Glove) { MeadowReview->MeasureSupport(Knight,*Glove,Storm->GetCube()->GetComponentTransform(),Inspect); }
		const TCHAR* Contact = HandReview ? TEXT("HandCubeContact.png") : TEXT("CubeContact.png");
		if (Glove && Inspect >= .91f && !Frames.Contains(Contact))
		{
			MeadowReview->MeasureGlove(*Glove,Storm->GetCube()->GetComponentTransform());
		}
		Frame(Inspect,.91f,Contact);
		Frame(Inspect,2.12f,HandReview ? TEXT("HandCubeCradle.png") : TEXT("CubeCradle.png"));
		Frame(Inspect,4.02f,HandReview ? TEXT("HandCubeRelease.png") : TEXT("CubeRelease.png"));
		Frame(Inspect,4.76f,HandReview ? TEXT("HandCubeOpen.png") : TEXT("CubeHover.png"));
		if (CubeOnly || Polish)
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
	if (Gestures || Polish)
	{
		Frame(Flame,.68f,TEXT("StoryOffer.png"));
		Frame(Flame,1.29f,TEXT("StoryRoll.png"));
		Frame(Flame,2.35f,TEXT("StoryWick.png"));
		Frame(Flame,2.73f,TEXT("StoryRecoil.png"));
		Frame(Flame,3.61f,TEXT("StoryReturnPalm.png"));
	}
	if (Storm)
	{
		if (Step == 0)
		{
			if (CubeOnly || HandReview || Threshold)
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
			if (Polish && Wait < 6.2f)
			{
				const float T = Wait-1.75f;
				const double Down = FMath::SmoothStep(.32f,.92f,T) - FMath::SmoothStep(3.32f,3.91f,T);
				Pad.SetControlRotation(FRotator(-9.-74.*Down,Entry.Yaw,0.));
				Frame(T,.31f,TEXT("ValleyPath.png"));
				Frame(T,1.23f,TEXT("HalfStep.png"));
				Frame(T,1.65f,TEXT("Stride.png"));
				Frame(T,2.22f,TEXT("Run.png"));
				Frame(T,2.47f,TEXT("JumpRise.png"));
				Frame(T,2.68f,TEXT("JumpApex.png"));
				Frame(T,2.96f,TEXT("JumpReach.png"));
				Frame(T,3.19f,TEXT("Landing.png"));
				Frame(T,4.12f,TEXT("ValleyVerge.png"));
				if (T > .58f && T < 2.96f)
				{
					if (T >= 1.99f && T-Dt < 1.99f) { Button(EKeys::LeftShift,true); }
					if (T >= 2.58f && T-Dt < 2.58f) { Button(EKeys::LeftShift,false); }
					Knight.Move(FVector2D(T < 1.57f ? .54 : 1.,0.),T > 1.99f,T >= 2.3f && T-Dt < 2.3f);
				}
				MeadowReview->Feet(*Knight.Armour,Wait);
				if (T > 4.1f && !Frames.Contains(TEXT("FootCheck")))
				{
					Frames.Add(TEXT("FootCheck"));
					UE_LOG(LogTemp,Display,TEXT("Polish: stride %.1f cm, grounded=%d, speed %.1f"),
						FVector::Dist2D(Start,Knight.GetActorLocation()),int32(Knight.GetCharacterMovement()->IsMovingOnGround()),
						Knight.GetVelocity().Size2D());
				}
				return;
			}
			if (FParse::Param(FCommandLine::Get(),TEXT("GrassReview")) &&
				!MeadowReview->Measure(Knight,Pad,Start,Entry.Yaw,Wait-1.75f)) { return; }
			Place(Storm->Target(),FVector(-230,0,0),-30);
			// Other checkpoint routes test the pickup. PrologueReview owns the full quiet interval.
			if (Weather < 0.f) { Weather = 0.f; }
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
			if (Journey) { Spin = FRotator(4.f,5.f,0.f); }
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
		else if (Step == 5 && (Journey || HandReview) && Burn < 0.f)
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
	case 0:
		if (Polish && !Closeups && Wait < 2.1f)
		{
			Frame(Wait,.62f,TEXT("MoonfallTrail.png"));
			Pad.SetControlRotation(FRotator(20.*FMath::SmoothStep(.75f,1.35f,Wait),Entry.Yaw,0.));
			Frame(Wait,1.77f,TEXT("MoonfallSky.png"));
			break;
		}
		Place(House->Sword(),-Axis*72,198);
		Next();
		break;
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
			const double HeadTurn = Closeups ? 25.*FMath::SmoothStep(2.f,18.f,House->Swing())
				* (1.-FMath::SmoothStep(30.f,50.f,House->Swing())) : 0.;
			Pad.SetControlRotation(FRotator(-23.,-20.+HeadTurn,0.));
			if (Gestures || !bDoorShot || Wait > .55f)
			{
				Knight.Move(FVector2D(1,0).GetRotated(-HeadTurn),false,false);
			}
			if (Closeups && House->Swing() > 60.f)
			{
				Travel(FName(FellLevel::Hearth));
				return;
			}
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
			if (Gestures || Polish || FParse::Param(FCommandLine::Get(),TEXT("RouteReview")))
			{
				Frame(House->Reach(),.60f,TEXT("StoryRaise.png"));
				if (DoorReview) { Frame(House->Reach(),.82f,TEXT("StoryReach.png")); }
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
