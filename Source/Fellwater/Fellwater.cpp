#include "Fellwater.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellLevel.h"
#include "FellLeafContact.h"
#include "FellLoading.h"
#include "FellSolids.h"
#include "FellMenuReview.h"
#include "FellSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FellStory.h"
#include "FellEpilogue.h"
#include "GreatHall.h"
#include "HearthResidents.h"
#include "StillreachReview.h"
#include "FellDialogue.h"
#include "FellWarmup.h"
#include "FellWalkerBody.h"
#include "GameDelegates.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SWindow.h"
#include "FellFireReview.h"
#include "FellProfile.h"
#include "FellSoundscape.h"
#include "FellSword.h"
#include "FellSwordReview.h"
#include "FellCombatHUD.h"
#include "FellWight.h"
#include "MoonfallReview.h"
#include "HearthReview.h"
#include "EnvironmentReview.h"
#if !UE_BUILD_SHIPPING
#include "BlackwaterReview.h"
#include "ContactReview.h"
#include "DuelReview.h"
#include "FellAuditRoute.h"
#include "VespersReview.h"
#endif
#include "ValeMist.h"
#include "WightFootworkReview.h"
#include "WightReview.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "MoviePlayer.h"

class FFellwaterModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		if (IsMoviePlayerEnabled() && GetMoviePlayer())
		{
			PrepareHandle = GetMoviePlayer()->OnPrepareLoadingScreen().AddStatic(&FellLoading::PrepareMap);
		}
	}

	virtual void ShutdownModule() override
	{
		if (PrepareHandle.IsValid() && GetMoviePlayer())
		{
			GetMoviePlayer()->OnPrepareLoadingScreen().Remove(PrepareHandle);
		}
	}

private:
	FDelegateHandle PrepareHandle;
};

IMPLEMENT_PRIMARY_GAME_MODULE(FFellwaterModule, Fellwater, "Fellwater");

namespace
{
	constexpr float EyeOffset = 73.0f;
	constexpr float WalkSpeed = 205.0f;
	constexpr float RunSpeed = 505.0f;
	constexpr double StrafeSpeedScale = .78;

	FVector2D ReadStick(const UPlayerInput* Input, FKey AxisX, FKey AxisY, double DeadZone)
	{
		if (!Input) { return FVector2D::ZeroVector; }
		// Use one radial dead zone instead of stacking it on UE's per-axis filtering.
		const FVector2D Raw(Input->GetRawKeyValue(AxisX), Input->GetRawKeyValue(AxisY));
		const double Magnitude = Raw.Size();
		if (Magnitude <= DeadZone) { return FVector2D::ZeroVector; }
		const double Amount = (FMath::Min(Magnitude, 1.0) - DeadZone) / (1.0 - DeadZone);
		return Raw * (Amount / Magnitude);
	}
}

AFellwaterGameMode::AFellwaterGameMode()
{
	DefaultPawnClass = AFellwaterWalker::StaticClass();
	HUDClass = AFellCombatHUD::StaticClass();
}

AFellwaterWalker::AFellwaterWalker()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(32.0f, 90.0f);
	Soundscape = CreateDefaultSubobject<UFellSoundscape>(TEXT("Soundscape"));
	Sword = CreateDefaultSubobject<UFellSword>(TEXT("Swordsmanship"));
	Armour = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Black plate"));
	// Ground detail and footprint decals must not project onto the sabatons.
	Armour->SetReceivesDecals(false);
	Weapon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Longsword"));
	StrongHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Right gauntlet"));
	WeakHand = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Left gauntlet"));
	UPrimitiveComponent* Parts[] = { Armour, Weapon, StrongHand, WeakHand };
	for (UPrimitiveComponent* Part : Parts)
	{
		Part->SetupAttachment(GetCapsuleComponent());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(true);
		Part->SetCastContactShadow(true);
		Part->SetVisibleInRayTracing(true);
	}
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCharacterMovement()->MaxAcceleration = 1050.0f;
	GetCharacterMovement()->BrakingDecelerationWalking = 950.0f;
	GetCharacterMovement()->GroundFriction = 5.0f;
	GetCharacterMovement()->JumpZVelocity = 370.0f;
	GetCharacterMovement()->AirControl = 0.32f;
	BaseEyeHeight = EyeOffset;

	UCameraComponent* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0, 0, EyeOffset));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(78.0f);
}

void AFellwaterWalker::BeginPlay()
{
	Super::BeginPlay();
	if (GetWorld()->WorldType == EWorldType::Game)
	{
		// UGameEngine issues this only for a confirmed exit. Retire the
		// standalone window before Slate and the scene release their layers.
		FGameDelegates::Get().GetExitCommandDelegate().AddWeakLambda(this, [this]()
		{
			if (auto* Viewport = GetWorld()->GetGameViewport())
			{
				Viewport->bDisableWorldRendering = true;
				if (auto Window = Viewport->GetWindow()) { Window->HideWindow(); }
			}
		});
	}
	FellSolids::Apply(*GetWorld());
	LeafContact = AFellLeafContact::Start(*this);
	bMoonfall = FellLevel::IsMoonfall(GetWorld());
	bArena = FellLevel::IsDuel(GetWorld());
	bKitDuel = bArena && GetWorld()->URL.HasOption(TEXT("KitDuel"));
	bHearth = FellLevel::IsHearth(GetWorld());
	bGreatHall = FellLevel::IsGreatHall(GetWorld());
	if (bHearth || bGreatHall) { GreatHall = MakeShared<FGreatHall>(*this); }
	bStillreach = FellLevel::IsStillreach(GetWorld());
	if (bStillreach && GetWorld()->URL.HasOption(TEXT("FromPortal"))) { RiftVeil = 1.f; }
	bBlackwater = FellLevel::IsBlackwater(GetWorld());
	Sword->Equip(*this, *Armour, *Weapon, *StrongHand, *WeakHand);
	if (bBlackwater && GetWorld()->URL.HasOption(TEXT("Story")))
	{
		// Hide the knight's equipment before attaching the driver's hands.
		for (UMeshComponent* Part : TInlineComponentArray<UMeshComponent*>(this))
		{
			Part->SetHiddenInGame(true);
		}
	}
}

