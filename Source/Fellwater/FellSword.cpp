#include "FellSword.h"
#include "FellHandMotion.h"
#include "FellStory.h"
#include "FellEpilogue.h"

#include "Camera/CameraTypes.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellLeafContact.h"
#include "PhysicsEngine/BodySetup.h"
#include "FellLevel.h"
#include "FellFire.h"
#include "FellSoundscape.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "WightFX.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundWave.h"

namespace
{
	struct FKeyPose
	{
		double Frame, X, Y, Z, Elevation, Yaw, Edge, Torso;

		FTransform Pose() const
		{
			const FQuat Aim = FRotator(Elevation - 90.0, Yaw, 0).Quaternion();
			return FTransform(Aim * FQuat(FVector::UpVector, FMath::DegreesToRadians(Edge)), FVector(X,Y,Z));
		}
	};

	#include "FellCuts.inl"
	#include "KitCuts.inl"
	#include "FellFinish.inl"

	constexpr FKeyPose RunningPose{0,35,20,-26,31,13,76,9};
	constexpr FKeyPose DiagonalGuard{0,41,-30,-18,25,64,-27,-16};
	constexpr FKeyPose LowCarry{0,14,24,-52,-22,12,78,28};
	constexpr FKeyPose CloseGuard{0,22,19,-24,83,-4,78,5};

	struct FStroke
	{
		TConstArrayView<FKeyPose> Keys;
		double Start, End, Link;
		const TCHAR* Name;
	};

	const FStroke Strokes[] = {
		{ Forehand,   .36, .65, .66, TEXT("Forehand") },
		{ Backhand,   .27, .57, .59, TEXT("Backhand") },
		{ Descending, .42, .73, .80, TEXT("Descending") },
		{ HighCut,    .78, 1.14, 1.17, TEXT("HighCut") },
		{ Rising,     .52, .88, 1.01, TEXT("Rising") },
		{ Riposte,    .13, .40, .61, TEXT("Riposte") },
	};

	const FStroke KitStrokes[] = {
		{ KitSlice,   .50, .88, 1.00, TEXT("Slice") },
		{ KitReturn,  .51, .86, .94, TEXT("Return") },
		{ KitDrop,    .57, .96, 1.08, TEXT("Drop") },
		{ KitChop,    .96, 1.36, 1.52, TEXT("Chop") },
		{ KitThrust,  .65, 1.00, 1.17, TEXT("Thrust") },
		{ KitCounter, .30, .54, .76, TEXT("Counter") },
	};
	static_assert(UE_ARRAY_COUNT(KitStrokes) == UE_ARRAY_COUNT(Strokes));

	const FStroke& PlayerStroke(bool Pack, int32 Index)
	{
		return Pack ? KitStrokes[Index] : Strokes[Index];
	}

	constexpr double GuardZ = 14.1;
	// Stretch the lift before the keyed apex at 0.76 s. Never pause the
	// contact, recovery or chain windows once the blade starts descending.
	constexpr double LiftStart = .49;
	constexpr double FullLoad = .48;
	constexpr double MaxLoad = .88;
	constexpr double ParryDuration = .36;
	constexpr float LoadCost = 11.f;
	constexpr double TipZ = GuardZ + 107.0;
	constexpr float BladeRadius = 3.05f;
	constexpr double Mass = 2.15; // kg
	constexpr double SwordInertia = .48; // kg m² about the centre of the two hands

	FTransform SampleKeys(TConstArrayView<FKeyPose> Keys, double Time, double& Turn)
	{
		const double Frame = Time * 100;
		int32 I = 1;
		while (I + 1 < Keys.Num() && Keys[I].Frame < Frame) { ++I; }
		const auto& A = Keys[I-1];
		const auto& B = Keys[I];
		const double T = FMath::Clamp((Frame - A.Frame) / (B.Frame - A.Frame), 0.0, 1.0);
		Turn = FMath::Lerp(A.Torso, B.Torso, T);
		FTransform Result;
		Result.Blend(A.Pose(), B.Pose(), T);
		return Result;
	}

	// The paired action bypasses the free sword's spring. Use continuous
	// tangents here and stop at a reversal so a wrist cannot overshoot a hold.
	FKeyPose ExecutionKey(double Seconds)
	{
		const double Frame = Seconds * 100;
		constexpr int32 Last = UE_ARRAY_COUNT(ExecutionStroke) - 1;
		int32 I = 1;
		while (I < Last && ExecutionStroke[I].Frame < Frame) { ++I; }
		const FKeyPose& A = ExecutionStroke[I-1];
		const FKeyPose& B = ExecutionStroke[I];
		const double Span = B.Frame - A.Frame;
		const double T = FMath::Clamp((Frame - A.Frame) / Span, 0., 1.);
		const auto Curve = [&](double FKeyPose::*Value)
		{
			const auto Tangent = [&](int32 Index)
			{
				if (Index == 0 || Index == Last) { return 0.; }
				const FKeyPose& P = ExecutionStroke[Index-1];
				const FKeyPose& Q = ExecutionStroke[Index];
				const FKeyPose& R = ExecutionStroke[Index+1];
				const double In = (Q.*Value - P.*Value) / (Q.Frame - P.Frame);
				const double Out = (R.*Value - Q.*Value) / (R.Frame - Q.Frame);
				return In * Out > 0. ? 2.*Span*In*Out / (In+Out) : 0.;
			};
			return FMath::CubicInterp(A.*Value, Tangent(I-1), B.*Value, Tangent(I), T);
		};
		return {Frame, Curve(&FKeyPose::X), Curve(&FKeyPose::Y), Curve(&FKeyPose::Z),
			Curve(&FKeyPose::Elevation), Curve(&FKeyPose::Yaw), Curve(&FKeyPose::Edge), Curve(&FKeyPose::Torso)};
	}

	template<class T>
	T* KnightAsset(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Dale/Knight/%s.%s"), Name, Name);
		return LoadObject<T>(nullptr, *Path);
	}
}

FTransform UFellSword::DuelStroke(int32 Index, double Seconds, double& Turn)
{
	if (Index >= 0) { return SampleKeys(Strokes[Index].Keys,Seconds,Turn); }
	// The opponent holds a low two-handed guard between exchanges. These
	// poses are relative to the eye, 20 cm in front of the breastplate.
	constexpr FKeyPose Watch{0,14,7,-45,54,-16,78,7};
	constexpr FKeyPose CrossGuard{0,20,-14,-32,37,52,-21,-12};
	constexpr FKeyPose RoofGuard{0,16,-29,2,49,72,-21,-12};
	const auto& Ready = Index==-3 ? RoofGuard : Index==-2 ? CrossGuard : Watch;
	Turn = Ready.Torso;
	return Ready.Pose();
}

double UFellSword::Heat() const { return Fire ? Fire->BladeHeat() : 0.; }
float UFellSword::Recharge() const { return Fire ? Fire->BladeCooldown() : 0.f; }

void UFellSword::BladeFlame(float Dt, bool bImbue)
{
	const bool Ready = bHasWeapon && bDrawn && Draw>.999 && !Fire->Active() && !IsLodged();
	Fire->UpdateBlade(Dt,bImbue,Ready,Blade->GetComponentLocation(),Blade->GetComponentLocation()+Blade->GetUpVector()*107.);
	if (Walker->bArena && Heat()>.05) { Walker->DuelLessons |= AFellwaterWalker::LearnFire; }
}

void UFellSword::Equip(AFellwaterWalker& Owner, UPoseableMeshComponent& Armour,
	UStaticMeshComponent& Weapon, UStaticMeshComponent& Strong, UStaticMeshComponent& Weak)
{
	Walker = &Owner;
	Fire = NewObject<UFellFire>(&Owner, TEXT("Left hand fire"));
	Fire->RegisterComponent();
	Fire->Equip(Owner);
	FWightFX::Preload(GetWorld(), false);
	bDrawn = bWasDrawing = !Owner.IsNight() && !Owner.bBlackwater;
	Draw = bDrawn ? 1.0 : 0.0;
	Blade = &Weapon;
	Right = &Strong;
	Left = &Weak;
	Weapon.SetStaticMesh(KnightAsset<UStaticMesh>(TEXT("SM_Longsword")));
	Blood.Bind(Weapon);
	Fire->BindBlade(Weapon);
	// The grip drives a kinematic steel blade. Chaos handles loose bodies.
	// Static scenery and skinned opponents use the swept edge below.
	auto* Steel = NewObject<UCapsuleComponent>(&Owner, TEXT("Moving steel"));
	Steel->SetupAttachment(&Weapon);
	Steel->InitCapsuleSize(1.25f, (TipZ-GuardZ)*.5f);
	Steel->SetRelativeLocation(FVector(0,0,(TipZ-GuardZ)*.5));
	Steel->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	// Like the knight, the kinematic blade must not push Chaos ragdolls.
	// The swept edge supplies a single finite impulse to the struck bone.
	Steel->SetCollisionObjectType(ECC_Pawn);
	Steel->SetCollisionResponseToAllChannels(ECR_Ignore);
	Steel->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	Steel->SetGenerateOverlapEvents(false);
	Steel->SetCanEverAffectNavigation(false);
	Steel->RegisterComponent();
	Bark = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_BarkCut.M_BarkCut"));
	Stone = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_StoneCut.M_StoneCut"));
	Earth = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Wight/M_SoilCut.M_SoilCut"));
	Strong.SetStaticMesh(KnightAsset<UStaticMesh>(TEXT("SM_Grip")));
	Weak.SetStaticMesh(Strong.GetStaticMesh());
	FitGlove(Owner);
	Scabbard.Equip(Owner, FingersOpen.Num());
	Armour.SetSkinnedAssetAndUpdate(KnightAsset<USkeletalMesh>(TEXT("SK_Harness")));
	Armour.SetBoundsScale(1.65f);
	Rig.Initialize(Armour, Owner.LeafContact.Get());
	DrawSound = KnightAsset<USoundWave>(TEXT("BladeDraw"));
	StowSound = KnightAsset<USoundWave>(TEXT("BladeStow"));
	SwingA = KnightAsset<USoundWave>(TEXT("SwingA"));
	SwingB = KnightAsset<USoundWave>(TEXT("SwingB"));
	CutSound = KnightAsset<USoundWave>(TEXT("Cut"));
	ClashSound = KnightAsset<USoundWave>(TEXT("BladeClash"));
	StoneSound = KnightAsset<USoundWave>(TEXT("HitStone"));
	WoodSound = KnightAsset<USoundWave>(TEXT("HitWood"));
	PullWoodSound = KnightAsset<USoundWave>(TEXT("PullWood"));
}

void UFellSword::FitGlove(AFellwaterWalker& Owner)
{
	USkeletalMesh* Asset = KnightAsset<USkeletalMesh>(TEXT("SK_Gauntlet"));
	if (!Asset) { return; }
	const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
	FingersOpen = Skeleton.GetRefBonePose();
	FingerDelay.Init(0., FingersOpen.Num());
	FingerHold.Init(0., FingersOpen.Num());
	constexpr double Delay[] = {.08, .04, .02, 0., .12};
	constexpr double Hold[] = {.58, .52, .49, .46, .45};
	const TCHAR* Names[] = { TEXT("Index"), TEXT("Middle"), TEXT("Ring"), TEXT("Little"), TEXT("Thumb") };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
	{
		for (int32 J = 0; J < 3; ++J)
		{
			const int32 Index = Skeleton.FindBoneIndex(*FString::Printf(TEXT("%s%d"), Names[I], J+1));
			if (Index == INDEX_NONE)
			{
				UE_LOG(LogTemp, Warning, TEXT("Missing hinge %s%d on SK_Gauntlet"), Names[I], J+1);
				FingersOpen.Reset();
				return;
			}
			// Convert the hinge axis through the imported FBX reference pose.
			const auto& Rest = Skeleton.GetRefBonePose();
			FTransform Joint = Rest[Index];
			for (int32 P = Skeleton.GetParentIndex(Index); P != INDEX_NONE; P = Skeleton.GetParentIndex(P))
			{
				Joint *= Rest[P];
			}
			const FVector Axis = Joint.InverseTransformVectorNoScale(FVector::UpVector);
			CastHand.BindHinge(I, J, Index, Joint);
			FingersOpen[Index].SetRotation(Rest[Index].GetRotation() *
				FQuat(Axis, FMath::DegreesToRadians(FingerExtension[I][J])));
			FingerDelay[Index] = Delay[I] + .02*J;
			FingerHold[Index] = Hold[I] + .04*J;
		}
	}
	CastHand.GripContact.Bind(*Asset);
	CastHand.BindPalm(*Asset);
	Glove = NewObject<UPoseableMeshComponent>(&Owner, TEXT("Articulated gauntlet"));
	Glove->SetupAttachment(Owner.GetRootComponent());
	Glove->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glove->SetCanEverAffectNavigation(false);
	Glove->SetSkinnedAssetAndUpdate(Asset);
	Glove->SetBoundsScale(2.f);
	Glove->SetVisibility(false);
	Glove->RegisterComponent();
}

