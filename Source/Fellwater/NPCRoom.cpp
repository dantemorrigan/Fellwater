#include "NPCRoom.h"

#include "Animation/MorphTarget.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "FellLevel.h"
#include "FellDialogue.h"
#include "FellInterface.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundWave.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"

#define LOCTEXT_NAMESPACE "FellRoom"

namespace
{
	// A reused mixer source can report the previous clip's percentage during
	// startup. Ignore impossible leads and allow the next valid callback to
	// correct in either direction. Interpolate for at most one audio buffer.
	constexpr float LineTime(float Age, float Predicted, float Heard)
	{
		if (Heard < 0.f || Heard > Age + .12f) { return Age; }
		return FMath::Clamp(Predicted, Heard, Heard + .022f);
	}

	static_assert(LineTime(.01f, .01f, 5.21f) == .01f);
	static_assert(LineTime(.75f, 1.686f, .725f) < .75f);
	static_assert(LineTime(1.f, 5.21f, .96f) < 1.f);
}

ANPCRoomMode::ANPCRoomMode()
{
	DefaultPawnClass = ARoomObserver::StaticClass();
	HUDClass = ANPCRoomHUD::StaticClass();
}

ARowanNPC::ARowanNPC()
{
	PrimaryActorTick.bCanEverTick = true;
	auto* Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Space"));
	SetRootComponent(Capsule);
	// The feet stay at Z=0. Keep the horizontal sweep 5 cm above the lane.
	Capsule->InitCapsuleSize(34, 85);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	Body = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Rowan"));
	Body->SetupAttachment(Capsule);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetRelativeLocation(FVector(0,0,-90));
	Body->SetBoundsScale(1.6f);
	Body->SetReceivesDecals(false);

	// The porch light falls behind the speaker at both ends of the lane.
	SkyFill = CreateDefaultSubobject<UPointLightComponent>(TEXT("Sky bounce"));
	SkyFill->SetupAttachment(Capsule);
	SkyFill->SetMobility(EComponentMobility::Movable);
	SkyFill->SetRelativeLocation(FVector(106., -48., 105.));
	SkyFill->SetIntensityUnits(ELightUnits::Candelas);
	SkyFill->SetIntensity(0.f);
	SkyFill->SetLightColor(FLinearColor(.78f, .86f, 1.f));
	SkyFill->SetSourceRadius(28.f);
	SkyFill->SetAttenuationRadius(182.f);
	SkyFill->SetCastShadows(false);
	SkyFill->SetVolumetricScatteringIntensity(0.f);
}