float AFellwaterWalker::TakeDamage(float DamageAmount, const FDamageEvent& Event,
	AController* InstigatorController, AActor* Causer)
{
	if (Health <= 0.f || Sword->Executing()) { return 0; }
	// The wight already tested its swept edge against the moving guard.
	if (!Cast<AFellWight>(Causer) && Event.IsOfType(FPointDamageEvent::ClassID) &&
		Sword->Deflect(static_cast<const FPointDamageEvent&>(Event)))
	{
		return 0;
	}
	if (bArena && Causer == Opponent && Opponent)
	{
		const float Integrity = PlayerPlate;
		PlayerPlate = FMath::Max(0.f, PlayerPlate - DamageAmount / 92.f);
		DamageAmount *= 1.f - .38f * Integrity;
	}
	const float Applied = Super::TakeDamage(DamageAmount, Event, InstigatorController, Causer);
	if (Applied > 0.f && Causer == Opponent && Opponent)
	{
		if (auto* Dialogue = GetWorld()->GetSubsystem<UFellDialogue>()) { Dialogue->Damage(*this); }
		Pulse(.85f,.48f,.21f);
		Hurt = 1.f;
		Health = FMath::Max(0.f, Health - Applied);
		if (Health <= 0.f)
		{
			GetCharacterMovement()->StopMovementImmediately();
			bLocked = false;
			if (!Opponent->IsKnight()) { Opponent->SetActorTickEnabled(false); }
			Sword->ResetView();
		}
	}
	return Applied;
}

FString AFellwaterWalker::DuelOptions(bool bPad, bool bSwitchMode) const
{
	FString Options = bPad ? TEXT("quiet?Pad") : TEXT("quiet");
	if (bKitDuel != bSwitchMode) { Options += TEXT("?KitDuel"); }
	return Options;
}

void AFellwaterWalker::ClearDuel()
{
	if (IsValid(Opponent)) { Opponent->Destroy(); }
	Opponent = nullptr;
	bLocked = false;
	Health = 100.f;
	Hurt = Fallen = 0.f;
}

FName AFellwaterWalker::ViewTag(int32 Index) const
{
	static const FName Valley[] = {TEXT("Wall"), TEXT("Brook"), TEXT("Ridge"), TEXT("Glade")};
	static const FName Chapel[] = {TEXT("Trail"), TEXT("Porch"), TEXT("Nave"), TEXT("Copse")};
	static const FName Hearth[] = {TEXT("Village"), TEXT("Crossroads"), TEXT("Ascent"), TEXT("Gate")};
	static const FName Hall[] = {TEXT("Threshold"), TEXT("Arcade"), TEXT("Breach"), TEXT("Throne")};
	static const FName Blackwater[] = {TEXT("Bough"), TEXT("Hollow"), TEXT("Windfall"), TEXT("Ridge")};
	if (bGreatHall) { return Hall[Index]; }
	static const FName Plain[] = {TEXT("Strand"), TEXT("Shallows"), TEXT("Wash"), TEXT("Cleft")};
	if (bStillreach) { return Plain[Index]; }
	if (bBlackwater) { return Blackwater[Index]; }
	return bHearth ? Hearth[Index] : bMoonfall ? Chapel[Index] : Valley[Index];
}

bool AFellwaterWalker::GoToView(FName Tag)
{
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(Tag))
		{
			continue;
		}

		const UCameraComponent* Camera = It->GetCameraComponent();
		const FVector Center = Camera->GetComponentLocation() - FVector(0, 0, EyeOffset);
		const FRotator Look = Camera->GetComponentRotation();

		// Keep the authored eye position until the first step, even over an uneven bank.
		StopJumping();
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
		SetActorLocationAndRotation(Center, FRotator(0, Look.Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
		if (auto* Player = GetController<APlayerController>(); Player && Player->PlayerCameraManager)
		{
			Player->PlayerCameraManager->SetGameCameraCutThisFrame();
		}
		ResetFooting();
		GetController()->SetControlRotation(Look);
		Head = {};
		Head.LastPosition = GetActorLocation();
		Sword->ResetView();
		return true;
	}
	UE_LOG(LogTemp, Warning, TEXT("Missing viewpoint camera with tag %s"), *Tag.ToString());
	return false;
}

void AFellwaterWalker::EnterRift()
{
	if (bCrossingRift) { return; }
	bCrossingRift = true;
	ConsumeMovementInputVector();
	GetCharacterMovement()->StopMovementImmediately();
	Pulse(.36f,.55f,.25f);
	FramesBeforeInterpolation = 0;
	if (Settings) { Settings->SetPlaying(false); }
	UE_LOG(LogTemp,Display,TEXT("Blackspire: entered rift on foot at %s"),*GetActorLocation().ToCompactString());
}

