#include "StillreachReview.h"

#if !UE_BUILD_SHIPPING
#include "Fellwater.h"
#include "StillreachWatcher.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FStillreachReview::Tick(AFellwaterWalker& Walker, APlayerController& Player, float Dt)
{
	if (FScreenshotRequest::IsScreenshotRequested()) { return; }
	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/Stillreach"));
	if (bStone)
	{
		// Compare the join between the cliff and scanned stone at two mip ranges.
		if (View == 2) { Player.ConsoleCommand(TEXT("quit")); return; }
		if (!Frames && View == 1)
		{
			if (!Walker.GoToView(TEXT("Cleft"))) { Player.ConsoleCommand(TEXT("quit")); return; }
			Player.SetControlRotation(FRotator(22.,-35.,0.));
		}
		++Frames;
		Elapsed += Dt;
		if (Frames < 120 || Elapsed < (View ? 3. : 6.)) { return; }
		FScreenshotRequest::RequestScreenshot(Folder / (View ? TEXT("WestFace.png") : TEXT("Basin.png")),false,false);
		++View;
		Frames = 0;
		Elapsed = 0.;
		return;
	}
	if (bDrift)
	{
		static const double Times[] = {2.5,7.8,11.6,14.15,15.73,20.9};
		static const TCHAR* Names[] = {TEXT("Strand"),TEXT("Gather"),TEXT("Eclipse"),
			TEXT("Palms"),TEXT("Collapse"),TEXT("Release")};
		TActorIterator<AStillreachWatcher> Watcher(Walker.GetWorld());
		if (!Watcher || View == UE_ARRAY_COUNT(Times)) { Player.ConsoleCommand(TEXT("quit")); return; }
		const double Now = Walker.GetWorld()->GetTimeSeconds();
		if (CycleStart < 0.)
		{
			const double Time = Watcher->GestureTime();
			CycleStart = Now-Time+(Time>1. ? 24. : 0.);
			Start = FPlatformTime::Seconds();
		}
		if (View==3 && !Frames) { Walker.GoToView(Walker.ViewTag(2)); }
		++Frames;
		if (Now-CycleStart < Times[View]) { return; }
		const double End = FPlatformTime::Seconds();
		UE_LOG(LogTemp, Display, TEXT("StillreachDrift %s phase=%.3f chest=%s disc=%.2fm eye=%s %.1f fps"),
			Names[View], Watcher->GestureTime(), *Watcher->Chest().ToString(), Watcher->Aperture(),
			*Player.PlayerCameraManager->GetCameraLocation().ToString(), Frames/(End-Start));
		FScreenshotRequest::RequestScreenshot(Folder / (FString(Names[View])+TEXT(".png")),false,false);
		Frames = 0;
		Start = End;
		++View;
		return;
	}
	if (View == 4) { Player.ConsoleCommand(TEXT("quit")); return; }
	const FName Tag = Walker.ViewTag(View);
	if (!Frames)
	{
		if (View && !Walker.GoToView(Tag)) { Player.ConsoleCommand(TEXT("quit")); return; }
		Start = FPlatformTime::Seconds();
		Origin = Walker.GetActorLocation();
		Elapsed = 0.;
	}
	++Frames;
	Elapsed += Dt;
	// Keep the exact arrival framing. Start walking immediately after the reveal.
	const double Walk = View ? 1.85 : 0.;
	if (Elapsed < Walk) { Walker.Move({1.,0.}, Elapsed > .65, false); }
	const double Duration = FPlatformTime::Seconds() - Start;
	if (Elapsed < Walk + (View ? 1.3 : 3.8) || Frames < 90 || Duration < 2.) { return; }
	int32 Width, Height;
	Player.GetViewportSize(Width, Height);
	UE_LOG(LogTemp, Display, TEXT("StillreachWalk %s %dx%d eye=%s FOV=%.2f grounded=%d moved=%.0fcm %.1f fps"),
		*Tag.ToString(), Width, Height, *Player.PlayerCameraManager->GetCameraLocation().ToString(),
		Player.PlayerCameraManager->GetFOVAngle(), int32(Walker.GetCharacterMovement()->IsMovingOnGround()),
		FVector::Dist2D(Origin, Walker.GetActorLocation()), Frames / Duration);
	FScreenshotRequest::RequestScreenshot(Folder / (Tag.ToString() + TEXT(".png")),false,false);
	++View;
	Frames = 0;
}
#endif