void ARowanNPC::BeginPlay()
{
	Super::BeginPlay();
	Body->SetSkinnedAssetAndUpdate(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Dale/Rowan/SK_Rowan.SK_Rowan")));
	if (!Motion.Initialize(*Body))
	{
		UE_LOG(LogTemp, Error, TEXT("Rowan could not load the shepherd rig or actions"));
		Destroy();
		return;
	}
	Motion.Pose(ERowanMove::Idle, 0, 0);
	for (int32 I = 1; I <= 5; ++I)
	{
		const FString Path = FString::Printf(TEXT("/Game/Dale/Audio/Gravel%d.Gravel%d"), I, I);
		if (auto* Sound = LoadObject<USoundWave>(nullptr, *Path)) { Footsteps.Add(Sound); }
	}
}

FVector ARowanNPC::Face() const
{
	return Motion.Eyes();
}

void ARowanNPC::PickGoal(const FVector& Player)
{
	const FVector Here = GetActorLocation();
	Goal = FVector(0, Here.Y > 0 ? -570 : 570, Here.Z);
	if (State == ERowanState::Panic)
	{
		// Pick the nearer refuge if it leads away from the player.
		double Best = -DBL_MAX;
		for (double X : {-465., 465.})
		for (double Y : {-330., 330.})
		{
			const FVector Refuge(X,Y,Here.Z);
			const double Travel = FVector::Dist2D(Here, Refuge);
			const double Score = FVector::Dist2D(Player, Refuge) - .35*Travel;
			if (Travel > 250 && Score > Best) { Goal = Refuge; Best = Score; }
		}
	}
}

void ARowanNPC::Change(ERowanState Next)
{
	if (State == ERowanState::Dead) { return; }
	if (State == ERowanState::Talk) { GetWorld()->GetSubsystem<UFellDialogue>()->Skip(*this); }
	State = Next;
	Age = Stride = Relief = 0;
	if (Next == ERowanState::Dead) { SetActorEnableCollision(false); }
	if (Next == ERowanState::Panic) { Scared = true; }
	if (APawn* Player = UGameplayStatics::GetPlayerPawn(this,0)) { PickGoal(Player->GetActorLocation()); }
}

void ARowanNPC::Say(FName Line)
{
	Change(ERowanState::Talk);
	SpeechTime = 0.f;
	Motion.BeginLine(Line);
	if (FPackageName::DoesPackageExist(TEXT("/Game/Dale/Audio/Dialogue/") + Line.ToString()))
	{
		GetWorld()->GetSubsystem<UFellDialogue>()->Play(*this, {Line, {}, {}});
	}
}

void ARowanNPC::Reassure()
{
	Scared = false;
	Change(ERowanState::Idle);
	Relief = 1.75f;
}

ERowanMove ARowanNPC::FollowLane(float Dt, const FVector& Player)
{
	const FVector Here = GetActorLocation();
	const ERowanMove Rest = Scared ? ERowanMove::Wary : ERowanMove::Idle;
	const bool Panic = State == ERowanState::Panic;
	const bool Arrived = FVector::Dist2D(Here, Goal) < 28;
	if (Panic && (Arrived || Age >= 5.f))
	{
		Change(ERowanState::Idle);
		return Rest;
	}
	if (Arrived) { PickGoal(Player); }

	const FVector Direction = (Goal - Here).GetSafeNormal2D();
	const float Yaw = FMath::FixedTurn(float(GetActorRotation().Yaw), float(Direction.Rotation().Yaw), Dt * 320.f);
	SetActorRotation(FRotator(0, Yaw, 0));
	if (GetActorForwardVector().Dot(Direction) < .95) { return Rest; }

	const bool Walk = State == ERowanState::Walk;
	const float Speed = Walk ? 131.f : 320.f;
	const FVector Target = Here + Direction * FMath::Min(double(Speed * Dt), FVector::Dist2D(Here, Goal));
	FHitResult Hit;
	SetActorLocation(Target, true, &Hit);
	if (Hit.bBlockingHit && Hit.GetComponent() && Hit.ImpactNormal.Z > .95 &&
		Hit.GetComponent()->GetBounds().GetBox().Max.Z < Here.Z - 75.)
	{
		// Retry a grazing floor contact without ignoring any other solid or the player.
		auto* Capsule = CastChecked<UCapsuleComponent>(GetRootComponent());
		UPrimitiveComponent* Floor = Hit.GetComponent();
		Capsule->IgnoreComponentWhenMoving(Floor, true);
		SetActorLocation(Target, true, &Hit);
		Capsule->IgnoreComponentWhenMoving(Floor, false);
	}
	if (Hit.bBlockingHit)
	{
		UE_LOG(LogTemp, Verbose, TEXT("Rowan blocked by %s at %s"), *GetNameSafe(Hit.GetActor()), *Here.ToString());
		if (Panic) { PickGoal(Player); }
		else { Change(ERowanState::Idle); }
		return Rest;
	}

	const float HalfStride = Walk ? .50f : .3125f;
	const int32 Beat = FMath::FloorToInt(Stride / HalfStride);
	Stride += FVector::Dist2D(Here, GetActorLocation()) / Speed;
	if (!Footsteps.IsEmpty() && FMath::FloorToInt(Stride / HalfStride) != Beat)
	{
		const float Level = FMath::Clamp(250.f / FMath::Max(1.f, float(FVector::Dist2D(Player, Here))), .18f, 1.f);
		UGameplayStatics::PlaySoundAtLocation(this, Footsteps[Beat % Footsteps.Num()], Here, Level * (Walk ? .24f : .38f));
	}
	return Walk ? ERowanMove::Walk : ERowanMove::Run;
}

void ARowanNPC::Tick(float Dt)
{
	Super::Tick(Dt);
	APawn* Player = UGameplayStatics::GetPlayerPawn(this,0);
	if (!Player) { return; }
	Age += Dt;
	const FVector Eye = Player->GetActorLocation();
	const FVector Here = GetActorLocation();
	const bool Panic = State == ERowanState::Panic;
	const bool Patrol = State == ERowanState::Walk || State == ERowanState::Run;
	const float Shade = FMath::SmoothStep(175.f, 475.f, float(Here.Size2D()));
	const float Fill = State == ERowanState::Talk ? .32f + 3.65f * Shade : 0.f;
	SkyFill->SetIntensity(FMath::FInterpConstantTo(SkyFill->Intensity, Fill, Dt, 12.f));
	ERowanMove Move = Scared ? ERowanMove::Wary : ERowanMove::Idle;
	float Time = Age;
	if (State == ERowanState::Dead) { Move = ERowanMove::Fall; }
	else if (Panic && Age < .63f) { Move = ERowanMove::Flinch; }
	else if (Panic || Patrol)
	{
		Move = FollowLane(Dt, Eye);
		Time = (Move == ERowanMove::Walk || Move == ERowanMove::Run) ? Stride : Age;
	}
	else
	{
		const bool Talking = State == ERowanState::Talk;
		if (Talking || FVector::Dist2D(Eye,Here) < 470)
		{
			const float Target = float((Eye-Here).Rotation().Yaw);
			const float Rate = Talking ? 330.f : 135.f;
			SetActorRotation(FRotator(0, FMath::FixedTurn(float(GetActorRotation().Yaw), Target, Dt*Rate),0));
		}
		const auto* Voice = GetWorld()->GetSubsystem<UFellDialogue>();
		if (Talking && Voice->IsSpeaking())
		{
			Move = ERowanMove::Speak;
			SpeechTime = LineTime(Age, SpeechTime + Dt, Voice->PlaybackPosition());
			Time = SpeechTime;
		}
		else if (Age < Relief) { Move = ERowanMove::Relieved; }
	}
	Motion.LookAt(State == ERowanState::Talk ? Face() + (Eye-Here).GetSafeNormal2D()*112. : Player->GetPawnViewLocation());
	Motion.Pose(Move, Time, Dt);
}


ARoomObserver::ARoomObserver()
{
	PrimaryActorTick.bCanEverTick = true;
	BaseEyeHeight = 72;
	GetCharacterMovement()->MaxWalkSpeed = 450;
}

void ARoomObserver::BeginPlay()
{
	Super::BeginPlay();
	ResetRoom();
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("NPCRoomReview"))) { ReviewTime = 0; }
#endif
}