void AFellwaterWalker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* Player = GetController<APlayerController>();
	if (!Player || !Player->IsLocalController())
	{
		return;
	}

	if (!bInitializedView)
	{
		Player->bForceFeedbackEnabled = true;
		bInitializedView = true;
		Head.LastPosition = GetActorLocation();
		const auto ReviewFlag = [this](const TCHAR* Flag)
		{
			return GetWorld()->WorldType == EWorldType::Game && FParse::Param(FCommandLine::Get(), Flag);
		};
#if !UE_BUILD_SHIPPING
		const bool bPicturePair = ReviewFlag(TEXT("CalibrationReview")) && GetWorld()->URL.HasOption(TEXT("PicturePair"));
		if (ReviewFlag(TEXT("GraphicsAudit")) && GetWorld()->URL.GetOption(TEXT("AuditScene="), nullptr))
		{
			AuditRoute = MakeShared<FFellAuditRoute>();
		}
#endif
		if (!bArena) { ValeMist = MakeShared<FValeMist>(GetWorld()); }
		if (bArena)
		{
			LoadSettings();
			bPadInput = GetWorld()->URL.HasOption(TEXT("Pad"));
			GoToView(TEXT("Duel"));
			Warmup = MakeShared<FFellWarmup>();
#if !UE_BUILD_SHIPPING
			if (ReviewFlag(TEXT("DuelReview"))) { ArenaReview = MakeShared<FDuelReview>(); }
#endif
		}
		else if (IsExplorationOnly())
		{
			LoadSettings();
			if (bHearth && GetWorld()->URL.HasOption(TEXT("InsideKeep")))
			{
				GetCharacterMovement()->DisableMovement();
				SetActorLocationAndRotation(FGreatHall::HearthOrigin + FVector(320,0,92), FRotator::ZeroRotator,
					false, nullptr, ETeleportType::TeleportPhysics);
				Player->SetControlRotation(FRotator::ZeroRotator);
				ResetFooting();
				Head.LastPosition = GetActorLocation();
				Sword->ResetView();
			}
			else { GoToView(ViewTag(0)); }
			if (bHearth) { Residents = Cast<AHearthResidents>(UGameplayStatics::GetActorOfClass(this, AHearthResidents::StaticClass())); }
			if (bStillreach) { bPadInput = GetWorld()->URL.HasOption(TEXT("Pad")); }
			Warmup = MakeShared<FFellWarmup>();
			if (!bStillreach && GetWorld()->URL.HasOption(TEXT("Story")))
			{
				bPadInput = GetWorld()->URL.HasOption(TEXT("Pad"));
				StartStory();
			}
			else if (bHearth) { ExplorationDoors = MakeShared<FFellEpilogue>(*this); }
#if !UE_BUILD_SHIPPING
			if (bStillreach && (ReviewFlag(TEXT("StillreachWalk")) || ReviewFlag(TEXT("StillreachDrift"))
				|| ReviewFlag(TEXT("StillreachStone"))))
			{
				StillreachReview = MakeShared<FStillreachReview>();
				StillreachReview->bDrift = ReviewFlag(TEXT("StillreachDrift"));
				StillreachReview->bStone = ReviewFlag(TEXT("StillreachStone"));
			}
			const bool bShadowReview = ReviewFlag(TEXT("ShadowReview"));
			const bool bRunReview = ReviewFlag(TEXT("RunReview"));
			const bool bLeafReview = ReviewFlag(TEXT("LeafReview"));
			const bool bGrassReview = ReviewFlag(TEXT("HearthGrassReview"));
			if (bHearth && (bShadowReview || bRunReview || bLeafReview || bGrassReview || ReviewFlag(TEXT("HearthReview"))))
			{
				HearthReview = MakeShared<FHearthReview>(bShadowReview, bRunReview, bLeafReview, bGrassReview);
			}
			if (bBlackwater && (ReviewFlag(TEXT("BlackwaterReview")) || (!Story && ReviewFlag(TEXT("PolishReview"))))) { BlackwaterReview = MakeShared<FBlackwaterReview>(); }
			if (bHearth && !Story && (ReviewFlag(TEXT("VespersReview")) || ReviewFlag(TEXT("PlaytestReview")) || ReviewFlag(TEXT("PolishReview"))))
			{
				VespersReview = MakeShared<FVespersReview>();
			}
#endif
		}
		else if (bMoonfall)
		{
			LoadSettings();
			GoToView(TEXT("Trail"));
			const bool bReviewChapel = ReviewFlag(TEXT("MoonfallReview")) || (!UE_BUILD_SHIPPING && ReviewFlag(TEXT("PlaytestReview")));
			if (!ReviewFlag(TEXT("FireReview")) && !bReviewChapel) { Warmup = MakeShared<FFellWarmup>(); }
			if (GetWorld()->URL.HasOption(TEXT("Story")))
			{
				bPadInput = GetWorld()->URL.HasOption(TEXT("Pad"));
				StartStory();
			}
#if !UE_BUILD_SHIPPING
			if (ReviewFlag(TEXT("FireReview"))) { FireReview = MakeShared<FFellFireReview>(); }
			static bool bReviewed = false;
			if (!bReviewed && bReviewChapel)
			{
				bReviewed = true;
				MoonfallReview = MakeShared<FMoonfallReview>();
			}
#endif
		}
#if !UE_BUILD_SHIPPING
		else if (AuditRoute)
		{
			LoadSettings();
			GoToView(TEXT("Wall"));
			Warmup = MakeShared<FFellWarmup>();
		}
		else if (ReviewFlag(TEXT("PlaytestReview")) && !GetWorld()->URL.HasOption(TEXT("Story")))
		{
			LoadSettings();
			GoToView(TEXT("Wall"));
			Warmup = MakeShared<FFellWarmup>();
			Review = MakeShared<FFellSwordReview>();
		}
		else if (bPicturePair || ReviewFlag(TEXT("EnvironmentReview")) || ReviewFlag(TEXT("BrushReview"))
			|| (ReviewFlag(TEXT("TurnReview")) && !ReviewFlag(TEXT("DisplayReview"))))
		{
			LoadSettings();
			GoToView(TEXT("Wall"));
			Warmup = MakeShared<FFellWarmup>();
		}
#endif
		else if (ReviewFlag(TEXT("FellProfile")))
		{
			Profile = MakeShared<FFellProfile>();
		}
		else if (ReviewFlag(TEXT("WightFootwork")))
		{
			GoToView(TEXT("Wall"));
			FootworkReview = MakeShared<FWightFootworkReview>();
		}
		else if (!GetWorld()->URL.HasOption(TEXT("Story")) &&
			(ReviewFlag(TEXT("SwordReview")) || ReviewFlag(TEXT("FellAudioReview")) || ReviewFlag(TEXT("WightReview"))
			|| (GetWorld()->WorldType == EWorldType::Game && FFellSwordReview::RecordMix())))
		{
			GoToView(TEXT("Wall"));
			if (ReviewFlag(TEXT("WindupReview")))
			{
				// Frame rates only compare under the player's own graphics settings.
				LoadSettings();
				Warmup = MakeShared<FFellWarmup>();
			}
			if (ReviewFlag(TEXT("SwordReview")) || FFellSwordReview::RecordMix())
			{
				Review = MakeShared<FFellSwordReview>();
			}
			else if (ReviewFlag(TEXT("WightReview")) && !ReviewFlag(TEXT("FellAudioReview")))
			{
				DuelReview = MakeShared<FWightReview>();
				Opponent = AFellWight::Spawn(*this);
			}
		}
		else if ((GetWorld()->URL.HasOption(TEXT("Story")) || ReviewFlag(TEXT("StoryReview")) || (!UE_BUILD_SHIPPING && ReviewFlag(TEXT("HandReview"))))
			&& !GetWorld()->URL.HasOption(TEXT("Finished")))
		{
			LoadSettings();
			GoToView(TEXT("Wall"));
			bPadInput = GetWorld()->URL.HasOption(TEXT("Pad"));
			StartStory();
		}
		else
		{
			LoadSettings();
			GoToView(TEXT("Glade"));
			bAtTitle = true;
			MenuView = Player->GetControlRotation();
			SetActorHiddenInGame(true);
			Warmup = MakeShared<FFellWarmup>();
		}
#if !UE_BUILD_SHIPPING
		if (bPicturePair || ReviewFlag(TEXT("EnvironmentReview")) || ReviewFlag(TEXT("TurnReview")))
		{
			EnvironmentReview = MakeShared<FEnvironmentReview>();
			EnvironmentReview->bPicturePair = bPicturePair;
			EnvironmentReview->bTurns = ReviewFlag(TEXT("TurnReview"));
		}
		if (ReviewFlag(TEXT("BrushReview"))) { ContactReview = MakeShared<FContactReview>(); }
#endif
	}
	if (ValeMist) { ValeMist->Tick(GetWorld()->GetTimeSeconds()); }
	if (Warmup)
	{
		if (!Warmup->Ready(*this,*Player,DeltaSeconds)) { return; }
		Warmup.Reset();
		Player->FlushPressedKeys();
		if (bArena)
		{
			Opponent = AFellWight::SpawnKnight(*this);
			if (!Opponent) { OpenMenu(*Player,false); return; }
		}
		if (bAtTitle) { OpenMenu(*Player,true); }
		// On Hearth the first live view can still lack the cottages after
		// streaming is idle. Render two live frames under the loading canvas.
		else if (Settings) { FramesBeforeInterpolation = bHearth ? 5 : 3; }
#if !UE_BUILD_SHIPPING
		if (!bAtTitle && !Story && (bMoonfall || bHearth) && GetWorld()->WorldType == EWorldType::Game
			&& FParse::Param(FCommandLine::Get(), TEXT("InterfaceReview")))
		{
			OpenMenu(*Player, false);
			ReviewFreeLocation(*GetWorld());
		}
#endif
	}
	if (Menu) { return; }
	// Seed interpolation with two clean gameplay frames. The loading canvas
	// and the pause menu have no corresponding motion vectors in the world.
	if (FramesBeforeInterpolation && --FramesBeforeInterpolation == 0 && Settings)
	{
		Settings->SetPlaying(true);
	}
