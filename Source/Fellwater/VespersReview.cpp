#include "VespersReview.h"

#if !UE_BUILD_SHIPPING
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Fellwater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

namespace
{
	struct FVespersStop
	{
		FVector2D Foot;
		FVector LookAt;
		const TCHAR* Frame;
		bool bPortrait = false;
	};

	// Local centimetres from the threshold. Only the first point sets the pawn's position.
	const FVespersStop RouteToAltar[] = {
		{{-1210,-1000}, {230,0,515}, TEXT("VespersApproach.png")},
		{{-1210,-1000}, {350,-155,515}, TEXT("VespersPortrait.png"), true},
		{{-995,-640}, {180,0,415}, nullptr},
		{{-720,-425}, {180,0,355}, nullptr},
		{{-530,-185}, {140,0,260}, nullptr},
		{{-420,0}, {140,0,173}, TEXT("VespersPortal.png")},
		{{-230,0}, {1100,0,165}, nullptr},
		{{120,0}, {1100,0,235}, TEXT("VespersNave.png")},
		{{760,0}, {1100,0,157}, TEXT("VespersAltar.png")},
		{{970,0}, {0,0,220}, TEXT("VespersReturn.png")}
	};

	void MeasureArch(AFellwaterWalker& Walker, const FTransform& Portal)
	{
		const auto* Body = Walker.GetCapsuleComponent();
		const double Height = 2. * Body->GetScaledCapsuleHalfHeight();
		const double Width = 2. * Body->GetScaledCapsuleRadius();
		const FVector Center = Portal.TransformPosition(FVector(30,0,120));
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(VespersArch), false, &Walker);
		const auto Reach = [&](FVector Offset)
		{
			FHitResult Hit;
			return Walker.GetWorld()->LineTraceSingleByChannel(Hit, Center, Center + Portal.TransformVector(Offset), ECC_Pawn, Query)
				? double(Hit.Distance) : -1.;
		};
		const double Left = Reach({0,-245,0}), Right = Reach({0,245,0});
		const double Floor = Reach({0,0,-200}), Crown = Reach({0,0,420});
		UE_LOG(LogTemp, Display, TEXT("VespersReview: capsule %.1f x %.1f cm, eyes %.1f cm, max step %.1f cm, arch %.1f x %.1f cm"),
			Width, Height, Height * .5 + Walker.BaseEyeHeight, Walker.GetCharacterMovement()->MaxStepHeight, Left + Right, Floor + Crown);
		if (FMath::Min(Left, Right) <= Width * .5 || Floor <= 0. || Floor + Crown <= Height)
		{
			UE_LOG(LogTemp, Error, TEXT("VespersReview: check portal collision or clearance"));
		}
	}
}