void ARoomObserver::ResetRoom()
{
	Dialogue.Reset();
	if (IsValid(Rowan)) { Rowan->Destroy(); }
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocationAndRotation(FVector(-280,0,100), FRotator::ZeroRotator);
	if (Controller) { Controller->SetControlRotation(FRotator(-13,0,0)); }
	Closeup = 0;
	Rowan = GetWorld()->SpawnActor<ARowanNPC>(FVector(0,0,90), FRotator(0,180,0));
}

bool ARoomObserver::CanTalk() const
{
	return IsValid(Rowan) && Rowan->State != ERowanState::Dead && Rowan->State != ERowanState::Panic &&
		FVector::Dist2D(GetActorLocation(), Rowan->GetActorLocation()) <= 345 &&
		GetActorForwardVector().Dot((Rowan->GetActorLocation()-GetActorLocation()).GetSafeNormal2D()) > .65;
}

void ARoomObserver::Respond(int32 Index)
{
	switch (Dialogue.Choose(Index))
	{
	case ENPCReply::Continue: Rowan->Say(Dialogue.VoiceLine()); return;
	case ENPCReply::Walk: Rowan->Change(ERowanState::Walk); return;
	case ENPCReply::Run: Rowan->Change(ERowanState::Run); return;
	case ENPCReply::Panic: Rowan->Change(ERowanState::Panic); return;
	case ENPCReply::Calm: Rowan->Reassure(); return;
	case ENPCReply::Leave: break;
	}
	Rowan->Change(ERowanState::Idle);
}