void UFellSword::SetStoryWeapon(bool bAcquired)
{
	if (bAcquired == bHasWeapon) { return; }
	bHasWeapon = bAcquired;
	Blade->SetVisibility(bAcquired);
	for (USceneComponent* Child : Blade->GetAttachChildren())
	{
		if (UCapsuleComponent* Steel = Cast<UCapsuleComponent>(Child))
		{
			Steel->SetCollisionEnabled(bAcquired ? ECollisionEnabled::PhysicsOnly : ECollisionEnabled::NoCollision);
		}
	}
	// The first inspection hands off to the existing reverse draw.
	bDrawn = bAcquired;
	ResetView();
	bFromInspection = bAcquired;
	bDrawn = false;
}

void UFellSword::ResetView(bool bKeepBlade)
{
	if (Fire) { Fire->Reset(bKeepBlade); }
	Finish = {};
	Bind = {};
	CutContact = {};
	LastImpact = ECut::None;
	bWinding = bCharged = false;
	LoadTime = 0.;
	CounterWindow = 0;
	bFromInspection = false;
	if (Glove) { Glove->SetVisibility(false); }
	bSnap = true;
	bGuard = false;
	ParryLeft = 0.;
	PalmTurn = Guard = Recoil = Kick = Wall = Twist = 0;
	CuffTurn = FVector2D::ZeroVector;
	Cut = Queued = ECut::None;
	Power = QueuedPower = EDrive::Neutral;
	Draw = bDrawn ? 1.0 : 0.0;
	Travel = Spin = FVector::ZeroVector;
}

void UFellSword::Play(USoundWave* Clip, float Volume, float Pitch) const
{
	if (Walker && Clip)
	{
		const bool Strike = Clip == ClashSound || Clip == StoneSound || Clip == WoodSound;
		Walker->Pulse(Strike ? .48f : .11f, Strike ? .64f : .18f, Strike ? .14f : .075f);
	}
	Volume *= UFellSoundscape::EffectsVolumeFor(GetWorld());
	if (!Clip || Volume <= 0.f) { return; }
	UE_LOG(LogTemp, Verbose, TEXT("Sword foley: %s gain=%.2f pitch=%.2f"), *Clip->GetName(), Volume, Pitch);
	UGameplayStatics::PlaySound2D(this, Clip, Volume, Pitch);
}

void UFellSword::SlideSound(double PreviousDraw)
{
	// SheathTrack includes a reach before the blade moves. On a reversal,
	// resume at the matching depth instead of replaying the whole stroke.
	constexpr double Unseat = .30 / FFellScabbard::Duration;
	constexpr double Insert = .87 / FFellScabbard::Duration;
	const bool bReversed = bWasDrawing != bDrawn;
	bWasDrawing = bDrawn;
	if (bReversed && SlideVoice.IsValid()) { SlideVoice->FadeOut(.025f, 0.f); }
	if (Draw < Unseat || Draw > Insert) { return; }
	if (!bReversed && PreviousDraw >= Unseat && PreviousDraw <= Insert) { return; }

	USoundWave* Clip = bDrawn ? DrawSound.Get() : StowSound.Get();
	const float Gain = (bDrawn ? .43f : .55f) * UFellSoundscape::EffectsVolumeFor(GetWorld());
	if (!Clip || Gain <= 0.f) { return; }
	const float Pitch = bDrawn ? .97f : .84f;
	const double Progress = bDrawn ? Draw - Unseat : Insert - Draw;
	const float Offset = bReversed ? float(Progress * FFellScabbard::Duration * Pitch) : 0.f;
	UE_LOG(LogTemp, Verbose, TEXT("Sword foley: %s gain=%.2f pitch=%.2f"), *Clip->GetName(), Gain, Pitch);
	SlideVoice = UGameplayStatics::SpawnSound2D(this, Clip, Gain, Pitch, Offset);
}

bool UFellSword::UsePack() const
{
	return Walker->IsKitDuel() || (Walker->bArena && Cut != ECut::None &&
		(Power != EDrive::Neutral || Cut == ECut::Riposte));
}

UFellSword::ECut UFellSword::ChooseCut(const FSwordInput& Input, ECut Previous, EDrive& Drive) const
{
	Drive = EDrive::Neutral;
	const FVector2D& Move = Input.Direction;
	if (Walker->bArena && Move.SizeSquared() >= .25*.25)
	{
		// Sample the intended step on the press. A queued stroke must not
		// change side when the player strafes again before the link.
		Drive = Input.Heavy ? EDrive::Heavy : EDrive::Light;
		if (FMath::Abs(Move.Y) >= FMath::Abs(Move.X))
		{
			return Move.Y < 0. ? ECut::Backhand : ECut::Forehand;
		}
		if (Move.X > 0.) { return ECut::Rising; }
		return Input.Heavy ? ECut::HighCut : ECut::Descending;
	}
	if (Input.Heavy) { return Previous == ECut::HighCut ? ECut::Rising : ECut::HighCut; }
	if (Previous == ECut::Forehand) { return ECut::Backhand; }
	return Previous == ECut::Backhand ? ECut::Descending : ECut::Forehand;
}

void UFellSword::StartCut(ECut Next, EDrive Drive)
{
	if (Walker->bArena)
	{
		if (Next==ECut::Riposte) { Walker->DuelLessons |= AFellwaterWalker::LearnRiposte; }
		else
		{
			// Pay for a queued cut only once the transition actually starts.
			if (Walker->bExhausted) { Queued = ECut::None; return; }
			const bool StrongCut = Drive == EDrive::Heavy ||
				(Drive == EDrive::Neutral && (Next == ECut::HighCut || Next == ECut::Rising));
			Walker->SpendStamina(StrongCut ? 29.f : 15.f);
			Walker->DuelLessons |= StrongCut ? AFellwaterWalker::LearnHeavy : AFellwaterWalker::LearnLight;
		}
	}
	bLinked = Cut != ECut::None;
	LastCut = Cut;
	LastPack = UsePack();
	Power = Drive;
	CutContact = {};
	Cut = Next;
	bWinding = bCharged = false;
	LoadTime = 0.;
	Queued = ECut::None;
	Elapsed = 0;
	bSwingSound = false;
	bGrazed = false;
	bShedLeaves = false;
	UE_LOG(LogTemp, Log, TEXT("Sword: %s%s%s"), PlayerStroke(UsePack(),int32(Cut)).Name, bLinked ? TEXT(" linked") : TEXT(""),
		Drive == EDrive::Neutral ? TEXT("") : Heavy() ? TEXT(" directional heavy") : TEXT(" directional light"));
}

bool UFellSword::RaisingHighCut() const
{
	// The rival can see the blade leave the shoulder before the charge begins.
	return Walker->IsKitDuel() && Cut == ECut::HighCut && Elapsed >= .30 && Elapsed < KitStrokes[int32(Cut)].Start;
}

float UFellSword::ChargeMeter() const
{
	return bWinding ? float(FMath::Min(LoadTime / FullLoad, 1.)) : 0.f;
}

void UFellSword::AdvanceHighCut(double Dt)
{
	// Only a continuous hold on a fresh press can charge. Use the actual
	// substep overlap so the cost and auto-release are frame-rate independent.
	const double Held = FMath::Clamp(Elapsed + Dt - LiftStart, 0., FMath::Min(Dt, MaxLoad - LoadTime));
	Elapsed += Dt - Held * .75;
	LoadTime += Held;
	if (!bCharged && LoadTime >= FullLoad)
	{
		bCharged = true;
		Walker->DuelLessons |= AFellwaterWalker::LearnCharge;
		Walker->SpendStamina(LoadCost);
		Walker->Pulse(.22f,.44f,.08f);
		UE_LOG(LogTemp, Log, TEXT("Duel: high cut charged, stamina %.1f"), Walker->Stamina);
	}
	if (LoadTime >= MaxLoad) { bWinding = false; }
}

void UFellSword::Read(const FSwordInput& Input)
{
	if (!bHasWeapon) { return; }
	if (!Input.HeavyHeld) { bWinding = false; }
	if (IsLodged())
	{
		if (Input.Light || Input.Heavy) { PullFree(); }
		return;
	}
	// Only the environment and an actual weapon intercept cause recoil.
	if (Input.Block)
	{
		Queued = ECut::None;
		if (Walker->bArena && Cut != ECut::None && Elapsed >= PlayerStroke(UsePack(),int32(Cut)).End)
		{
			Cut = ECut::None;
			bLinked = false;
		}
	}
	if (Recoil > 0.)
	{
		if (!Input.Block && Queued == ECut::None && !Bind.Wood && (Input.Heavy || Input.Light) &&
			LastImpact != ECut::Descending && LastImpact != ECut::Rising)
		{
			Queued = ChooseCut(Input,LastImpact,QueuedPower);
		}
		return;
	}
	if (Input.Draw && Cut == ECut::None && Recoil <= 0)
	{
		bDrawn = !bDrawn;
	}
	if (Input.Light && CounterWindow > 0 && Cut == ECut::None && Recoil <= 0 && !Input.Draw && bDrawn && Draw >= .999)
	{
		CounterWindow = 0;
		bGuard = false;
		StartCut(ECut::Riposte);
		return;
	}
	if (Walker->bArena)
	{
		if (Input.Block && Cut == ECut::None && Guard <= .40 && bDrawn && Draw >= .999 && !Walker->bExhausted)
		{
			ParryLeft = ParryDuration;
			UE_LOG(LogTemp,Log,TEXT("Duel: parry press at %.3f"),Walker->BoutTime);
		}
		bGuard = ParryLeft > 0.;
	}
	else { bGuard = bDrawn && Draw > .98 && Input.Block && Recoil <= 0 && Cut == ECut::None; }
	if (Input.Draw || bGuard || Recoil > 0 || !(Input.Light || Input.Heavy)) { return; }
	if (!bDrawn)
	{
		bDrawn = true;
		return;
	}
	if (Draw < .999 || Input.Block || Queued != ECut::None) { return; }
	EDrive Drive;
	const ECut Next = ChooseCut(Input,Cut,Drive);
	if (Cut == ECut::None)
	{
		StartCut(Next,Drive);
		bWinding = Walker->IsKitDuel() && Cut == ECut::HighCut && Input.HeavyHeld && Walker->Stamina >= LoadCost;
		return;
	}
	Queued = Next;
	QueuedPower = Drive;
}

double UFellSword::SpeedLimit() const
{
	if (IsLodged() || (Bind.Wood && Recoil > .22)) { return 0.; }
	if (Recoil > .19) { return 35.; }
	if (Draw > .06 && Draw < .96) { return 175.; }
	if (Cut != ECut::None) { return Heavy() ? 108.0 : 163.0; }
	return Guard > .15 || Recoil > 0 ? 148.0 : 505.0;
}

double UFellSword::TurnScale() const
{
	// An embedded edge fixes the hilt in the world. The eyes can still turn.
	if (Bind.Wood && Recoil > 0.) { return 1.; }
	if (Recoil > .19) { return .65; }
	if (Cut == ECut::None) { return 1; }
	const FStroke& Stroke = PlayerStroke(UsePack(),int32(Cut));
	const double Lock = FMath::SmoothStep(Stroke.Start - .16, Stroke.Start, Elapsed)
		* (1.0 - FMath::SmoothStep(Stroke.End, Stroke.End + .18, Elapsed));
	return 1.0 - (Heavy() ? .69 : .45) * Lock;
}

FRotator UFellSword::CameraMotion() const
{
	return FRotator(Kick * .79, Twist * .058, -Twist * .048 + Kick * .38);
}

bool UFellSword::Deflect(const FPointDamageEvent& Hit)
{
	if (!CanParry()) { return false; }
	const FVector Incoming = Hit.ShotDirection.GetSafeNormal();
	if (FVector::DotProduct(-Incoming, Walker->GetControlRotation().Vector()) < .47) { return false; }

	// Trace the incoming path back from the body, against the simulated blade
	// only. Two swept blade radii allow for the width of the incoming weapon.
	const FVector ImpactPoint = Hit.HitInfo.ImpactPoint;
	FVector OnBlade;
	if (!Parry(ImpactPoint, ImpactPoint - Incoming * 200., Incoming, OnBlade)) { return false; }
	Play(ClashSound, .50f, .96f);
	return true;
}

