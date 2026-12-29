#include "GripReview.h"

#if !UE_BUILD_SHIPPING

#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "FellFire.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void FFellGripReview::Sample(const AFellwaterWalker& Walker, const APlayerController& Player, int32 Film, float Dt)
{
	// The pose on screen was advanced by the step of the previous call.
	const double Step = FMath::Max(PoseDt, .001);
	Clock += PoseDt;
	PoseDt = Dt;
	const UFellSword& Sword = *Walker.Sword;
	const FTransform& Grip = Sword.Grip;
	const FVector Hilt = Grip.GetUnitAxis(EAxis::Z);
	const FTransform Chest(FRotator(0, Sword.PreviousFrame.Rotator().Yaw, 0), Sword.PreviousFrame.GetLocation());
	const bool bCutting = Sword.Cut != UFellSword::ECut::None;
	const bool bTwoHands = Sword.Draw >= .9999 && Sword.Fire->Blend() <= 0. && !Sword.Executing();
	int32 Width, Height;
	Player.GetViewportSize(Width, Height);
	CutFrames += int32(bCutting);
	const FVector Lever = Sword.Blade->GetComponentTransform().TransformPosition(FVector(0,0,107)) - Grip.GetLocation();

	Rows += FString::Printf(TEXT("%.4f,%d,%d,%.4f,%.3f,%.3f,%.3f,%.3f,%.1f"), Clock, Film, int32(Sword.Cut), Sword.Elapsed,
		Sword.Draw, Sword.Guard, Sword.Fire->Blend(), Sword.Recoil, (Sword.Travel + Sword.Spin.Cross(Lever)).Size());
	for (int32 Side = 0; Side < 2; ++Side)
	{
		FSide& Arm = Sides[Side];
		const UStaticMeshComponent& Palm = Side ? *Sword.Left : *Sword.Right;
		const FVector Wrist = Walker.Armour->GetBoneLocation(Side ? TEXT("LeftHand") : TEXT("RightHand"));
		const FVector Joint = Walker.Armour->GetBoneLocation(Side ? TEXT("LeftForeArm") : TEXT("RightForeArm"));
		const FVector Forearm = (Wrist - Joint).GetSafeNormal();
		const double Bend = FMath::RadiansToDegrees(FMath::Acos(Forearm.Dot((Palm.GetComponentLocation() - Wrist).GetSafeNormal())));

		// A smooth arc changes its travel a little with every frame. A pop does it at once.
		const FVector Elbow = Chest.InverseTransformPosition(Joint);
		if (Arm.Samples > 1) { Arm.Jolt = FMath::Max(Arm.Jolt, (Elbow - 2.*Arm.Elbow[0] + Arm.Elbow[1]).Size() / FMath::Square(60.*Step)); }
		Arm.Elbow[1] = Arm.Elbow[0];
		Arm.Elbow[0] = Elbow;

		const double Along = Grip.InverseTransformPosition(Palm.GetComponentLocation()).Z;
		if (bTwoHands && Arm.Samples) { Arm.Creep = FMath::Max(Arm.Creep, FMath::Abs(Along - Arm.Along) / Step); }
		Arm.Along = Along;
		Arm.Samples = bTwoHands ? Arm.Samples + 1 : 0;

		FFellDigits Gaps;
		if (const auto* Glove = Sword.Scabbard.Hands[Side].Get(); Glove && Glove->IsVisible())
		{
			Gaps = Sword.CastHand.GripContact.Clearance(*Glove, Grip.GetLocation(), Hilt, FFellGripContact::SwordRadius[Side]);
			for (int32 I = 0; bTwoHands && I < 5; ++I)
			{
				if (Sword.Tension[Side][I] < .75) { continue; }
				Arm.Nearest = FMath::Min(Arm.Nearest, Gaps[I]);
				Arm.Farthest = FMath::Max(Arm.Farthest, Gaps[I]);
			}
		}
		FVector2D Screen(-1., -1.);
		const bool bInFront = Player.ProjectWorldLocationToScreen(Palm.GetComponentLocation(), Screen);
		const bool bSeen = bInFront && Screen.X >= 0. && Screen.X < Width && Screen.Y >= 0. && Screen.Y < Height;
		Arm.Seen += int32(bCutting && bSeen);

		Rows += FString::Printf(TEXT(",%.2f,%.3f,%.3f,%.3f,%.3f,%.0f,%.0f"), Bend, Elbow.X, Elbow.Y, Elbow.Z, Along, Screen.X, Screen.Y);
		for (int32 I = 0; I < 5; ++I) { Rows += FString::Printf(TEXT(",%.3f,%.3f"), Sword.Tension[Side][I], Gaps[I]); }
	}
	Rows += LINE_TERMINATOR;
}

void FFellGripReview::Report()
{
	FString Header = TEXT("time,film,cut,elapsed,draw,guard,cast,recoil,tip");
	for (const TCHAR* Side : {TEXT("r"), TEXT("l")})
	{
		for (const TCHAR* Name : {TEXT("wrist"), TEXT("elbow_x"), TEXT("elbow_y"), TEXT("elbow_z"), TEXT("palm"), TEXT("screen_x"), TEXT("screen_y")})
		{
			Header += FString::Printf(TEXT(",%s_%s"), Side, Name);
		}
		for (const TCHAR* Digit : {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("little"), TEXT("thumb")})
		{
			Header += FString::Printf(TEXT(",%s_%s,%s_%s_gap"), Side, Digit, Side, Digit);
		}
	}
	FFileHelper::SaveStringToFile(Header + LINE_TERMINATOR + Rows, *(FPaths::ProjectLogDir() / TEXT("GripReview.csv")));
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSide& Arm = Sides[Side];
		UE_LOG(LogTemp, Display, TEXT("GripReview %s: tight pads %.2f..%.2f mm off the hilt, palm creep up to %.1f cm/s, elbow jolt up to %.2f cm per 60 Hz frame, in view for %.0f%% of the cuts"),
			Side ? TEXT("left") : TEXT("right"), 10.*Arm.Nearest, 10.*Arm.Farthest, Arm.Creep, Arm.Jolt, 100.*Arm.Seen/FMath::Max(1,CutFrames));
	}
}

#endif