void ARoomObserver::Tick(float Dt)
{
	Super::Tick(Dt);
	auto* PC = Cast<APlayerController>(Controller);
	if (!PC) { return; }
#if !UE_BUILD_SHIPPING
	if (ReviewTime >= 0 && IsValid(Rowan)) { Review(Dt); }
#endif
	auto Press = [PC](FKey Key) { return PC->WasInputKeyJustPressed(Key); };
	const bool Back = Press(EKeys::Escape) || Press(EKeys::Gamepad_Special_Right);
	if (Press(EKeys::R) || Press(EKeys::Gamepad_Special_Left)) { ResetRoom(); return; }
	if (Back)
	{
		if (IsValid(Rowan) && Rowan->State == ERowanState::Talk) { Rowan->Change(ERowanState::Idle); }
		else { UGameplayStatics::OpenLevel(this, FName(FellLevel::Valley)); }
		return;
	}
	if (!IsValid(Rowan)) { return; }
	if (Rowan->State == ERowanState::Talk)
	{
		if (Press(EKeys::Up) || Press(EKeys::W) || Press(EKeys::Gamepad_DPad_Up)) { Dialogue.Step(-1); }
		if (Press(EKeys::Down) || Press(EKeys::S) || Press(EKeys::Gamepad_DPad_Down)) { Dialogue.Step(1); }
		if (Press(EKeys::E) || Press(EKeys::Enter)) { Respond(Dialogue.Selected()); }
		else if (Press(EKeys::One) || Press(EKeys::Gamepad_FaceButton_Top)) { Respond(0); }
		else if (Press(EKeys::Two) || Press(EKeys::Gamepad_FaceButton_Left)) { Respond(1); }
		else if (Press(EKeys::Three) || Press(EKeys::Gamepad_FaceButton_Right)) { Respond(2); }
		else if (Press(EKeys::Four) || Press(EKeys::Gamepad_FaceButton_Bottom)) { Respond(3); }
		return;
	}
	if ((Press(EKeys::E) || Press(EKeys::Gamepad_FaceButton_Bottom)) && CanTalk())
	{
		GetCharacterMovement()->StopMovementImmediately();
		Dialogue.Begin(Rowan->Scared);
		Rowan->Say(Dialogue.VoiceLine());
		return;
	}
	const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
	const FKey Pad[] = { EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
		EKeys::Gamepad_DPad_Down, EKeys::Gamepad_FaceButton_Top };
	for (int32 I=0; I<5; ++I)
	{
		if (Press(Keys[I]) || Press(Pad[I])) { Rowan->Change(static_cast<ERowanState>(I)); }
	}
	auto Axis = [PC](FKey Key) { return PC->GetInputAnalogKeyState(Key); };
	auto Held = [PC](FKey Key) { return PC->IsInputKeyDown(Key) ? 1.f : 0.f; };
	AddMovementInput(GetActorForwardVector(), Held(EKeys::W)-Held(EKeys::S)+Axis(EKeys::Gamepad_LeftY));
	AddMovementInput(GetActorRightVector(), Held(EKeys::D)-Held(EKeys::A)+Axis(EKeys::Gamepad_LeftX));
	float X,Y;
	PC->GetInputMouseDelta(X,Y);
	FRotator Look = PC->GetControlRotation().GetNormalized();
	Look.Yaw += X*1.8 + 155.*Dt*Axis(EKeys::Gamepad_RightX);
	Look.Pitch = FMath::Clamp(Look.Pitch + Y*1.8 - 108.*Dt*Axis(EKeys::Gamepad_RightY), -88., 88.);
	PC->SetControlRotation(Look);
}

