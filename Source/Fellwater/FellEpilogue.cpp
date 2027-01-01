#include "FellEpilogue.h"

#include "FellCastHand.h"
#include "FellChapel.h"
#include "FellCubeAudio.h"
#include "FellCubeMotion.h"
#include "FellLevel.h"
#include "FellSoundscape.h"
#include "FellStory.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "Camera/CameraTypes.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWave.h"

#define LOCTEXT_NAMESPACE "FellEpilogue"

float FellMirrorInput(APlayerController& Pad, float Dt, FRotator& Spin, bool& PadInput)
{
	float X, Y;
	Pad.GetInputMouseDelta(X,Y);
	auto Axis = [&Pad](FKey Key)
	{
		const float Value = Pad.GetInputAnalogKeyState(Key);
		return FMath::Abs(Value) > .14f ? Value : 0.f;
	};
	const float Turn = Axis(EKeys::Gamepad_RightX), Tilt = Axis(EKeys::Gamepad_RightY);
	if (Turn || Tilt) { PadInput = true; }
	else if (X || Y) { PadInput = false; }
	const double Yaw = Turn*Dt*117 + X*1.55;
	const double Pitch = Tilt*Dt*100 - Y*1.55;
	Spin.Yaw = FRotator::NormalizeAxis(Spin.Yaw + Yaw);
	Spin.Pitch = FRotator::NormalizeAxis(Spin.Pitch + Pitch);
	return float(FVector2D(Yaw,Pitch).Size()/FMath::Max(.001f,Dt));
}

FFellEpilogue::FFellEpilogue(AFellwaterWalker& Owner, FFellChapel* Chapel)
	: Knight(Owner), House(Chapel)
{
	if (House)
	{
		PrepareMirror();
		UE_LOG(LogTemp,Display,TEXT("Story: Moonfall encounter finished, control restored"));
	}
	else { PrepareGate(); }
}

void FFellEpilogue::Lock(FSwordInput& Input)
{
	Entry = Knight.GetControlRotation().GetNormalized();
	Knight.StopJumping();
	Knight.ConsumeMovementInputVector();
	Knight.GetCharacterMovement()->StopMovementImmediately();
	// Clear an interrupted cast or swing and request one normal reverse draw.
	Knight.Sword->ResetView();
	Input = {};
	Input.Draw = !Knight.Sword->IsSheathed();
}

void FFellEpilogue::Sound(const TCHAR* Path, float Level, float Pitch) const
{
	const float Gain = Level*UFellSoundscape::EffectsVolumeFor(Knight.GetWorld());
	if (Gain <= 0.f) { return; }
	if (auto* Wave = LoadObject<USoundWave>(nullptr,Path))
	{
		UGameplayStatics::PlaySound2D(&Knight,Wave,Gain,Pitch,0.f,nullptr,&Knight,false);
	}
}

void FFellEpilogue::Tick(APlayerController& Pad, float Dt, bool, FSwordInput& Input, FText& Hint)
{
	if (bTravelling) { return; }
	if (Locked()) { Input = {}; }
	if (!House)
	{
		Approach(Pad,Dt,Input,Hint);
		return;
	}
	if (OutsideTime < 0.f)
	{
		if (!House->Outside() || Knight.GetCharacterMovement()->IsFalling()) { return; }
		Lock(Input);
		OutsideTime = 0.f;
		Clouds = FellCloudBank(Knight.GetWorld(),House->ExitApproach()+FVector(2370,-410,9100));
		Sound(TEXT("/Game/Dale/Storm/CubePull.CubePull"),.27f,.56f);
		UE_LOG(LogTemp,Display,TEXT("Story: crossed Moonfall porch at %s"),*Knight.GetActorLocation().ToCompactString());
	}
	OutsideTime += Dt;
	const float Cover = FMath::SmoothStep(0.f,2.8f,OutsideTime);
	if (Clouds.IsValid() && OutsideTime - Dt < 2.8f)
	{
		Clouds->SetScalarParameterValue(TEXT("Thickness"),.038f*Cover);
	}
	// Glance up over the canopy and follow the hand back into view.
	const float Rise = FMath::SmoothStep(0.f,1.23f,OutsideTime);
	const float Lower = FMath::SmoothStep(1.62f,2.92f,OutsideTime);
	const double Pitch = FMath::Lerp(FMath::Lerp(Entry.Pitch,26.,Rise),-6.,Lower);
	Pad.SetControlRotation(FRotator(Pitch,Entry.Yaw,0));
	Knight.Soundscape->StoryAmbience = (1.f-.63f*Cover)*(1.f-FMath::SmoothStep(.9f,1.65f,Burn));
	if (OutsideTime > 2.f && Knight.Sword->IsSheathed()) { Lift(Pad,Dt,Hint); }
}

