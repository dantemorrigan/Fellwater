#include "GreatHall.h"

#include "Camera/CameraTypes.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellLevel.h"
#include "FellSoundscape.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "GameFramework/CharacterMovementComponent.h"

#define LOCTEXT_NAMESPACE "BlackspireHall"

const FVector FGreatHall::Pivot(6450,-265,212);
const FVector FGreatHall::Portal(385,-35,-602);
const FVector FGreatHall::HearthOrigin(47000,0,12900);

FGreatHall::FGreatHall(AFellwaterWalker& Owner) : Knight(Owner),
	Origin(FellLevel::IsHearth(Owner.GetWorld()) ? HearthOrigin : FVector::ZeroVector)
{
	// Keep visible stone and its separate collision on the same travel curve.
	for (TActorIterator<AActor> It(Knight.GetWorld()); It; ++It)
	{
		if (const auto* Skylight = Cast<ASkyLight>(*It))
		{
			Sky = Skylight->GetLightComponent();
			if (Sky.IsValid()) { OutsideSky = Sky->Intensity; }
		}
		const auto* Root = It->GetRootComponent();
		for (auto* Part : TInlineComponentArray<USceneComponent*>(*It))
		{
			auto Matches = [&](FName Tag)
			{
				return Part->ComponentHasTag(Tag) || (Part == Root && It->ActorHasTag(Tag));
			};
			if (Part->Mobility != EComponentMobility::Movable) { continue; }
			if (Matches(TEXT("HallLever"))) { Lever.Add({Part,Part->GetComponentTransform()}); }
			else if (Matches(TEXT("HallNorthLid"))) { North.Add({Part,Part->GetComponentTransform()}); }
			else if (Matches(TEXT("HallSouthLid"))) { South.Add({Part,Part->GetComponentTransform()}); }
			else if (Matches(TEXT("HallRail"))) { Rail.Add({Part,Part->GetComponentTransform()}); }
		}
	}
	if (Lever.IsEmpty() || North.IsEmpty() || South.IsEmpty() || Rail.IsEmpty())
	{
		UE_LOG(LogTemp,Error,TEXT("Blackspire: incomplete mechanism, lever %d north %d south %d rail %d"),
			Lever.Num(),North.Num(),South.Num(),Rail.Num());
		Lever.Reset();
	}
}

FGreatHall::~FGreatHall()
{
	if (VaultDepth > 0.f && Sky.IsValid()) { Sky->SetIntensity(OutsideSky); }
}

void FGreatHall::Shade(FMinimalViewInfo& View) const
{
	// Let the eye adapt to the stair as the bounce from the hall fades.
	// Keep some separation between the stone treads and the darker risers.
	if (VaultDepth <= 0.f) { return; }
	auto& Lens = View.PostProcessSettings;
	View.PostProcessBlendWeight = 1.f;
	Lens.bOverride_AutoExposureBias = true;
	Lens.AutoExposureBias = FMath::Lerp(.22f,.36f,VaultDepth);
	Lens.bOverride_LocalExposureShadowContrastScale = true;
	Lens.LocalExposureShadowContrastScale = FMath::Lerp(.86f,.74f,VaultDepth);
	Lens.bOverride_ColorGammaShadows = true;
	Lens.ColorGammaShadows = FVector4(1.,1.,1.,FMath::Lerp(1.117f,1.17f,VaultDepth));
	Lens.bOverride_ColorOffsetShadows = true;
	Lens.ColorOffsetShadows = FVector4(.007,.012,.016,0.)*(1.-.18*VaultDepth);
}

bool FGreatHall::AboveHatch(const FVector& Position)
{
	// Never keep a respawn or recovery point on the moving stone. The stairs
	// below it share the same XY coordinates and are safe once uncovered.
	const FVector Local = Position.X > 44000. ? Position-HearthOrigin : Position;
	return Local.Z > -35. && FVector::DistSquared2D(Local,FVector(3600,0,0)) < FMath::Square(420.);
}