void ARoomObserver::CalcCamera(float Dt, FMinimalViewInfo& Out)
{
	Super::CalcCamera(Dt, Out);
	if (!IsValid(Rowan)) { return; }
	const bool Talking = Rowan->State == ERowanState::Talk;
	if (Talking)
	{
		const FVector Forward = (Rowan->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
		const FVector Target = Rowan->Face() - Forward*112;
		Portrait = Closeup == 0 ? Target : FMath::VInterpTo(Portrait, Target, Dt, 5);
		Framing = Forward.Rotation() + FRotator(-5.8,9.6,0);
	}
	Closeup = FMath::FInterpConstantTo(Closeup, Talking ? 1.f : 0.f, Dt, 3.5f);
	const float Blend = FMath::SmoothStep(0.f, 1.f, Closeup);
	Out.Location = FMath::Lerp(Out.Location, Portrait, Blend);
	Out.Rotation = FQuat::Slerp(Out.Rotation.Quaternion(), Framing.Quaternion(), Blend).Rotator();
	Out.FOV = FMath::Lerp(81.f, 51.f, Blend);
#if !UE_BUILD_SHIPPING
	if (ReviewTime > 31.1f)
	{
		const bool Profile = ReviewTime > 35.6f;
		const FVector Center = Rowan->Face() + FVector(Profile ? 10. : 0., 0., -3.);
		Out.Location = Center + (Profile ? FVector(0., ReviewTime < 37.f ? -62. : 62., 0.) : FVector(-79., 0., 3.));
		Out.Rotation = (Center - Out.Location).Rotation();
		Out.FOV = Profile ? 32.f : 28.f;
	}
#endif
}

void ANPCRoomHUD::DrawHUD()
{
	Super::DrawHUD();
	const auto* Observer = Cast<ARoomObserver>(GetOwningPawn());
	if (!Observer || !Canvas || !IsValid(Observer->Rowan)) { return; }
#if !UE_BUILD_SHIPPING
	if (Observer->CleanView()) { return; }
#endif
	const auto State = Observer->Rowan->State;
	if (State == ERowanState::Talk) { Observer->Dialogue.Draw(Canvas); return; }
	const float S = FellUI::CanvasScale(Canvas->SizeX, Canvas->SizeY, .94f) * 1.5f;
	using namespace FellUI;
	const bool Nearby = Observer->CanTalk();
	const FText Prompt = State == ERowanState::Dead ? LOCTEXT("Reset","[ R / View ]    Reset") :
		!Nearby ? LOCTEXT("Lane","Shepherd's Lane") : Observer->Rowan->Scared ?
		LOCTEXT("Soothe","[ E / A ]    Reassure Rowan") : LOCTEXT("Talk","[ E / A ]    Talk to Rowan");
	const float Y = Canvas->SizeY - 92*S;
	auto* Font = FellHintStyle::Face(EFace::Book, 18*S);
	DrawRect(Ink.CopyWithNewOpacity(.82f), 36*S,Y, Canvas->K2_StrLen(Font, Prompt.ToString()).X+40*S,48*S);
	DrawRect(Gold,36*S,Y,2*S,48*S);
	DrawText(Prompt.ToString(), Light,56*S,Y+6*S,Font);
	DrawText(LOCTEXT("Keys","1  Idle     2  Walk     3  Run     4  Panic     5  Fall      R  Reset      Esc  Exit").ToString(),
		Bone,36*S,Y+51*S,FellHintStyle::Face(EFace::Book,12*S));
}

#if !UE_BUILD_SHIPPING
void ARowanNPC::LogExpression() const
{
	FString Shapes;
	for (const auto& Pair : Body->ActiveMorphTargets)
	{
		Shapes += FString::Printf(TEXT(" %s=%.2f"), *Pair.Key->GetName(), Body->MorphTargetWeights[Pair.Value]);
	}
	UE_LOG(LogTemp,Display,TEXT("Rowan: voice %.3f face %.3f%s"),
		GetWorld()->GetSubsystem<UFellDialogue>()->PlaybackPosition(), SpeechTime, *Shapes);
}

void ARoomObserver::Review(float Dt)
{
	// Run before handling reset and escape so a held key still gets its release.
	if (ReviewTime == 0 && (FAssetCompilingManager::Get().GetNumRemainingAssets() ||
		(GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs()))) { return; }
	const float Previous = ReviewTime;
	ReviewTime += FMath::Min(Dt, .06f);
	auto At = [&](float T) { return Previous < T && ReviewTime >= T; };
	auto Press = [&](float T, FKey Key)
	{
		const bool Down = At(T);
		if (!Down && !At(T+.1f)) { return; }
		CastChecked<APlayerController>(Controller)->InputKey(FInputKeyEventArgs(nullptr,
			FInputDeviceId::CreateFromInternalId(0), Key, Down ? IE_Pressed : IE_Released,
			Down ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
	};
	auto Check = [&](float T, ERowanState Expected, const TCHAR* Name = nullptr)
	{
		if (!At(T)) { return; }
		UE_LOG(LogTemp,Display,TEXT("NPC review %.1f state %d expected %d at %s head %s fps %.1f"),T,
			int32(Rowan->State),int32(Expected),*Rowan->GetActorLocation().ToString(),*Rowan->Face().ToString(),1.f/Dt);
		if (Name)
		{
			if (Expected == ERowanState::Talk) { Rowan->LogExpression(); }
			const FString Path = FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name;
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Path), true, false, false, FIntRect(), true);
		}
	};
	Check(1.4f, ERowanState::Idle, TEXT("NPCLane.png"));
	Check(2, ERowanState::Idle, TEXT("NPCIdle.png"));
	Press(3,EKeys::E);
	Check(4, ERowanState::Talk, TEXT("NPCTalk.png"));
	Press(6,EKeys::Down);
	Press(6.4f,EKeys::Enter);
	Check(7.6f, ERowanState::Talk, TEXT("NPCOven.png"));
	Press(8,EKeys::One);
	Press(9,EKeys::Two);
	Press(10,EKeys::Two);
	Check(11, ERowanState::Walk, TEXT("NPCWalk.png"));
	Press(11.5f,EKeys::Three);
	Check(12.2f, ERowanState::Run);
	Press(13,EKeys::R);
	Press(13.6f,EKeys::E);
	Press(14.5f,EKeys::Three);
	Check(14.87f, ERowanState::Panic, TEXT("NPCFlinch.png"));
	Check(16, ERowanState::Panic, TEXT("NPCFlee.png"));
	if (At(18))
	{
		const FVector Refuge = Rowan->GetActorLocation();
		SetActorLocation(FVector(Refuge.X-230, Refuge.Y, GetActorLocation().Z));
		Controller->SetControlRotation(FRotator(-12,0,0));
	}
	Press(19,EKeys::E);
	Check(20, ERowanState::Talk, TEXT("NPCFear.png"));
	Press(20.4f,EKeys::Two);
	Press(21.3f,EKeys::One);
	Check(22, ERowanState::Idle);
	Press(23.3f,EKeys::E);
	Check(24.6f, ERowanState::Talk, TEXT("NPCSafe.png"));
	Press(25,EKeys::Four);
	Press(25.6f,EKeys::R);
	Press(26.5f,EKeys::Five);
	Press(28.7f,EKeys::E);
	Check(29, ERowanState::Dead, TEXT("NPCDeath.png"));
	Press(30,EKeys::R);
	Check(31, ERowanState::Idle);
	Check(31.7f, ERowanState::Idle, TEXT("NPCNeutral.png"));
	Press(32.1f,EKeys::E);
	if (ReviewTime > 32.1f && ReviewTime < 35.6f)
	{
		// Use the speech clock so a slow screenshot write cannot shift the B in "black".
		const float Now = Rowan->LineSeconds();
		auto Mouth = [&](float Cue, const TCHAR* Name)
		{
			if (PreviousLineTime < Cue && Now >= Cue) { Check(ReviewTime, ERowanState::Talk, Name); }
		};
		Mouth(.73f, TEXT("NPCRound.png"));
		Mouth(1.235f, TEXT("NPCSeal.png"));
		Mouth(2.91f, TEXT("NPCVowel.png"));
		PreviousLineTime = Now;
	}
	Check(36.4f, ERowanState::Talk, TEXT("NPCProfileLeft.png"));
	Check(37.9f, ERowanState::Talk, TEXT("NPCProfileRight.png"));
	if (ReviewTime > 38.3f)
	{
		ReviewTime = -1;
		if (FParse::Param(FCommandLine::Get(), TEXT("ExitAfterReview"))) { FPlatformMisc::RequestExit(false); }
	}
}
#endif

#undef LOCTEXT_NAMESPACE
