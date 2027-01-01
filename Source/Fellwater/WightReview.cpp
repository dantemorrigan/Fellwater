#include "WightReview.h"

#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "FellLevel.h"
#include "FellSword.h"
#include "FellSwordReview.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "WightRagdoll.h"

#if !UE_BUILD_SHIPPING
bool FWightReview::MeasureCorpse(AFellwaterWalker& Walker, APlayerController& Player, float Dt)
{
	if (bDone) { return true; }
	UWorld* World = Walker.GetWorld();
	const auto FinishReview = [&]()
	{
		Player.SetControlRotation(EntryLook);
		Walker.ClearDuel();
		bDone = true;
		return true;
	};
	if (Frames++ == 0)
	{
		EntryLook = Player.GetControlRotation();
		Walker.ClearDuel();
		const FVector Spot = Walker.GetActorLocation() + FRotator(0, EntryLook.Yaw, 0).Vector() * 125.;
		FHitResult Floor;
		if (World->LineTraceSingleByChannel(Floor, Spot + FVector(0,0,80), Spot - FVector(0,0,260),
			ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(CorpseReview), false, &Walker)))
		{
			Walker.Opponent = AFellWight::Spawn(Walker, Floor.ImpactPoint);
			if (AFellWight* Spawned = Walker.Opponent)
			{
				// Take the normal flinch, stagger and death path, without the paired execution.
				for (int32 I = 0; I < 3; ++I) { Spawned->TakeDamage(100.f, FDamageEvent(), &Player, &Walker); }
			}
		}
	}
	AFellWight* Wight = Walker.Opponent;
	if (!IsValid(Wight) || Wight->GetMove() != EWightMove::Death)
	{
		UE_LOG(LogTemp, Error, TEXT("CorpseReview: failed to spawn and kill the wight"));
		return FinishReview();
	}

	Time += FMath::Min(.1f, Dt);
	const FVector Chest = Wight->Point(TEXT("Chest"));
	const FVector ToBody = Chest - Walker.GetPawnViewLocation();
	Player.SetControlRotation(ToBody.Rotation());
	if (Time < 2.4f) { return false; }
	const UWightRagdoll* Ragdoll = Wight->FindComponentByClass<UWightRagdoll>();
	if (!Ragdoll || !Ragdoll->bLanded)
	{
		UE_LOG(LogTemp, Error, TEXT("CorpseReview: chest did not reach the ground before the first cut"));
		return FinishReview();
	}
	if (!Cuts) { StartEnemy = Chest; }
	EnemyDrift = FMath::Max(EnemyDrift, FVector::Dist(Chest, StartEnemy));
	PeakLift = FMath::Max(PeakLift, Chest.Z - StartEnemy.Z);
	if (Cuts < 2 && Time >= 2.4f + .6f * Cuts)
	{
		// Drive the same swept edge twice from opposite sides at 14 m/s.
		UFellSword& Sword = *Walker.Sword;
		const FVector Forward = ToBody.GetSafeNormal2D();
		const FVector Side = FVector::UpVector.Cross(Forward) * (Cuts ? -1. : 1.);
		const FVector Blade = (Forward - FVector::UpVector).GetSafeNormal();
		const FVector Stroke = (Side - FVector::UpVector).GetSafeNormal();
		const FTransform End(FRotationMatrix::MakeFromZY(Blade, Stroke).ToQuat(), Chest - Blade * 117.);
		FTransform From = End;
		From.AddToTranslation(-Stroke * 70.);
		Sword.StartCut(Cuts ? UFellSword::ECut::Backhand : UFellSword::ECut::Forehand);
		const int32 Before = Ragdoll->BodyStrikes;
		Sword.Sweep(From, End, .05, true);
		Hits += Sword.CutContact.Victim.Get() == Wight && Ragdoll->BodyStrikes == Before + 1;
		Sword.ResetView();
		++Cuts;
	}
	if (Time >= 3.65f) { Shot(TEXT("Corpse")); }
	if (Time < 4.f || FScreenshotRequest::IsScreenshotRequested()) { return false; }
	// The old bug bypassed the edge sweep entirely through the kinematic blade.
	int32 Simulated = 0, BladeShapes = 0, BlockingPairs = 0;
	TInlineComponentArray<UCapsuleComponent*> Parts(Wight);
	for (UCapsuleComponent* Part : Parts) { Simulated += Part->IsSimulatingPhysics(); }
	for (USceneComponent* Child : Walker.Sword->Blade->GetAttachChildren())
	{
		if (!Child->IsA<UCapsuleComponent>() || !Child->IsPhysicsCollisionEnabled()) { continue; }
		++BladeShapes;
		for (UCapsuleComponent* Part : Parts)
		{
			BlockingPairs += Part->IsSimulatingPhysics() && Part->GetCollisionResponseToComponent(Child) == ECR_Block;
		}
	}
	const auto* Mesh = Wight->FindComponentByClass<UPoseableMeshComponent>();
	const bool bInBounds = Mesh && Mesh->Bounds.GetBox().IsInsideOrOn(Chest)
		&& Mesh->Bounds.GetBox().IsInsideOrOn(Wight->Point(TEXT("Head")))
		&& Mesh->Bounds.GetBox().IsInsideOrOn(Wight->Point(TEXT("Pelvis")));
	const bool bVisible = Mesh && Mesh->IsVisible() && World->GetTimeSeconds() - Mesh->GetLastRenderTimeOnScreen() < .3;
	UE_LOG(LogTemp, Display, TEXT("CorpseReview: contacts=%d/%d, peak displacement=%.2f cm, peak lift=%.2f cm, in bounds=%d, on screen=%d, blocking pairs=%d"),
		Hits, Cuts, EnemyDrift, PeakLift, int32(bInBounds), int32(bVisible), BlockingPairs);
	UE_LOG(LogTemp, Display, TEXT("CorpseReview: simulated bodies=%d, blade shapes=%d, body impulses=%d"),
		Simulated, BladeShapes, Ragdoll->BodyStrikes);
	// The ordinary fall has 22 body segments and one loose sword.
	if (Simulated != 23 || !BladeShapes || Hits != 2 || EnemyDrift > 15. || PeakLift > 6. || !bInBounds || !bVisible || BlockingPairs)
	{
		UE_LOG(LogTemp, Error, TEXT("CorpseReview: unstable or missing body, or missed cut"));
	}
	return FinishReview();
}
#endif