#if !UE_BUILD_SHIPPING
	if (AuditRoute)
	{
		AuditRoute->Tick(*this, *Player);
		if (!Story) { Sword->Advance(DeltaSeconds, {}, GetPawnViewLocation(), 0., 0.); }
		return;
	}
#endif
	if (Story && Story->IsTravelling()) { return; }
	if (bCrossingRift)
	{
		// Present the full veil before switching maps. The arrival keeps it
		// over the warmup cameras, then reveals the plain in the same colour.
		if (RiftVeil < 1.f) { RiftVeil = FMath::Min(1.f,RiftVeil + DeltaSeconds/.65f); }
		else
		{
			bCrossingRift = false;
			UGameplayStatics::OpenLevel(this,FName(FellLevel::Stillreach),true,
				bPadInput ? TEXT("quiet?FromPortal?Pad") : TEXT("quiet?FromPortal"));
		}
		return;
	}
	if (bStillreach && RiftVeil > 0.f) { RiftVeil = FMath::Max(0.f,RiftVeil - DeltaSeconds/1.35f); }
	if (Story && Story->Ended()) { Story->Tick(*Player,DeltaSeconds); return; }
	if (!Profile && !HearthReview && !MoonfallReview && !DuelReview && !FootworkReview && (!Review || Review->Finished()) && (Health > 0.f || bArena) && !Sword->Executing() &&
		(Player->WasInputKeyJustPressed(EKeys::Tab) || Player->WasInputKeyJustPressed(EKeys::Escape) ||
		 Player->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left) || Player->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right)))
	{
		OpenMenu(*Player, false);
		return;
	}

	Hurt = FMath::Max(0.f, Hurt - DeltaSeconds * 1.85f);
	if (bArena)
	{
		const bool bPadSwitch = Player->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up);
		if (bPadSwitch || Player->WasInputKeyJustPressed(EKeys::F7))
		{
			UGameplayStatics::OpenLevel(this, FName(FellLevel::Duel), true, DuelOptions(bPadInput || bPadSwitch, true));
			return;
		}
		BoutTime += DeltaSeconds;
		DuelStepCooldown = FMath::Max(0.f,DuelStepCooldown-DeltaSeconds);
		DuelStepLeft = FMath::Max(0.f,DuelStepLeft-DeltaSeconds);
		if (Health>0.f && ResultTime<=0.f)
		{
			BreathDelay = FMath::Max(0.f,BreathDelay-DeltaSeconds);
			if (!bExhausted && DuelStepLeft<=0.f && GetVelocity().Size2D()>WalkSpeed+12.)
			{
				SpendStamina(13.f*DeltaSeconds);
			}
			else if (BreathDelay<=0.f && !Sword->IsAttacking())
			{
				Stamina = FMath::Min(100.f,Stamina+DeltaSeconds*(Sword->CanParry() ? 11.f : 25.f));
				if (Stamina>=25.f) { bExhausted = false; }
			}
		}
		if (Health <= 0.f || (IsValid(Opponent) && Opponent->IsDead() && !Sword->Executing()))
		{
			ResultTime += DeltaSeconds;
			if (ResultTime > 1.f && (Player->WasInputKeyJustPressed(EKeys::Enter) ||
				Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)))
			{
				UGameplayStatics::OpenLevel(this,FName(FellLevel::Duel),true,DuelOptions(bPadInput));
				return;
			}
		}
	}
	if (Health <= 0 && !DuelReview && !FootworkReview)
	{
		Fallen += DeltaSeconds;
		if (bArena)
		{
#if !UE_BUILD_SHIPPING
			if (ArenaReview) { FSwordInput Empty; ArenaReview->Tick(*this,*Player,Empty,DeltaSeconds); }
#endif
			return;
		}
		if (Fallen > 2.25f)
		{
			GoToView(ViewTag(0));
			ClearDuel();
		}
		return;
	}
	if (!Story || !Story->InCar())
	{
		Boundary.Tick(*this,DeltaSeconds);
		UpdateFooting(DeltaSeconds);
		UpdateHeadMotion(DeltaSeconds);
	}
	// Make room at close quarters without changing the exploration lens.
	const bool InDuel = IsValid(Opponent) && !Opponent->IsDead();
	double Lean = 0.;
	if (InDuel)
	{
		const FVector To = Opponent->GetActorLocation() - GetActorLocation();
		const double Facing = To.GetSafeNormal2D().Dot(GetControlRotation().Vector());
		Lean = (bKitDuel ? 3. : 8.) * (1. - FMath::SmoothStep(160., 235., To.Size2D())) * FMath::SmoothStep(.55, .9, Facing);
	}
	GuardLean = FMath::FInterpTo(GuardLean, Lean, double(DeltaSeconds), 10.);
	FSwordInput Combat;
	if (Story)
	{
		Combat = Story->Tick(*Player,DeltaSeconds);
	}
	else if (Profile)
	{
		Profile->Tick(*this, *Player);
	}
#if !UE_BUILD_SHIPPING
	else if (StillreachReview)
	{
		StillreachReview->Tick(*this, *Player, DeltaSeconds);
	}
	else if (ArenaReview)
	{
		ArenaReview->Tick(*this,*Player,Combat,DeltaSeconds);
	}
	else if (ContactReview)
	{
		ContactReview->Tick(*this, *Player);
	}
	else if (BlackwaterReview)
	{
		BlackwaterReview->Tick(*this, *Player);
	}
	else if (VespersReview)
	{
		VespersReview->Tick(*this, *Player);
	}
	else if (EnvironmentReview)
	{
		if (EnvironmentReview->bTurns) { EnvironmentReview->TickTurns(*this, *Player, Combat); }
		else { EnvironmentReview->Tick(*this, *Player); }
	}
	else if (FireReview)
	{
		FireReview->Tick(*this, *Player, Combat, DeltaSeconds);
	}
	else if (HearthReview)
	{
		if (HearthReview->Tick(*this, Combat)) { HearthReview.Reset(); }
	}
	else if (MoonfallReview)
	{
		if (MoonfallReview->Tick(*this, *Player)) { MoonfallReview.Reset(); }
	}
