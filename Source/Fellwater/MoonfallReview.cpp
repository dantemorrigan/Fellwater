#include "MoonfallReview.h"

#if !UE_BUILD_SHIPPING

#include "AssetCompilingManager.h"
#include "Engine/World.h"
#include "FellSpawn.h"
#include "FellSettings.h"
#include "FellLevel.h"
#include "FellBayReview.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

bool FMoonfallReview::Tick(AFellwaterWalker& Walker, APlayerController& Player)
{
	const bool Playtest = FParse::Param(FCommandLine::Get(),TEXT("PlaytestReview"));
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = Now - Start;
	const FVector Position = Walker.GetActorLocation();
	const auto Fail = [&](const TCHAR* Reason)
	{
		UE_LOG(LogTemp, Error, TEXT("MoonfallReview: %s at %s on leg %d"), Reason, *Position.ToString(), Leg);
		Walker.GoToView(TEXT("Trail"));
		if (Playtest) { UGameplayStatics::OpenLevel(&Walker,FName(FellLevel::Hearth),true,TEXT("quiet")); }
		return true;
	};
	const auto Photograph = [&](const TCHAR* Name)
	{
		UE_LOG(LogTemp, Display, TEXT("MoonfallReview: %s at %s"), Name, *Position.ToString());
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / (Playtest ? TEXT("Screenshots/Playtest") : TEXT("Screenshots")));
		FScreenshotRequest::RequestScreenshot(Folder / FString(Name), false, false);
	};
	if (Elapsed > 90.) { return Fail(TEXT("timed out")); }
	if (FScreenshotRequest::IsScreenshotRequested()) { return false; }

	struct FStop
	{
		FVector2D Point;
		FRotator Look;
		const TCHAR* Photo = nullptr;
	};
	// Walk the curved trail and follow the axis of the nave.
	static const FStop Stops[] = {
		{{550,30}, {1, 4, 0}}, {{1020,220}, {2, 10, 0}}, {{1450,270}, {7, 0, 0}, TEXT("MoonfallPorch.png")},
		{{1740,285}, {4, 0, 0}}, {{2060,310}, {-1, -20, 0}},
		{{2380,194}, {-4, -20, 0}, TEXT("MoonfallNave.png")}, {{2910,0}, {-4, -20, 0}}
	};
	const FStop& Stop = Stops[Leg];
	switch (Stage)
	{
	case EStage::Warmup:
		if (Elapsed < 3. || FAssetCompilingManager::Get().GetNumRemainingAssets() ||
			(GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs())) { break; }
		if (Position.Size2D() > 20. || !Walker.Sword->IsSheathed()) { return Fail(TEXT("unexpected entry pose")); }
		UE_LOG(LogTemp, Display, TEXT("MoonfallReview: trail encounter space=%d"), int32(FindWightSpawn(Walker, nullptr).IsSet()));
		Photograph(TEXT("MoonfallTrail.png"));
		Start = Now;
		Stage = Playtest ? EStage::Sky : EStage::Measure;
		break;
	case EStage::Sky:
		Player.SetControlRotation(FRotator(69.,12.,0.));
		if (Elapsed > .5 && !Frames) { Photograph(TEXT("SkyEarly.png")); Frames = 1; }
		if (Elapsed < 4.) { break; }
		Photograph(TEXT("SkyLate.png"));
		Frames = 0;
		Stage = EStage::Shadows;
		Start = Now;
		break;
	case EStage::Shadows:
	{
		// Compare the former Epic cascades, the new fallback and RT from
		// one camera. Leave interpolation off and never save the test rows.
		Player.SetControlRotation(FRotator(4.,6.,0.));
		const TCHAR* Names[] = { TEXT("LegacyCSM"), TEXT("BudgetCSM"), TEXT("RayShadows") };
		if (!Frames)
		{
			FFellSettings Test = *Walker.Settings;
			Test.Rows[FFellSettings::RayShadows].Value = ShadowPass == 2;
			Test.Rows[FFellSettings::Shadows].Value = 3;
			Test.Rows[FFellSettings::FrameLimit].Value = 0;
			Test.Rows[FFellSettings::VSync].Value = 0;
			Test.SetPlaying(false);
			Test.ApplyVideo();
			auto& Vars = IConsoleManager::Get();
			if (ShadowPass == 0)
			{
				const FName Tag(TEXT("Fellwater.Menu"));
				Vars.FindConsoleVariable(TEXT("r.Shadow.CSM.MaxCascades"))->Set(10,ECVF_SetByGameOverride,Tag);
				Vars.FindConsoleVariable(TEXT("r.Shadow.MaxCSMResolution"))->Set(2048,ECVF_SetByGameOverride,Tag);
				Vars.FindConsoleVariable(TEXT("r.Shadow.DistanceScale"))->Set(1.f,ECVF_SetByGameOverride,Tag);
				Vars.FindConsoleVariable(TEXT("r.Shadow.CSMCaching"))->Set(0,ECVF_SetByGameOverride,Tag);
			}
			UE_LOG(LogTemp,Display,TEXT("Playtest: %s RT=%d cascades=%d distance=%.2f resolution=%d"),
				Names[ShadowPass],Vars.FindConsoleVariable(TEXT("r.RayTracing.Shadows"))->GetInt(),
				Vars.FindConsoleVariable(TEXT("r.Shadow.CSM.MaxCascades"))->GetInt(),
				Vars.FindConsoleVariable(TEXT("r.Shadow.DistanceScale"))->GetFloat(),
				Vars.FindConsoleVariable(TEXT("r.Shadow.MaxCSMResolution"))->GetInt());
			Frames = 1;
			Start = Now;
		}
		else if (Elapsed >= 1.25)
		{
			if (!Timing) { Timing = MakeShared<FFellBayReview>(true); }
			Timing->Sample(FName(Names[ShadowPass]), FIntVector::ZeroValue);
			if (Elapsed < 4.25) { break; }
			Timing->Finish();
			Timing.Reset();
			Photograph(*FString::Printf(TEXT("%s.png"),Names[ShadowPass]));
			if (++ShadowPass >= (Walker.Settings->bRayCapable ? 3 : 2))
			{
				Stage = EStage::Return;
			}
			Frames = 0;
			Start = Now;
		}
		break;
	}
	case EStage::Measure:
		if (Frames++ == 0) { Start = Now; break; }
		if (Elapsed < 3.) { break; }
		UE_LOG(LogTemp, Display, TEXT("MoonfallReview: %d frames over %.2f s, %.2f FPS at trailhead without captures"),
			Frames - 1, Elapsed, (Frames - 1) / Elapsed);
		Stage = EStage::Walk;
		Start = Now;
		break;
	case EStage::Walk:
	{
		if (Elapsed > 7.) { return Fail(TEXT("route blocked")); }
		Player.SetControlRotation(Stop.Look);
		if (Leg == UE_ARRAY_COUNT(Stops) - 1 && Position.X > 2670. && Walker.GetVelocity().Size2D() < 3.)
		{
			const FVector Forward = FRotator(0,-20,0).Vector();
			FHitResult Wall;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(MoonfallWall), false, &Walker);
			if (!Walker.GetCharacterMovement()->IsMovingOnGround() ||
				!Walker.GetWorld()->LineTraceSingleByChannel(Wall, Position, Position + Forward * 65., ECC_Visibility, Query) ||
				Wall.ImpactNormal.Dot(Forward) > -.5) { return Fail(TEXT("missing end wall or floor")); }
			UE_LOG(LogTemp, Display, TEXT("MoonfallReview: walked through arch, stopped at %s, wall %s at %.1f cm"),
				*Position.ToString(), *GetNameSafe(Wall.GetActor()), Wall.Distance);
			Player.SetControlRotation(FRotator(-5, 160, 0));
			Stage = EStage::Settle;
			Start = Now;
			break;
		}
		const FVector2D Travel = Stop.Point - FVector2D(Position);
		if (Travel.Size() < 16.)
		{
			if (Leg == UE_ARRAY_COUNT(Stops) - 1) { return Fail(TEXT("walked through end wall")); }
			if (Stop.Photo) { Stage = EStage::Settle; }
			else { ++Leg; }
			Start = Now;
			break;
		}
		Walker.Move(Travel.GetSafeNormal().GetRotated(-Stop.Look.Yaw), false, false);
		break;
	}
	case EStage::Settle:
		if (Elapsed < .8) { break; }
		if (Stop.Photo)
		{
			Photograph(Stop.Photo);
			++Leg;
			Stage = EStage::Walk;
		}
		else
		{
			Photograph(TEXT("MoonfallReturn.png"));
			Stage = EStage::Return;
		}
		Start = Now;
		break;
	case EStage::Return:
		if (Playtest)
		{
			Walker.Settings->ApplyVideo();
			UGameplayStatics::OpenLevel(&Walker,FName(FellLevel::Hearth),true,TEXT("quiet"));
			return true;
		}
		Walker.GoToView(TEXT("Trail"));
		UE_LOG(LogTemp, Display, TEXT("MoonfallReview: complete, control returned to player"));
		return true;
	}
	return false;
}

#endif