double UFellSword::CastingBlend() const
{
	return Fire ? Fire->Blend() : 0.;
}

bool UFellSword::CanParry() const
{
	if (!Walker || CastingBlend() || !bDrawn || Draw < .999 || Cut != ECut::None || Recoil > 0 || Executing()) { return false; }
	if (Walker->bArena) { return ParryLeft > 0. && !Walker->bExhausted && Walker->DuelStepLeft <= 0.f; }
	return Guard >= .83;
}

bool UFellSword::CheckGuard(const FVector& Edge, const FVector& Tip, FVector& OnBlade, double FrameFraction)
{
	if (!CanParry()) { return false; }
	// The wight ticks after the player. A guard raised late in a long frame
	// cannot intercept a point which has already gone past.
	if (FrameFraction < 1. && (GuardStartWeight < 0. ||
		(!Walker->bArena && FMath::Lerp(GuardStartWeight, Guard, FrameFraction) < .83))) { return false; }
	// On a crossing cut the guard can already be beside the defender.
	// Face the attacker rather than tracking his moving hilt.
	const FVector Source = Walker->bArena && IsValid(Walker->Opponent) ? Walker->Opponent->GetActorLocation() : Edge;
	const FVector Incoming = (Walker->GetActorLocation() - Source).GetSafeNormal2D();
	if (FVector::DotProduct(-Incoming, Walker->GetControlRotation().Vector()) < .47) { return false; }
	return Parry(Edge, Tip, Incoming, OnBlade, FrameFraction);
}

bool UFellSword::Parry(const FVector& A, const FVector& B, const FVector& Incoming, FVector& OnBlade, double FrameFraction)
{
	FTransform Pose = Grip;
	if (FrameFraction < 1.) { Pose.Blend(GuardStartGrip, Grip, FrameFraction); }
	const FVector Strong = Pose.TransformPosition(FVector(0,0,GuardZ + 4));
	const FVector Tip = Pose.TransformPosition(FVector(0,0,TipZ));
	FVector OnPath, Contact;
	FMath::SegmentDistToSegmentSafe(A, B, Strong, Tip, OnPath, Contact);
	const bool Direct = FVector::DistSquared(OnPath, Contact) <= FMath::Square(2. * BladeRadius);
	if (!Direct)
	{
		if (!Walker->bArena || !IsValid(Walker->Opponent) || !Walker->Opponent->IsKnight()) { return false; }
		// A late tap can intercept a sweeping blade before the pose catches up.
		// Only the actual incoming segment crossing the front of the torso
		// qualifies. Neither a nearby opponent nor a missed swing is enough.
		const FVector Forward = Walker->GetControlRotation().Vector().GetSafeNormal2D();
		const FVector Centre = Walker->GetActorLocation() + Forward*40.;
		FVector Line;
		FMath::SegmentDistToSegmentSafe(A,B,Centre+FVector(0,0,4),Centre+FVector(0,0,69),OnPath,Line);
		if (FVector::DistSquared(OnPath,Line) > FMath::Square(29.)) { return false; }
		Contact = OnPath;
	}
	OnBlade = Contact;
	if (Walker->bArena)
	{
		Walker->DuelLessons |= AFellwaterWalker::LearnGuard;
		Walker->SpendStamina(9.f);
	}
	CounterWindow = .48;
	if (Walker->bArena)
	{
		UE_LOG(LogTemp,Log,TEXT("Duel: blade contact %.3f s after tap (%s)"),ParryDuration-ParryLeft,
			Direct ? TEXT("blade") : TEXT("front guard"));
		ParryLeft = 0.;
		bGuard = false;
	}
	Kick = 1.5;
	Squeeze[0] = Squeeze[1] = 1.;
	const FVector Lever = (OnBlade - Pose.GetLocation()) * .01;
	Spin += FVector::CrossProduct(Lever, Incoming * (Walker->bArena ? 1.6 : 4.)) / SwordInertia;
	return true;
}

namespace
{
	bool IsTree(const FHitResult& Hit)
	{
		const auto* Component = Cast<UStaticMeshComponent>(Hit.GetComponent());
		if (!Component || !Component->GetStaticMesh()) { return false; }
		const FString Name = Component->GetStaticMesh()->GetName();
		return Name.StartsWith(TEXT("tree_small_02")) || Name.StartsWith(TEXT("spruce_"));
	}

	bool IsBranch(const FHitResult& Hit)
	{
		if (!IsTree(Hit)) { return false; }
		const auto* Part = CastChecked<UStaticMeshComponent>(Hit.GetComponent());
		const UBodySetup* Body = Part->GetStaticMesh()->GetBodySetup();
		if (!Body) { return true; }
		FTransform Pose = Part->GetComponentTransform();
		if (const auto* Batch = Cast<UInstancedStaticMeshComponent>(Part))
		{
			if (!Batch->GetInstanceTransform(Hit.Item, Pose, true)) { return true; }
		}
		// The fitted trunk sections end at the fork. Allow a little bark relief
		// between their walking collision and the triangles struck by the edge.
		const FVector Point = Pose.InverseTransformPosition(Hit.ImpactPoint);
		for (const FKSphylElem& Section : Body->AggGeom.SphylElems)
		{
			FVector Offset = Section.GetTransform().InverseTransformPosition(Point);
			Offset.Z -= FMath::Clamp(Offset.Z, -.5 * Section.Length, .5 * Section.Length);
			if (Offset.SizeSquared() > FMath::Square(Section.Radius * 1.25)) { continue; }
			// Leaf cards and small branches can overlap the bark allowance.
			// Simple trunk hits have no triangle and keep the fitted collision.
			if (Hit.FaceIndex == INDEX_NONE) { return false; }
			int32 SectionIndex = INDEX_NONE;
			const FString Material = GetNameSafe(Part->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, SectionIndex));
			return Material.Contains(TEXT("Branch")) || Material.Contains(TEXT("Leaves")) ||
				Material.Contains(TEXT("Leaf")) || Material.Contains(TEXT("Canopy"));
		}
		return true;
	}

	bool BladeTrace(UWorld& World, const FVector& From, const FVector& To, const FCollisionQueryParams& Params,
		FHitResult& Hit, FHitResult& Branch)
	{
		if (!World.LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params)) { return false; }
		if (!IsBranch(Hit)) { return true; }
		Branch = Hit;
		// The trunk may be behind a leaf card in the very same mesh instance.
		FCollisionQueryParams Solid = Params;
		Solid.bTraceComplex = false;
		return World.LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Solid) && !IsBranch(Hit);
	}
}

#if !UE_BUILD_SHIPPING
void UFellSword::ReviewTreeContact()
{
	bool bTrunk = false, bPassed = false;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TreeContactReview), true, Walker);
	Params.bReturnFaceIndex = true;
	for (TActorIterator<AActor> It(GetWorld()); It && !(bTrunk && bPassed); ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(*It);
		for (const auto* Part : Parts)
		{
			if (!Part->IsQueryCollisionEnabled() || !Part->GetStaticMesh() ||
				!Part->GetStaticMesh()->GetName().StartsWith(TEXT("tree_small_02"))) { continue; }
			FTransform Pose;
			if (!Part->GetInstanceTransform(0, Pose, true)) { continue; }
			FHitResult Hit, Branch;
			auto Sample = [&](double Y, double Z)
			{
				Branch = FHitResult();
				return BladeTrace(*GetWorld(), Pose.TransformPosition(FVector(-60,Y,Z)),
					Pose.TransformPosition(FVector(60,Y,Z)), Params, Hit, Branch);
			};
			bTrunk |= Sample(0,65) && Hit.GetComponent() == Part && Hit.Item == 0;
			for (int32 Z = 150; Z < 400 && !bPassed; Z += 15)
			{
				bPassed = !Sample(85,Z) && Branch.GetComponent() == Part && Branch.Item == 0;
			}
			if (bTrunk && bPassed) { break; }
		}
	}
	UE_LOG(LogTemp, Display, TEXT("TreeContactReview trunkBlocked=%d branchPassed=%d"), int32(bTrunk), int32(bPassed));
}
#endif

void UFellSword::Impact(const FHitResult& Hit, const FVector& Velocity, const FTransform& Contact)
{
	const double Speed = Velocity.Size() * .01;
	const double Energy = .5 * Mass * Speed * Speed;
	const FVector Direction = Velocity.GetSafeNormal();
	Squeeze[0] = Squeeze[1] = 1.;
	AFellWight* Victim = Cast<AFellWight>(Hit.GetActor());
	const bool bTree = IsTree(Hit);
	const bool bFlesh = Victim && Hit.Item == int32(EWightSurface::Flesh);
	const auto* Surface = Cast<UStaticMeshComponent>(Hit.GetComponent());
	const bool bWood = bTree || (Surface && (GetNameSafe(Surface->GetStaticMesh()) == TEXT("VespersTimbers") ||
		GetNameSafe(Surface->GetMaterial(0)) == TEXT("M_ChapelOak")));
	UE_LOG(LogTemp, Log, TEXT("Sword: %s struck %s at %.2f m/s (%.1f J) bone=%s face=%d material=%s point=%s"),
		PlayerStroke(UsePack(),int32(Cut)).Name, Surface ? *GetNameSafe(Surface->GetStaticMesh()) :
		*GetNameSafe(Hit.GetActor()), Speed, Energy, *Hit.BoneName.ToString(), Hit.FaceIndex,
		bWood ? TEXT("wood") : bFlesh ? TEXT("flesh") : Victim ? TEXT("metal") :
			FellLevel::IsTerrain(Surface) ? TEXT("terrain") : TEXT("hard"),
		*Hit.ImpactPoint.ToString());
#if !UE_BUILD_SHIPPING
	if (Walker->bArena && (Cut <= ECut::HighCut || Cut == ECut::Riposte))
	{
		const FVector Local = Contact.InverseTransformVectorNoScale(Velocity);
		const double EdgeAngle = FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(Local.X),FMath::Abs(Local.Y)));
		UE_LOG(LogTemp,Display,TEXT("KitReview: %s contact t=%.3f edge=%.1f deg"),
			PlayerStroke(UsePack(),int32(Cut)).Name,Elapsed,EdgeAngle);
	}
#endif
	if (Victim && Victim->IsDead())
	{
		CutContact.Victim = Victim;
		Victim->StrikeCorpse(Hit, Velocity * Mass);
		Kick = .26;
		return;
	}
	if (Hit.GetActor() && Speed > 1.5)
	{
		const float Damage = FMath::Clamp(Energy * .14, 1., 120.) * (1. + .27 * Heat());
		const float Applied = UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage,
			Direction, Hit, Walker->GetController(), Walker, UDamageType::StaticClass());
		if (Applied > 0 && Victim && Heat() > 0.) { Fire->IgniteBladeHit(*Victim, Hit); }
		if (Victim && Victim->GetMove() == EWightMove::Stagger) { Queued = ECut::None; }
	}
	if (Victim && Hit.Item != int32(EWightSurface::Guard))
	{
		// Carry the stroke through flesh without stopping the weapon clock.
		const double Load = 1. - FMath::Exp(-Energy / 134.);
		CutContact.Victim = Victim;
		CutContact.bBleeding = bFlesh;
		CutContact.Bone = Hit.BoneName;
		CutContact.LocalPoint = Victim->BoneLocal(Hit.BoneName, Hit.ImpactPoint);
		CutContact.Direction = Direction;
		Kick = (bFlesh ? .26 : .52) + (Heavy() ? 1.26 : .76) * Load;
		// A short opposing torque at the actual contact, without freezing the simulation.
		Spin -= FVector::CrossProduct((Hit.ImpactPoint-Contact.GetLocation())*.01,Direction)
			* (Load * (bFlesh ? 1.1 : 2.8) / SwordInertia);
		if (Walker->bPadInput) { Walker->Pulse(.12f + .24f*float(Load), bFlesh ? .14f : .32f, .063f); }
		return;
	}
	Grip = Contact;
	Bind = {};
	Bind.Wood = bTree && Speed > 2. && !Walker->GetCharacterMovement()->IsFalling();
	Bind.Entry = Contact;
	Bind.BodyYaw = Walker->GetControlRotation().Yaw;
	Bind.Point = Hit.ImpactPoint;
	Bind.Normal = Hit.ImpactNormal.GetSafeNormal();
	if (Bind.Normal.Dot(Direction) > 0.) { Bind.Normal *= -1.; }
	Bind.Strike = (Direction - Bind.Normal * .42).GetSafeNormal();
	Bind.Strength = 1. - FMath::Exp(-Energy / 134.);
	Bind.Depth = .82 + Bind.Strength * (Bind.Wood ? 4.35 : 2.38);
	if (!Victim) { MarkSurface(Hit, Direction, Energy, bWood); }
	Bind.Victim = Victim;
	Bind.Duration = Victim ? .269 + (Heavy() ? .035 : 0.) : .326 + (Heavy() ? .08 : 0.);
	if (Walker->IsKitDuel() && Victim) { Bind.Duration += Heavy() ? .095 : .055; }
	Recoil = Bind.Duration;
	Kick = .86 + Bind.Strength * 1.24;
	Travel = Spin = FVector::ZeroVector;
	LastImpact = Cut;
	Cut = ECut::None;
	// A broken guard still stops this blade. Only the next cut may pass.
	if (Bind.Wood || (Victim && Hit.Item == int32(EWightSurface::Guard) && !Victim->GuardBroken())) { Queued = ECut::None; }
	if (Bind.Wood)
	{
		Walker->GetCharacterMovement()->StopMovementImmediately();
		Walker->ConsumeMovementInputVector();
	}
	// Glancing hits still sound like wood. The wight handles its own surface and guard.
	if (!Victim)
	{
		const float Strength = .30f + .70f * float(Bind.Strength);
		if (FellLevel::IsTerrain(Surface))
		{
			Walker->Soundscape->StrikeGround(Hit.ImpactPoint, Strength);
		}
		else
		{
			Play(bWood ? WoodSound : StoneSound, Strength * (bWood ? .60f : .63f), 1.06f - .12f * Strength);
			const FVector Out = Bind.Normal + .65 * FVector::VectorPlaneProject(Direction, Bind.Normal);
			FWightFX::Emit(GetWorld(), bWood ? EWightCue::Wood : EWightCue::Stone,
				Hit.ImpactPoint, Out.GetSafeNormal(), float(Bind.Strength));
		}
	}
}