#endif
	else if (Review && !Review->Finished())
	{
		Review->Tick(*this, *Player, Combat, DeltaSeconds);
	}
	else if (DuelReview)
	{
		DuelReview->Tick(*this, Opponent, *Player, Combat, DeltaSeconds);
	}
	else if (FootworkReview)
	{
		FootworkReview->Tick(*this, *Player, Combat, DeltaSeconds);
	}
	else
	{
		if (GreatHall)
		{
			const bool Use = Player->WasInputKeyJustPressed(EKeys::E) || Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top);
			if (GreatHall->Tick(DeltaSeconds,Use))
			{
				EnterRift();
				return;
			}
		}
		ReadControls(*Player, DeltaSeconds, Combat);
		if (ExplorationDoors)
		{
			FText UnusedHint;
			ExplorationDoors->Tick(*Player, DeltaSeconds, false, Combat, UnusedHint);
		}
	}
#if !UE_BUILD_SHIPPING
	if (Review) { Review->Observe(*this, *Player, DeltaSeconds); }
#endif
	if (bLocked) { TrackOpponent(*Player,DeltaSeconds); }
	if (bArena)
	{
		if (bKitDuel) { Combat.Draw = Combat.MagicPressed = Combat.MagicHeld = Combat.Imbue = false; }
		// Consume the edge even during a step or exhaustion. Holding through
		// recovery must never start another parry.
		const bool Held = Combat.Block;
		Combat.Block = Held && !bGuardDown;
		bGuardDown = Held;
	}
	if (DuelStepLeft > 0.f)
	{
		Combat = {};
		AdvanceDuelStep();
	}
	if (bArena && bExhausted)
	{
		Combat.Heavy = Combat.Block = false;
		Combat.Light = Combat.Light && Sword->HasCounter();
	}
	bFriendlyInSight = Residents.IsValid() && Residents->AimingAt(GetPawnViewLocation(), GetControlRotation().Vector(), 9000.f);
	if (bFriendlyInSight)
	{
		Combat.Light = Combat.Heavy = Combat.Imbue = Combat.MagicPressed = false;
		if (Sword->IsSheathed()) { Combat.Draw = false; }
	}
	if (!(Story && bBlackwater))
	{
		Sword->Advance(DeltaSeconds, Combat, GetActorLocation() + FVector(0,0,EyeOffset) + Head.Offset, Head.Steps, Head.Gait);
	}
	if (Settings && !bAtTitle)
	{
		if (auto* Dialogue = GetWorld()->GetSubsystem<UFellDialogue>()) { Dialogue->Update(*this, DeltaSeconds); }
	}
}

void AFellwaterWalker::ExecutionFeedback(double Before, double Now)
{
	// Clip markers stay in sync as the paired motion slows under load.
	struct FBeat { double Marker; float Low, High, Duration; };
	static constexpr FBeat Beats[] = {
		{.47,.61f,.49f,.15f}, {1.02,.56f,.26f,.17f},
		{2.55,1.f,.86f,.17f}, {2.65,.79f,.32f,.26f},
		{2.78,.22f,.06f,.33f}, {2.98,.29f,.11f,.28f},
		{3.10,.68f,.17f,.32f}, {3.21,.47f,.24f,.16f},
		{3.30,.97f,.83f,.17f}, {3.54,.63f,.18f,.18f}
	};
	for (const FBeat& Beat : Beats)
	{
		if (Before < Beat.Marker && Now >= Beat.Marker) { Pulse(Beat.Low, Beat.High, Beat.Duration); }
	}
}

