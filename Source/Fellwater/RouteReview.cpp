#include "FellStory.h"

#if !UE_BUILD_SHIPPING
#include "FellChapel.h"
#include "FellFire.h"
#include "FellForest.h"
#include "FellLevel.h"
#include "FellSedan.h"
#include "FellSettings.h"
#include "FellSwordReview.h"
#include "Fellwater.h"
#include "HearthResidents.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"

// Checkpoints before the existing Moonfall door, sword and hall walks.
bool FFellStory::ReviewRoute(APlayerController& Pad, float Dt)
{
	const bool Focus = FParse::Param(FCommandLine::Get(),TEXT("RouteFixes"));
	auto Key = [&](FKey Button, bool Down)
	{
		Pad.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Button,
			Down ? IE_Pressed : IE_Released,Down ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
	};
	auto Shot = [&](const TCHAR* Name)
	{
		if (Frames.Contains(Name) || FScreenshotRequest::IsScreenshotRequested()) { return; }
		Frames.Add(Name);
		FScreenshotRequest::RequestScreenshot(FFellSwordReview::ScreenshotFolder() / (FString(Name)+TEXT(".png")),false,false);
		UE_LOG(LogTemp,Display,TEXT("RouteReview %s %.2fs at %s %.2f ms"),Name,Age,*Knight.GetActorLocation().ToCompactString(),Dt*1000.);
	};
	auto Place = [&](FVector Feet, FRotator View)
	{
		Stop();
		Knight.SetActorLocation(Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
		Knight.ResetFooting();
		Knight.Head.LastPosition = Knight.GetActorLocation();
		Knight.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Pad.SetControlRotation(View);
	};
	if (Sedan)
	{
		if (!Forest)
		{
			if (Focus && Step == 0) { Sedan->ReviewStation(90.); Step = 3; }
			if (Focus && Step == 3 && Age > 1.f) { Key(EKeys::E,true); Step = 4; }
			else if (Focus && Step == 4) { Key(EKeys::E,false); Step = 5; }
			else if (Focus) { return true; }
			else if (Age < 2.8f) { if (Age > 2.45f) { Shot(TEXT("Markings")); } }
			else if (Age < 4.f) { Sedan->ReviewLook(0.,-60.); if (Age > 3.7f) { Shot(TEXT("Driving")); } }
			else if (Step == 0) { Sedan->ReviewStation(80.); Step = 1; }
			else if (Step == 1 && Age > 5.5f) { Shot(TEXT("Braking")); Step = 2; }
			else if (Step == 2) { Sedan->ReviewLook(0.); Sedan->ReviewStation(90.); Step = 3; }
			else if (Step == 3 && Age > 6.6f) { Key(EKeys::E,true); Step = 4; }
			else if (Step == 4) { Key(EKeys::E,false); Step = 5; }
		}
		else
		{
			Wait += Dt;
			if (Step == 5) { Key(EKeys::D,true); Pad.SetControlRotation(FRotator(-80.,0.,0.)); Step = 6; }
			if (Step == 6 && Wait > .68f) { Shot(TEXT("SideStep")); }
			if (Step == 6 && Wait > .95f)
			{
				Key(EKeys::D,false);
				Place({350.,0.,Knight.GetActorLocation().Z-68.},FRotator(12.,0.,0.));
				Step = 7;
			}
			if (Step == 7 && Wait > 1.5f) { Shot(TEXT("Windfall")); }
			if (Step == 7 && Wait > 1.8f)
			{
				Pad.SetControlRotation(FRotator(-14.,0.,0.));
				Key(EKeys::W,true);
				Key(EKeys::LeftShift,true);
				Step = 8;
			}
			if (Step == 8 && Wait > 3.5f) { Shot(TEXT("Sprint")); }
			const bool bToggle = !Knight.Settings || Knight.Settings->UsesSprintToggle();
			if (Step == 8 && Wait > 4.25f)
			{
				UE_LOG(LogTemp,Display,TEXT("RouteReview sprint %.0f cm/s"),Knight.GetVelocity().Size2D());
				Key(EKeys::LeftShift,false);
				Step = 9;
			}
			else if (Step == 9 && Wait > 5.f)
			{
				UE_LOG(LogTemp,Display,TEXT("RouteReview %s after Shift release %.0f cm/s"),
					bToggle ? TEXT("Toggle") : TEXT("Hold"),Knight.GetVelocity().Size2D());
				if (bToggle) { Key(EKeys::Gamepad_LeftThumbstick,true); }
				Step = 10;
			}
			else if (Step == 10)
			{
				if (bToggle) { Key(EKeys::Gamepad_LeftThumbstick,false); }
				Step = 11;
			}
			else if (Step == 11 && Wait > 6.f)
			{
				UE_LOG(LogTemp,Display,TEXT("RouteReview walk %.0f cm/s"),Knight.GetVelocity().Size2D());
				Key(EKeys::W,false);
				Step = 12;
			}
			if (Forest->CrowTime() > 5.3f || Wait > 11.f)
			{
				if (!Frames.Contains(TEXT("Night"))) { Shot(TEXT("Night")); return true; }
				if (FScreenshotRequest::IsScreenshotRequested()) { return true; }
				UE_LOG(LogTemp,Display,TEXT("RouteReview crows %.2f"),Forest->CrowTime());
				if (Focus) { UGameplayStatics::OpenLevel(&Knight,FName(FellLevel::Valley),true,TEXT("quiet")); }
				else { Travel(FName(FellLevel::Chapel)); }
			}
		}
		if (Age > 32.f) { UE_LOG(LogTemp,Error,TEXT("RouteReview car timeout")); Travel(FName(FellLevel::Chapel)); }
		return true;
	}
	if (House)
	{
		if (Age < 4.f) { return true; }
		if (Age < 6.2f)
		{
			if (!Frames.Contains(TEXT("WindowPosition")))
			{
				Frames.Add(TEXT("WindowPosition"));
				const FTransform Church(FRotator(0,-20,0),FVector(2060,310,198));
				Place(Church.TransformPosition(FVector(520,332,8)),FRotator(-2,-110,0));
				Key(EKeys::Q,true);
			}
			if (Age > 5.6f) { Shot(TEXT("Shutters")); }
			return true;
		}
		if (Age-Dt < 6.2f)
		{
			Key(EKeys::Q,false);
			UE_LOG(LogTemp,Display,TEXT("RouteReview before torch active=%d learned=%d"),int32(Knight.Sword->Fire->Active()),int32(bLearnedFire));
		}
		if (House->Swing() > 49.f || Age > 39.f)
		{
			UE_LOG(LogTemp,Display,TEXT("RouteReview Moonfall learned=%d flame=%.2f door=%.2f"),int32(bLearnedFire),Flame,House->Swing());
			UGameplayStatics::OpenLevel(&Knight,FName(FellLevel::Valley),true,TEXT("quiet"));
			return true;
		}
	}
	if (Knight.bHearth && Age >= 17.f && Age < 19.5f)
	{
		if (!Frames.Contains(TEXT("Outlook")))
		{
			Frames.Add(TEXT("Outlook"));
			Knight.GoToView(TEXT("Gate"));
			Pad.SetControlRotation(FRotator(34,0,0));
		}
		if (Age > 19.f) { Shot(TEXT("Keep")); }
		return true;
	}
	if (Knight.bHearth && Age < 17.f && Knight.Residents.IsValid())
	{
		if (Age < 4.f) { return true; }
		const FVector Carrier = Knight.Residents->CarrierPosition();
		if (!Frames.Contains(TEXT("MarketPosition")))
		{
			Frames.Add(TEXT("MarketPosition"));
			Place(Carrier+FVector(145,145,10),FRotator(0,-135,0));
		}
		if (Age < 6.5f)
		{
			Pad.SetControlRotation((Carrier+FVector(0,0,146)-Knight.GetPawnViewLocation()).Rotation());
			if (Age >= 5.7f && Age-Dt < 5.7f) { Key(EKeys::LeftMouseButton,true); }
			if (Age >= 6.f && Age-Dt < 6.f)
			{
				Key(EKeys::LeftMouseButton,false);
				Shot(TEXT("Carrier"));
				UE_LOG(LogTemp,Display,TEXT("RouteReview civilian=%d attacking=%d"),int32(Knight.bFriendlyInSight),int32(Knight.Sword->IsAttacking()));
			}
		}
		else if (!Frames.Contains(TEXT("Pews")))
		{
			Frames.Add(TEXT("Pews"));
			Place({8521,-1715,298},FRotator(-39,90,0));
		}
		else if (Age < 9.f)
		{
			if (Age > 7.6f) { Shot(TEXT("Vigil")); }
		}
		else if (!Frames.Contains(TEXT("Store")))
		{
			Frames.Add(TEXT("Store"));
			Place({4180,-132,40},FRotator(-16,28,0));
		}
		else if (Age > 15.6f) { Shot(TEXT("Delivery")); }
		return true;
	}
	return false;
}
#endif
