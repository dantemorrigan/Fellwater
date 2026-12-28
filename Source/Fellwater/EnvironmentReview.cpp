#include "EnvironmentReview.h"

#if !UE_BUILD_SHIPPING
#include "Fellwater.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

// A single standalone session follows the three saved terrain meshes through level travel.
void FEnvironmentReview::Tick(AFellwaterWalker& Walker, APlayerController& Player)
{
	if (FScreenshotRequest::IsScreenshotRequested()) { return; }
	UWorld* World = Walker.GetWorld();
	const double Now = FPlatformTime::Seconds();
	if (Frames++ == 0) { Start = Now; }
	const double Elapsed = Now - Start;
	auto Capture = [&](const TCHAR* Shot, EStage Next)
	{
		const FString Name = World->GetMapName() + Shot;
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
		FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), false, false);
		TActorIterator<ADirectionalLight> Key(World);
		const float Lux = Key ? Key->FindComponentByClass<UDirectionalLightComponent>()->Intensity : 0.f;
		UE_LOG(LogTemp, Display, TEXT("EnvironmentReview: %s at %.2f s, %.3f lux"), *Name, World->GetTimeSeconds(), Lux);
		Stage = Next;
		Frames = 0;
	};
	switch (Stage)
	{
	case EStage::View:
		if (Elapsed < 2.5 || Frames < 30) { return; }
		Origin = Walker.GetActorLocation();
		UE_LOG(LogTemp, Display, TEXT("EnvironmentReview: %s %.1f FPS over %.2f s"), *World->GetMapName(), (Frames - 1) / Elapsed, Elapsed);
		Capture(TEXT("Landscape"), Walker.IsNight() ? EStage::Sky : EStage::Walk);
		break;
	case EStage::Sky:
		Player.SetControlRotation(FRotator(17., Walker.bHearth ? -2. : 0., 0.));
		if (Frames > 15 && World->GetTimeSeconds() >= 16.60) { Capture(TEXT("Firmament"), EStage::Walk); }
		break;
	case EStage::Walk:
		Player.SetControlRotation(FRotator(-29., Walker.bHearth ? 23. : Walker.bMoonfall ? -17. : 4., 0.));
		if (Elapsed < 1.) { Walker.Move(FVector2D(1., 0.), false, false); return; }
		Stage = EStage::Ground;
		Frames = 0;
		break;
	case EStage::Ground:
	{
		if (Elapsed < .65) { return; }
		const double Distance = FVector::Dist2D(Origin, Walker.GetActorLocation());
		const bool bGrounded = Walker.GetCharacterMovement()->IsMovingOnGround();
		UE_LOG(LogTemp, Display, TEXT("EnvironmentReview: walked %.0f cm, grounded=%d"), Distance, int32(bGrounded));
		if (!bGrounded || Distance < 90.) { UE_LOG(LogTemp, Error, TEXT("EnvironmentReview: check walk")); }
		Capture(TEXT("Footing"), EStage::Detail);
		break;
	}
	case EStage::Detail:
		if (Frames == 1)
		{
			if (!Walker.IsNight()) { Walker.GoToView(TEXT("Brook")); }
			const double Yaw = Walker.bHearth ? 1. : Walker.bMoonfall ? -27. : 27.;
			Player.SetControlRotation(FRotator(-50., Yaw, 0.));
		}
		if (Elapsed >= 1.5) { Capture(TEXT("Close"), EStage::Travel); }
		break;
	case EStage::Travel:
		if (Walker.bHearth)
		{
			UE_LOG(LogTemp, Display, TEXT("EnvironmentReview: complete"));
			Player.ConsoleCommand(TEXT("quit"));
		}
		else
		{
			UGameplayStatics::OpenLevel(World, Walker.bMoonfall ? TEXT("/Game/Hearth/Hearth") : TEXT("/Game/Moonfall/Moonfall"));
		}
		break;
	}
}
#endif