void AFellwaterWalker::ReadControls(APlayerController& Player, float DeltaSeconds, FSwordInput& Combat)
{
	if (Sword->Executing()) { return; }
#if !UE_BUILD_SHIPPING
	FVector2D ReviewInput = FVector2D::ZeroVector;
	bool bReviewRun = false, bReviewJump = false;
	if (Soundscape->ReviewWalk(ReviewInput, bReviewRun, bReviewJump))
	{
		Move(ReviewInput, bReviewRun, bReviewJump);
		return;
	}
#endif
	const auto Pressed = [&Player](FKey Key, FKey Button)
	{
		return Player.WasInputKeyJustPressed(Key) || Player.WasInputKeyJustPressed(Button);
	};
	const bool bLookouts = !Story && !bArena && (!UE_BUILD_SHIPPING || !bStillreach);
	if (bLookouts && Pressed(EKeys::One, EKeys::Gamepad_DPad_Up))
	{
		GoToView(ViewTag(0));
		ClearDuel();
		return;
	}
	if (DuelStepLeft <= 0.f && Pressed(EKeys::E, EKeys::Gamepad_FaceButton_Top))
	{
		bPadInput = Player.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top);
		if (Sword->IsLodged()) { Sword->PullFree(); return; }
		if (!Story && !bKitDuel && IsValid(Opponent) && Sword->TryExecute(*Opponent)) { return; }
	}
	if (bLookouts && Pressed(EKeys::Two, EKeys::Gamepad_DPad_Right))   { GoToView(ViewTag(1)); return; }
	if (bLookouts && Pressed(EKeys::Three, EKeys::Gamepad_DPad_Down))  { GoToView(ViewTag(2)); return; }
	if (bLookouts && Pressed(EKeys::Four, EKeys::Gamepad_DPad_Left))   { GoToView(ViewTag(3)); return; }
	const bool Toggle = Pressed(EKeys::MiddleMouseButton,EKeys::Gamepad_RightThumbstick);
	if (!Story && Toggle) { ToggleLock(); }
	Combat.Imbue = Pressed(EKeys::C,EKeys::Gamepad_FaceButton_Right);

	const float Trigger = Player.GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
	const bool bFire = Trigger > (bTriggerDown ? .24f : .54f) || Player.IsInputKeyDown(EKeys::Gamepad_RightTrigger);
	Combat.Light = Player.WasInputKeyJustPressed(EKeys::LeftMouseButton) || (bFire && !bTriggerDown);
	bTriggerDown = bFire;
	Combat.Heavy = Pressed(EKeys::RightMouseButton, EKeys::Gamepad_RightShoulder);
	Combat.HeavyHeld = Player.IsInputKeyDown(EKeys::RightMouseButton) || Player.IsInputKeyDown(EKeys::Gamepad_RightShoulder);
	Combat.Block = Player.IsInputKeyDown(EKeys::F) || Player.IsInputKeyDown(EKeys::Gamepad_LeftTrigger)
		|| Player.GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis) > (bGuardDown ? .20f : .35f);
	if (bArena) { Combat.Block |= Pressed(EKeys::F, EKeys::Gamepad_LeftTrigger); }
	Combat.Draw = Pressed(EKeys::R, EKeys::Gamepad_FaceButton_Left);
	Combat.MagicPressed = Pressed(EKeys::Q, EKeys::Gamepad_LeftShoulder);
	Combat.MagicHeld = Player.IsInputKeyDown(EKeys::Q) || Player.IsInputKeyDown(EKeys::Gamepad_LeftShoulder);

	const FVector2D Aim = ReadStick(Player.PlayerInput.Get(), EKeys::Gamepad_RightX, EKeys::Gamepad_RightY, 0.16);
	const double Turn = DeltaSeconds * (0.3 + 0.7 * Aim.Size());
	float DX, DY;
	Player.GetInputMouseDelta(DX, DY);
	FRotator Look = Player.GetControlRotation().GetNormalized();
	const double Response = Story && bBlackwater ? 1. : Sword->TurnScale();
	Look.Yaw += (DX * 1.8f + Aim.X * Turn * 155.0) * Response;
	// FSceneViewport reverses the right stick's vertical axis before player input.
	Look.Pitch = FMath::Clamp(Look.Pitch + (DY * 1.8f - Aim.Y * Turn * 108.0) * Response, -88.0, 88.0);
	Player.SetControlRotation(Look);

	const FVector2D Stick = ReadStick(Player.PlayerInput.Get(), EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, 0.18);
	const int32 Forward = Player.IsInputKeyDown(EKeys::W) - Player.IsInputKeyDown(EKeys::S);
	const int32 Right = Player.IsInputKeyDown(EKeys::D) - Player.IsInputKeyDown(EKeys::A);
	if (!Stick.IsNearlyZero() || !Aim.IsNearlyZero() || bFire || Player.IsInputKeyDown(EKeys::Gamepad_RightShoulder)
		|| Player.IsInputKeyDown(EKeys::Gamepad_LeftTrigger) || Player.GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis)>.35f
		|| Player.IsInputKeyDown(EKeys::Gamepad_FaceButton_Left)
		|| Player.IsInputKeyDown(EKeys::Gamepad_LeftShoulder) || Player.WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick)
		|| Player.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))
	{ bPadInput = true; }
	else if (Forward || Right || DX || DY || Combat.Light || Combat.Heavy || Combat.Block || Combat.Draw || Combat.MagicPressed || Combat.Imbue || Toggle)
	{ bPadInput = false; }
	const FVector2D Input(Forward + Stick.Y, Right + Stick.X);
	if (bArena && (Combat.Light || Combat.Heavy)) { Combat.Direction = Input; }
	if (bKitDuel && Pressed(EKeys::LeftAlt, EKeys::Gamepad_DPad_Down))
	{
		bPadInput = Player.WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down);
		TryDuelStep(Input);
	}
	if (DuelStepLeft > 0.f) { return; }
	const bool bToggleSprint = !Settings || Settings->UsesSprintToggle();
	if (!bToggleSprint || (bArena && bExhausted)) { bRunToggled = false; }
	else if (Pressed(EKeys::LeftShift, EKeys::Gamepad_LeftThumbstick)) { bRunToggled = !bRunToggled; }
	const bool bRun = bToggleSprint ? bRunToggled : Player.IsInputKeyDown(EKeys::LeftShift)
		|| (Player.IsInputKeyDown(EKeys::Gamepad_LeftThumbstick) && !Stick.IsNearlyZero());
	Move(Input.GetClampedToMaxSize(1.0), bRun, Pressed(EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom));
	if (Player.WasInputKeyJustReleased(EKeys::SpaceBar) || Player.WasInputKeyJustReleased(EKeys::Gamepad_FaceButton_Bottom))
	{
		StopJumping();
	}
}

bool AFellwaterWalker::TryDuelStep(const FVector2D& Input)
{
	constexpr float Cost = 18.f;
	auto* Movement = GetCharacterMovement();
	if (!bKitDuel || ResultTime > 0.f || Health <= 0.f || !IsValid(Opponent) || Opponent->IsDead()
		|| DuelStepCooldown > 0.f || bExhausted || Stamina < Cost || Footing.Pause > 0.f
		|| (Movement->MovementMode != MOVE_None && !Movement->IsMovingOnGround())
		|| Sword->Executing() || Sword->SpeedLimit() < RunSpeed)
	{
		return false;
	}
	const FVector2D Axis = Input.IsNearlyZero() ? FVector2D(-1., 0.) : Input.GetSafeNormal();
	const FVector Direction = FRotator(0., GetControlRotation().Yaw, 0.).RotateVector(FVector(Axis.X, Axis.Y, 0.));
	if (Boundary.HeldOutward(Direction)) { return false; }
	// Reject a blocked push-off before spending stamina. Character movement sweeps the rest of the stride.
	const auto* Capsule = GetCapsuleComponent();
	const FVector Start = GetActorLocation();
	if (GetWorld()->SweepTestByProfile(Start, Start + Direction * 30., FQuat::Identity,
		Capsule->GetCollisionProfileName(), Capsule->GetCollisionShape(-1.f),
		FCollisionQueryParams(SCENE_QUERY_STAT(DuelStep), false, this)))
	{
		return false;
	}
	StopJumping();
	ConsumeMovementInputVector();
	// GoToView keeps movement disabled until the first stride.
	if (Movement->MovementMode == MOVE_None) { Movement->SetMovementMode(MOVE_Walking); }
	bRunToggled = false;
	DuelStepIndex = FMath::Abs(Axis.X) >= FMath::Abs(Axis.Y) ? (Axis.X < 0. ? 0 : 1) : (Axis.Y < 0. ? 2 : 3);
	DuelStepDirection = Direction;
	DuelStepLeft = DuelStepDuration;
	DuelStepCooldown = .70f;
	SpendStamina(Cost);
	DuelLessons |= LearnStep;
	return true;
}

void AFellwaterWalker::AdvanceDuelStep()
{
	auto* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = RunSpeed;
	Movement->MaxAcceleration = 7200.f;
	Movement->GroundFriction = 10.f;
	Movement->BrakingDecelerationWalking = 4200.f;
	// Keep the initial heading when the camera turns. Leave the last tenth to plant the foot.
	if (DuelStepLeft > .1f && Movement->IsMovingOnGround() && !Boundary.HeldOutward(DuelStepDirection))
	{
		AddMovementInput(DuelStepDirection);
	}
}