void FWightReview::Shot(const TCHAR* Name, bool bUI)
{
	if (Captures.Contains(Name) || FScreenshotRequest::IsScreenshotRequested()) { return; }
	if (FParse::Param(FCommandLine::Get(),TEXT("RouteReview")))
	{
		static const TSet<FName> Select = {TEXT("Guard"),TEXT("Parry"),TEXT("ReturnContact"),TEXT("LightContact"),TEXT("Sever"),TEXT("Grasp"),TEXT("Pierce")};
		if (!Select.Contains(FName(Name))) { return; }
	}
	const bool CutsOnly = FParse::Param(FCommandLine::Get(), TEXT("CutsOnly"));
	if (CutsOnly && !FCString::Strstr(Name, TEXT("Hit")) && FCString::Strcmp(Name, TEXT("Stagger"))) { return; }
	if (FParse::Param(FCommandLine::Get(), TEXT("BrookReview")) &&
		FCString::Strcmp(Name, TEXT("Release")) && FCString::Strcmp(Name, TEXT("Body")) &&
		FCString::Strcmp(Name, TEXT("Side"))) { return; }
	// Capture the guard early. A screenshot on the parry can delay the
	// audio render command until the riposte has already started.
	if (FFellSwordReview::RecordMix() && FCString::Strcmp(Name, TEXT("Guard")) != 0) { return; }
	const FString Folder = FFellSwordReview::ScreenshotFolder();
	const FString Prefix = CutsOnly ? TEXT("Cuts") :
		FParse::Param(FCommandLine::Get(), TEXT("StormReview")) ? TEXT("Storm") :
		FFellSwordReview::RecordMix() ? TEXT("SwordMix") :
		FParse::Param(FCommandLine::Get(),TEXT("ChainReview")) ? TEXT("Chain") : TEXT("Wight");
	FScreenshotRequest::RequestScreenshot(Folder / (Prefix + Name + TEXT(".png")), bUI, false);
	Captures.Add(Name);
}