void FVespersReview::Tick(AFellwaterWalker& Walker, APlayerController& Player)
{
	if (FScreenshotRequest::IsScreenshotRequested()) { return; }
	const bool Polish = FParse::Param(FCommandLine::Get(), TEXT("PolishReview"));
	const bool Playtest = Polish || FParse::Param(FCommandLine::Get(), TEXT("PlaytestReview"));
	const auto* Body = Walker.GetCapsuleComponent();
	auto* Movement = Walker.GetCharacterMovement();
	if (Stop == INDEX_NONE)
	{
		if (Polish && !Arrived)
		{
			if (Walker.GetWorld()->GetTimeSeconds() < 3.) { return; }
			Arrived = FPlatformTime::Seconds();
			const FString File = FPaths::ProjectSavedDir() / TEXT("Screenshots/Polish/Village.png");
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File), false, false);
			return;
		}
		Arrived = 0.;
		TArray<AActor*> Entrances;
		UGameplayStatics::GetAllActorsWithTag(Walker.GetWorld(), TEXT("VespersPortal"), Entrances);
		if (Entrances.Num() != 1)
		{
			UE_LOG(LogTemp, Error, TEXT("VespersReview: expected one portal, found %d"), Entrances.Num());
			FPlatformMisc::RequestExit(false);
			return;
		}
		Portal = Entrances[0]->GetActorTransform();
		MeasureArch(Walker, Portal);
		FHitResult Floor;
		const FVector Road = Portal.TransformPosition(FVector(RouteToAltar[0].Foot, 0.));
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(VespersStart), false, &Walker);
		if (!Walker.GetWorld()->SweepSingleByChannel(Floor, Road + FVector(0,0,420), Road - FVector(0,0,1200),
			FQuat::Identity, ECC_Pawn, Body->GetCollisionShape(), Query) || !Movement->IsWalkable(Floor))
		{
			UE_LOG(LogTemp, Error, TEXT("VespersReview: unsafe starting ground near %s"), *Road.ToString());
			FPlatformMisc::RequestExit(false);
			return;
		}
		if (AHUD* HUD = Player.GetHUD()) { HUD->bShowHUD = false; }
		Walker.SetActorLocation(Floor.Location + FVector(0,0,2), false, nullptr, ETeleportType::TeleportPhysics);
		Walker.Head.LastPosition = Walker.GetActorLocation();
		Movement->SetMovementMode(MOVE_Walking);
		Stop = 0;
	}
	const double Now = FPlatformTime::Seconds();
	if (Stop == UE_ARRAY_COUNT(RouteToAltar))
	{
		UE_LOG(LogTemp, Display, TEXT("VespersReview: walked to altar in %.2f s, %.1f engine FPS, %d airborne frames"),
			WalkTime, Frames / FMath::Max(.001, WalkTime), AirFrames);
		if (Playtest) { Walker.StartStory(); }
		else { FPlatformMisc::RequestExit(false); }
		return;
	}
	const FVespersStop& Next = RouteToAltar[Stop];
	const FVector Position = Walker.GetActorLocation();
	const FVector Target = Portal.TransformPosition(FVector(Next.Foot, 0.));
	const FRotator Look = (Portal.TransformPosition(Next.LookAt) - Walker.GetPawnViewLocation()).Rotation();
	Player.SetControlRotation(Look);
	if (Arrived == 0. && FVector::Dist2D(Target, Position) > 16.)
	{
		if (LastFrame > 0.)
		{
			WalkTime += Now - LastFrame;
			Travel += Now - LastFrame;
			++Frames;
			if (Movement->IsFalling()) { ++AirFrames; }
		}
		LastFrame = Now;
		if (Travel > 12.)
		{
			UE_LOG(LogTemp, Error, TEXT("VespersReview: blocked heading to %d at local %s"), Stop, *Portal.InverseTransformPosition(Position).ToString());
			FPlatformMisc::RequestExit(false);
			return;
		}
		Walker.Move(FVector2D(Target - Position).GetSafeNormal().GetRotated(-Look.Yaw), false, false);
		return;
	}

	if (!Arrived) { Arrived = Now; }
	if (Next.Frame)
	{
		if (Now - Arrived < (Next.bPortrait ? .4 : 2.4)) { return; }
		const FVector Feet = Portal.InverseTransformPosition(Position - FVector(0,0,Body->GetScaledCapsuleHalfHeight()));
		UE_LOG(LogTemp, Display, TEXT("VespersReview: %s local feet %s grounded=%d"), Next.Frame, *Feet.ToString(), int32(Movement->IsMovingOnGround()));
		if (!Movement->IsMovingOnGround() || (Next.Foot.X > 0. && FMath::Abs(Feet.Z - (Next.Foot.X > 920. ? 16. : 0.)) > 10.))
		{
			UE_LOG(LogTemp, Error, TEXT("VespersReview: check footing at %s"), Next.Frame);
		}
		FIntRect Crop;
		if (Next.bPortrait)
		{
			int32 W, H;
			Player.GetViewportSize(W, H);
			const int32 Half = FMath::Min(W / 2, H / 3);
			Crop = FIntRect(W / 2 - Half, 0, W / 2 + Half, H);
		}
		const FString File = FPaths::ProjectSavedDir() / (Polish ? TEXT("Screenshots/Polish") : Playtest ? TEXT("Screenshots/Playtest") : TEXT("Screenshots")) / Next.Frame;
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File), false, false, false, Crop);
	}
	Arrived = LastFrame = Travel = 0.;
	++Stop;
}
#endif