void FGreatHall::Advance(float Dt)
{
	constexpr float Release = LeverTime + 1.2f;
	constexpr float SlideStart = Release + .95f;
	// A free-exploration camera jump can bypass the long walk from the lever.
	if (Elapsed < Release && AboveHatch(Knight.GetActorLocation())) { return; }
	const float Before = Elapsed;
	Elapsed = FMath::Min(Elapsed+Dt,OpenTime);
	const FQuat Turn = FRotator(75.*FMath::SmoothStep(0.f,LeverTime,Elapsed),0,0).Quaternion();
	for (const auto& Part : Lever)
	{
		if (auto* Component = Part.Component.Get())
		{
			const FVector Arm = Part.Rest.GetLocation()-ToWorld(Pivot);
			Component->SetWorldLocationAndRotation(ToWorld(Pivot)+Turn.RotateVector(Arm),Turn*Part.Rest.GetRotation());
		}
	}
	auto Slide = [](const TArray<FPart>& Parts, const FVector& Offset)
	{
		for (const auto& Part : Parts)
		{
			if (auto* Component = Part.Component.Get()) { Component->SetWorldLocation(Part.Rest.GetLocation()+Offset); }
		}
	};
	Slide(Rail,FVector(0,0,110.*FMath::SmoothStep(LeverTime,Release,Elapsed)));
	if (Elapsed < Release) { return; }
	if (Before < Release) { Knight.Soundscape->MoveHallFloor(true); }
	const double Drop = -30.*FMath::SmoothStep(Release,SlideStart,Elapsed);
	const double Travel = 392.*FMath::SmoothStep(SlideStart,OpenTime,Elapsed);
	Slide(North,FVector(0,-Travel,Drop));
	Slide(South,FVector(0, Travel,Drop));
	if (IsOpen())
	{
		Knight.Soundscape->MoveHallFloor(false);
		UE_LOG(LogTemp,Display,TEXT("Blackspire: stair uncovered at %.2fs"),Elapsed);
	}
}

bool FGreatHall::LookingAt(const FVector& Target, double Reach) const
{
	const FVector Eye = Knight.GetPawnViewLocation();
	const FVector To = ToWorld(Target)-Eye;
	return To.SizeSquared2D() < FMath::Square(Reach) && FMath::Abs(To.Z) < 165. &&
		To.GetSafeNormal().Dot(Knight.GetControlRotation().Vector()) > .57;
}

bool FGreatHall::Tick(float Dt, bool Use)
{
	// The raster skylight has no knowledge of the layers of earth above the
	// crypt. Attenuate its actual diffuse and specular contribution in stops.
	const FVector Local = Knight.GetActorLocation()-Origin;
	const bool InVault = Local.X >= 0. && Local.X < 4050. && FMath::Abs(Local.Y) < 850.;
	const float Depth = InVault ? float(FMath::SmoothStep(0.,840.,90.-Local.Z)) : 0.f;
	if (VaultDepth != Depth)
	{
		VaultDepth = Depth;
		if (Sky.IsValid()) { Sky->SetIntensity(OutsideSky*FMath::Exp2(-1.25f*Depth)); }
	}
	Hint = FText::GetEmpty();
	if (Elapsed >= 0.f && !IsOpen()) { Advance(Dt); }
	const bool Free = !Knight.Sword->Executing() && !Knight.Sword->IsLodged() &&
		!Knight.GetCharacterMovement()->IsFalling() &&
		!(IsValid(Knight.Opponent) && Knight.Sword->CanExecute(*Knight.Opponent));
	if (Gate.Time() >= 0.f)
	{
		return Gate.Tick(Knight,Dt,Free,Knight.bPadInput,Hint);
	}
	if (!Free) { return false; }

	if (Elapsed < 0.f && !Lever.IsEmpty() && LookingAt(Pivot,190.))
	{
		if (!Use)
		{
			Hint = Knight.bPadInput ? LOCTEXT("LeverPad","[Y]  Pull Lever") : LOCTEXT("Lever","[E]  Pull Lever");
			return false;
		}
		Elapsed = 0.f;
		Knight.Soundscape->PullHallLever(ToWorld(Pivot));
		Knight.Pulse(.32f,.16f,.21f);
		UE_LOG(LogTemp,Display,TEXT("Blackspire: pulled lever at %s"),*Knight.GetActorLocation().ToCompactString());
		return false;
	}
	if (!IsOpen()) { return false; }

	const bool Facing = Knight.GetActorLocation().X > ToWorld(Portal).X && LookingAt(Portal,430.);
	if (!bSeen)
	{
		Inspection = Facing ? Inspection+Dt : 0.f;
		if (Inspection >= .8f)
		{
			bSeen = true;
			UE_LOG(LogTemp,Display,TEXT("Blackspire: found the portal"));
		}
		return false;
	}
	if (!Facing || FVector::Dist2D(Knight.GetActorLocation(),ToWorld(Portal)) > 300.) { return false; }
	if (Use)
	{
		Gate.Ignite(Knight,ToWorld(Portal));
		Knight.Pulse(.18f,.08f,.26f);
	}
	else
	{
		Hint = Knight.bPadInput ? LOCTEXT("WakePortalPad","[Y]  Awaken Portal") : LOCTEXT("WakePortal","[E]  Awaken Portal");
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
