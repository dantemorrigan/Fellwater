#include "FellAuditRoute.h"

#if !UE_BUILD_SHIPPING
#include "Camera/PlayerCameraManager.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellForest.h"
#include "FellGraphicsAudit.h"
#include "FellLevel.h"
#include "FellSedan.h"
#include "FellSettings.h"
#include "FellStory.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GreatHall.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/Package.h"

namespace FellAudit
{
	enum EStop { Valley, Highway, DayForest, NightForest, House, Village, Castle, Crypt, Stillreach };
	struct FPoint
	{
		const TCHAR* Name;
		const TCHAR* Level;
		const TCHAR* Bookmark = nullptr;
	};
	const FPoint Points[] = {
		{ TEXT("Valley"), FellLevel::Valley, TEXT("Wall") },
		{ TEXT("Highway"), FellLevel::Approach },
		{ TEXT("DayForest"), FellLevel::Approach },
		{ TEXT("NightForest"), FellLevel::Approach },
		{ TEXT("House"), FellLevel::Hearth },
		{ TEXT("Village"), FellLevel::Hearth, TEXT("Village") },
		{ TEXT("Castle"), FellLevel::Hearth, TEXT("Gate") },
		{ TEXT("Crypt"), FellLevel::Hearth },
		{ TEXT("Stillreach"), FellLevel::Stillreach, TEXT("Strand") }
	};

	// Croft 02 in hearth_survey.py. Use its final mesh transform for the door.
	bool Cottage(UWorld* World, FVector& Feet, FVector& Target)
	{
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			const auto* Surface = It->GetStaticMeshComponent();
			if (!Surface || !Surface->GetStaticMesh() ||
				FVector::Dist2D(Surface->GetComponentLocation(), FVector(3100,1000,140)) > 200.) { continue; }
			const FName Mesh = Surface->GetStaticMesh()->GetFName();
			if (Mesh != TEXT("Cottage") && Mesh != TEXT("TallCroft")) { continue; }
			Feet = Surface->GetComponentTransform().TransformPosition(FVector(-145,-740,0));
			Target = Surface->GetComponentTransform().TransformPosition(FVector(0,-381,154));
			return true;
		}
		return false;
	}
}

bool FFellAuditRoute::OpenScene(AFellwaterWalker& Walker, int32 Index)
{
	if (Index < 0 || Index >= UE_ARRAY_COUNT(FellAudit::Points)) { return false; }
	const FString Options = FString::Printf(TEXT("quiet?AuditScene=%d%s"), Index,
		Index >= FellAudit::Highway && Index <= FellAudit::NightForest ? TEXT("?Story") : TEXT(""));
	UGameplayStatics::OpenLevel(&Walker, FName(FellAudit::Points[Index].Level), true, Options);
	return true;
}

bool FFellAuditRoute::Place(AFellwaterWalker& Walker, APlayerController& Player)
{
	using namespace FellAudit;
	if (Points[Scene].Bookmark) { return Walker.GoToView(FName(Points[Scene].Bookmark)); }
	FVector Feet, Target;
	FRotator Look;
	if (Scene == DayForest || Scene == NightForest)
	{
		auto& Forest = *Walker.Story->Forest;
		if (!Forest.Terrain.IsValid()) { return false; }
		Feet = Forest.OnTrail(Scene == DayForest ? FVector(880,95,100) : FVector(1360,136,100));
		Look = Scene == DayForest ? FRotator(-8,8,0) : FRotator(7,-88,0);
	}
	else
	{
		if (Scene == House)
		{
			if (!Cottage(Walker.GetWorld(), Feet, Target)) { return false; }
		}
		else if (Scene == Crypt && Walker.GreatHall)
		{
			// The Catacombs stop from GreatHallReview, below the closed hatch.
			Feet = Walker.GreatHall->ToWorld(FVector(1700,0,-840));
			Target = Walker.GreatHall->ToWorld(FGreatHall::Portal);
		}
		else { return false; }
		FHitResult Ground;
		const FVector Up(0,0,220);
		if (!Walker.GetWorld()->LineTraceSingleByChannel(Ground, Feet + Up, Feet - Up, ECC_Pawn,
			FCollisionQueryParams(SCENE_QUERY_STAT(AuditFloor), false, &Walker))) { return false; }
		Feet = Ground.ImpactPoint;
		Look = (Target - Feet - FVector(0,0,92 + Walker.BaseEyeHeight)).Rotation();
	}
	Walker.GetCharacterMovement()->StopMovementImmediately();
	Walker.GetCharacterMovement()->DisableMovement();
	Walker.SetActorLocationAndRotation(Feet + FVector(0,0,92), FRotator(0,Look.Yaw,0),
		false, nullptr, ETeleportType::TeleportPhysics);
	Walker.ResetFooting();
	Walker.Head = {};
	Walker.Head.LastPosition = Walker.GetActorLocation();
	Walker.Sword->ResetView();
	Player.SetControlRotation(Look);
	if (Player.PlayerCameraManager) { Player.PlayerCameraManager->SetGameCameraCutThisFrame(); }
	return true;
}