void UFellSword::PullFree()
{
	if (!IsLodged()) { return; }
	Bind.Pulling = true;
	Bind.Age = 0.;
	Bind.Duration = Recoil = .54;
}

// The spring inherits the last contact pose when the hands return to guard.
void UFellSword::UpdateContact(double Dt)
{
	Bind.Age += Dt;
	const double T = Bind.Age;
	Grip = Bind.Entry;
	const FVector Lever = Bind.Point - Bind.Entry.GetLocation();
	if (Bind.Wood)
	{
		const double Bite = Bind.Pulling ? 1. : FMath::SmoothStep(.016, .081, T);
		const double Pull = IsLodged() ? 0. : FMath::SmoothStep(.13,.30,T);
		Grip.AddToTranslation(Bind.Strike * (Bind.Depth*Bite - (Bind.Depth+9.)*Pull));
		// Let the wrists settle below the cut while the edge stays buried.
		const FVector PivotAxis = Lever.Cross(FVector::UpVector).GetSafeNormal();
		if (!PivotAxis.IsNearlyZero())
		{
			const FQuat Settle(PivotAxis, (.105*Bite)*(1.-Pull));
			Grip.AddToTranslation(Lever - Settle.RotateVector(Lever));
			Grip.SetRotation(Settle * Grip.GetRotation());
		}
		if (Bind.Pulling)
		{
			const double Strain = FMath::Sin(17.*T) * (1.-Pull);
			Grip.SetRotation(Grip.GetRotation() * FQuat(FVector::UpVector, .087*Strain));
		}
		if (!Bind.Released && Pull*(Bind.Depth+9.) >= Bind.Depth)
		{
			Bind.Released = true;
			Kick = -1.26;
			Play(PullWoodSound, .36f, .74f);
			if (Walker->bPadInput) { Walker->Pulse(.24f, .15f, .085f); }
		}
	}
	else
	{
		const double Spring = Bind.Victim.IsValid() ? FMath::SmoothStep(.020, Bind.Duration-.146, T)
			: FMath::SmoothStep(.048+.026*Bind.Strength,.17,T);
		const FVector Axis = Lever.Cross(Bind.Normal).GetSafeNormal();
		Grip.AddToTranslation(Bind.Normal * ((1.35+1.7*Bind.Strength) * Spring));
		if (!Axis.IsNearlyZero())
		{
			Grip.SetRotation(FQuat(Axis,(.05+.052*Bind.Strength)*Spring)*Grip.GetRotation());
		}
	}
	if (!IsLodged()) { Recoil = FMath::Max(0., Bind.Duration - T); }
}

void UFellSword::MarkSurface(const FHitResult& Hit, const FVector& Direction, double Energy, bool Wood)
{
	auto* Part = Hit.GetComponent();
	if (!Part || Hit.ImpactNormal.IsNearlyZero()) { return; }
	const auto* Mesh = Cast<UStaticMeshComponent>(Part);
	const bool Soil = FellLevel::IsTerrain(Mesh);
	auto* Material = Wood ? Bark.Get() : Soil ? Earth.Get() : Stone.Get();
	if (!Material) { return; }

	// Project a short, shallow incision along the tangential motion.
	// At normal incidence the orientation of the edge resolves the ambiguity.
	const FVector N = Hit.ImpactNormal;
	FVector Slash = FVector::VectorPlaneProject(Wood ? Grip.GetUnitAxis(EAxis::Z) : Direction,N);
	if (Slash.SizeSquared() < .02) { Slash = FVector::VectorPlaneProject(Grip.GetUnitAxis(EAxis::Z),N); }
	if (Slash.IsNearlyZero()) { Slash = Grip.GetUnitAxis(EAxis::X); }
	const FRotator Axis = FRotationMatrix::MakeFromXZ(-N, Slash).Rotator();
	const double Work = Energy * (.52 + .48*FMath::Abs(Direction.Dot(N)));
	const double Severity = 1. - FMath::Exp(-Work / 128.);
	const double Length = 1.65 + Severity * (Soil ? 18. : Wood ? 12. : 9.);
	const double Width = .44 + Severity * (Soil ? 4.6 : Wood ? 2.8 : 1.6);
	const double Depth = Wood ? 2.2 + .37*Length : 1.7;
	// The edge starts cutting on the near side of the bite. Leave more
	// exposed grain towards the guard when the cut grazes a curved trunk.
	const FVector Centre = Hit.ImpactPoint - Slash.GetSafeNormal() * (Wood ? .36*Length : 0.);
	Part->SetReceivesDecals(true);
	auto* Mark = UGameplayStatics::SpawnDecalAttached(Material, FVector(Depth,Width,Length),
		Part, NAME_None, Centre, Axis, EAttachLocation::KeepWorldPosition, 0.f);
	if (!Mark) { return; }
	Mark->SetFadeScreenSize(.0003f);
	constexpr int32 MaxMarks = 96;
	if (Marks.Num() < MaxMarks) { Marks.Add(Mark); }
	else
	{
		if (auto* Previous = Marks[NextMark].Get()) { Previous->DestroyComponent(); }
		Marks[NextMark] = Mark;
		NextMark = (NextMark+1)%MaxMarks;
	}
	UE_LOG(LogTemp, Log, TEXT("Sword: %s cut %.1f x %.1f cm at %.1f J, normal %s centre %s"),
		*Material->GetName(), 2*Length, 2*Width, Energy, *N.ToString(), *Mark->GetComponentLocation().ToString());
}

void UFellSword::Resist(const FHitResult& Hit, double Radius)
{
	// Non-damaging contact. Distribute the normal impulse between translation
	// and rotation about the hilt. An edge can slide along a wall.
	const FVector N = Hit.ImpactNormal.GetSafeNormal();
	if (N.IsNearlyZero()) { return; }
	const bool OnBody = Hit.GetActor() && Hit.GetActor() == Walker->Opponent;
	// On a wall the deepest end of the blade determines the correction.
	// Use the local lever instead on narrow obstacles and moving limbs.
	const double Lever = !OnBody && Grip.GetUnitAxis(EAxis::Z).Dot(N) < -.025 ?
		TipZ : FMath::Clamp(Grip.InverseTransformPosition(Hit.ImpactPoint).Z,GuardZ,TipZ);
	const FVector Arm = Grip.GetUnitAxis(EAxis::Z)*Lever;
	const FVector Moment = Arm.Cross(N);
	const double InvLever = 1. / (FMath::Square(42.) + Moment.SizeSquared());
	const double Gap = (Grip.GetLocation()+Arm-Hit.ImpactPoint).Dot(N);
	const double Into = (Travel + Spin.Cross(Arm)).Dot(N);
	const double Dist = FMath::Clamp(Radius - Gap, 0., 16.);
	const FVector TwistCorrection = Moment * (Dist * InvLever);
	Grip.AddToTranslation(N*(Dist*FMath::Square(42.)*InvLever));
	Grip.SetRotation((FQuat::MakeFromRotationVector(TwistCorrection)*Grip.GetRotation()).GetNormalized());
	if (Into < 0.)
	{
		Travel -= N*(Into*FMath::Square(42.)*InvLever);
		Spin -= Moment * (Into*InvLever);
	}
}

bool UFellSword::CrossesBody(const AFellWight& Enemy, const FTransform& Pose) const
{
	// Sweep across the width of the tapered blade in a single pose. The
	// moving edge test alone misses a pauldron moving over stationary steel.
	const FVector Root = Pose.TransformPosition(FVector(0,0,GuardZ+.5));
	const FVector End = Pose.TransformPosition(FVector(0,0,TipZ));
	const FVector Across = Pose.GetUnitAxis(EAxis::Y);
	FHitResult Hit;
	return Enemy.SweepBlade(Root-Across*1.9, End-Across*.25, Root+Across*1.9, End+Across*.25, Hit, false);
}

void UFellSword::SeparateFrom(const AFellWight& Enemy)
{
	if (!Walker || Draw < .9999 || Executing() || IsLodged() || Walker->Opponent != &Enemy) { return; }
	if (Cut != ECut::None)
	{
		// Check the animated body once per frame for the exit spray. Never
		// push the hands out of a moving shoulder during a cut.
		if (CutContact.bBleeding && CutContact.Victim.Get() == &Enemy && !CrossesBody(Enemy, Grip))
		{
			CutContact.bBleeding = false;
			const FVector Point = Enemy.BoneWorld(CutContact.Bone, CutContact.LocalPoint);
			FWightFX::Emit(GetWorld(), EWightCue::Withdraw, Point, CutContact.Direction);
		}
		return;
	}
	const FVector Away = Walker->GetActorLocation() - Enemy.GetActorLocation();
	if (Away.SizeSquared2D() > FMath::Square(225.) || !CrossesBody(Enemy, Grip)) { return; }

	// Stay on the entry side as the armour moves. Find the smallest clear
	// displacement along the return stroke or back towards the breastplate.
	const bool Returning = Recoil > 0. && Bind.Victim.Get() == &Enemy;
	const FVector Back = Away.GetSafeNormal2D();
	const FVector Exit = Returning ? (Bind.Normal - Bind.Strike).GetSafeNormal() : Back;
	// A forearm can cross the return path during a counter. Pivot the
	// point around the hands if drawing straight back would still intersect.
	const FVector Edge = Grip.GetUnitAxis(EAxis::Z);
	const FVector Side = Edge.Cross(Back).GetSafeNormal(UE_SMALL_NUMBER, Grip.GetUnitAxis(EAxis::Y));
	const auto Apply = [&](const FTransform& Clear)
	{
		const FVector Shift = Clear.GetLocation() - Grip.GetLocation();
		const FQuat Deflection = Clear.GetRotation() * Grip.GetRotation().Inverse();
		if (Returning)
		{
			Bind.Entry.AddToTranslation(Shift);
			Bind.Entry.SetRotation((Deflection * Bind.Entry.GetRotation()).GetNormalized());
		}
		Grip = Clear;
		const FVector Normal = Shift.GetSafeNormal();
		Travel -= Normal * FMath::Min(0., Travel.Dot(Normal));
		const FTransform Base(FRotator(0, Walker->GetControlRotation().Yaw, 0),
			Walker->GetActorLocation() - FVector(0,0,90));
		PlaceHands(0.f, Base, Walker->Head.Steps, Walker->Head.Gait);
	};
	for (const double Distance : { .85, 1.8, 3.6, 6., 10., 16., 24. })
	{
		FTransform Clear = Grip;
		Clear.AddToTranslation(Exit * Distance);
		if (CrossesBody(Enemy, Clear))
		{
			Clear = Grip;
			Clear.AddToTranslation(Back * Distance);
			if (!Returning || CrossesBody(Enemy, Clear))
			{
				if (Distance < 3.6) { continue; }
				for (const FVector& Direction : {Side, -Side, Side.Cross(Edge), Edge.Cross(Side)})
				{
					FTransform Pivot = Grip;
					Pivot.AddToTranslation((Back + Direction) * (.21 * Distance));
					const FQuat Turn(Edge.Cross(Direction), Distance / 66.);
					Pivot.SetRotation((Turn * Grip.GetRotation()).GetNormalized());
					if (!CrossesBody(Enemy, Pivot)) { Apply(Pivot); return; }
				}
				continue;
			}
		}
		// Refine larger corrections to avoid overshooting the moving surface.
		double Low = Distance * .5, High = Distance;
		const FVector Normal = (Clear.GetLocation() - Grip.GetLocation()).GetSafeNormal();
		while (High - Low > .9)
		{
			const double Mid = (High + Low) * .5;
			FTransform Test = Grip;
			Test.AddToTranslation(Normal * Mid);
			if (CrossesBody(Enemy, Test)) { Low = Mid; }
			else { Clear = Test; High = Mid; }
		}
		Apply(Clear);
		return;
	}
}