void FWightReview::End(APlayerController& Player, const TCHAR* Result)
{
	bDone = true;
	int32 X, Y;
	Player.GetViewportSize(X, Y);
	const double Seconds = FPlatformTime::Seconds() - SampleStart;
	UE_LOG(LogTemp, Display,
		TEXT("WightReview %s | %dx%d, %d frames over %.2f s, %.2f FPS including captures | guard=%d parry=%d cut inputs=%d sword hits=%d execution=%d screenshots requested=%d"),
		Result, X, Y, Frames, Seconds, Frames / FMath::Max(.001, Seconds), int32(bHeldGuard), int32(bParried),
		Cuts, Hits, int32(bExecuted), Captures.Num());
	if (FParse::Param(FCommandLine::Get(), TEXT("HeavyReview")))
	{
		UE_LOG(LogTemp, Display, TEXT("HeavyReview high hit=%d rising linked=%d rising hit=%d"),
			int32(bHighHit), int32(bLinkedRising), int32(bRisingHit));
	}
	if (FFellSwordReview::RecordMix()) { FFellSwordReview::EndMix(Player.GetWorld()); }
#if !UE_BUILD_SHIPPING
	const auto* Walker = Cast<AFellwaterWalker>(Player.GetPawn());
	if (Walker && Walker->Review) { Walker->Review->Report(); }
	if (FParse::Param(FCommandLine::Get(),TEXT("RouteReview")))
	{
		UGameplayStatics::OpenLevel(&Player,FName(FellLevel::Hearth),true,TEXT("quiet?Story"));
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("HandReview")))
	{
		// Go on to the cube, the pickup, the torch and the door in the same session.
		UGameplayStatics::OpenLevel(&Player, FName(FellLevel::Valley), true, TEXT("Story"));
		return;
	}
#endif
	FPlatformMisc::RequestExit(false);
}