void AFellwaterWalker::Move(const FVector2D& Input, bool bRun, bool bJump)
{
	if (Footing.Pause > 0.f || DuelStepLeft > 0.f) { return; }
	if (bArena && bExhausted) { bRun = false; }
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement->MovementMode == MOVE_None && (!Input.IsNearlyZero() || bJump))
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
	const FRotator Facing(0, bPushingGate ? PushYaw : GetControlRotation().Yaw, 0);
	const double Lateral = FMath::Square(Input.GetSafeNormal().Y);
	const double Scale = FMath::Lerp(1., StrafeSpeedScale, Lateral);
	Movement->MaxWalkSpeed = float(FMath::Min((bRun ? RunSpeed : WalkSpeed) * Scale, Sword->SpeedLimit()));
	// Brake a sidestep with the planted foot even after the stick returns to centre.
	const double SideSpeed = Facing.UnrotateVector(GetVelocity().GetSafeNormal2D()).Y;
	Movement->BrakingDecelerationWalking = 950.f + 1150.f * float(FMath::Square(SideSpeed));
	Movement->MaxAcceleration = 1050.f + (Movement->IsMovingOnGround() ? 830.f * float(Lateral) : 0.f);
	Movement->GroundFriction = 5.f + 5.f * float(Lateral);
	FVector Direction = Facing.RotateVector(FVector(Input.X, Input.Y, 0));
	if (IsValid(Opponent) && !Opponent->IsDead() && Opponent->GetMove() != EWightMove::Stagger)
	{
		// Shorten only the last step towards a live opponent. Circling,
		// disengaging and approaching for the finish keep their full travel.
		const FVector To = Opponent->GetActorLocation() - GetActorLocation();
		const FVector Axis = To.GetSafeNormal2D();
		const double Inward = FMath::Max(0., Direction.Dot(Axis));
		const double Close = 1. - FMath::SmoothStep(125., 190., To.Size2D());
		Direction -= Axis * (Inward * Close * .68);
	}
	if (Boundary.HeldOutward(Direction)) { Direction = FVector::ZeroVector; }
	AddMovementInput(Direction);
	if (bJump && Movement->MaxWalkSpeed > 0.f) { Jump(); }
}

bool AFellwaterWalker::IsExploringSheathed() const
{
	return !(Story && bBlackwater) && Sword && Sword->IsSheathed() && !IsValid(Opponent);
}

void AFellwaterWalker::UpdateHeadMotion(float DeltaSeconds)
{
	Head.TravelerFootfall = 0.f;
	if (DeltaSeconds <= 0 || GetCharacterMovement()->MovementMode == MOVE_None) { return; }

	const FVector Travel = GetActorLocation() - Head.LastPosition;
	Head.LastPosition = GetActorLocation();
	const double Dt = DeltaSeconds;
	const bool bGrounded = GetCharacterMovement()->IsMovingOnGround();
	const FVector Horizontal = FVector(Travel.X, Travel.Y, 0);
	const FVector Speed = (Horizontal / Dt).GetClampedToMaxSize(RunSpeed);
	const double Pace = bGrounded ? Speed.Size() : 0.0;
	const FVector Right = GetActorRightVector();
	const double Lateral = FMath::Square(Speed.GetSafeNormal2D().Dot(Right));
	const double GaitSpeed = Pace / FMath::Lerp(1., StrafeSpeedScale, Lateral);
	const double Running = FMath::Clamp((GaitSpeed - WalkSpeed) / (RunSpeed - WalkSpeed), 0.0, 1.0);
	const double Blend = 1.0 - FMath::Exp(-12.0 * Dt);

	// Advance the gait only with actual travel after floor and wall collision.
	const double Strength = FMath::Clamp((GaitSpeed - 18.0) / (WalkSpeed - 18.0), 0.0, 1.0);
	if (Strength > 0.0)
	{
		double StepLength = Story && bBlackwater
			? FFellWalkerBody::StepLength(Strength, Running, Lateral)
			: FFellHarness::StepLength(Strength, Running, Lateral);
		// Match the shorter contact stroke of the sheathed knight at half stick.
		// Avoid a burst of tiny steps when starting or stopping against a wall.
		if (IsExploringSheathed())
		{
			StepLength *= FMath::Max(.35, Strength);
		}
		const double NewSteps = Head.Steps + Pace * Dt / StepLength;
		if (FMath::FloorToInt(NewSteps) != FMath::FloorToInt(Head.Steps))
		{
			const FName Foot = FMath::FloorToInt(NewSteps) % 2 ? TEXT("LeftFoot") : TEXT("RightFoot");
			const float Force = float(.20 + .40 * Strength + .40 * Running);
			// The traveler fits both boots to the ground later this frame.
			if (Story && bBlackwater) { Head.TravelerFootfall = Force; }
			else { Soundscape->Footfall(Force, Armour->GetBoneLocation(Foot)); }
			if (bPadInput && Running > .08 && Travel.Size2D() < 100.)
			{
				const float Load = float(FMath::SmoothStep(.08, 1., Running));
				Pulse(.07f + .14f * Load, .065f * Load, .048f + .023f * Load);
				UE_LOG(LogTemp, Verbose, TEXT("Run feedback: %s load %.2f"), *Foot.ToString(), Load);
			}
		}
		Head.Steps = FMath::Fmod(NewSteps, 2.0);
	}
	Head.Gait += (Strength * (1.0 + 0.85 * Running) - Head.Gait) * Blend;
	const double Phase = Head.Steps * UE_DOUBLE_PI;
	const double Sway = Head.Gait * FMath::Cos(Phase) * (1. - .65 * Lateral);
	Head.Bob = -1.25 * Head.Gait * FMath::Cos(Phase * 2.0);

	// Lag the head under acceleration and absorb short steps in the ground mesh.
	Head.FilteredVelocity += (Speed - Head.FilteredVelocity) * Blend;
	FVector Inertia = ((Head.FilteredVelocity - Speed) * 0.016).GetClampedToMaxSize(3.0);
	Inertia -= Right * (.7 * Inertia.Dot(Right));
	const double Step = bGrounded ? Travel.Z : 0.0;
	Head.GroundLag = FMath::Clamp((Head.GroundLag - Step) * (1.0 - Blend), -12.0, 12.0);

	// Exact critically damped spring response to the landing impulse.
	constexpr double Frequency = 14.0;
	const double Damping = FMath::Exp(-Frequency * Dt);
	const double Spring = Head.SpringVelocity + Frequency * Head.Compression;
	Head.Compression = (Head.Compression + Spring * Dt) * Damping;
	Head.SpringVelocity = (Head.SpringVelocity - Frequency * Spring * Dt) * Damping;

	Head.Offset = Inertia + GetActorRightVector() * Sway;
	Head.Offset.Z = Head.Bob + Head.GroundLag + Head.Compression;
	Head.Tilt.Pitch = Head.Bob * 0.10 + Head.Compression * 0.18 + FVector::DotProduct(Inertia, GetActorForwardVector()) * 0.17;
	Head.Tilt.Roll = Sway * 0.24 - FVector::DotProduct(Inertia, GetActorRightVector()) * 0.19;
}