void UFellSword::Sweep(const FTransform& Old, const FTransform& Next, double Dt, bool bStrike)
{
	constexpr double Start = GuardZ + .5;
	const FVector A = Old.TransformPosition(FVector(0,0,Start));
	const FVector B = Old.TransformPosition(FVector(0,0,TipZ));
	const FVector C = Next.TransformPosition(FVector(0,0,Start));
	const FVector D = Next.TransformPosition(FVector(0,0,TipZ));
	FHitResult Best;
	AFellWight* Enemy = Walker->Opponent;
	const bool NearEnemy = IsValid(Enemy) && (Enemy->IsDead() ? bStrike :
		FVector::DistSquared2D(A, Enemy->GetActorLocation()) < FMath::Square(219.));
	if (NearEnemy && (Cut == ECut::None || (bStrike && CutContact.Victim.Get() != Enemy)))
	{
		// A cut can start inside a closing opponent's reach. A stationary
		// overlap instead belongs to the post-animation separation pass.
		if (Enemy->SweepBlade(A,B,C,D,Best,bStrike) && !bStrike && Best.Time <= 0.f)
		{
			Best = FHitResult();
		}
	}

	// Query render triangles on props. Cross-sections catch narrow props
	// between time samples, while longitudinal traces catch the first edge.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Longsword), true, Walker);
	if (IsValid(Enemy)) { Params.AddIgnoredActor(Enemy); }
	Params.bReturnFaceIndex = true;
	FHitResult Branch;
	auto Trace = [&](const FVector& From, const FVector& To, bool Along)
	{
		FHitResult Hit, Twig;
		const bool bBlocked = BladeTrace(*GetWorld(), From, To, Params, Hit, Twig);
		// Compare distances on this ray before comparing times across the sweep.
		// The guard-to-tip ray samples the final pose, regardless of reach.
		if (Twig.bBlockingHit && (!bBlocked || Twig.Time <= Hit.Time))
		{
			if (Along) { Twig.Time = 1.f; }
			if (!Branch.bBlockingHit || Twig.Time < Branch.Time) { Branch = Twig; }
		}
		if (!bBlocked) { return; }
		if (Along) { Hit.Time = 1.f; }
		if (!Best.bBlockingHit || Hit.Time < Best.Time) { Best = Hit; }
	};
	const int32 Samples = bStrike ? 32 : 9;
	if (!bStrike)
	{
		FHitResult Press;
		if (GetWorld()->SweepSingleByChannel(Press,C,D,FQuat::Identity,ECC_Visibility,
			FCollisionShape::MakeSphere(1.25f),Params) && !Best.bBlockingHit && !IsBranch(Press))
		{
			Best = Press;
			Best.Time = 1.f;
		}
	}
	else { Trace(C, D, true); }
	for (int32 I = 0; I <= Samples; ++I)
	{
		const double T = double(I)/Samples;
		Trace(FMath::Lerp(A,B,T), FMath::Lerp(C,D,T), false);
	}
	if (bStrike && !bShedLeaves && Branch.bBlockingHit && (!Best.bBlockingHit || Branch.Time <= Best.Time))
	{
		bShedLeaves = true;
		if (Walker->bPadInput) { Walker->Pulse(.035f, .11f, .044f); }
		if (auto* Leaves = Walker->LeafContact.Get())
		{
			const UStaticMesh* Mesh = CastChecked<UStaticMeshComponent>(Branch.GetComponent())->GetStaticMesh();
			const double Reach = FMath::Clamp(Old.InverseTransformPosition(Branch.ImpactPoint).Z, Start, TipZ);
			const FVector Local(0,0,Reach);
			Leaves->StrikeBranch(*Mesh, Branch.ImpactPoint, (Next.TransformPosition(Local) - Old.TransformPosition(Local))/Dt);
		}
	}
	if (!Best.bBlockingHit) { return; }
	if (!bStrike) { Resist(Best,1.25); return; }
	FTransform Contact;
	Contact.Blend(Old,Next,Best.Time);
	const double Z = FMath::Clamp(Contact.InverseTransformPosition(Best.ImpactPoint).Z, Start, TipZ);
	const FVector Local(0,0,Z);
	const FVector Velocity = (Next.TransformPosition(Local) - Old.TransformPosition(Local))/Dt;
	const double Speed = Velocity.Size() * .01;
	if (Enemy && Best.GetActor() == Enemy && Speed <= 1.5)
	{
		if (Enemy->IsDead()) { return; }
		// A brush can leave a single scratch without stopping the cut.
		if (!bGrazed && Speed > .5 && Best.Item != int32(EWightSurface::Guard))
		{
			bGrazed = true;
			FWightFX::Wound(*Best.GetComponent(), Best.BoneName, Best.ImpactPoint, Best.ImpactNormal,
				Velocity.GetSafeNormal(), float(.07*Mass*Speed*Speed), Best.Item != int32(EWightSurface::Flesh));
		}
		if (Best.Item == int32(EWightSurface::Guard)) { Resist(Best,1.25); }
		return;
	}
	// Correct only the chord error from interpolating the rotating edge.
	const FVector Error = Best.ImpactPoint - Contact.TransformPosition(Local);
	Contact.AddToTranslation(Error.GetClampedToMaxSize(.55));
	Impact(Best, Velocity, Contact);
}

FTransform UFellSword::KitStance(double& Turn) const
{
	if (Walker->DuelStepLeft > 0.f)
	{
		static const TConstArrayView<FKeyPose> Steps[] = {KitBackward,KitForward,KitLeft,KitRight};
		return SampleKeys(Steps[Walker->DuelStepIndex],Walker->DuelStepDuration-Walker->DuelStepLeft,Turn);
	}
	return SampleKeys(KitIdle,FMath::Fmod(Time,1.30),Turn);
}

