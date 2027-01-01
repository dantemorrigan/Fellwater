#include "FellStory.h"
#include "FellSedan.h"
#include "FellForest.h"
#include "FellEpilogue.h"
#include "GreatHall.h"
#include "Fellwater.h"
#include "FellStorm.h"
#include "FellCubeAudio.h"
#include "FellCubeMotion.h"
#include "FellWarmup.h"
#include "FellSettings.h"
#include "FellChapel.h"
#include "FellFinale.h"
#include "FellFire.h"
#include "FellLevel.h"
#include "FellSoundscape.h"
#include "FellCombatHUD.h"
#include "FellHints.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "FellStory"

void AFellwaterWalker::StartStory()
{
	Story = MakeShared<FFellStory>(*this);
	if (!Warmup) { Warmup = MakeShared<FFellWarmup>(); }
}

void AFellwaterWalker::Pulse(float Low, float High, float Duration)
{
	if (auto* PC = GetController<APlayerController>())
	{
		if (Low > 0) { PC->PlayDynamicForceFeedback(Low,Duration,true,false,true,false); }
		if (High > 0) { PC->PlayDynamicForceFeedback(High,Duration,false,true,false,true); }
	}
}

FFellStory::FFellStory(AFellwaterWalker& Owner) : Knight(Owner)
{
	Start = Knight.GetActorLocation();
	Entry = Knight.GetControlRotation();
	const bool Armed = Knight.bHearth || Knight.bGreatHall;
	Knight.Sword->SetStoryWeapon(Armed);
#if !UE_BUILD_SHIPPING
	bReview = (FParse::Param(FCommandLine::Get(),TEXT("NightTrailReview"))
		|| FParse::Param(FCommandLine::Get(),TEXT("BoundaryReview"))
		|| FParse::Param(FCommandLine::Get(),TEXT("PrologueReview"))
		|| FParse::Param(FCommandLine::Get(),TEXT("PolishReview")) || FParse::Param(FCommandLine::Get(),TEXT("PlaytestReview")) || FParse::Param(FCommandLine::Get(),TEXT("JourneyReview")) || FParse::Param(FCommandLine::Get(),TEXT("StoryReview")) || FParse::Param(FCommandLine::Get(),TEXT("InterfaceReview"))
		|| FParse::Param(FCommandLine::Get(),TEXT("HandReview")) || FParse::Param(FCommandLine::Get(),TEXT("GreatHallReview")))
		&& !Knight.GetWorld()->URL.HasOption(TEXT("Finished"));
#endif
	if (!Armed)
	{
		if (auto* Warp = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_Collapse.M_Collapse")))
		{
			Knight.CubeCollapse = UMaterialInstanceDynamic::Create(Warp,&Knight);
		}
	}
	if (Knight.bBlackwater)
	{
		Sedan = MakeShared<FFellSedan>(Knight);
		// Load the walking rig and the flock before the opening fade.
		Trail = MakeShared<FFellForest>(Knight,*Sedan);
	}
	else if (Armed)
	{
		Age = 4;
		if (Knight.bHearth) { Epilogue = MakeShared<FFellEpilogue>(Knight); }
	}
	else if (Knight.bMoonfall)
	{
		House = MakeShared<FFellChapel>();
		House->Init(&Knight);
		Finale = MakeShared<FFellFinale>();
		Finale->Init(&Knight, House->Monster());
		if (auto* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_NaveMist.M_NaveMist")))
		{
			Gloom = UMaterialInstanceDynamic::Create(Material,&Knight);
			Knight.NaveEffect = Gloom.Get();
		}
	}
	else
	{
		Storm = MakeShared<FFellStorm>();
		Storm->Init(&Knight);
		CubeAudio = MakeShared<FFellCubeAudio>();
		CubeAudio->Init(&Knight);
		if (auto* Polished = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Dale/Storm/SM_Obsidian.SM_Obsidian")))
		{
			Storm->GetCube()->SetStaticMesh(Polished);
			Veil = NewObject<UStaticMeshComponent>(&Knight);
			Veil->SetStaticMesh(Polished);
			Veil->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_EdgeMist.M_EdgeMist")));
			Veil->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Veil->SetCastShadow(false);
			Veil->SetVisibleInRayTracing(false);
			Veil->SetVisibility(false);
			Veil->RegisterComponent();
			EdgeMist = Veil->CreateDynamicMaterialInstance(0);
		}
	}
	UE_LOG(LogTemp,Display,TEXT("Story: waking at %s"),*Start.ToCompactString());
}

bool FFellStory::Near(FVector Point, double Reach) const
{
	const FVector To = Point - Knight.GetPawnViewLocation();
	return To.Size2D() < Reach && FMath::Abs(To.Z) < 245 &&
		To.GetSafeNormal().Dot(Knight.GetControlRotation().Vector()) > .56;
}

void FFellStory::Stop()
{
	Entry = Knight.GetControlRotation();
	Knight.StopJumping();
	Knight.ConsumeMovementInputVector();
	Knight.GetCharacterMovement()->StopMovementImmediately();
}

void FFellStory::Focus(FVector Point, double Alpha)
{
	const FQuat Aim = (Point - Knight.GetPawnViewLocation()).Rotation().Quaternion();
	Knight.GetController()->SetControlRotation(FQuat::Slerp(Entry.Quaternion(),Aim,Alpha).Rotator());
}

bool FFellStory::CanMove() const
{
	if (Sedan) { return !bTravel && Forest && Forest->CanMove(); }
	return !bTravel && End < 0 && Age >= 4 && Inspect < 0 && !bScene && (!Epilogue || !Epilogue->Locked()) &&
		(Steel < 0 || Steel > 5.25f) && (Flame < 0 || Flame > FellKindle::Done);
}

void FFellStory::CancelHeldInput()
{
	if (Forest) { Forest->CancelLightInput(); }
}

void FFellStory::Travel(FName Destination)
{
	if (bTravel || Destination.IsNone()) { return; }
	bTravel = true;
	NextLevel = Destination;
	Hint = FText::GetEmpty();
	Knight.FramesBeforeInterpolation = 0;
	if (Knight.Settings) { Knight.Settings->SetPlaying(false); }
}

void FFellStory::LoadingDrawn()
{
	// One complete non-interpolated present must separate the old scene
	// from teardown. Slate can redraw the HUD twice in one engine frame.
	if (NextLevel.IsNone()) { return; }
	if (FirstLoadingFrame == MAX_uint64) { FirstLoadingFrame = GFrameCounter; }
	if (GFrameCounter <= FirstLoadingFrame) { return; }
	const TCHAR* Options = End >= 0.f ? TEXT("quiet?Finished") :
		Knight.bPadInput ? TEXT("quiet?Story?Pad") : TEXT("quiet?Story");
#if !UE_BUILD_SHIPPING
	// The polish route enters through the village and walks up the chapel
	// steps before handing the same pawn to the last story checkpoint.
	if (NextLevel == FName(FellLevel::Hearth) && FParse::Param(FCommandLine::Get(),TEXT("PolishReview"))
		&& !FParse::Param(FCommandLine::Get(),TEXT("Closeups")))
	{
		Options = TEXT("quiet");
	}
	if (Sedan && NextLevel == FName(FellLevel::Valley) && FParse::Param(FCommandLine::Get(),TEXT("PlaytestReview")))
	{
		Options = TEXT("quiet?PlaytestReview");
	}
	if (Sedan && NextLevel == FName(FellLevel::Approach) && FParse::Param(FCommandLine::Get(),TEXT("BayReview")))
	{
		Options = TEXT("quiet?Story?ReturnPass");
	}
#endif
	UE_LOG(LogTemp, Display, TEXT("Story: covered travel to %s"), *NextLevel.ToString());
	UGameplayStatics::OpenLevel(&Knight, NextLevel, true, Options);
	NextLevel = NAME_None;
}

FSwordInput FFellStory::Tick(APlayerController& Pad, float Dt)
{
	FSwordInput Input;
	if (bTravel) { return Input; }
	Age += Dt;
	Hint = FText::GetEmpty();
	bool Use = Pad.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top);
	if (!Sedan || Forest)
	{
		if (Use) { Knight.bPadInput = true; }
		if (Pad.WasInputKeyJustPressed(EKeys::E)) { Use = true; Knight.bPadInput = false; }
	}
#if !UE_BUILD_SHIPPING
	if (bReview && !(FParse::Param(FCommandLine::Get(),TEXT("RouteReview")) && ReviewRoute(Pad,Dt)))
	{
		Review(Pad,Dt,Use);
	}
#endif
	if (bTravel) { return Input; }
	if (End >= 0)
	{
		End += Dt;
		Knight.Soundscape->StoryAmbience = 1.f-FMath::SmoothStep(.35f,2.75f,End);
		if (End > 4 && (Pad.WasInputKeyJustPressed(EKeys::Enter) ||
			Pad.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom) || Pad.WasInputKeyJustPressed(EKeys::LeftMouseButton)))
		{
			Travel(FName(FellLevel::Valley));
		}
		return Input;
	}
	if (Sedan)
	{
		if (!Forest)
		{
			if (Sedan->Tick(Pad,Dt,Hint))
			{
				Forest = MoveTemp(Trail);
#if !UE_BUILD_SHIPPING
				FMinimalViewInfo Seat, Walking;
				Sedan->Camera(Seat);
				Knight.CalcCamera(0,Walking);
				UE_LOG(LogTemp,Display,TEXT("Highway: landing during exit fade on %s, eye %.3f cm, rotation %.3f deg, FOV %.2f to %.2f"),
					*Knight.GetWorld()->GetMapName(),FVector::Distance(Seat.Location,Walking.Location),
					FMath::RadiansToDegrees(Seat.Rotation.Quaternion().AngularDistance(Walking.Rotation.Quaternion())),Seat.FOV,Walking.FOV);
#endif
			}
			return {};
		}
		if (!bTravel && Forest->EncounterTime() < 0.f) { Knight.ReadControls(Pad,Dt,Input); }
		if (Forest->Tick(Pad,Dt,Use))
		{
			Travel(FName(FellLevel::Valley));
		}
		Sedan->OnFoot(Dt,Forest->LightPower());
		Hint = Forest->Prompt();
		return {};
	}
	if (Age < 4) { return Input; }
	if (Knight.GreatHall)
	{
		if (Knight.GreatHall->Tick(Dt,Use))
		{
			Knight.EnterRift();
			return {};
		}
		Hint = Knight.GreatHall->Prompt();
	}
	if (CanMove()) { Knight.ReadControls(Pad,Dt,Input); }
	if (Storm)
	{
		Valley(Pad,Dt,Use);
		return {};
	}
	if (House) { Moonfall(Pad,Dt,Use,Input); }
	if (Epilogue)
	{
		Epilogue->Tick(Pad,Dt,Use,Input,Hint);
	}
	return Input;
}

void FFellStory::Valley(APlayerController& Pad, float Dt, bool Use)
{
	if (Weather < 0.f)
	{
		// Only count time the player owns. Waking, warm-up and the pause menu
		// cannot spend any of the first quiet stretch in the field.
		if (!CanMove()) { return; }
		FieldSeconds += FMath::Min(Dt, Age - 4.f);
		if (FieldSeconds < 45.f) { return; }

		const FVector Here = Knight.GetActorLocation();
		const FVector Bank = Storm->Target() - Knight.GetPawnViewLocation();
		const bool Explored = FVector::DistSquared2D(Start, Here) >= FMath::Square(900.);
		const bool FacingBank = Bank.GetSafeNormal().Dot(Pad.GetControlRotation().Vector()) > .52;
		if (FieldSeconds < 60.f && !(Explored && (FacingBank || Bank.Size2D() < 800.))) { return; }

		Weather = 0.f;
		UE_LOG(LogTemp,Display,TEXT("Valley: clouds after %.3f s of free movement, %.1f m from waking, facing bank=%d"),
			FieldSeconds,FVector::Dist2D(Start,Here)*.01,int32(FacingBank));
	}
	Weather += Dt;
	if (Weather >= 10 && Weather-Dt < 10) { Knight.Pulse(1,.93f,.24f); }
	if (Weather >= 10.24f && Weather-Dt < 10.24f) { Knight.Pulse(.54f,.09f,.49f); }
	// Wind reaches the field before rain. The birds and brook fall back as it passes.
	Knight.Soundscape->StormGust = FMath::SmoothStep(.32f,3.25f,Weather)*(1.f-FMath::SmoothStep(3.73f,7.35f,Weather));
	Knight.Soundscape->StoryAmbience = 1.f-.86f*FMath::SmoothStep(0.f,7.f,Weather);
	if (Weather > 10.4f && Inspect < 0 && Near(Storm->Target(),103))
	{
		Hint = Knight.bPadInput ? LOCTEXT("PickPad","[Y]  Pick Up") : LOCTEXT("Pick","[E]  Pick Up");
		if (Use && !Knight.GetCharacterMovement()->IsFalling())
		{
			Stop();
			Inspect = 0;
			// Soften high-contrast metal edges only for the close-up.
			auto& Console = IConsoleManager::Get();
			if (auto* Filter = Console.FindConsoleVariable(TEXT("r.TemporalAAFilterSize")))
			{
				Filter->Set(1.f,ECVF_SetByGameOverride,TEXT("Fellwater.Mirror"));
			}
			for (const TCHAR* Name : { TEXT("r.Tonemapper.Sharpen"), TEXT("r.FidelityFX.FSR.Sharpness") })
			{
				if (auto* Sharpen = Console.FindConsoleVariable(Name); Sharpen && Sharpen->GetFloat() > 0.f)
				{
					Sharpen->Set(0.f,ECVF_SetByGameOverride,TEXT("Fellwater.Mirror"));
				}
			}
			Hint = FText::GetEmpty();
			UE_LOG(LogTemp,Display,TEXT("Story: cube acquired"));
		}
	}
	float SpinSpeed = 0;
	if (Inspect >= 0)
	{
		Inspect += Dt;
		if (Inspect >= FellCubeMotion::Contact && Inspect-Dt < FellCubeMotion::Contact)
		{
			Knight.Pulse(.19f,.35f,.19f);
		}
		if (Inspect >= FellCubeMotion::LiftOff && Inspect-Dt < FellCubeMotion::LiftOff)
		{
			Knight.Pulse(.12f,.23f,.22f);
		}
		if (Inspect < FellCubeMotion::Upright)
		{
			const FRotator Aim = (Storm->Target()-Knight.GetPawnViewLocation()).Rotation();
			FRotator Look = FQuat::Slerp(Entry.Quaternion(),Aim.Quaternion(),FMath::SmoothStep(0.f,.6f,Inspect)).Rotator();
			Look.Pitch = FMath::Lerp(Look.Pitch,-6.,FMath::SmoothStep(.79f,1.17f,Inspect));
			Pad.SetControlRotation(Look);
		}
		else if (Inspect >= FellCubeMotion::InspectReady && Burn < 0)
		{
			SpinSpeed = FellMirrorInput(Pad,Dt,Spin,Knight.bPadInput);
			// The camera is fixed during inspection. The star is on the -X face.
			// Allow a little stick drift after the player finds the star.
			const double Cone = StarHold > 0.f ? 17. : 14.;
			if (Spin.Vector().X >= FMath::Cos(FMath::DegreesToRadians(Cone)))
			{
				Hint = FText::GetEmpty();
				StarHold += Dt;
				if (StarHold >= FellCubeMotion::GazeDuration)
				{
					Burn = FellCubeMotion::Ignition;
					Knight.Pulse(.21f,.56f,.12f);
					UE_LOG(LogTemp,Display,TEXT("Cube: activated by gaze after %.3f s"),StarHold);
				}
			}
			else
			{
				if (bReview && StarHold > 0.f) { UE_LOG(LogTemp,Display,TEXT("Cube: gaze reset at %.3f s"),StarHold); }
				StarHold = 0.f;
				Hint = Knight.bPadInput ? LOCTEXT("RotatePad","[Right Stick] Rotate") :
					LOCTEXT("Rotate","[Mouse] Rotate");
			}
		}
	}
	if (Burn >= 0)
	{
		Burn += Dt;
		Knight.Soundscape->StoryAmbience *= 1.f-FMath::SmoothStep(FellCubeMotion::Ignition,1.35f,Burn);
		if (Burn >= 2.6f && Burn-Dt < 2.6f) { Knight.Pulse(.31f,.06f,1.3f); }
		if (Burn >= 3.9f && Burn-Dt < 3.9f) { Knight.Pulse(.85f,.5f,.8f); }
		if (Burn >= 5)
		{
			Travel(FName(FellLevel::Chapel));
		}
	}
	FMinimalViewInfo View;
	Knight.CalcCamera(0,View);
	const FTransform Eye(View.Rotation,View.Location);
	const double ApproachYaw = (Storm->Target()-Knight.GetPawnViewLocation()).Rotation().Yaw;
	// Release the mirror from eye space before the camera starts moving into it.
	const FTransform Held = Burn >= 0.f ? Storm->GetCube()->GetComponentTransform() :
		FellCubeMotion::Cube(Eye,Storm->Target(),ApproachYaw,Spin,Inspect);
	const float Glow = FMath::Min(1.f,StarHold/FellCubeMotion::GazeDuration);
	Storm->Update(Dt,Weather,Inspect,Held,Burn,Glow);
	CubeAudio->Update(Dt,Inspect,Burn,SpinSpeed,Glow);
	UpdateMist();
}

void FFellStory::UpdateMist()
{
	if (!Veil.IsValid() || !EdgeMist.IsValid() || Weather < 10) { return; }
	const FTransform Cube = Storm->GetCube()->GetComponentTransform();
	FMinimalViewInfo View;
	Knight.CalcCamera(0,View);
	Veil->SetVisibility(true);
	Veil->SetWorldTransform(FTransform(Cube.GetRotation(),Cube.GetLocation(),Cube.GetScale3D()*1.24));
	EdgeMist->SetVectorParameterValue(TEXT("LocalEye"),FLinearColor(Cube.InverseTransformPosition(View.Location)/50.));
	EdgeMist->SetVectorParameterValue(TEXT("ForwardAxis"),FLinearColor(Cube.GetUnitAxis(EAxis::X)));
	EdgeMist->SetVectorParameterValue(TEXT("RightAxis"),FLinearColor(Cube.GetUnitAxis(EAxis::Y)));
}

void FFellStory::Moonfall(APlayerController& Pad, float Dt, bool Use, FSwordInput& Input)
{
	auto& Blade = *Knight.Sword;
	auto& Fire = *Blade.Fire;
	const bool PadMode = Knight.bPadInput;
	if (!bLearnedFire)
	{
		Input.MagicPressed = Input.MagicHeld = Input.Imbue = false;
	}
	if (Steel < 0)
	{
		Input.Draw = Input.Heavy = Input.Block = false;
		if (!Fire.Active()) { Input.Light = false; }
	}
	auto Advance = [Dt](float& Clock) { if (Clock >= 0) { Clock += Dt; } };
	Advance(Steel);
	Advance(Flame);
	if (Steel >= 3.65f && Steel-Dt < 3.65f)
	{
		Blade.SetStoryWeapon(true);
		Knight.Pulse(.23f,.14f,.12f);
	}
	if (Flame >= FellKindle::Ignite && Flame-Dt < FellKindle::Ignite)
	{
		Fire.ConsumeFlame();
		Knight.Pulse(.28f,.39f,.18f);
	}
	if (Flame >= FellKindle::Lower && Flame-Dt < FellKindle::Lower) { Fire.TransferFlame(); }
	if (Flame >= FellKindle::Latch && Flame-Dt < FellKindle::Latch) { Knight.Pulse(.46f,.19f,.11f); }
	const float PreviousSwing = FMath::Abs(House->Swing());
	const bool Unlocked = Flame >= FellKindle::Unlock && Steel >= 5.25f;
	House->PushDoor(Dt,Unlocked);
	const float Swing = FMath::Abs(House->Swing());
	if (House->Pushing() && !bWasPushing && !Unlocked) { Knight.Pulse(.21f,.23f,.1f); }
	bWasPushing = House->Pushing();
	if (PreviousSwing < .4f && Swing >= .4f) { Knight.Pulse(.49f,.16f,.28f); }
	if (PreviousSwing < 84.f && Swing >= 84.f) { Knight.Pulse(.41f,.19f,.17f); }
	if (Unlocked && Swing > .1f) { bDoorOpened = true; }
	if (!Epilogue && bDoorOpened && House->Inside()) { bScene = true; }
	if (bScene)
	{
		Input = {};
		if (Finale->Update(Dt,true))
		{
			bScene = false;
			Epilogue = MakeShared<FFellEpilogue>(Knight,House.Get());
			UE_LOG(LogTemp,Display,TEXT("Story: Moonfall complete, returning control"));
		}
		Execution = Finale->ExecutionTime();
	}
	else if (Steel >= 0 && Steel < 5.25f)
	{
		const FQuat Bend = (House->Sword()-Knight.GetPawnViewLocation()).Rotation().Quaternion();
		const double Turn = FMath::SmoothStep(1.34f,3.56f,Steel);
		const double Yaw = Entry.Yaw + Turn * FMath::FindDeltaAngleDegrees(Entry.Yaw, House->InspectionYaw());
		const FQuat InspectLook = FRotator(-5,Yaw,0).Quaternion();
		const FQuat Contact = FQuat::Slerp(Entry.Quaternion(),Bend,FMath::SmoothStep(0.f,.8f,Steel));
		Pad.SetControlRotation(FQuat::Slerp(Contact,InspectLook,FMath::SmoothStep(1.09f,2.19f,Steel)).Rotator());
		if (Steel >= .82f && Steel-Dt < .82f) { Knight.Pulse(.26f,.21f,.1f); }
	}
	else if (Flame >= 0 && Flame < FellKindle::Done) { Focus(House->Torch()+FVector(0,0,14),FMath::SmoothStep(0.f,.85f,Flame)); }
	else if (!Blade.IsLodged() && !Knight.GetCharacterMovement()->IsFalling())
	{
		const bool AtSword = Steel < 0 && Near(House->Sword(),75);
		const bool AtDoor = Swing < 13 && Near(House->Door(),128);
		const FVector Eye = Knight.GetPawnViewLocation();
		auto Aim = [&](FVector Point) { return Knight.GetControlRotation().Vector().Dot((Point-Eye).GetSafeNormal()); };
		if (AtSword && (!AtDoor || Aim(House->Sword()) >= Aim(House->Door())))
		{
			Hint = PadMode ? LOCTEXT("SteelPad","[Y]  Take Sword") : LOCTEXT("Steel","[E]  Take Sword");
			if (Use)
			{
				Stop();
				Fire.Reset();
				Steel = 0;
				Input = {};
				Knight.Pulse(.27f,.19f,.12f);
				UE_LOG(LogTemp,Display,TEXT("Story: sword"));
			}
		}
		else if (Near(House->Torch(),89) && Flame < 0)
		{
			if (Fire.Charge() > .04 && Fire.ThrowTime() < 0)
			{
				Hint = PadMode ? LOCTEXT("LightPad","[Y]  Light Torch") : LOCTEXT("Light","[E]  Light Torch");
				if (Use) { Stop(); Flame = 0; Input = {}; UE_LOG(LogTemp,Display,TEXT("Story: torch")); }
			}
			else
			{
				bLearnedFire = true;
				Hint = PadMode ? LOCTEXT("FirePad","Hold [LB] to conjure a fireball") : LOCTEXT("Fire","Hold [Q] to conjure a fireball");
			}
		}
		else if (AtDoor && !Unlocked)
		{
			Hint = Flame >= FellKindle::Unlock && Steel < 0 ? LOCTEXT("Missing","Take the sword first") : LOCTEXT("Locked","Locked");
		}
		else if (Steel >= 5.25f && Steel < 8 && Blade.IsSheathed())
		{
			Hint = PadMode ? LOCTEXT("DrawPad","[X]  Draw Sword") : LOCTEXT("Draw","[R]  Draw Sword");
		}
	}
	House->Update(Dt,Steel,Flame);
}

void FFellStory::Camera(FMinimalViewInfo& View) const
{
	if (Forest) { Forest->Camera(View); return; }
	if (Sedan) { Sedan->Camera(View); return; }
	if (Epilogue) { Epilogue->Camera(View); }
	if (House && Gloom.IsValid())
	{
		const FVector Axis = FRotator(0,-20,0).Vector();
		const double Depth = (View.Location-House->Door()).Dot(Axis);
		const float Strength = FMath::SmoothStep(-23.,171.,Depth)*
			(1.-FMath::SmoothStep(715.,800.,Depth))*
			(1.-FMath::SmoothStep(189.,370.,FMath::Abs((View.Location-House->Door()).Dot(Axis.RotateAngleAxis(90,FVector::UpVector)))));
		if (Strength > .001f)
		{
			auto& Lens = View.PostProcessSettings;
			// Leave enough direct moonlight in the mist for the close execution.
			Gloom->SetScalarParameterValue(TEXT("Strength"), .43f * Strength);
			Gloom->SetVectorParameterValue(TEXT("Origin"),FLinearColor(View.Location-House->Monster()));
			Gloom->SetVectorParameterValue(TEXT("Forward"),FLinearColor(View.Rotation.Vector()));
			Lens.WeightedBlendables.Array.Emplace(1.f,Gloom.Get());
			Lens.VignetteIntensity += .21f*Strength;
		}
	}
	if (Age < 4)
	{
		// A shoulder roll, a pause on one knee and a separate push off the ground.
		const double Side = House ? -1. : 1.;
		const double Time = Age+(House ? .17 : 0.)*FMath::Sin(.7854*Age);
		auto Ease = [Time](double A,double B) { return FMath::SmoothStep(A,B,Time); };
		const double Roll = Ease(.67,1.5);
		const double Sit = Ease(1.22,2.12);
		const double Plant = Ease(2.21,2.61);
		const double Stand = Ease(2.53,3.62);
		// The supporting shoulder takes the weight first. The head dips
		// over the planted knee, then settles after the legs straighten.
		const double Shoulder = Ease(.56,.98)*(1.-Ease(1.08,1.61));
		const double Brace = Ease(2.05,2.42)*(1.-Ease(2.46,2.98));
		const double Balance = Ease(3.21,3.59)*(1.-Ease(3.59,3.98));
		View.Location.Z += -128+17*Roll+48*Sit-8*Plant+71*Stand-1.8*Brace+2.3*Balance;
		View.Location += Knight.GetActorForwardVector()*((18*Sit+12*Plant)*(1.-Stand)+2.1*Brace);
		View.Location += Knight.GetActorRightVector()*Side*(9*Roll-14*Sit+5*Stand+2.5*Shoulder-2.8*Brace);
		View.Rotation.Pitch = FMath::Lerp(House ? 60. : 74.,FRotator::NormalizeAxis(View.Rotation.Pitch),Ease(.91,2.32))
			-14*(Sit-Stand)-7*(Plant-Stand)-1.9*Brace+1.1*Balance;
		View.Rotation.Roll += Side*(11-17*Roll+10*Sit-6*Plant+2*Stand+1.6*Shoulder-.7*Balance);
		View.Rotation.Yaw += Side*(7*Roll-10*Sit+3*Stand+1.2*Brace);
		View.PostProcessSettings.VignetteIntensity += .33f*(1-Ease(.45,2.39));
		View.PostProcessSettings.bOverride_SceneFringeIntensity = true;
		View.PostProcessSettings.SceneFringeIntensity = .92f*(1-Ease(.38,1.98));
	}
	if (Inspect >= 0 && Inspect < FellCubeMotion::Upright)
	{
		const float Bend = FellCubeMotion::Bend(Inspect);
		const FVector Approach = (Storm->Target()-Knight.GetPawnViewLocation()).GetSafeNormal2D();
		const FVector Crouch = Storm->Target()-Approach*25.+FVector(0,0,39);
		View.Location = FMath::Lerp(View.Location,Crouch,Bend);
		View.Rotation.Pitch = FMath::Lerp(FRotator::NormalizeAxis(View.Rotation.Pitch),-55.,double(Bend));
		View.Rotation.Roll *= 1.-Bend;
	}
	if (Steel >= 0 && Steel < 1.8f)
	{
		const float Bend = FMath::SmoothStep(0.f,.75f,Steel)*(1-FMath::SmoothStep(.94f,1.79f,Steel));
		const FVector To = House->Sword()-View.Location;
		View.Location += (To.GetSafeNormal2D()*FMath::Clamp(To.Size2D()-42.,0.,33.)+FVector(0,0,To.Z+32))*Bend;
		View.Rotation.Roll += 4*Bend;
	}
	if (Flame >= 0 && Flame < FellKindle::Done)
	{
		const float Reach = FMath::SmoothStep(.58f,1.74f,Flame)*(1-FMath::SmoothStep(2.49f,3.93f,Flame));
		View.Location += (House->Torch()+FVector(0,0,14)-View.Location-View.Rotation.Vector()*54).GetClampedToMaxSize(36.)*Reach;
	}
	if (House && !bScene)
	{
		const double Weight = House->Brace();
		View.Rotation.Roll -= Weight*2.4;
		View.Rotation.Pitch -= Weight*3.;
		View.Location.Z -= Weight*4.5;
	}
	if (Weather >= 10 && Weather < 10.62f)
	{
		// Stagger the flinch and recovery across the two thunder impulses.
		const double T = Weather-10.;
		const double Flinch = FMath::SmoothStep(0.,.067,T)*(1.-FMath::SmoothStep(.067,.28,T));
		const double Recoil = FMath::SmoothStep(.12,.29,T)*(1.-FMath::SmoothStep(.29,.62,T));
		View.Rotation.Roll += 2.4*Flinch-1.1*Recoil;
		View.Rotation.Pitch += 5.3*Flinch-1.45*Recoil;
	}
	if (Storm && Burn >= 0.f) { FellCubeMotion::Dive(View,Storm->Center(),Burn,Knight.CubeCollapse.Get()); }
}

bool FFellStory::Draw(AFellCombatHUD& Hud,int32 Width,int32 Height) const
{
	const float Fade = FMath::Max3(Sedan ? FMath::Max(Sedan->ExitFade(),1.f-FMath::SmoothStep(.25f,2.1f,Age)) : 1-FMath::SmoothStep(.32f,1.65f,Age),
		FMath::SmoothStep(4.38f,4.95f,Burn), Epilogue ? Epilogue->Fade() : FMath::SmoothStep(.35f,2.2f,End));
	if (Fade > 0) { Hud.DrawRect(FLinearColor(0,0,0,Fade),0,0,Width,Height); }
	if (!Sedan && Age < 1.66f)
	{
		const float Blink = FMath::SmoothStep(.92f,1.1f,Age)*(1-FMath::SmoothStep(1.1f,1.49f,Age));
		Hud.DrawRect(FLinearColor(0,0,0,Blink*(House ? .72f : .39f)),0,0,Width,Height);
	}
	if (End > 2.9f)
	{
		FFellHints::End(Hud,Width,Height,LOCTEXT("End","END OF DEMO"),FMath::SmoothStep(2.9f,3.85f,End));
	}
	if (End > 4)
	{
		FFellHints::Prompt(Hud,Width,Height,Knight.bPadInput ? LOCTEXT("ReturnPad","[A] Return to Main Menu") :
			LOCTEXT("Return","[Enter] Return to Main Menu"),.72f);
	}
	if (!Hint.IsEmpty() && Fade < .01f)
	{
		// Keep the rotation prompt clear of the supporting fingers.
		FFellHints::Prompt(Hud,Width,Height,Hint,PromptHeight(),-1.f,Inspect >= 0 ? .63f : .5f,
			Forest ? Forest->PromptAlpha() : Sedan ? Sedan->PromptAlpha() : 1.f);
	}
	return Sedan || Storm || bScene || End >= 0 || Age < 4 || !Hint.IsEmpty() ||
		(House && Steel < 0 && !Knight.Sword->CastingBlend());
}


// Mount armour, belt and both wrists on the same moving frame as the eyes.
// The capsule stays planted while the shoulders roll up from the grass.
void FFellStory::GuidePickup(FTransform& Grip) const
{
	if (House && Steel >= 3.65f && Steel < 5.25f) { House->ClearFacade(Grip); }
}

void FFellStory::AlignBody(FTransform& Base) const
{
	if (Epilogue && Epilogue->GateLean() > 0.)
	{
		Epilogue->AlignBody(Base);
		return;
	}
	if (Age >= 4 && !(Inspect >= 0 && Inspect < FellCubeMotion::Upright) &&
		!(Steel >= 0 && Steel < 1.8f) && !(Flame >= 0 && Flame < FellKindle::Done)) { return; }
	FMinimalViewInfo View;
	Knight.CalcCamera(0,View);
	const float Recline = 1-FMath::SmoothStep(.86f,2.7f,Age);
	const float Crouch = FellCubeMotion::Bend(Inspect);
	const float Kneel = FMath::SmoothStep(0.f,.75f,Steel)*(1-FMath::SmoothStep(.94f,1.79f,Steel));
	const FRotator Spine(79*Recline-32*Crouch-9*Kneel,Base.Rotator().Yaw,View.Rotation.Roll);
	const double Clearance = 17*(1-FMath::SmoothStep(2.6f,3.96f,Age))+20*Crouch;
	Base = FTransform(Spine,View.Location-Spine.RotateVector(FVector(Clearance,0,163)));
}

void FFellStory::Pose(const FTransform& Base, FTransform& Right, FTransform& Left)
{
	auto& Blade = *Knight.Sword;
	auto* Main = Blade.Scabbard.Hands[0].Get();
	auto* Off = Blade.Scabbard.Hands[1].Get();
	if (!Main || !Off) { return; }
	if (Steel >= 0 && Steel < 3.65f)
	{
		const FTransform Grip = House->SwordGrip();
		// Use exactly the combat grip anchors and fixed glove rolls after
		// contact. A world-space wrist blend alone can pass through the guard.
		const double Reach = FMath::SmoothStep(.18f,.74f,Steel);
		const double Support = FMath::SmoothStep(1.83f,2.34f,Steel);
		const FTransform Strong = FFellHarness::GrippingHand(Grip,Base,false);
		const FTransform Weak = FFellHarness::GrippingHand(Grip,Base,true);
		Right.BlendWith(Strong,Reach);
		Right.AddToTranslation(Base.TransformVector(FVector(9,5,10))*FMath::Sin(Reach*UE_PI));
		Left.BlendWith(Weak,Support);
		Left.AddToTranslation(Base.TransformVector(FVector(15,-1,6))*FMath::Sin(Support*UE_PI));
		// The chapel sword drives both wrists until the handoff at 3.65 s.
		// Seat the little finger first, then finish the wrap with the thumb.
		auto Close = [&](UPoseableMeshComponent& Hand, const FTransform& Wrist, int32 Side,
			double StartTime, double EndTime, double Extension)
		{
			Hand.SetWorldTransform(Wrist);
			// Close towards the same wrap as the combat grip, which takes over at 3.65 s.
			const double Across = Wrist.GetRotation().GetAxisX().Dot(Grip.GetUnitAxis(EAxis::Z));
			const double Tilt = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Across,-1.,1.)));
			Blade.CastHand.Wrap(Hand,Tilt,Blade.Tension[Side]);
			const double Progress = (Steel-StartTime)/(EndTime-StartTime);
			const double Seat = FMath::SmoothStep(.59,1.,Progress);
			Blade.CastHand.GripContact.Cylinder(Hand,Grip.GetLocation(),Grip.GetUnitAxis(EAxis::Z),
				FFellGripContact::SwordRadius[Side],Seat);
			for (int32 I = 0; I < Hand.BoneSpaceTransforms.Num(); ++I)
			{
				const double Delay = 2.*Blade.FingerDelay[I];
				const double Open = Extension*(1.-FMath::SmoothStep(Delay,.68+Delay,Progress));
				Hand.BoneSpaceTransforms[I].BlendWith(Blade.FingersOpen[I],Open);
			}
			Blade.CastHand.FinishPose(Hand,Seat,Tilt);
		};
		Close(*Main,Right,0,.64,.82,.80);
		Close(*Off,Left,1,2.21,2.43,.74);
		return;
	}
	if (Age < 4)
	{
		Main->SetVisibility(false);
		Off->SetVisibility(false);
		return;
	}
	const bool Pour = Flame >= 0 && Flame < FellKindle::Lower && Blade.Glove;
	const bool Handle = House && !bScene && House->Reach() > .001f;
	if (Epilogue && !Handle)
	{
		Epilogue->Pose(Left,*Off,Blade.CastHand,Right,*Main);
		return;
	}
	if (Inspect < 0 && !Handle && !Pour) { return; }
	FMinimalViewInfo View;
	Knight.CalcCamera(0,View);
	const FTransform Eye(View.Rotation,View.Location);
	if (Pour)
	{
		Blade.CastHand.Pour(*Blade.Glove,*Blade.Fire,Left,Eye,House->Torch(),Flame);
		return;
	}
	if (Handle && Blade.IsSheathed())
	{
		Blade.CastHand.Push(*Main,Right,Eye,House->HandContact(1.),1.,House->Reach(),House->Flatten());
	}
	if (Handle) { return; }
	const FTransform Cube = Storm->GetCube()->GetComponentTransform();
	const double ApproachYaw = (Storm->Target()-Knight.GetPawnViewLocation()).Rotation().Yaw;
	FellCubeMotion::Support(Left,*Off,Blade.CastHand,Eye,Cube,ApproachYaw,Inspect,Burn);
}

#undef LOCTEXT_NAMESPACE