void FFellEpilogue::PrepareMirror()
{
	Resonance = MakeShared<FFellCubeAudio>();
	Resonance->Init(&Knight);
	Resonance->SkipPickup();
	auto* Mirror = NewObject<UStaticMeshComponent>(&Knight);
	Mirror->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Dale/Storm/SM_Obsidian.SM_Obsidian")));
	Mirror->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_Obsidian.M_Obsidian")));
	Mirror->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mirror->SetGenerateOverlapEvents(false);
	Mirror->SetCastShadow(false);
	Mirror->SetVisibleInRayTracing(false);
	Mirror->SetVisibility(false);
	Mirror->RegisterComponent();
	Surface = Mirror->CreateDynamicMaterialInstance(0);
	Cube = Mirror;

	auto* Mist = NewObject<UStaticMeshComponent>(&Knight);
	Mist->SetupAttachment(Mirror);
	Mist->SetRelativeScale3D(FVector(1.24));
	Mist->SetStaticMesh(Mirror->GetStaticMesh());
	Mist->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_EdgeMist.M_EdgeMist")));
	Mist->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mist->SetCastShadow(false);
	Mist->SetVisibleInRayTracing(false);
	Mist->SetVisibility(false);
	Mist->RegisterComponent();
	Edge = Mist->CreateDynamicMaterialInstance(0);
	Veil = Mist;

	auto* Glow = NewObject<UPointLightComponent>(&Knight);
	Glow->SetIntensity(0.f);
	Glow->SetCastShadows(false);
	Glow->RegisterComponent();
	Bounce = Glow;
}

UMaterialInstanceDynamic* FellCloudBank(UWorld* World, FVector Center)
{
	// Reuse the billowing bank from the keep. Its shader ray-marches in
	// actor space, so the centre must stay over the forest as the eyes move.
	AActor* Bank = World->SpawnActor<AActor>();
	if (!Bank) { return nullptr; }
	auto* Sky = NewObject<UStaticMeshComponent>(Bank);
	Bank->SetRootComponent(Sky);
	Sky->SetWorldTransform(FTransform(FQuat::Identity,Center,FVector(356)));
	Sky->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Sky->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Hearth/M_BlackspireVeil.M_BlackspireVeil")));
	Sky->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sky->SetGenerateOverlapEvents(false);
	Sky->SetCastShadow(false);
	Sky->SetVisibleInRayTracing(false);
	Sky->RegisterComponent();
	auto* Cloud = Sky->CreateDynamicMaterialInstance(0);
	if (Cloud)
	{
		Cloud->SetScalarParameterValue(TEXT("Thickness"),0.f);
		Cloud->SetScalarParameterValue(TEXT("Speed"),1.72f);
	}
	return Cloud;
}

void FFellEpilogue::Lift(APlayerController& Pad, float Dt, FText& Hint)
{
	// Re-enter the authored Cast.blend motion with the cube already in
	// the glove, leaving out the valley's kneel and ground pickup.
	if (Inspect < 0.f)
	{
		Inspect = 2.32f;
		Cube->SetVisibility(true,true);
		Knight.Pulse(.15f,.29f,.17f);
	}
	Inspect += Dt;
	float Speed = 0.f;
	if (Inspect >= FellCubeMotion::InspectReady && Burn < 0.f)
	{
		Speed = FellMirrorInput(Pad,Dt,Spin,Knight.bPadInput);
		const double Cone = Hold > 0.f ? 17. : 14.;
		if (Spin.Vector().X >= FMath::Cos(FMath::DegreesToRadians(Cone)))
		{
			Hold += Dt;
			if (Hold >= FellCubeMotion::GazeDuration)
			{
				Burn = FellCubeMotion::Ignition;
				Knight.Pulse(.21f,.56f,.12f);
				UE_LOG(LogTemp,Display,TEXT("Story: returning mirror activated, Hearth next"));
			}
		}
		else
		{
			Hold = 0.f;
			Hint = Knight.bPadInput ? LOCTEXT("ReturnPad","[Right Stick] Rotate") : LOCTEXT("ReturnMouse","[Mouse] Rotate");
		}
	}
	if (Burn >= 0.f)
	{
		Burn += Dt;
		if (Burn >= 3.9f && Burn-Dt < 3.9f) { Knight.Pulse(.78f,.45f,.63f); }
		if (Burn >= 5.f)
		{
			bTravelling = true;
			Knight.Story->Travel(FName(FellLevel::Hearth));
			return;
		}
	}
	FMinimalViewInfo View;
	Knight.CalcCamera(0,View);
	SetMirror(View);
	Resonance->Update(Dt,Inspect,Burn,Speed,FMath::Min(1.f,Hold/FellCubeMotion::GazeDuration));
}