void UFellSword::Simulate(double Dt, const FTransform& Frame, const FVector& Carry, double Phase, double Gait)
{
	Time += Dt;
	const double PreviousDraw = Draw;
	const double DrawPace = bDrawn ? 1. : -FFellScabbard::StowPace(Draw);
	Draw = FMath::Clamp(Draw + DrawPace * Dt / FFellScabbard::Duration, 0., 1.);
	if (Draw < .80) { bFromInspection = false; }
	if (PreviousDraw != Draw) { SlideSound(PreviousDraw); }
	const double GuardTime = Walker->bArena ? (bGuard ? .067 : .155) : .22;
	Guard = FMath::Clamp(Guard + (bGuard ? Dt : -Dt) / GuardTime, 0., 1.);
	Kick *= FMath::Exp(-10 * Dt);
	CounterWindow = FMath::Max(0., CounterWindow - Dt);
	if (Recoil > 0.)
	{
		if (IsLodged() || Recoil > .146)
		{
			if (Bind.Victim.IsValid()) { Bind.Entry.AddToTranslation(Carry); }
			UpdateContact(Dt);
			return;
		}
		Recoil = FMath::Max(0., Recoil - Dt);
		if (Queued != ECut::None && Recoil <= .072)
		{
			Recoil = 0.;
			StartCut(Queued,QueuedPower);
		}
	}
	const bool Trial = UsePack();
	bool bDanger = false;
	double RestWeight = 1. - FMath::SmoothStep(0., 1., Guard);
	double Turn;
	FTransform Local;
	if (Cut != ECut::None)
	{
		const FStroke& Stroke = PlayerStroke(Trial,int32(Cut));
		// Wind-up, contact, sound and recovery share the stroke clock.
		const double LinkRate = !Trial && bLinked && Elapsed < Stroke.Start ? (Heavy() ? 1.43 : 1.72) : 1.;
		if (bWinding) { AdvanceHighCut(Dt); }
		else
		{
			const bool StrongSide = Power == EDrive::Heavy && Cut <= ECut::Backhand;
			const double Pace = StrongSide ? (Elapsed < Stroke.Start ? .73 : Elapsed < Stroke.End ? 1.12 : .88)
				: Power == EDrive::Light && Cut == ECut::Rising ? 1.22 : 1.;
			Elapsed += Dt * LinkRate * (!Trial && Cut <= ECut::Descending ? .91 : Pace);
		}
		Local = SampleKeys(Stroke.Keys, Elapsed, Turn);
		if (Power == EDrive::Heavy && Cut <= ECut::Backhand)
		{
			const double Load = FMath::SmoothStep(.05,.34,Elapsed)*(1.-FMath::SmoothStep(.4,.61,Elapsed));
			Local.AddToTranslation(FVector(-5.,0.,3.)*Load);
			Turn += (Cut == ECut::Backhand ? -6. : 6.)*Load;
		}
		if (Power == EDrive::Light && Cut == ECut::Rising)
		{
			const double Load = FMath::SmoothStep(.05,.32,Elapsed)*(1.-FMath::SmoothStep(.49,.64,Elapsed));
			Local.AddToTranslation(FVector(9.,0.,0.)*Load);
			Turn -= 8.*Load;
		}
		if ((Trial || LastPack) && bLinked && Elapsed < Stroke.Start)
		{
			// Start the new wind-up from the previous follow-through. Passing
			// through idle between the two cuts whips both wrists back to the right.
			const FStroke& Previous = PlayerStroke(LastPack,int32(LastCut));
			double PreviousTurn;
			const FTransform Exit = SampleKeys(Previous.Keys,Previous.Link,PreviousTurn);
			const double FromExit = 1. - FMath::SmoothStep(0.,Stroke.Start*.82,Elapsed);
			Local.BlendWith(Exit,FromExit);
			Turn = FMath::Lerp(Turn,PreviousTurn,FromExit);
		}
		RestWeight = bLinked ? 0. : 1. - FMath::SmoothStep(0., Stroke.Start, Elapsed);
		if (Queued == ECut::None) { RestWeight += FMath::SmoothStep(Stroke.End, Stroke.Keys.Last().Frame * .01, Elapsed); }
		bDanger = Elapsed >= Stroke.Start && Elapsed <= Stroke.End;
		if (!bSwingSound && Elapsed >= Stroke.Start - (Heavy() ? .16 : .06))
		{
			bSwingSound = true;
			if (Heavy()) { Play(CutSound, .68f, Cut == ECut::HighCut ? .81f : .88f); }
			else
			{
				const float Pitch = Cut == ECut::Riposte ? 1.09f : Cut == ECut::Descending ? .87f : .97f;
				Play(bSecondSwing ? SwingB : SwingA, .44f, Pitch);
				bSecondSwing = !bSecondSwing;
			}
		}
	}
	else if (Walker->IsKitDuel())
	{
		Local = KitStance(Turn);
	}
	else
	{
		Local = Forehand[0].Pose();
		Turn = Forehand[0].Torso;
		const double Run = FMath::Clamp((Gait - 1) / .85, 0., 1.);
		const double Cover = FMath::SmoothStep(0.,1.,Guard);
		Local.BlendWith(RunningPose.Pose(), Run);
		Turn = FMath::Lerp(Turn, RunningPose.Torso, Run);
		if (!Walker->bArena)
		{
			Local.BlendWith(DiagonalGuard.Pose(),Cover);
			Turn = FMath::Lerp(Turn,DiagonalGuard.Torso,Cover);
		}
	}
	if (Walker->bArena && Cut == ECut::None && Guard > 0.)
	{
		double BraceTurn;
		const FTransform Brace = SampleKeys(KitGuard,FMath::Fmod(Time,1.12),BraceTurn);
		const double Cover = FMath::SmoothStep(0.,1.,Guard);
		Local.BlendWith(Brace,Cover);
		Turn = FMath::Lerp(Turn,BraceTurn,Cover);
	}

	const double Pitch = Frame.Rotator().Pitch;
	const double Down = FMath::SmoothStep(26., 78., -Pitch);
	const double Sway = Gait * FMath::Sin(Phase);
	const FVector Motion(.48 * Sway, -1.28 * Sway, .91 * Gait * FMath::Cos(Phase*2 - .53));
	Local.AddToTranslation(Motion + FVector(0, 4. * Down * Draw, Down * 1.5) * (1. - RestWeight));
	const FQuat Facing = FRotator(0, Frame.Rotator().Yaw, 0).Quaternion();
	// The shoulders do not follow the head all the way down when looking at the boots.
	// A chamber is relative to the shoulder even when the eyes follow a
	// higher or lower target. Blend aim back in as the elbows extend.
	const double Chamber = Trial && Cut != ECut::None ? 1.-FMath::SmoothStep(12.,37.,Local.GetLocation().X) : 0.;
	const double ArmPitch = Trial ? FMath::Clamp(Pitch,-38.,40.)*(1.-.88*Chamber) : FMath::Clamp(Pitch,-48.,52.);
	const double EdgePitch = FMath::Clamp(Pitch - ArmPitch,-32.,20.) * (1.-RestWeight) * (1.-Chamber);
	const FQuat ArmFrame = Facing * FRotator(ArmPitch, 0, 0).Quaternion();
	FTransform Goal(ArmFrame * FRotator(EdgePitch,0,0).Quaternion() * Local.GetRotation(), Frame.GetLocation() + ArmFrame.RotateVector(Local.GetLocation()));
	// Reach the low grip before both hands close. Keep it in front of the
	// breastplate even during a draw with the head fully tilted down.
	const double CarryWeight = RestWeight * FMath::SmoothStep(0., .5, Draw);
	const double Relax = FMath::SmoothStep(24., 60., -Pitch) * CarryWeight;
	// Lean past the two-handed grip with the head, independently of the
	// shoulders. Smooth quick changes of pitch and stay inside the capsule.
	const double Drawing = FMath::SmoothStep(.14,.30,Draw) * (1.-FMath::SmoothStep(.79,.95,Draw));
	const FVector LowLook = FMath::Lerp(FVector(16., -7., -2.), FVector(24., -6., -6.), FMath::SmoothStep(71.,88.,-Pitch));
	const FVector Lean = FMath::Lerp(LowLook * FMath::SmoothStep(.25,.95,Draw),
		FVector(11.,-9.,1.), Drawing) * FMath::SmoothStep(36.,72.,-Pitch);
	FVector HandLean = FMath::Lerp(Lean, FVector(22.,-5.,-4.) * FMath::SmoothStep(39.,80.,-Pitch), Fire->Blend());
	if (Cut==ECut::HighCut)
	{
		const double Lift = Trial ? FMath::SmoothStep(.35,.67,Elapsed)*(1.-FMath::SmoothStep(.85,1.10,Elapsed))
			: FMath::SmoothStep(.29,.54,Elapsed)*(1.-FMath::SmoothStep(.72,.93,Elapsed));
		HandLean += (Trial ? FVector(0,-2.,0.) : FVector(0,-14.,3.))*Lift*(1.-Down);
	}
	LookPastGrip = bSnap ? HandLean : FMath::Lerp(LookPastGrip, HandLean, 1. - FMath::Exp(-17. * Dt));
	const auto& CarryPose = Walker->IsKitDuel() ? KitIdle[0] : LowCarry;
	FTransform Low = CarryPose.Pose();
	if (Walker->IsKitDuel())
	{
		Low.AddToTranslation(FVector(-7,0,-20));
		Low.SetRotation(FRotator(-62.,16.,0.).Quaternion()*Low.GetRotation());
	}
	Low.AddToTranslation(Motion);
	Goal.BlendWith(Low * FTransform(Facing, Frame.GetLocation()), Relax);
	Turn = FMath::Lerp(Turn, CarryPose.Torso, Relax);
	if (Draw > .55 && Wall > .001)
	{
		double Gather = 1.;
		if (Cut != ECut::None)
		{
			const FStroke& Stroke = PlayerStroke(Trial,int32(Cut));
			// Keep the point high when crossing back to the opposite side
			// for a return cut, then let the full swing clear the guard.
			Gather = bLinked ? 0. : 1. - FMath::SmoothStep(0., .6 * Stroke.Start, Elapsed);
			if (Queued == ECut::None) { Gather += FMath::SmoothStep(Stroke.End, Stroke.Keys.Last().Frame * .01, Elapsed); }
		}
		constexpr FKeyPose ShortGuard{0,23,19,-20,32,9,66,4};
		const FTransform Close = (Trial ? ShortGuard : CloseGuard).Pose() * FTransform(Facing, Frame.GetLocation());
		Goal.BlendWith(Close, Gather * Wall * (1. - Guard) * (1. - Down));
	}
	// Both fists follow the same simulated hilt. Suppress drift on cuts and near walls.
	const double Loose = (Cut == ECut::None ? 1.-.42*Guard : RestWeight)*(1.-Wall)*(1.-.23*Gait);
	const FTransform Breath = FellHandMotion::Sway(Time,.86*Loose);
	Goal.AddToTranslation(Facing.RotateVector(Breath.GetLocation()));
	Goal.SetRotation(Facing * Breath.GetRotation() * Facing.Inverse() * Goal.GetRotation());
	FFellHarness::LimitGrip(Goal, FTransform(Facing,Frame.GetLocation()), Turn,
		Trial ? FMath::Max(Down,FMath::SmoothStep(18.,55.,Pitch)) : Down);
	const double Free = Fire->Blend();
	if (Draw >= .999 && Free > 0.)
	{
		// The fingers open around a still hilt before the sword swings aside. On the
		// way back it waits in front of the chest for the palm to land and close.
		const double Aside = FMath::SmoothStep(.16, 1., Free);
		FTransform OneHand = FFellCastHand::Carry(Frame);
		OneHand.AddToTranslation(Facing.RotateVector(Motion*.68+Breath.GetLocation()*.74));
		Goal.BlendWith(OneHand, Aside);
		Turn = FMath::Lerp(Turn, 0., Aside);
		// The point sinks while one wrist takes over the weight from two.
		// Turn about the right palm, which never leaves the leather.
		const double Load = 4. * Free * (1. - Free);
		const FVector Palm(0, 0, 6.14);
		const FVector Before = Goal.TransformPosition(Palm);
		Goal.SetRotation(Facing * FRotator(-3.6*Load,0,0).Quaternion() * Facing.Inverse() * Goal.GetRotation());
		Goal.AddToTranslation(Before - Goal.TransformPosition(Palm) - FVector(0,0,1.1*Load));
	}
	Scabbard.Guide(Goal,Turn,Draw,FTransform(Facing,Walker->GetActorLocation()-FVector(0,0,90)),Phase,Gait);
	Twist = FMath::Lerp(Twist, Turn, 1. - FMath::Exp(-18. * Dt));
	if (bSnap || Draw < .9999)
	{
		Grip = Goal;
		Travel = Spin = FVector::ZeroVector;
		bSnap = false;
		return;
	}

	// Drive the hands with a limited force and the blade with a separate torque.
	// Angular velocity survives key changes, including the turn into a return cut.
	const FTransform Before = Grip;
	// Work in the moving shoulder frame so sprint speed cannot pull the grip
	// behind the eyes. The contact sweep still covers the full world motion.
	Grip.AddToTranslation(Carry);
	const double Omega = Walker->bArena && bGuard ? 46. : Trial ? (Heavy() ? 23. : Cut == ECut::None ? 20. : 28.)
		: (Heavy() ? 27.0 : (Cut == ECut::None ? 23. : 35.));
	const FVector Delta = Goal.GetLocation() - Grip.GetLocation();
	const FVector Accel = Delta * (Omega * Omega) - Travel * (1.84 * Omega);
	Travel += Accel.GetClampedToMaxSize(16500. / Mass) * Dt;
	FQuat Error = Goal.GetRotation() * Grip.GetRotation().Inverse();
	Error.EnforceShortestArcWith(FQuat::Identity);
	const FVector Torque = (Error.ToRotationVector() * (Omega * Omega) - Spin * (1.72 * Omega)) * SwordInertia;
	const double Limit = Trial && !bGuard ? (Heavy() ? 59. : 71.) : (Heavy() ? 69. : 84.);
	Spin += Torque.GetClampedToMaxSize(Limit) * (Dt / SwordInertia);
	Grip.AddToTranslation(Travel * Dt);
	Grip.SetRotation((FQuat::MakeFromRotationVector(Spin * Dt) * Grip.GetRotation()).GetNormalized());
#if !UE_BUILD_SHIPPING
	// Measure the original edge path without steering it during a stroke.
	if (bDanger && (Cut != ECut::Riposte || Walker->bArena))
	{
		const FVector Mid(0,0,GuardZ+69.);
		const FVector TravelLocal = Grip.InverseTransformVectorNoScale(Grip.TransformPosition(Mid) - Before.TransformPosition(Mid));
		if (TravelLocal.SizeSquared2D() > FMath::Square(180. * Dt))
		{
			EdgeErrorDegrees = FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(TravelLocal.X),FMath::Abs(TravelLocal.Y)));
		}
	}
#endif
	const FTransform Proposed = Grip;
	Sweep(Before, Proposed, Dt, bDanger);
	if (Cut != ECut::None)
	{
		const FStroke& Stroke = PlayerStroke(Trial,int32(Cut));
		if (Queued != ECut::None && Elapsed >= Stroke.Link) { StartCut(Queued,QueuedPower); }
		else if (Elapsed >= Stroke.Keys.Last().Frame * .01) { Cut = ECut::None; }
	}
}

bool UFellSword::CanExecute(const AFellWight& Target) const
{
	return Walker && !Walker->IsKitDuel() && !CastingBlend() && !Executing() && bDrawn && Draw >= .999 && Recoil <= 0 && Cut == ECut::None &&
		!Walker->GetCharacterMovement()->IsFalling() && Target.CanFinish();
}

bool UFellSword::TryExecute(AFellWight& Target)
{
	if (!CanExecute(Target) || !Target.TryExecute(*Walker)) { return false; }

	Walker->StopJumping();
	Walker->ConsumeMovementInputVector();
	Walker->GetCharacterMovement()->StopMovementImmediately();
	ResetView(true);
	Finish.Target = &Target;
	Finish.Seconds = 0;
	Finish.EntryLook = Walker->GetControlRotation().GetNormalized();
	Finish.EntryGrip = Grip;
	Finish.Yaw = Finish.EntryLook.Yaw;
	if (Target.IsKnight()) { Finish.Yaw = (Target.GetActorLocation()-Walker->GetActorLocation()).Rotation().Yaw; }
	const FTransform Frame(FRotator(0,Finish.Yaw,0), Walker->GetActorLocation() - FVector(0,0,90));
	Finish.Mark = Frame.InverseTransformPosition(Target.GetActorLocation() + Target.GetActorForwardVector() * 50.);
	return true;
}

bool UFellSword::Executing() const
{
	return Finish.Seconds >= 0 && Finish.Target.IsValid();
}