void FWightReview::Tick(AFellwaterWalker& Walker, AFellWight* Wight, APlayerController& Player, FSwordInput& Combat, float Dt)
{
	if (bDone) { return; }
	if (Frames++ == 0) { SampleStart = FPlatformTime::Seconds(); }
	Time += FMath::Min(.1f, Dt);
	if (Time >= 32.f || Walker.Health <= 0.f) { End(Player, TEXT("duel failed")); return; }
	if (!IsValid(Wight))
	{
		if (Time > 1.f) { End(Player, TEXT("missing enemy")); }
		return;
	}

	if (FParse::Param(FCommandLine::Get(),TEXT("RouteReview")) &&
		Walker.Sword->Cut == UFellSword::ECut::Riposte && Walker.Sword->Elapsed >= .34)
	{
		Shot(TEXT("ReturnContact"));
	}
	const EWightMove Move = Wight->GetMove();
	const float Clock = Wight->GetMoveTime();
	const FVector Base = Wight->GetActorLocation();
	const FVector Eye = Walker.GetActorLocation() + FVector(0, 0, 73);
	const double Range = FVector::Dist2D(Eye, Base);
	const auto Look = [&](const FVector& Target) { Player.SetControlRotation((Target - Eye).Rotation()); };

	if (Move == EWightMove::Finish)
	{
		if (Rest == 0)
		{
			PlayerDrift = FMath::Max(PlayerDrift, FVector::Distance(Walker.GetActorLocation(), StartPlayer));
			EnemyDrift = FMath::Max(EnemyDrift, FVector::Distance(Base, StartEnemy));
			EnemyTurn = FMath::Max(EnemyTurn, FMath::Abs(FMath::FindDeltaAngleDegrees(StartYaw, Wight->GetActorRotation().Yaw)));
		}
		// Leave the camera entirely to the paired animation through the release.
		if (Clock >= .61f) { Shot(TEXT("Sever")); }
		if (Clock >= 1.11f) { Shot(TEXT("Kneel")); }
		if (Clock >= 1.61f) { Shot(TEXT("Grasp")); }
		if (Clock >= 1.94f) { Shot(TEXT("Hold")); }
		if (Clock >= 2.26f) { Shot(TEXT("EyesMid")); }
		if (Clock >= 2.67f) { Shot(TEXT("Pierce")); }
		if (Clock >= 2.85f) { Shot(TEXT("EyesLate")); }
		if (Clock >= 3.51f) { Shot(TEXT("Shove")); }
		if (Clock >= 3.87f) { Shot(TEXT("Release")); }
		if (Wight->ExecutionTime() < 0 && !Walker.Sword->Executing())
		{
			if (Rest == 0)
			{
				UE_LOG(LogTemp, Display, TEXT("WightReview maximum execution drift (cm): player %.3f wight %.3f, wight yaw %.3f degrees"),
					PlayerDrift, EnemyDrift, EnemyTurn);
			}
			Rest += Dt;
			Look(Wight->Point(TEXT("Chest")));
			Walker.Move(FVector2D(Rest < .55f ? -1. : 0., 0), false, false);
			if (Rest >= .94f) { Shot(TEXT("Body")); }
			if (FParse::Param(FCommandLine::Get(), TEXT("StormReview")))
			{
				if (Rest > 1.14f && Rest < 2.25f) { Walker.Move({.6, .82}, false, false); }
				if (Rest >= 2.53f) { Shot(TEXT("Side")); }
				if (Rest >= 2.9f) { End(Player, TEXT("finished")); }
			}
			else if (Rest >= 1.44f) { End(Player, TEXT("finished")); }
		}
		return;
	}
	if (Move == EWightMove::Death)
	{
		Look(Wight->Point(TEXT("Chest")));
		if (Clock >= 1.85f) { Shot(TEXT("Body")); }
		if (Clock >= 2.f) { End(Player, TEXT("died without execution")); }
		return;
	}

	static const bool HeavyReview = FParse::Param(FCommandLine::Get(), TEXT("HeavyReview"));
	const bool Rising = Walker.Sword->Cut == UFellSword::ECut::Rising;
	const bool HeavyPair = HeavyReview && Cuts <= 3;
	bLinkedRising |= HeavyPair && Rising && Walker.Sword->bLinked && Walker.Sword->LastCut == UFellSword::ECut::HighCut;
	if (Wight->GetHealth() < LastHealth)
	{
		++Hits;
		if (HeavyPair && Walker.Sword->Heavy())
		{
			bHighHit |= Walker.Sword->Cut == UFellSword::ECut::HighCut;
			bRisingHit |= Rising;
			Shot(Rising ? TEXT("RisingContact") : TEXT("HighContact"));
		}
		else if (FParse::Param(FCommandLine::Get(), TEXT("ChainReview")))
		{
			Shot(Walker.Sword->Heavy() ? TEXT("HeavyContact") : TEXT("LightContact"));
		}
		LastHealth = Wight->GetHealth();
		HitTime = Time;
		EntryEdge = Walker.Sword->Grip.GetUnitAxis(EAxis::Z);
		UE_LOG(LogTemp, Display, TEXT("WightReview t=%.2f sword hit %d, enemy %.1f HP at %.1f cm"), Time, Hits, LastHealth, Range);
	}
	if (!EntryEdge.IsZero() && Time - HitTime >= .14f)
	{
		const FVector Edge = Walker.Sword->Grip.GetUnitAxis(EAxis::Z);
		const double Arc = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(EntryEdge.Dot(Edge), -1., 1.)));
		UE_LOG(LogTemp, Display, TEXT("WightReview follow-through %d: %.1f deg in %.3f s, recoil %.3f s"),
			Hits, Arc, Time - HitTime, Walker.Sword->Recoil);
		EntryEdge = FVector::ZeroVector;
	}
	if (HitTime >= 0 && Time - HitTime > .048f && Hits <= 3)
	{
		Shot(Hits == 1 ? TEXT("Hit") : Hits == 2 ? TEXT("Hit02") : TEXT("Hit03"));
		if (Time - HitTime > .14f) { Shot(TEXT("Reaction")); }
	}
	if (!bCounter)
	{
		Look(Base + FVector(0, 0, 124));
		if (Move == EWightMove::Walk && Time > .78f) { Shot(TEXT("Patrol")); }
		if (Move == EWightMove::Alert && Clock > .74f) { Shot(TEXT("Notice")); }
		if (Move == EWightMove::Run && Range < 388.) { Shot(TEXT("Pursuit")); }
		if (Move == EWightMove::Stab) { bSawStab = true; }
		if (bSawStab && Wight->WasParried()) { bParried = true; Shot(TEXT("Parry")); }
		if (Time > 7.5f || (bSawStab && (Move != EWightMove::Stab || Clock >= .71f)))
		{
			bCounter = true;
			UE_LOG(LogTemp, Display, TEXT("WightReview counter t=%.2f, guard=%d parry=%d, %.1f cm"),
				Time, int32(bHeldGuard), int32(bParried), Range);
		}
		else
		{
			if (Range < 259.)
			{
				// The diagonal guard crosses the centre about 57 cm ahead of the eyes.
				const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Base.Z + 163. - Eye.Z, 57.));
				Player.SetControlRotation(FRotator(FMath::Clamp(Pitch, -20., 5.), (Base - Eye).Rotation().Yaw, 0));
				Combat.Block = true;
				bHeldGuard |= Walker.Sword->CanParry();
				if (bSawStab && Clock > .23f) { Shot(TEXT("Guard")); }
			}
			return;
		}
	}

	const double StandOff = Move == EWightMove::Stagger ? 109. : 158.;
	const double Advance = FMath::Clamp((Range - StandOff) / 45., -.8, 1.);
	Walker.Move(FVector2D(Advance, 0), false, false);
	if (Move == EWightMove::Stagger)
	{
		Look(Base + FVector(0, 0, 193));
		if (Clock >= .45f) { Shot(TEXT("Stagger")); }
		if (FParse::Param(FCommandLine::Get(), TEXT("CutsOnly")))
		{
			if (Clock > .60f) { End(Player, TEXT("cuts complete")); }
			return;
		}
		if (Clock < .60f || !Walker.Sword->CanExecute(*Wight)) { return; }
		if (PromptSince < 0)
		{
			PromptSince = Clock;
			UE_LOG(LogTemp, Display, TEXT("WightReview execution available t=%.2f, player %.1f HP, %.1f cm"), Time, Walker.Health, Range);
		}
		if (Clock - PromptSince >= .16f) { Shot(TEXT("Prompt"), true); }
		if (Clock - PromptSince < .55f) { return; }
		StartPlayer = Walker.GetActorLocation();
		StartEnemy = Base;
		StartYaw = Wight->GetActorRotation().Yaw;
		if (Walker.Sword->TryExecute(*Wight))
		{
			bExecuted = true;
			UE_LOG(LogTemp, Display, TEXT("WightReview execution t=%.2f, %.1f cm"), Time, Range);
		}
		return;
	}
	if (Move == EWightMove::Block && Clock > .28f) { Shot(TEXT("Block")); }
	if (HeavyReview || FFellSwordReview::RecordMix() || FParse::Param(FCommandLine::Get(),TEXT("ChainReview")))
	{
		// First parry and riposte, then a quick three-press chain starting
		// below the guard. The next two inputs fall into separate buffers.
		static constexpr float Aim[] = {150.f, 70.f, 88.f, 168.f, 169.f, 109.f};
		static constexpr float Delay[] = {.89f, .37f, .65f, 1.46f, 1.35f, .96f};
		if (Range < 174. && Time >= NextCut)
		{
			const int32 Index = Cuts % UE_ARRAY_COUNT(Aim);
			// Keep the same opening, distance and opponent. Buffer a second heavy
			// press during the high cut, then resume the usual inputs if needed.
			const bool High = HeavyReview && Cuts == 1;
			const bool Return = HeavyReview && Cuts == 2;
			AimHeight = High ? 169.f : Return ? 109.f : Aim[Index];
			Combat.Heavy = High || Return || Index == 4;
			Combat.Light = !Combat.Heavy;
			NextCut = Time + (High ? 1.02f : Return ? 1.15f : Delay[Index]);
			++Cuts;
		}
		const FRotator AimAt = (Base + FVector(0,0,AimHeight) - Eye).Rotation();
		Player.SetControlRotation(FMath::RInterpConstantTo(Player.GetControlRotation(), AimAt, Dt, 150.f));
		return;
	}
	if (Range < 174. && Time >= NextCut)
	{
		// Aim at the abdomen, breastplate and thigh in successive passes. The
		// weapon query determines what the moving edge actually meets first.
		static constexpr float Aim[] = {150.f, 183.f, 103.f, 165.f, 179.f, 148.f};
		AimHeight = Aim[Cuts % UE_ARRAY_COUNT(Aim)];
		Combat.Heavy = Cuts % 2 != 0;
		Combat.Light = !Combat.Heavy;
		NextCut = Time + (Combat.Heavy ? 1.66f : 1.04f);
		UE_LOG(LogTemp, Display, TEXT("WightReview cut %d, %s, aim %.0f cm, range %.1f cm"),
			Cuts + 1, Combat.Heavy ? TEXT("heavy") : TEXT("regular"), AimHeight, Range);
		++Cuts;
	}
	const FRotator Aim = (Base + FVector(0,0,AimHeight) - Eye).Rotation();
	Player.SetControlRotation(FMath::RInterpConstantTo(Player.GetControlRotation(), Aim, Dt, 160.f));
}