void FFellEpilogue::SetMirror(const FMinimalViewInfo& View)
{
	const float Raise = FMath::SmoothStep(2.32f,3.45f,Inspect);
	const float Glow = FMath::Min(1.f,Hold/FellCubeMotion::GazeDuration);
	if (Burn < 0.f)
	{
		const FTransform Eye(View.Rotation,View.Location);
		FTransform Held = FellCubeMotion::Cube(Eye,FVector::ZeroVector,Entry.Yaw,Spin,Inspect);
		Held.AddToTranslation(View.Rotation.RotateVector(FVector(-9,-17,-53))*(1.-Raise));
		Held.SetScale3D(FVector(.01*FellCubeMotion::SideCm));
		Cube->SetWorldTransform(Held);
	}
	const FTransform& Mirror = Cube->GetComponentTransform();
	if (Surface.IsValid())
	{
		FellCubeMotion::MirrorSurface(*Surface.Get(),Mirror,View,Burn,Glow,FMath::SmoothStep(3.52f,4.84f,Inspect));
	}
	if (Edge.IsValid())
	{
		const FVector EyeInMist = Veil->GetComponentTransform().InverseTransformPosition(View.Location)/50.;
		Edge->SetVectorParameterValue(TEXT("LocalEye"),FLinearColor(EyeInMist));
		Edge->SetVectorParameterValue(TEXT("ForwardAxis"),FLinearColor(Mirror.GetUnitAxis(EAxis::X)));
		Edge->SetVectorParameterValue(TEXT("RightAxis"),FLinearColor(Mirror.GetUnitAxis(EAxis::Y)));
	}
	FellCubeMotion::ReflectStarlight(*Bounce.Get(),Mirror.GetLocation(),View.Rotation,Inspect,Burn,Glow,Raise);
}

float FFellEpilogue::Fade() const
{
	return FMath::SmoothStep(4.38f,4.95f,Burn);
}

double FFellEpilogue::GateLean() const
{
	const double Meet = FMath::SmoothStep(.23, 1., double(Reach));
	const double Load = FMath::SmoothStep(.03, 1.36, double(Opening));
	const double Drive = FMath::SmoothStep(.35f,.87f,Opening)*(1.-FMath::SmoothStep(1.95f,2.78f,Opening));
	return Meet * (.80 + .20 * Load + .16 * Drive);
}

// The torso stays square to the gate. As the neck turns, the eyes travel
// over the near shoulder and lift slightly clear of the gorget.
static FVector GateGlance(double Yaw, double Lean, double PushYaw)
{
	const double Side = FMath::Sin(FMath::DegreesToRadians(Yaw-PushYaw));
	return FRotator(0,PushYaw,0).RotateVector(FVector(0., 10. * Side, 2. * Side * Side)) * Lean;
}

void FFellEpilogue::AlignBody(FTransform& Base) const
{
	const double Load = GateLean();
	if (Load <= 0.) { return; }
	// Pivot the cuirass about the boots while looking over either shoulder.
	const FVector Foot(-15.,0.,0.);
	const double Yaw = Knight.PushYaw + FMath::FindDeltaAngleDegrees(Knight.PushYaw,Base.Rotator().Yaw)
		* (1. - FMath::SmoothStep(0.,.52,Load));
	const FVector Ground = Base.GetLocation() + FRotator(0.,Yaw,0.).RotateVector(Foot);
	Base.SetRotation(FRotator(-7.3*Load,Yaw,0.).Quaternion());
	Base.AddToTranslation(Ground - Base.TransformPosition(Foot));
}