void UFellSword::FinishPose(AFellWight& Target, double Seconds, const FTransform& Base)
{
	Walker->ExecutionFeedback(Finish.Seconds, Seconds);
	if (Finish.Seconds < .35 && Seconds >= .35) { Play(CutSound, .91f, 1.08f); }
	if (Finish.Seconds < 2.42 && Seconds >= 2.42) { Play(CutSound, .74f, .88f); }
	const double Dt = FMath::Max(0., Seconds - Finish.Seconds);
	Finish.Seconds = Seconds;
	const auto Ease = [Seconds](double A, double B) { return FMath::SmoothStep(A, B, Seconds); };
	const FRotator RestLook(-21, Finish.Yaw, 0);
	Walker->GetController()->SetControlRotation(FQuat::Slerp(Finish.EntryLook.Quaternion(),
		RestLook.Quaternion(), Ease(0,.36)).Rotator());
	const FVector Knee = Base.InverseTransformPosition(Target.Point(TEXT("Stump")));
	Finish.Head = Base.InverseTransformPosition(Target.Point(TEXT("Head")));
	const FVector Face = Base.InverseTransformPosition(Target.FacePoint({10,-2.5,.5}));
	if (Seconds <= 3.54)
	{
		// Initial contact slips along the mask. Friction rises as the fingers
		// close. Only tangent motion can lag, never the normal to the cheek.
		const double Clamp = Ease(1.58,1.87);
		const FVector Cheek = Base.InverseTransformPosition(Target.FacePoint({4,10.8-1.7*Clamp,-1}));
		const FVector Normal = (Cheek - Finish.Head).GetSafeNormal();
		const FVector TravelOnMask = FVector::VectorPlaneProject(Finish.Cheek - Cheek, Normal);
		Finish.Slide = Seconds < 1.58 ? FVector::ZeroVector :
			((Finish.Slide + TravelOnMask) * FMath::Exp(-(10.+29.*Clamp)*Dt)).GetClampedToMaxSize(1.6);
		Finish.Cheek = Cheek;
	}
	const FKeyPose Key = ExecutionKey(Seconds);
	FTransform Pose = Key.Pose();
	Twist = Key.Torso;

	// Redirect the whole cut through the knee without stopping the edge at contact.
	if (Seconds < .64)
	{
		const FVector Reference = FRotator(-45,-21,0).Vector();
		const FVector ThroughKnee = (Knee - FVector(41,-4,100)).GetSafeNormal();
		const FQuat Correction = FQuat::FindBetweenNormals(Reference, ThroughKnee);
		const double Weight = Ease(.31,.47) * (1. - Ease(.47,.64));
		Pose.SetRotation(FQuat::Slerp(FQuat::Identity, Correction, Weight) * Pose.GetRotation());
	}

	// Keep the point just off the cheek while the arm draws back. Strike from
	// the right hip, turn the blade on the way out, then clear the fingers.
	const double Track = Ease(1.66,2.24) * (1. - Ease(3.32,3.49));
	if (Track > 0)
	{
		const FVector Axis = (Face - Pose.GetLocation()).GetSafeNormal();
		const FQuat Aim = FQuat::FindBetweenNormals(Pose.GetUnitAxis(EAxis::Z), Axis);
		Pose.SetRotation(FQuat::Slerp(FQuat::Identity, Aim, Track) * Pose.GetRotation());
		// The point catches on the mask, recoils, then breaks through.
		// Keep the blade on the moving wound through both pulls. Only the
		// second pull clears the mask and frees the wrist for recovery.
		const double Catch = .24*Ease(2.55,2.57) - .08*Ease(2.57,2.59);
		const double Drive = Catch + .84*Ease(2.59,2.66);
		const double Pull = .16*Ease(3.10,3.17) - .07*Ease(3.17,3.21) + .91*Ease(3.21,3.30);
		const double Clear = 15. * (1. - Ease(2.42,2.55) + Ease(3.30,3.42));
		const double Depth = FMath::Max(0., TipZ - FVector::Dist(Face,Pose.GetLocation())) * Drive * (1. - Pull);
		const double TwistAngle = 9.*Ease(2.70,2.97) - 16.*Ease(3.10,3.21) + 7.*Ease(3.21,3.34);
		Pose.SetRotation(FQuat(Axis,FMath::DegreesToRadians(TwistAngle)) * Pose.GetRotation());
		Pose.SetLocation(FMath::Lerp(Pose.GetLocation(), Face - Axis * (TipZ + Clear - Depth), Track));
	}
	Grip.Blend(Finish.EntryGrip, Pose * Base, Ease(0,.20));
	// Test the moving wound in the final grip frame, after aiming and recoil.
	// A point still short of the cheek cannot transfer blood.
	Finish.Penetration = 0.;
	if (Track >= .999)
	{
		const FVector Entry = Grip.InverseTransformPosition(Base.TransformPosition(Face));
		if (Entry.SizeSquared2D() < 1. && Entry.Z > GuardZ && Entry.Z < TipZ-.05)
		{
			Finish.Penetration = TipZ-Entry.Z;
			Target.PierceMask();
		}
	}

	// Frame the beat from the initial stance. A moving knee or a flinch
	// should not drag the camera along with it.
	const FVector Low = Finish.Mark + FMath::Lerp(FVector(19,-18,66), FVector(23,-9,68), Ease(.46,.70));
	const FVector High = Finish.Mark + FVector(3,0,137);
	Finish.Focus = FMath::Lerp(Low, High, Ease(.81,1.44));
	const FVector Fall = Base.InverseTransformPosition(Target.Point(TEXT("Chest")));
	Finish.Focus = FMath::Lerp(Finish.Focus, Fall + FVector(0,0,15), Ease(3.48,4.13));
}

void UFellSword::ExecutionView(FMinimalViewInfo& View) const
{
	if (!Executing()) { return; }
	if (Finish.Target->IsKnight())
	{
		const double Fall = FMath::SmoothStep(.05,.48,Finish.Seconds);
		const double End = Finish.Target->FinishLength();
		const double Blend = Fall * (1. - FMath::SmoothStep(End-.6,End,Finish.Seconds));
		View.Location.Z -= 6.*Blend;
		View.Rotation.Pitch -= (Finish.Target->IsVerdict() ? 10. : 4.5)*Blend;
		View.Rotation.Roll += 2.2*Blend*FMath::Sin(6.*Finish.Seconds);
		return;
	}
	const double T = Finish.Seconds;
	const auto Ease = [T](double A, double B) { return FMath::SmoothStep(A, B, T); };
	const double Weight = Ease(0,.32) * (1. - Ease(4.,4.5));
	const double Crouch = Ease(.12,.43) * (1. - Ease(.62,1.3));
	const double Hold = Ease(1.13,1.87) * (1. - Ease(3.42,4.08));
	const double Pressure = Ease(1.55,1.69) * (1. - Ease(1.69,1.95));
	const double Push = Ease(3.36,3.54) * (1. - Ease(3.54,3.83));
	const double Hit = Ease(2.49,2.62) * (1. - Ease(2.62,2.83));
	const double Brace = Ease(3.05,3.17) * (1. - Ease(3.17,3.23));
	const double Yank = Ease(3.20,3.31) * (1. - Ease(3.31,3.50));
	const auto CameraImpulse = [T](double At)
	{
		const double Age = FMath::Max(0., T - At);
		return FMath::Sin(82.*Age) * FMath::Exp(-21.*Age);
	};
	const double Jolt = CameraImpulse(2.55) + 1.4*CameraImpulse(2.65) - CameraImpulse(3.30);
	const double Slash = Ease(.39,.50) * (1. - Ease(.50,.72));
	const FRotator Facing(0,Finish.Yaw,0);
	const FVector Origin = Walker->GetActorLocation() - FVector(0,0,90);
	const FVector Lean(6*Crouch - 4*Hold + 5*Hit + 2*Pressure + 6*Push - 2*Brace - 6*Yank,
		-4*Slash - 5*Hold + 2*Push + 2*Yank, 163 - 13*Crouch - 6*Hold - 2*Hit - Pressure + Jolt);
	const FVector Eye = Origin + Facing.RotateVector(Lean);
	FRotator Look = Facing + (Finish.Focus - Lean).Rotation();
	Look.Pitch += .86*Jolt;
	Look.Roll = -2*Crouch + 4*Slash + 1.7*Hold - 3*Hit - .9*Pressure + 2.3*Push + Brace + 2.1*Yank;
	View.Location = FMath::Lerp(View.Location, Eye, Weight);
	View.Rotation = FQuat::Slerp(View.Rotation.Quaternion(), Look.Quaternion(), Weight).Rotator();
	View.FOV += float(Weight * (5*Crouch - 4*Hold + 2*Hit));
}

FTransform UFellSword::ReachHead(const FTransform& Hilt, const FTransform& Base)
{
	const double T = Finish.Seconds;
	const auto Ease = [T](double A, double B) { return FMath::SmoothStep(A, B, T); };
	const double OffHilt = Ease(.71,.99) * (1. - Ease(3.84,4.19));
	const double Lead = Ease(1.14,1.49);
	const double Catch = Ease(1.39,1.58);
	const double Press = Ease(1.57,1.84);
	const double Push = Ease(3.38,3.59);
	const double Release = Ease(3.58,3.94);
	FVector Palm = FMath::Lerp(FVector(30,-27,100), Finish.Cheek + FVector(-10,-11,-11), Lead);
	const FVector Skid(-1.7, -.6, -3.3);
	Palm = FMath::Lerp(Palm, Finish.Cheek + Skid*(1.-Press) + Finish.Slide, Catch);
	Palm += FVector(3,-1,1)*Push;
	Palm = FMath::Lerp(Palm, FVector(29,-23,110), Release);
	const FRotator Reach(5 + 8*Lead - 9*Press - 9*Release, -22 + 11*Lead + 14*Catch - 18*Release,
		-5 + 11*Catch - 6*Press - 4*Push);
	FTransform Result = Hilt;
	Result.BlendWith(FTransform(Reach, Palm, FVector(1,-1,1)) * Base, OffHilt);
	if (Glove)
	{
		Glove->SetWorldTransform(Result);
		const auto& Rest = Glove->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
		for (int32 I = 0; I < Rest.Num(); ++I)
		{
			const double Delay = FingerDelay[I];
			const double Close = Ease(1.56+Delay,1.76+Delay) * (1. - Ease(3.38+Delay*.5,3.52+Delay*.5));
			const double Strain = Ease(2.51,2.65) * (1. - Ease(2.65,2.84));
			const double Open = Ease(.72,1.28) * (1. - Ease(3.74,4.18)) -
				Close * (1. - FingerHold[I] + .06*Strain);
			Glove->BoneSpaceTransforms[I].Blend(Rest[I], FingersOpen[I], Open);
		}
		CastHand.FinishPose(*Glove);
	}
	return Result;
}

void UFellSword::Advance(float Dt, const FSwordInput& Input, const FVector& Eye, double Step, double Gait)
{
	if (!Walker || Dt <= 0) { return; }
#if !UE_BUILD_SHIPPING
	EdgeErrorDegrees = -1.;
#endif
	if (Finish.Seconds >= 0)
	{
		AFellWight* Target = Finish.Target.Get();
		const double Seconds = Target ? Target->ExecutionTime() : -1.;
		if (Seconds >= 0 && Seconds < 4.5)
		{
			const FTransform Facing(FRotator(0,Finish.Yaw,0), Walker->GetActorLocation() - FVector(0,0,90));
			if (Target->IsKnight()) { DuelFinish(*Target, Seconds, Facing); }
			else { FinishPose(*Target, Seconds, Facing); }
			PlaceHands(Dt, Facing, Step, 0);
			BladeFlame(Dt,false);
			return;
		}
		// Let the weapon settle from the last recovery key, retaining its world pose.
		ResetView(true);
		bSnap = false;
		PreviousFrame = FTransform(Walker->GetControlRotation().GetNormalized(), Eye);
	}
	GuardStartWeight = bSnap || FVector::DistSquared(Eye, PreviousFrame.GetLocation()) > FMath::Square(85.) ? -1. : Guard;
	GuardStartGrip = Grip;
	// Only the rival slows down. Expire a tap once per player frame,
	// including time beyond the motion integrator's 100 ms cap.
	if (Walker->bArena) { ParryLeft = FMath::Max(0.,ParryLeft-Dt); }
	if (Walker->bFriendlyInSight)
	{
		Queued = ECut::None;
		// Let the grip spring return from the actual pose instead of snapping to idle.
		if (Cut != ECut::None && !Bind.Wood) { Cut = ECut::None; bLinked = false; }
	}
	const bool FreeHand = Cut == ECut::None && Recoil <= 0. && !IsLodged() && (Draw == 0. || Draw == 1.);
	if (Fire->Read(Input, Dt, FreeHand, IsLodged()))
	{
		bGuard = false;
		ParryLeft = 0.;
		Queued = ECut::None;
		CounterWindow = 0.;
	}
	else { Read(Input); }
	const FRotator Look = Walker->bPushingGate ? FRotator(0, Walker->PushYaw, 0) : Walker->GetControlRotation().GetNormalized();
	const FTransform Frame(Look, Eye);
	const double Brace = Bind.Wood ? FMath::SmoothStep(0., .15, Recoil) : 0.;
	const double BodyYaw = Look.Yaw + Brace * FMath::FindDeltaAngleDegrees(Look.Yaw, Bind.BodyYaw);
	const FTransform Base(FRotator(0,BodyYaw,0), Walker->GetActorLocation() - FVector(0,0,90));
	if (bSnap) { PreviousFrame = Frame; }
	const double Delta = FMath::Min(double(Dt), .1);
	const int32 Count = FMath::CeilToInt(Delta * 144.);
	if (Cut == ECut::None && Draw > .55)
	{
		FHitResult Hit;
		const FVector Start = Eye - FVector(0,0,20);
		const FVector End = Start + Base.GetUnitAxis(EAxis::X)*110;
		const bool bNear = GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity,
			ECC_Visibility, FCollisionShape::MakeSphere(19.f), FCollisionQueryParams(SCENE_QUERY_STAT(GuardSpace),false,Walker));
		double Tight = bNear ? 1. - FMath::SmoothStep(.12, .94, double(Hit.Time)) : 0.;
		if (Walker->bFriendlyInSight) { Tight = 1.; }
		const AFellWight* Enemy = Walker->Opponent;
		if (IsValid(Enemy) && !Enemy->IsDead())
		{
			// Gather the hands before a closing opponent reaches the point.
			const FVector Approach = Enemy->GetActorLocation() - Walker->GetActorLocation();
			const double Ahead = Approach.GetSafeNormal2D().Dot(Base.GetUnitAxis(EAxis::X));
			const double Close = 1. - FMath::SmoothStep(105., 182., Approach.Size2D());
			Tight = FMath::Max(Tight, Close * FMath::SmoothStep(.22, .75, Ahead));
		}
		Wall = FMath::Lerp(Wall, Tight, 1. - FMath::Exp(-16 * Delta));
	}

	const FVector Carry = (Eye - PreviousFrame.GetLocation()) * (.93 / Count);
	for (int32 I = 1; I <= Count; ++I)
	{
		FTransform Substep;
		Substep.Blend(PreviousFrame, Frame, double(I) / Count);
		Simulate(Delta / Count, Substep, Carry, Step * UE_DOUBLE_PI, Gait);
	}
	PreviousFrame = Frame;
	FTransform BodyBase = Base;
	if (Walker->Story)
	{
		Walker->Story->GuidePickup(Grip);
		Walker->Story->AlignBody(BodyBase);
	}
	else if (Walker->ExplorationDoors) { Walker->ExplorationDoors->AlignBody(BodyBase); }
	PlaceHands(Dt, BodyBase, Step, Gait);
	BladeFlame(Dt, Input.Imbue);
}