bool FFellAuditRoute::PrepareForest(AFellwaterWalker& Walker, APlayerController& Player, float Dt)
{
	auto& Story = *Walker.Story;
	auto& Car = *Story.Sedan;
	if (Age == 0.f && !Story.Forest)
	{
		Car.ReviewLook(0.);
		Car.ReviewStation(Scene == FellAudit::Highway ? 39. : 90.);
	}
	if (Scene == FellAudit::Highway)
	{
		// Let the suspension settle, then keep the road and cockpit stationary.
		if (Age < .6f) { Story.Tick(Player, Dt); return false; }
		Seat = Player.GetControlRotation();
		Car.ReviewLook(0.);
		return true;
	}
	if (Story.Forest) { return true; }
	// Follow the same park, key release and exit as NightTrailReview.
	if (bExitPressed || (Age > .7f && Car.Parked()))
	{
		bExitPressed = !bExitPressed;
		Player.InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), EKeys::E,
			bExitPressed ? IE_Pressed : IE_Released, bExitPressed ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
	}
	Story.Tick(Player, Dt);
	return Story.Forest.IsValid();
}

void FFellAuditRoute::Tick(AFellwaterWalker& Walker, APlayerController& Player)
{
	using namespace FellAudit;
	if (bTravelling) { return; }
	UWorld* World = Walker.GetWorld();
	const float Dt = World->GetDeltaSeconds();
	if (Scene == INDEX_NONE)
	{
		Scene = FCString::Atoi(World->URL.GetOption(TEXT("AuditScene="), TEXT("-1")));
		if (Scene < 0 || Scene >= UE_ARRAY_COUNT(Points) ||
			World->GetOutermost()->GetFName() != FName(Points[Scene].Level) ||
			(Walker.bBlackwater && (!Walker.Story || !Walker.Story->Sedan)))
		{
			UE_LOG(LogTemp, Error, TEXT("GraphicsAudit invalid scene %d in %s"), Scene, *World->GetMapName());
			bTravelling = true;
			FPlatformMisc::RequestExit(false);
			return;
		}
		if (AHUD* HUD = Player.GetHUD()) { HUD->bShowHUD = false; }
		Player.SetIgnoreLookInput(true);
	}
	const auto& Point = Points[Scene];
	if (!Audit && Age > 20.f)
	{
		UE_LOG(LogTemp, Error, TEXT("GraphicsAudit %s camera or flashlight not ready"), Point.Name);
		if (Transition) { Transition->End(); Transition.Reset(); }
		bTravelling = OpenScene(Walker, Scene + 1);
		if (!bTravelling) { FPlatformMisc::RequestExit(false); }
		return;
	}
	if (!bPlaced)
	{
		if (Walker.bBlackwater && !PrepareForest(Walker, Player, Dt)) { Age += Dt; return; }
		if (Scene != Highway && !Place(Walker, Player))
		{
			UE_LOG(LogTemp, Error, TEXT("GraphicsAudit missing viewpoint for %s"), Point.Name);
			bTravelling = OpenScene(Walker, Scene + 1);
			if (!bTravelling) { FPlatformMisc::RequestExit(false); }
			return;
		}
		bPlaced = true;
		Age = 0.f;
		if (Scene == NightForest && !FParse::Param(FCommandLine::Get(), TEXT("AuditFollowup")))
		{
			Transition = MakeShared<FFellAuditMetrics>();
			Transition->Initialize(*World);
			Transition->Begin(Point.Name, TEXT("DuskAndFlashlight"));
		}
	}
	Age += Dt;
	if (Walker.GreatHall) { Walker.GreatHall->Tick(Dt, false); }
	if (Scene == DayForest || Scene == NightForest)
	{
		auto& Forest = *Walker.Story->Forest;
		Forest.Tick(Player, Dt, Scene == NightForest && !Forest.HasFlashlight());
		Walker.Story->Sedan->OnFoot(Dt, Forest.LightPower());
		if (Transition) { Transition->Sample(); }
		if (Scene == NightForest && (Forest.CrowTime() < 4.9f ||
			Forest.LightPower() < .99f || !Forest.Beam.IsValid() || Forest.Beam->Intensity <= 0.f)) { return; }
		if (Transition) { Transition->End(); Transition.Reset(); }
	}
	if (Age < .65f) { return; }
	if (!Audit)
	{
		UE_LOG(LogTemp, Display, TEXT("GraphicsAudit ready %s at %s facing %s"), Point.Name,
			*Walker.GetActorLocation().ToCompactString(), *Player.GetControlRotation().ToCompactString());
		Audit = MakeShared<FFellGraphicsAudit>();
	}
	const bool bDone = Audit->Tick(Walker, Player, FString(Point.Name));
	if (Scene == Highway)
	{
		const FRotator Pan = (Player.GetControlRotation() - Seat).GetNormalized();
		Walker.Story->Sedan->ReviewLook(Pan.Yaw, Pan.Pitch);
	}
	if (!bDone) { return; }
	Audit.Reset();
	Walker.Settings->SetPlaying(false);
	const bool bFollowup = FParse::Param(FCommandLine::Get(), TEXT("AuditFollowup"));
	Scene = bFollowup && Scene == Valley ? DayForest : Scene + 1;
	int32 Last = UE_ARRAY_COUNT(Points) - 1;
	FParse::Value(FCommandLine::Get(), TEXT("AuditEnd="), Last);
	if (Scene > Last || Scene == UE_ARRAY_COUNT(Points))
	{
		bTravelling = true;
		UE_LOG(LogTemp, Display, TEXT("GraphicsAudit route complete"));
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (FCString::Strcmp(Points[Scene].Level, Point.Level) != 0)
	{
		bTravelling = OpenScene(Walker, Scene);
		return;
	}
	bPlaced = false;
	Age = 0.f;
}
#endif