void AFellwaterWalker::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	if (Warmup && Warmup->PreviewCamera(OutResult)) { return; }
#if !UE_BUILD_SHIPPING
	if (ArenaReview && ArenaReview->Outside) { ArenaReview->ArmView(*this,OutResult); return; }
	if (bBlackwater && ContactReview && ContactReview->FernView(GetActorLocation(),OutResult)) { return; }
#endif
	if (Settings)
	{
		auto& Glass = OutResult.PostProcessSettings;
		OutResult.PostProcessBlendWeight = 1.f;
		Settings->ApplyCamera(Glass);
		if (LensFilter && Settings->Rows[FFellSettings::Diffusion].Value)
		{
			Glass.AddBlendable(LensFilter.Get(), 1.f);
		}
	}
	if (bAtTitle)
	{
		// Keep the glade in motion without rotating the pawn or moving the listener.
		const double Phase = GetWorld()->GetTimeSeconds() * .13;
		OutResult.Rotation = MenuView + FRotator(-1.5 + .9 * FMath::Sin(Phase), -13. + 6. * FMath::Sin(Phase * 1.4), 0.);
		OutResult.Location += MenuView.Quaternion().GetRightVector() * (65. * FMath::Sin(Phase));
		// Grade the glade behind the title only. Keep the lettering outside the grade.
		auto& Glade = OutResult.PostProcessSettings;
		OutResult.PostProcessBlendWeight = 1.f;
		Glade.bOverride_ColorSaturation = true;
		Glade.ColorSaturation = FVector4(1.f, 1.f, 1.f, .58f);
		Glade.bOverride_ColorGainShadows = true;
		Glade.ColorGainShadows = FVector4(.78f, .97f, 1.05f, .9f);
		Glade.bOverride_VignetteIntensity = true;
		Glade.VignetteIntensity = .69f;
		return;
	}
	const FRotator Facing(0, GetControlRotation().Yaw, 0);
	if (Story && bBlackwater)
	{
		OutResult.PostProcessBlendWeight = 1.f;
		OutResult.Rotation += Head.Tilt;
		OutResult.Location += Head.Offset;
		Story->Camera(OutResult);
		return;
	}
	OutResult.Rotation += Head.Tilt + Sword->CameraMotion();
	FVector Lean = Sword->HeadLean() - FVector(GuardLean,0,0);
	// Keep the lower edge of the view on the outside of the gorget. Use
	// this frame's pitch even when a fast look down outruns the grip spring.
	const double Down = FMath::SmoothStep(47., 86., -OutResult.Rotation.GetNormalized().Pitch);
	const double Clearance = 8. + 5. * FMath::SmoothStep(0., 1.85, Head.Gait)
		+ .6 * FMath::Max(0., Head.GroundLag);
	Lean.X = FMath::Lerp(Lean.X, FMath::Max(Lean.X, Clearance), Down);
	if (bKitDuel)
	{
		// Keep the near plane in front of the collar even when a quick
		// downward glance gets ahead of the spring-driven hands.
		const double LookDown = FMath::SmoothStep(18.,72.,-OutResult.Rotation.GetNormalized().Pitch);
		Lean.X = FMath::Max(Lean.X, -3. + 22.*LookDown);
		OutResult.PerspectiveNearClipPlane = 1.5f;
	}
	OutResult.Location += Head.Offset + Facing.RotateVector(Lean);
	if (IsNight())
	{
		// Keep the moon and the path in frame when the viewport gets wider.
		OutResult.AspectRatioAxisConstraint = AspectRatio_MaintainYFOV;
		const float HalfHeight = FMath::Tan(FMath::DegreesToRadians(32.f));
		OutResult.FOV = 2.f * FMath::RadiansToDegrees(FMath::Atan(HalfHeight * OutResult.AspectRatio));
	}
	Sword->ExecutionView(OutResult);
	// Blackwater's volume supplies its own lens settings.
	if (bBlackwater && Hurt <= 0.f && Fallen <= 0.f) { return; }
	auto& Lens = OutResult.PostProcessSettings;
	OutResult.PostProcessBlendWeight = 1.f;
	Lens.bOverride_VignetteIntensity = true;
	// Each map grades its own highlights and grain. Story and damage add to this vignette.
	Lens.VignetteIntensity = IsNight() ? .36f : .29f;
	Lens.bOverride_FilmGrainIntensityShadows = true;
	Lens.FilmGrainIntensityShadows = .83f;
	Lens.bOverride_FilmGrainIntensityMidtones = true;
	Lens.FilmGrainIntensityMidtones = .26f;
	Lens.bOverride_FilmGrainIntensityHighlights = true;
	Lens.FilmGrainIntensityHighlights = .04f;
	if (Story) { Story->Camera(OutResult); }
	else if (ExplorationDoors) { ExplorationDoors->Camera(OutResult); }
	if (GreatHall) { GreatHall->Shade(OutResult); }
	if (Hurt > 0.f || Fallen > 0.f)
	{
		const float Fall = FMath::SmoothStep(0.f, 1.1f, Fallen);
		OutResult.Location.Z -= 121.f * Fall;
		OutResult.Rotation.Roll += 5.f * Hurt + 73.f * Fall;
		OutResult.Rotation.Pitch += 3.f * Hurt;
		auto& Post = OutResult.PostProcessSettings;
		Post.bOverride_VignetteIntensity = true;
		Post.VignetteIntensity = FMath::Min(1.f, Lens.VignetteIntensity + .6f * Hurt + Fall);
		Post.bOverride_SceneColorTint = true;
		Post.SceneColorTint = FLinearColor(1.f, 1.f-.55f*Hurt, 1.f-.6f*Hurt) * (1.f-Fall);
	}
}

void AFellwaterWalker::Landed(const FHitResult& Hit)
{
	const double Impact = -FVector::DotProduct(GetVelocity(), Hit.ImpactNormal);
	Super::Landed(Hit);
	Head.LastPosition = GetActorLocation();
	if (Impact > 105.0)
	{
		const double Strength = FMath::Clamp(Impact / 460.0, 0.0, 1.0);
		Pulse(.42f * Strength,.12f,.12f);
		Head.SpringVelocity = -230.0 * Strength;
		// Keep the leading foot through touchdown while exploring.
		const bool FreeJump = (Story && bBlackwater) || IsExploringSheathed();
		Head.Steps = FreeJump && Head.Steps > .5 && Head.Steps < 1.5 ? 1. : 0.;
		Soundscape->Footfall(float(Strength), Hit.ImpactPoint, &Hit);
	}
}

void AFellwaterWalker::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
	bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);
	if (Profile && bSelfMoved) { Profile->RecordHit(Hit); }
}