void FFellEpilogue::Camera(FMinimalViewInfo& View) const
{
	if (OutsideTime >= 0.f)
	{
		const float Cover = FMath::SmoothStep(0.f,2.8f,OutsideTime);
		auto& Lens = View.PostProcessSettings;
		Lens.bOverride_SceneColorTint = true;
		Lens.SceneColorTint = FLinearColor(1.f-.61f*Cover,1.f-.55f*Cover,1.f-.43f*Cover);
		Lens.VignetteIntensity = .36f+.16f*Cover;
		if (Burn >= 0.f) { FellCubeMotion::Dive(View,Cube->GetComponentLocation(),Burn,Knight.CubeCollapse.Get()); }
	}
	if (Reach > 0.f)
	{
		// Absorb first contact before leaning into the bar. Keep the
		// feet and both palm anchors independent of the player's gaze.
		const double Weight = FMath::SmoothStep(0.f,1.f,Reach);
		const double Catch = Weight*FMath::SmoothStep(0.f,.12f,Opening)*(1.-FMath::SmoothStep(.12f,.39f,Opening));
		const double Load = Weight*FMath::SmoothStep(.04f,1.38f,Opening);
		const double Release = FMath::SmoothStep(2.17f,2.80f,Opening);
		const double Strain = Load*(1.-.53*Release);
		// Let the eye follow a fraction of the shoulders' travel, along
		// the gate normal even when looking down or over a shoulder.
		const double Lean = GateLean();
		// As the hands spread, the shoulders extend and the head falls
		// back over the feet. Keep the player's own look rotation.
		const double Extend = Cottage == INDEX_NONE ? FMath::SmoothStep(1.14f,2.7f,Opening) : 0.;
		View.Location += FRotator(0,Knight.PushYaw,0).Vector() * ((8.6-12.*Extend)*Lean);
		View.Location.Z -= 4.1*Strain+1.15*Catch;
		View.Location += GateGlance(View.Rotation.Yaw, Lean, Knight.PushYaw);
		View.PerspectiveNearClipPlane = 2.f;
		View.Rotation.Pitch -= 4.8*Strain+.85*Catch;
		View.Rotation.Roll += 1.8*Strain-1.3*Load*Release-.55*Catch;
	}
}

void FFellEpilogue::Pose(FTransform& Left, UPoseableMeshComponent& Off, const FFellCastHand& Hands,
	FTransform& Right, UPoseableMeshComponent& Main) const
{
	if (Inspect < 0.f && Reach <= 0.f) { return; }
	FMinimalViewInfo View;
	Knight.CalcCamera(0,View);
	// Measure both the approach arc and the reach limit from the braced
	// body so glancing aside cannot pull the far palm off the wood.
	if (Reach > 0.f) { View.Location -= GateGlance(View.Rotation.Yaw, GateLean(), Knight.PushYaw); }
	const FTransform Eye(View.Rotation,View.Location);
	if (Inspect >= 0.f)
	{
		FellCubeMotion::Support(Left,Off,Hands,Eye,Cube->GetComponentTransform(),Entry.Yaw,Inspect,Burn);
		return;
	}
	if (!Knight.Sword->IsSheathed() || Knight.Sword->CastingBlend() > 0.) { return; }

	// The two gauntlets share Moonfall's finger poses. Mirror the palm axes,
	// then let the harness solve each elbow from its own contact on the oak.
	auto Brace = [&](UPoseableMeshComponent& Glove, FTransform& Hand, int32 I)
	{
		const double Side = I ? 1. : -1.;
		const FTransform& Contact = Contacts[I];
		const double Raise = FMath::SmoothStep(.07*I,.8,double(Reach));
		const double Meet = FMath::SmoothStep(.51+.05*I,1.,double(Reach));
		// Peel the heel away first if the player releases before the latch.
		const double Flat = FMath::SmoothStep(.07*I,.58+.09*I,double(Opening))*FMath::SmoothStep(.65,1.,double(Reach));
		const FTransform Target = Hands.PalmOnWood(Contact,Side,Meet,Flat);
		const double Swing = FMath::Sin(UE_DOUBLE_PI*Raise);
		const FVector Arc = View.Location + FRotator(0,Knight.PushYaw,0).RotateVector(
			FVector(24.+10.*Reach,Side*(24.-7.*Reach+3.*Swing),-35.+20.*Reach+5.*Swing));
		// Once planted each wrist follows its leaf, even when the eyes turn.
		const FVector Near = Eye.GetLocation()+(Target.GetLocation()-Eye.GetLocation()).GetClampedToMaxSize(69.);
		const FVector Limit = Cottage == INDEX_NONE ? FMath::Lerp(Near,Target.GetLocation(),FMath::SmoothStep(.83,1.,Meet)) : Near;
		Hand.BlendWith(FTransform(Target.GetRotation(),FMath::Lerp(Arc,Limit,Meet),Hand.GetScale3D()),Raise);
		Glove.SetWorldTransform(Hand);
		Hands.Shape(Glove,Raise,.72+.19*Meet,.52*Meet+.48*Flat,.47+.48*Flat,Meet);
		Hands.GripContact.Plane(Glove,Contact.GetLocation(),-Contact.GetUnitAxis(EAxis::X),.19*Meet);
		Hands.FinishPose(Glove);
	};
	if (Cottage == INDEX_NONE) { Brace(Off,Left,0); }
	Brace(Main,Right,1);
}

#undef LOCTEXT_NAMESPACE