// The outer fingers clamp first and let go last. Index and thumb steer the hilt,
// so the strain reaches them a moment later and leaves them before the others.
void UFellSword::TightenGrip(double Dt)
{
	constexpr double Closing[] = {32., 42., 55., 70., 36.};
	constexpr double Opening[] = {34., 26., 20., 15., 30.};
	const double Away = FMath::SmoothStep(0., .2, CastingBlend());
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Keyed = Side ? 1. - Away : 1.;
		// Both fists clench on a blow and round a regained hilt, then ease off.
		Squeeze[Side] *= FMath::Exp(-2.6 * Dt);
		const double Hold = Executing() ? .95 : FMath::Max(Keyed, Squeeze[Side] * (1. - (Side ? Away : 0.)));
		for (int32 I = 0; I < 5; ++I)
		{
			double& Digit = Tension[Side][I];
			Digit += (Hold - Digit) * (1. - FMath::Exp(-(Hold > Digit ? Closing[I] : Opening[I]) * Dt));
		}
	}
	if (Away > 0. || Draw < 1.) { Squeeze[1] = 1.; }
}

// Close a glove round the hilt. Contact is 0 while the palm is still on its way.
// Returns the angle of the hilt across the palm for the shape of the leather.
double UFellSword::SeatFingers(UPoseableMeshComponent& Hand, int32 Side, const FTransform& Wrist, double Contact) const
{
	Hand.SetWorldTransform(Wrist);
	const FVector Hilt = Grip.GetUnitAxis(EAxis::Z);
	const double Across = Wrist.GetRotation().GetAxisX().Dot(Hilt);
	const double Tilt = Contact * FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Across, -1., 1.)));
	CastHand.Wrap(Hand, Tilt, Tension[Side]);
	FFellDigits Fit;
	for (int32 I = 0; I < 5; ++I) { Fit[I] = Contact * FMath::SmoothStep(.35, .75, Tension[Side][I]); }
	CastHand.GripContact.Cylinder(Hand, Grip.GetLocation(), Hilt, FFellGripContact::SwordRadius[Side], Fit);
	return Tilt;
}

// Both palms stay on the wrap. When a cut folds one sleeve into the
// other, roll the cuffs around the hilt before solving the two elbows.
static void ClearVambraces(const FTransform& Base, const FVector& Hilt, FTransform& Right, FTransform& Left,
	bool Cutting, double Dt, FVector2D& Previous)
{
	FVector2D Target = FVector2D::ZeroVector;
	if (Cutting)
	{
		const FVector ShoulderR = Base.TransformPosition(FVector(-17,22,145));
		const FVector ShoulderL = Base.TransformPosition(FVector(-17,-22,145));
		const FVector PalmR = Right.GetLocation(), PalmL = Left.GetLocation();
		const FVector CuffR = Right.TransformVector(FFellHarness::Cuff);
		const FVector CuffL = Left.TransformVector(FFellHarness::Cuff);
		auto Clearance = [&](FVector2D Roll)
		{
			const FVector R = PalmR + FQuat(Hilt,Roll.X).RotateVector(CuffR);
			const FVector L = PalmL + FQuat(Hilt,Roll.Y).RotateVector(CuffL);
			const FVector A = FMath::Lerp(ShoulderR,R,.43);
			const FVector B = FMath::Lerp(ShoulderL,L,.43);
			FVector P, Q;
			FMath::SegmentDistToSegmentSafe(A,R,B,L,P,Q);
			double Gap = FVector::Distance(P,Q);
			FMath::SegmentDistToSegmentSafe(R,PalmR,B,L,P,Q);
			Gap = FMath::Min(Gap,FVector::Distance(P,Q));
			FMath::SegmentDistToSegmentSafe(L,PalmL,A,R,P,Q);
			return FMath::Min(Gap,FVector::Distance(P,Q));
		};
		const double Gap = Clearance(Target);
		constexpr double Space = 10.;
		if (Gap < Space)
		{
			double Best = -FMath::Square(Space-Gap) - Previous.SizeSquared();
			for (int32 I=-3; I<=3; ++I)
			{
				for (int32 J=-3; J<=3; ++J)
				{
					const FVector2D Roll(.22*I,.22*J);
					const double Shortfall = FMath::Max(0.,Space-Clearance(Roll));
					const double Score = -Shortfall*Shortfall - 2.*Roll.SizeSquared() - (Roll-Previous).SizeSquared();
					if (Score > Best) { Best = Score; Target = Roll; }
				}
			}
		}
	}
	// Keep the bend plane continuous through the reversal and recovery.
	const double Speed = Target.IsNearlyZero() ? 5.5 : 10.;
	Previous.X = FMath::FInterpConstantTo(Previous.X,Target.X,Dt,Speed);
	Previous.Y = FMath::FInterpConstantTo(Previous.Y,Target.Y,Dt,Speed);
	Right.SetRotation(FQuat(Hilt,Previous.X)*Right.GetRotation());
	Left.SetRotation(FQuat(Hilt,Previous.Y)*Left.GetRotation());
}

void UFellSword::PlaceHands(float Dt, const FTransform& Base, double Step, double Gait)
{
	const bool bVisible = !Scabbard.Articulated(Draw);
	const bool bReaching = Finish.Seconds > .70 && Finish.Seconds < 4.2 && Finish.Target.IsValid() && !Finish.Target->IsKnight();
	const bool bCasting = Fire && Fire->Blend() > 0. && Glove && !bReaching;
	const bool bSupport = !bCasting && !(Glove && bReaching);
	Blade->SetVisibility(bHasWeapon);
	Right->SetVisibility(bVisible && !Scabbard.Hands[0].IsValid());
	Left->SetVisibility(bVisible && bSupport && !Scabbard.Hands[1].IsValid());
	if (Glove) { Glove->SetVisibility(bCasting || (bVisible && bReaching)); }
	Blade->SetWorldTransform(FTransform(FVector(0,0,GuardZ)) * Grip);
	Blood.Advance(Blade->GetComponentTransform(), FMath::Min(double(Dt), .1), Finish.Penetration);
	TightenGrip(Dt);
	const bool bTurn = (Cut!=ECut::None || (Executing() && Finish.Target->IsKnight())) && !bCasting;
	FTransform UpperHand, LowerHand;
	const bool FitGrip = Walker->bArena && !bCasting && !Executing() && Draw >= .999;
	if (FitGrip)
	{
		// The harness solves the glove orientation from the actual shoulder
		// and elbow after the spine has turned. Keep both grip points fixed.
		UpperHand = FTransform(Grip.GetRotation(),Grip.TransformPosition({0,0,6.69}));
		LowerHand = FTransform(Grip.GetRotation(),Grip.TransformPosition({0,0,-6.89}),FVector(1,-1,1));
	}
	else
	{
		const FTransform Wrap = FFellHarness::TurnWrap(Grip,Base,bTurn,Dt,PalmTurn);
		UpperHand = FFellHarness::GrippingHand(Wrap, Base, false);
		LowerHand = FFellHarness::GrippingHand(Wrap, Base, true);
		if (bTurn || !CuffTurn.IsNearlyZero())
		{
			ClearVambraces(Base,Grip.GetUnitAxis(EAxis::Z),UpperHand,LowerHand,bTurn,Dt,CuffTurn);
		}
	}
	if (bReaching) { LowerHand = ReachHead(LowerHand, Base); }
	Scabbard.Pose(Rig, Base, Step*UE_DOUBLE_PI, Gait, Draw, Grip.GetRotation(), UpperHand, LowerHand, bCasting);
	const auto CloseHand = [&](UPoseableMeshComponent& Hand, int32 Side, double Contact)
	{
		const double Tilt = SeatFingers(Hand, Side, Side ? LowerHand : UpperHand, Contact);
		CastHand.Unfold(Hand, FingersOpen, Scabbard.Extension[Side]);
		CastHand.FinishPose(Hand, Contact * FMath::SmoothStep(.1, .55, Tension[Side][1]), Tilt);
	};
	const double Seconds = Draw * FFellScabbard::Duration;
	const double Idle = 1. - FMath::SmoothStep(0.,.16,Seconds);
	if (!bVisible)
	{
		// On the draw the lower hand holds the scabbard until the point clears.
		if (Idle > 0.)
		{
			auto RestHand = [&](FTransform& Wrist, int32 Side)
			{
				const FTransform Breath = FellHandMotion::Sway(Time-.24*Side,Idle*.84);
				Wrist.AddToTranslation(Base.TransformVectorNoScale(Breath.GetLocation()));
				Wrist.SetRotation(Wrist.GetRotation()*Breath.GetRotation());
			};
			RestHand(UpperHand,0);
			if (!bCasting) { RestHand(LowerHand,1); }
		}
		CloseHand(*Scabbard.Hands[0].Get(), 0, FMath::SmoothStep(.27, .33, Seconds));
		if (!bCasting) { CloseHand(*Scabbard.Hands[1].Get(), 1, FMath::SmoothStep(1.38, 1.45, Seconds)); }
	}
	if (bCasting)
	{
		FTransform Eye(Walker->GetControlRotation(), PreviousFrame.GetLocation());
		Eye.AddToTranslation(Base.TransformVectorNoScale(LookPastGrip));
		// Start from the pose the hand has on the hilt or beside the thigh.
		const double Tilt = SeatFingers(*Glove, 1, LowerHand, bVisible ? 1. : 0.);
		if (!bVisible) { CastHand.Unfold(*Glove, FingersOpen, Scabbard.Extension[1]); }
		CastHand.Pose(*Glove, *Fire, Eye, LowerHand, !bVisible, Dt, Time, Step * UE_DOUBLE_PI, Gait);
		CastHand.FinishPose(*Glove, bVisible ? 1. - FMath::SmoothStep(.08, .22, Fire->Blend()) : 0., Tilt);
	}
	if (Walker->Story) { Walker->Story->Pose(Base, UpperHand, LowerHand); }
	else if (Walker->ExplorationDoors && Scabbard.Hands[0].IsValid() && Scabbard.Hands[1].IsValid())
	{
		Walker->ExplorationDoors->Pose(LowerHand,*Scabbard.Hands[1].Get(),CastHand,UpperHand,*Scabbard.Hands[0].Get());
	}
	const bool bOnHilt = bVisible && !bFromInspection;
	Rig.Pose(Dt, Base, Step, Gait, Walker->GetVelocity(), Walker->GetCharacterMovement()->IsFalling(),
		Twist, Idle, Guard, CastingBlend(), UpperHand, LowerHand, bOnHilt, bReaching, FitGrip);
	Right->SetWorldTransform(UpperHand);
	Left->SetWorldTransform(LowerHand);
	if (bVisible)
	{
		// Reuse the drawing hands. Start from the closed bind pose every frame
		// so neither the last spell nor a previous contact can accumulate.
		for (int32 Side = 0; Side < 2; ++Side)
		{
			auto* Hand = Scabbard.Hands[Side].Get();
			if (!Hand) { continue; }
			const bool bHolding = Side == 0 || bSupport;
			Hand->SetVisibility(bHolding);
			if (bHolding) { CloseHand(*Hand, Side, 1.); }
		}
	}

	if (auto* Plants = Walker->LeafContact.Get())
	{
		Plants->PressGrass(Rig.Soles[1], Rig.Soles[0], Base.GetUnitAxis(EAxis::X));
	}
	Scabbard.FitHangers(Base, Rig.BeltFrame());
}
