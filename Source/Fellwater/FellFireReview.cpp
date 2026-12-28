#include "FellFireReview.h"

#if !UE_BUILD_SHIPPING

#include "AssetCompilingManager.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/Texture2D.h"
#include "FellFire.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

void FFellFireReview::Tick(AFellwaterWalker& Knight, APlayerController& Player, FSwordInput& Combat, float Dt)
{
	if (bDone) { return; }
	static const bool bCheckHilt = FParse::Param(FCommandLine::Get(), TEXT("CastClearance"));
	const double Now = FPlatformTime::Seconds();
	if (!Frames)
	{
		if (Now - Start > 90.)
		{
			UE_LOG(LogTemp, Error, TEXT("FireReview: asset warmup timed out"));
			bDone = true;
			FPlatformMisc::RequestExit(false);
			return;
		}
		if (Now - Start < 3. || FAssetCompilingManager::Get().GetNumRemainingAssets() ||
			(GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs())) { return; }
		if (!bCheckHilt)
		{
			Knight.GoToView(TEXT("Nave"));
			Player.SetControlRotation(FRotator(-8., 149., 0.));
		}
		Entry = Knight.GetActorLocation();
		Start = Now;
	}

	++Frames;
	// Measure the stationary torch between captures, with the charge key released.
	if (!bCheckHilt && Time >= 3.85 && Time < 4.1)
	{
		if (!TorchFrames) { TorchStart = Now; }
		++TorchFrames;
		if (Now - TorchStart < 2.5) { return; }
	}
	const double Previous = Time;
	Time += FMath::Min(Dt, .1f);
	const auto At = [&](double T) { return Previous < T && Time >= T; };
	const UFellSword& Sword = *Knight.Sword;
	const UFellFire& Fire = *Sword.Fire;
	const auto Check = [&](bool Passed, const TCHAR* Name)
	{
		bPassed &= Passed;
		UE_LOG(LogTemp, Display, TEXT("FireReview: %s %s at %.2f s, active=%d blend=%.2f charge=%.3f throw=%.2f draw=%.2f cut=%d guard=%.2f"),
			Passed ? TEXT("PASS") : TEXT("FAIL"), Name, Time, int32(Fire.Active()), Fire.Blend(), Fire.Charge(),
			Fire.ThrowTime(), Sword.Draw, int32(Sword.Cut), Sword.Guard);
	};
	const auto Capture = [&](const TCHAR* Name)
	{
		if (FScreenshotRequest::IsScreenshotRequested()) { Check(false, Name); return; }
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
		FScreenshotRequest::RequestScreenshot(Folder / (FString(TEXT("Fire")) + Name + TEXT(".png")), false, false);
		++Captures;
		UE_LOG(LogTemp, Display, TEXT("FireReview: %s at %.2f s, charge=%.3f throw=%.2f"), Name, Time, Fire.Charge(), Fire.ThrowTime());
	};

	if (bCheckHilt)
	{
		Player.SetControlRotation(FRotator(-88. + 26.*FMath::SmoothStep(1.05,1.6,Time)
			- 26.*FMath::SmoothStep(1.9,2.45,Time) + 84.*FMath::SmoothStep(4.05,4.65,Time),0.,0.));
		Combat.MagicPressed = At(.2) || At(1.95) || At(3.96);
		Combat.MagicHeld = Combat.MagicPressed || (Time >= 1.95 && Time < 3.75);
		if (Fire.Blend() > 0. && Sword.Glove)
		{
			const FVector Hand = Sword.Grip.InverseTransformPosition(Sword.Glove->GetComponentLocation());
			const FVector Axis(0,0,FMath::Clamp(Hand.Z,-19.,14.1));
			HiltDistance = FMath::Min(HiltDistance,FVector::Distance(Hand,Axis));
		}
		if (At(.9)) { Check(Sword.IsSheathed() && Fire.Active(),TEXT("raised")); Capture(TEXT("HiltDown")); }
		if (At(1.8)) { Capture(TEXT("HiltAngle")); }
		if (At(3.8)) { Check(Fire.Charge() >= .99,TEXT("lit")); Capture(TEXT("HiltLit")); }
		if (At(4.62))
		{
			Check(Sword.IsSheathed() && Fire.Blend() == 0., TEXT("returned"));
			UE_LOG(LogTemp, Display, TEXT("FireReview: minimum palm to hilt axis %.2f cm"), HiltDistance);
		}
		if (At(4.72)) { Combat.MagicPressed = Combat.MagicHeld = true; }
		if (Time >= 5.2 && Time < 6.65)
		{
			Knight.Move({1.,0.},false,false);
			if (Time > 5.55 && Sword.Glove)
			{
				const FVector Wrist = Sword.Glove->GetComponentLocation() - Knight.GetActorLocation() - Knight.Head.Offset;
				WristRange += Wrist;
			}
		}
		if (At(6.17)) { Capture(TEXT("HiltWalk")); }
		if (At(6.85))
		{
			const FVector Travel = WristRange.GetSize();
			Check(Travel.Y > 2. && Travel.Z > 1.5, TEXT("wrist sway"));
			UE_LOG(LogTemp, Display, TEXT("FireReview: wrist excursion cm %s"), *Travel.ToString());
			bDone = true;
			FPlatformMisc::RequestExit(false);
		}
		return;
	}

	// The first pair of views shares a camera position so the torch can be judged against the unlit stone.
	if (At(.75)) { Capture(TEXT("Dark")); }
	Combat.MagicPressed = At(.95) || At(1.95) || At(11.85) || At(14.75) || At(19.3);
	Combat.MagicHeld = Combat.MagicPressed || (Time >= 1.95 && Time < 3.8) || (Time >= 14.75 && Time < 16.6);
	Combat.Light = At(1.55) || At(5.45) || At(17.45);
	Combat.Heavy = At(1.67) || At(15.45);
	Combat.Block = Time >= 15.6 && Time < 16.15;
	if (At(1.85))
	{
		Check(Fire.Active() && Fire.Blend() > .98 && Fire.Charge() == 0. && Sword.IsSheathed(), TEXT("empty hand blocks attacks"));
	}
	if (At(2.34))
	{
		Check(Fire.Charge() > 0. && Fire.Charge() < .5, TEXT("ignition"));
		Capture(TEXT("Spark"));
	}
	if (At(4.1))
	{
		UE_LOG(LogTemp, Display, TEXT("FireReview: stationary torch %.2f FPS over %.2f s without captures"),
			TorchFrames / (Now - TorchStart), Now - TorchStart);
		for (const TCHAR* Name : {TEXT("T_Bonfire"), TEXT("T_Flare")})
		{
			const FString Path = FString::Printf(TEXT("/Game/Dale/Fire/%s.%s"),Name,Name);
			const UTexture2D* Map = FindObject<UTexture2D>(nullptr,*Path);
			const int32 Missing = Map ? FMath::Max(0, Map->GetNumMips() - Map->GetNumResidentMips()) : 0;
			Check(Map && (Map->GetSizeX() >> Missing) == 4096 && (Map->GetSizeY() >> Missing) == 4096, Name);
		}
		Check(Fire.Charge() >= .99 && Sword.IsSheathed(), TEXT("torch after key release"));
		Capture(TEXT("Torch"));
	}
	if (Time >= 4.35 && Time < 4.85) { Knight.Move({1., 0.}, false, false); }
	if (Time >= 4.35 && Time < 5.45)
	{
		Player.SetControlRotation(FRotator(-8. - 21. * FMath::SmoothStep(4.35, 5.15, Time), 149., 0.));
	}
	if (At(5.36)) { Check(FVector::Dist2D(Entry, Knight.GetActorLocation()) > 40. && Fire.Charge() >= .99, TEXT("walk with torch")); }
	if (At(5.74))
	{
		Check(Fire.ThrowTime() >= 0. && Fire.ThrowTime() < .68, TEXT("throw animation"));
		Capture(TEXT("Release"));
	}
	if (At(6.5))
	{
		Check(Fire.Active() && Fire.Charge() == 0. && Fire.ThrowTime() < 0., TEXT("empty hand after throw"));
		Capture(TEXT("Burn"));
	}
	if (At(11.6)) { Capture(TEXT("Ash")); }

	// Spawn on open terrain. The stone slabs in the nave are not valid spawn surfaces.
	if (At(12.55))
	{
		Check(!Fire.Active() && Fire.Blend() < .01 && Sword.IsSheathed(), TEXT("return to sheathed stance"));
		Knight.GoToView(TEXT("Trail"));
	}
	Combat.Draw = At(12.9);
	if (At(16.08))
	{
		Check(Fire.Active() && Sword.Draw >= .999 && Sword.Cut == UFellSword::ECut::None && !Sword.bGuard && Sword.Guard < .01,
			TEXT("drawn sword cannot cut or guard"));
	}
	if (At(16.72))
	{
		Check(Fire.Charge() >= .99, TEXT("direct hold from sword stance"));
		Capture(TEXT("Sword"));
	}
	if (At(16.98))
	{
		Check(Knight.SpawnOpponent(), TEXT("spawn"));
		if (IsValid(Knight.Opponent)) { InitialHealth = Knight.Opponent->GetHealth(); }
	}
	if (IsValid(Knight.Opponent) && Time < 18.25)
	{
		const FVector Chest = Knight.Opponent->GetActorLocation() + FVector(0., 0., 130.);
		Player.SetControlRotation((Chest - Knight.GetPawnViewLocation()).Rotation());
	}
	if (At(18.07)) { Capture(TEXT("Wight")); }
	if (At(19.15))
	{
		const float Health = IsValid(Knight.Opponent) ? Knight.Opponent->GetHealth() : InitialHealth;
		Check(Health < InitialHealth && Fire.Charge() == 0., TEXT("wight damaged"));
		UE_LOG(LogTemp, Display, TEXT("FireReview: wight HP %.1f -> %.1f"), InitialHealth, Health);
	}
	if (At(20.1))
	{
		Check(!Fire.Active() && Fire.Blend() < .01 && Sword.Draw >= .999, TEXT("return to sword stance"));
		bDone = true;
		UE_LOG(LogTemp, Display, TEXT("FireReview: %s, %d frames over %.2f s, %.2f FPS including %d captures"),
			bPassed ? TEXT("complete") : TEXT("incomplete"), Frames, Now - Start, Frames / (Now - Start), Captures);
		FPlatformMisc::RequestExit(false);
	}
}

#endif
