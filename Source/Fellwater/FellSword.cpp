#include "FellSword.h"
#include "FellHandMotion.h"
#include "FellStory.h"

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
		FFellCutGrip Hands{};

		static constexpr int32 Channels = 23;

		FTransform Pose() const
		{
			const FQuat Aim = FRotator(Elevation - 90.0, Yaw, 0).Quaternion();
			return FTransform(Aim * FQuat(FVector::UpVector, FMath::DegreesToRadians(Edge)), FVector(X,Y,Z));
		}
	};

	// Sample() reads a key as a row of doubles, from the frame to the last hand channel.
	static_assert(sizeof(FKeyPose) == FKeyPose::Channels * sizeof(double));

	#include "FellCuts.inl"
	#include "FellFinish.inl"

	const FKeyPose RunningPose{0,24,5,-18.4,25,22,-3,-6};
	const FKeyPose RunningLow{0,22,13,-42,34,46,54,7};
	// The Moonfall pickup ends on the original reverse-draw key.
	const FKeyPose InspectionEnd{0,43,17,-24,39,4,83,2};
	// Carry the point diagonally across the view. Pointing down along
	// the right forearm forces the closed fist to fold back at the cuff.
	const FKeyPose LowCarry{0,20,14,-45,37,44,55,9};
	const FKeyPose CloseGuard{0,24,11,-14,70,51,-20,5};

	FRotator SwordFrame(FRotator View)
	{
		// Keep cut entries and the simulation in the same limited frame.
		// Spell aim and the camera still have the full range of the neck.
		View.Pitch = FMath::Clamp(View.Pitch, -54., 42.);
		return View;
	}

	struct FStroke
	{
		TConstArrayView<FKeyPose> Keys;
		double Start, End, Link;
		const TCHAR* Name;
	};

	const FStroke Strokes[] = {
		{ Forehand,   .40, .60, .70, TEXT("Forehand") },
		{ Backhand,   .30, .63, .65, TEXT("Backhand") },
		{ Descending, .51, .75, .79, TEXT("Descending") },
		{ HighCut,    .80, 1.06, 1.18, TEXT("HighCut") },
		{ Rising,     .59, .92, .96, TEXT("Rising") },
		{ Riposte,    .13, .355, .49, TEXT("Riposte") },
	};

	constexpr double GuardZ = 14.1;
	constexpr double TipZ = GuardZ + 107.0;
	constexpr float BladeRadius = 3.05f;
	constexpr double Mass = 2.15; // kg
	constexpr double SwordInertia = .48; // kg m² about the centre of the two hands

	// Half widths of the sharpened edges in Bilateral fuller, measured from
	// the guard. Local X is the flat, Y runs along the quillons, Z to the point.
	double EdgeWidth(double Z)
	{
		constexpr double Profile[][2] = {
			{0.,3.46}, {12.,3.03}, {26.,2.75}, {61.,2.28}, {76.,2.05},
			{90.,1.66}, {99.,1.09}, {105.,.37}, {107.,0.}
		};
		const double H = Z - GuardZ;
		for (int32 I = 1; I < UE_ARRAY_COUNT(Profile); ++I)
		{
			const auto& A = Profile[I-1];
			const auto& B = Profile[I];
			if (H <= B[0]) { return FMath::Lerp(A[1], B[1], (H-A[0]) / (B[0]-A[0])); }
		}
		return 0.;
	}

	// Continuous tangents stop at a reversal so a wrist cannot overshoot a hold.
	FKeyPose Sample(TConstArrayView<FKeyPose> Keys, double Seconds)
	{
		const double Frame = Seconds * 100;
		const int32 Last = Keys.Num() - 1;
		int32 I = 1;
		while (I < Last && Keys[I].Frame < Frame) { ++I; }
		const FKeyPose& A = Keys[I-1];
		const FKeyPose& B = Keys[I];
		const double Span = B.Frame - A.Frame;
		const double T = FMath::Clamp((Frame - A.Frame) / Span, 0., 1.);
		const auto Value = [&Keys](int32 Key, int32 Channel) { return reinterpret_cast<const double*>(&Keys[Key])[Channel]; };
		// The hands ride the same curves as the steel, so a palm cannot jerk between two keys.
		const auto Tangent = [&](int32 Key, int32 Channel)
		{
			if (Key == 0 || Key == Last) { return 0.; }
			const double In = (Value(Key,Channel) - Value(Key-1,Channel)) / (Keys[Key].Frame - Keys[Key-1].Frame);
			const double Out = (Value(Key+1,Channel) - Value(Key,Channel)) / (Keys[Key+1].Frame - Keys[Key].Frame);
			return In * Out > 0. ? 2.*Span*In*Out / (In+Out) : 0.;
		};
		FKeyPose Result;
		for (int32 Channel = 1; Channel < FKeyPose::Channels; ++Channel)
		{
			reinterpret_cast<double*>(&Result)[Channel] = FMath::CubicInterp(Value(I-1,Channel), Tangent(I-1,Channel),
				Value(I,Channel), Tangent(I,Channel), T);
		}
		Result.Frame = Frame;
		return Result;
	}

	// The hands are already up when one cut follows another. Hurry through the
	// turnaround and ease back to the authored clock before the edge can strike.
	double LinkedPace(double Windup, bool bHeavy)
	{
		return 1. + (bHeavy ? .515 : .8) * (1. - FMath::SmoothStep(.5, 1., Windup));
	}

	template<class T>
	T* KnightAsset(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Dale/Knight/%s.%s"), Name, Name);
		return LoadObject<T>(nullptr, *Path);
	}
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

void UFellSword::ResetView()
{
	if (Fire) { Fire->Reset(); }
	Finish = {};
	Bind = {};
	CutContact = {};
	LastImpact = ECut::None;
	CounterWindow = 0;
	bFromInspection = false;
	bPalmsSeated = false;
	ContactPause = 0.;
	ShiftTime = -1.;
	ShiftDelay = 9.;
	bFollowKeys = false;
	if (Glove) { Glove->SetVisibility(false); }
	bSnap = true;
	bGuard = false;
	Guard = Recoil = Kick = Wall = Twist = 0;
	Cut = Queued = ECut::None;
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

void UFellSword::StartCut(ECut Next)
{
	bLinked = Cut != ECut::None;
	// A return cut is keyed to carry on where the last one links. A late press misses that pose.
	const bool bReturn = Next == ECut::Backhand || Next == ECut::Descending || Next == ECut::Rising;
	bSeamless = bLinked && bReturn && Elapsed <= Strokes[int32(Cut)].Link + .02;
	LastCut = Cut;
	LastElapsed = Elapsed;
	CutEntry = bSnap ? Forehand[0].Pose() : Grip.GetRelativeTransform(PreviousFrame);
	EntryTurn = Twist;
	EntryGrip = CutGrip;
	bFollowKeys &= bLinked;
	ShiftTime = -1.;
	CutContact = {};
	Cut = Next;
	Queued = ECut::None;
	Elapsed = 0;
	bSwingSound = false;
	bGrazed = false;
	bShedLeaves = false;
	UE_LOG(LogTemp, Log, TEXT("Sword: %s%s"), Strokes[int32(Cut)].Name, bLinked ? TEXT(" linked") : TEXT(""));
}

void UFellSword::Read(const FSwordInput& Input)
{
	if (!bHasWeapon) { return; }
	if (IsLodged())
	{
		if (Input.Light || Input.Heavy) { PullFree(); }
		return;
	}
	// Only the environment and an actual weapon intercept cause recoil.
	if (Input.Block) { Queued = ECut::None; }
	if (Recoil > 0.)
	{
		if (!Input.Block && Queued == ECut::None && !Bind.Wood && (Input.Heavy || Input.Light) &&
			LastImpact != ECut::Descending && LastImpact != ECut::Rising)
		{
			if (Input.Heavy) { Queued = LastImpact == ECut::HighCut ? ECut::Rising : ECut::HighCut; }
			else if (LastImpact == ECut::Forehand) { Queued = ECut::Backhand; }
			else if (LastImpact == ECut::Backhand) { Queued = ECut::Descending; }
			else { Queued = ECut::Forehand; }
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
	bGuard = bDrawn && Draw > .98 && Input.Block && Recoil <= 0 && Cut == ECut::None;
	if (Input.Draw || bGuard || Recoil > 0 || !(Input.Light || Input.Heavy)) { return; }
	if (!bDrawn)
	{
		bDrawn = true;
		return;
	}
	if (Draw < .999 || Input.Block || Queued != ECut::None) { return; }
	ECut Next = Input.Heavy ? ECut::HighCut : ECut::Forehand;
	if (Cut == ECut::None)
	{
		StartCut(Next);
		return;
	}
	// A fresh press can join the return stroke, including after a finisher.
	if (Input.Heavy && Cut == ECut::HighCut) { Next = ECut::Rising; }
	if (!Input.Heavy && Cut == ECut::Forehand) { Next = ECut::Backhand; }
	if (!Input.Heavy && Cut == ECut::Backhand) { Next = ECut::Descending; }
	Queued = Next;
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
	const FStroke& Stroke = Strokes[int32(Cut)];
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
	return Walker && !CastingBlend() && bDrawn && Draw >= .999 && Guard >= .83 && Cut == ECut::None && Recoil <= 0 && !Executing();
}

bool UFellSword::CheckGuard(const FVector& Edge, const FVector& Tip, FVector& OnBlade, double FrameFraction)
{
	if (!CanParry()) { return false; }
	// The wight ticks after the player. A guard raised late in a long frame
	// cannot intercept a point which has already gone past.
	if (FrameFraction < 1. && (GuardStartWeight < 0. || FMath::Lerp(GuardStartWeight, Guard, FrameFraction) < .83)) { return false; }
	const FVector Incoming = (Walker->GetActorLocation() - Edge).GetSafeNormal2D();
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
	if (FVector::DistSquared(OnPath, Contact) > FMath::Square(2. * BladeRadius)) { return false; }
	OnBlade = Contact;
	CounterWindow = .48;
	Kick = 1.5;
	Squeeze[0] = Squeeze[1] = 1.;
	const FVector Lever = (OnBlade - Pose.GetLocation()) * .01;
	Spin += FVector::CrossProduct(Lever, Incoming * 4.) / SwordInertia;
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

void UFellSword::Impact(const FHitResult& Hit, const FVector& Velocity, const FTransform& Contact, bool bCutting)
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
		Strokes[int32(Cut)].Name, Surface ? *GetNameSafe(Surface->GetStaticMesh()) :
		*GetNameSafe(Hit.GetActor()), Speed, Energy, *Hit.BoneName.ToString(), Hit.FaceIndex,
		bWood ? TEXT("wood") : bFlesh ? TEXT("flesh") : Victim ? TEXT("metal") :
			FellLevel::IsTerrain(Surface) ? TEXT("terrain") : TEXT("hard"),
		*Hit.ImpactPoint.ToString());
	if (Victim && Victim->IsDead())
	{
		CutContact.Victim = Victim;
		Victim->StrikeCorpse(Hit, Velocity * Mass);
		Kick = .26;
		return;
	}
	if ((bCutting || Victim) && Hit.GetActor() && (Speed > 1.5 || (Victim && PointLeading())))
	{
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), FMath::Clamp(Energy * .14, 1., 120.),
			Direction, Hit, Walker->GetController(), Walker, UDamageType::StaticClass());
		if (Victim && Victim->GetMove() == EWightMove::Stagger) { Queued = ECut::None; }
	}
	if (Victim && Hit.Item != int32(EWightSurface::Guard))
	{
		// Catch the edge at the crossing. Only the weapon clock pauses.
		// Keep the queued input and most of the angular momentum on release.
		Grip = Contact;
		const double Load = 1. - FMath::Exp(-Energy / 134.);
		ContactPause = (.009 + (bFlesh ? .011 : .020) * Load) * (Heavy() ? 1.23 : 1.);
		Travel *= bFlesh ? .91 : .81;
		Spin *= bFlesh ? .89 : .76;
		CutContact.Victim = Victim;
		CutContact.bBleeding = bFlesh;
		CutContact.Bone = Hit.BoneName;
		CutContact.LocalPoint = Victim->BoneLocal(Hit.BoneName, Hit.ImpactPoint);
		CutContact.Direction = Direction;
		Kick = .17 + (bFlesh ? .48 : .67) * Load;
		if (Walker->bPadInput) { Walker->Pulse(.12f + .24f*float(Load), bFlesh ? .14f : .32f, .063f); }
		return;
	}
	Grip = Contact;
	Bind = {};
	Bind.Wood = bTree && bCutting && Speed > 2. && !Walker->GetCharacterMovement()->IsFalling();
	Bind.Entry = Contact;
	Bind.BodyYaw = Walker->GetControlRotation().Yaw;
	Bind.Point = Hit.ImpactPoint;
	Bind.Normal = Hit.ImpactNormal.GetSafeNormal();
	if (Bind.Normal.Dot(Direction) > 0.) { Bind.Normal *= -1.; }
	Bind.Strike = (Direction - Bind.Normal * .42).GetSafeNormal();
	Bind.Strength = 1. - FMath::Exp(-Energy / 134.);
	Bind.Depth = .82 + Bind.Strength * (Bind.Wood ? 4.35 : 2.38);
	if (!Victim && bCutting) { MarkSurface(Hit, Direction, Energy, bWood); }
	Bind.Victim = Victim;
	Bind.Duration = Victim ? .269 + (Heavy() ? .035 : 0.) : .326 + (Heavy() ? .08 : 0.);
	Recoil = Bind.Duration;
	Kick = .54 + Bind.Strength * .91;
	Travel = Spin = FVector::ZeroVector;
	LastImpact = Cut;
	Cut = ECut::None;
	if (Bind.Wood || (Victim && Hit.Item == int32(EWightSurface::Guard))) { Queued = ECut::None; }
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
	// A short-edge counter clears the near line before the point drives forward.
	const bool Thrust = bStrike && PointLeading();
	const FVector Middle(0,0,GuardZ+69.);
	const FVector SweepDelta = Next.TransformPosition(Middle) - Old.TransformPosition(Middle);
	const double Side = !bStrike || Thrust ? 0. : (SweepDelta.Dot(Next.GetUnitAxis(EAxis::Y)) > 0. ? 1. : -1.);
	const auto Edge = [Side](double Z) { return FVector(0, Side * EdgeWidth(Z), Z); };
	const FVector A = Old.TransformPosition(Edge(Start));
	const FVector B = Old.TransformPosition(FVector(0,0,TipZ));
	const FVector C = Next.TransformPosition(Edge(Start));
	const FVector D = Next.TransformPosition(FVector(0,0,TipZ));
	FHitResult Best;
	AFellWight* Enemy = Walker->Opponent;
	const bool NearEnemy = IsValid(Enemy) && (Enemy->IsDead() ? bStrike :
		FVector::DistSquared2D(A, Enemy->GetActorLocation()) < FMath::Square(219.));
	if (NearEnemy && (Cut == ECut::None || (bStrike && CutContact.Victim.Get() != Enemy)))
	{
		if (!bStrike)
		{
			if (Enemy->SweepBlade(A,B,C,D,Best,false) && Best.Time <= 0.f) { Best = FHitResult(); }
		}
		else if (Thrust)
		{
			// Only the last two centimetres may pierce, and only on the advance.
			const FVector Point(0,0,TipZ-2.);
			const FVector Drive = D-B;
			if (Drive.Dot(Next.GetUnitAxis(EAxis::Z)) > .72 * Drive.Size())
			{
				Enemy->SweepBlade(Old.TransformPosition(Point),B,Next.TransformPosition(Point),D,Best,true);
			}
		}
		else
		{
			// Split at the change of taper. Test both pieces in the same time interval.
			const FVector Shoulder = Edge(GuardZ+90.);
			const FVector P = Old.TransformPosition(Shoulder), Q = Next.TransformPosition(Shoulder);
			FHitResult Point;
			Enemy->SweepBlade(A,P,C,Q,Best,true);
			if (Enemy->SweepBlade(P,B,Q,D,Point,true) && (!Best.bBlockingHit || Point.Time < Best.Time))
			{
				Best = Point;
			}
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
	else
	{
		const FVector Shoulder = Next.TransformPosition(Edge(GuardZ+90.));
		Trace(C, Shoulder, true);
		Trace(Shoulder, D, true);
	}
	for (int32 I = 0; I <= Samples; ++I)
	{
		const FVector Local = Edge(FMath::Lerp(Start,TipZ,double(I)/Samples));
		Trace(Old.TransformPosition(Local), Next.TransformPosition(Local), false);
	}
	if (bStrike && !bShedLeaves && Branch.bBlockingHit && (!Best.bBlockingHit || Branch.Time <= Best.Time))
	{
		bShedLeaves = true;
		if (Walker->bPadInput) { Walker->Pulse(.035f, .11f, .044f); }
		if (auto* Leaves = Walker->LeafContact.Get())
		{
			const UStaticMesh* Mesh = CastChecked<UStaticMeshComponent>(Branch.GetComponent())->GetStaticMesh();
			const double Reach = FMath::Clamp(Old.InverseTransformPosition(Branch.ImpactPoint).Z, Start, TipZ);
			const FVector Local = Edge(Reach);
			Leaves->StrikeBranch(*Mesh, Branch.ImpactPoint, (Next.TransformPosition(Local) - Old.TransformPosition(Local))/Dt);
		}
	}
	if (!Best.bBlockingHit) { return; }
	if (!bStrike) { Resist(Best,1.25); return; }
	FTransform Contact;
	Contact.Blend(Old,Next,Best.Time);
	const double Z = FMath::Clamp(Contact.InverseTransformPosition(Best.ImpactPoint).Z, Start, TipZ);
	const FVector Local = Edge(Z);
	const FVector Velocity = (Next.TransformPosition(Local) - Old.TransformPosition(Local))/Dt;
	const double Speed = Velocity.Size() * .01;
	const FVector Across = Contact.InverseTransformVectorNoScale(Velocity);
	const bool Flat = !Thrust && FMath::Abs(Across.X) > .58 * FMath::Abs(Across.Y);
	if (Flat && Enemy && Best.GetActor() == Enemy && Best.Item != int32(EWightSurface::Guard))
	{
		if (!Enemy->IsDead()) { Resist(Best, 1.25); }
		return;
	}
	if (Enemy && Best.GetActor() == Enemy && Speed <= (Thrust ? .65 : 1.5))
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
	const bool Cutting = Thrust ? Z >= TipZ-2. && Across.Z > .72 * Velocity.Size() : !Flat;
	Impact(Best, Velocity, Contact, Cutting);
}

void UFellSword::UpdateGripShift(double Dt, double Gait, bool bInterrupted)
{
	if (bInterrupted || !bDrawn || Draw < 1. || Guard > 0. || Cut != ECut::None ||
		Recoil > 0. || Wall > .05 || Gait > 1.05 || Fire->Blend() > 0. || Walker->GetCharacterMovement()->IsFalling())
	{
		ShiftTime = -1.;
		ShiftDelay = FMath::Max(ShiftDelay, 4.);
		return;
	}
	if (ShiftTime >= 0.)
	{
		ShiftTime += Dt;
		if (ShiftTime > (bUpperShift ? .78 : .93)) { ShiftTime = -1.; }
	}
	else if ((ShiftDelay -= Dt) <= 0.)
	{
		bUpperShift = !bUpperShift;
		ShiftTime = 0.;
		ShiftDelay = FMath::FRandRange(10.f, 19.f);
	}
}

void UFellSword::Simulate(double Dt, const FTransform& Frame, const FVector& Carry, const FQuat& BodyTurn,
	double Phase, double Gait)
{
	Time += Dt;
#if !UE_BUILD_SHIPPING
	EdgeErrorDegrees = -1.;
#endif
	const double PreviousDraw = Draw;
	const double DrawPace = bDrawn ? 1. : -FFellScabbard::StowPace(Draw);
	Draw = FMath::Clamp(Draw + DrawPace * Dt / FFellScabbard::Duration, 0., 1.);
	if (Draw < .80) { bFromInspection = false; }
	if (PreviousDraw != Draw) { SlideSound(PreviousDraw); }
	Guard = FMath::Clamp(Guard + (bGuard ? Dt : -Dt) / .22, 0., 1.);
	Kick *= FMath::Exp(-10 * Dt);
	CounterWindow = FMath::Max(0., CounterWindow - Dt);
	if (ContactPause > 0.)
	{
		ContactPause = FMath::Max(0., ContactPause - Dt);
		Grip.AddToTranslation(Carry);
		return;
	}
	if (Recoil > 0.)
	{
		if (IsLodged() || Recoil > .146)
		{
			if (Bind.Victim.IsValid()) { Bind.Entry.AddToTranslation(Carry); }
			UpdateContact(Dt);
			bFollowKeys = false;
			return;
		}
		Recoil = FMath::Max(0., Recoil - Dt);
		if (Queued != ECut::None && Recoil <= .072)
		{
			Recoil = 0.;
			StartCut(Queued);
		}
	}
	bool bDanger = false;
	double RestWeight = 1. - FMath::SmoothStep(0., 1., Guard);
	const double Run = Cut == ECut::None ? FFellHarness::RunBlend(Gait) : 0.;
	const FKeyPose& Rest = bFromInspection ? InspectionEnd : Forehand[0];
	double Turn = Rest.Torso;
	FTransform Local = Rest.Pose();
	double Entry = 0.;
	const double Omega = Heavy() ? 27.0 : (Cut == ECut::None ? 23. : 35.);
	FFellCutGrip Hands = Forehand[0].Hands;
	if (Cut != ECut::None)
	{
		const FStroke& Stroke = Strokes[int32(Cut)];
		Elapsed += Dt * (bLinked ? LinkedPace(Elapsed / Stroke.Start, Heavy()) : 1.);
		const FKeyPose Key = Sample(Stroke.Keys, Elapsed);
		Local = Key.Pose();
		Turn = Key.Torso;
		Hands = Key.Hands;
		Entry = 1. - FMath::SmoothStep(0., FMath::Min(bLinked ? .26 : .15, .65 * Stroke.Start), Elapsed);
		if (bLinked)
		{
			if (!bSeamless)
			{
				// Let the last cut play on beneath the new one. The blade keeps
				// moving through a late press or a switch from light to heavy.
				LastElapsed += Dt;
				const FKeyPose Tail = Sample(Strokes[int32(LastCut)].Keys, LastElapsed);
				Local.BlendWith(Tail.Pose(), Entry);
				Turn = FMath::Lerp(Turn, Tail.Torso, Entry);
				Hands.BlendWith(Tail.Hands, Entry);
			}
			Entry = 0.;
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
	else
	{
		if (ShiftTime >= 0.)
		{
			const FKeyPose Shift = bUpperShift ? Sample(ShiftGrip, ShiftTime) : Sample(SettleGrip, ShiftTime);
			Local = Shift.Pose();
			Turn = Shift.Torso;
			Hands = Shift.Hands;
		}
		Local.BlendWith(RunningPose.Pose(), Run);
		Turn = FMath::Lerp(Turn, RunningPose.Torso, Run);
		if (Guard > 0.)
		{
			const FKeyPose Cover = Sample(RaiseGuard, bGuard ? .22*Guard : .87 - .22*Guard);
			const double Weight = FMath::SmoothStep(0., .45, Guard);
			Local.BlendWith(Cover.Pose(), Weight);
			Turn = FMath::Lerp(Turn, Cover.Torso, Weight);
			Hands.BlendWith(Cover.Hands, Weight);
		}
	}

	const double Pitch = Frame.Rotator().Pitch;
	const double Down = FMath::SmoothStep(22., 54., -Pitch);
	const double Walk = FMath::Min(1., Gait) * (1. - Run) * RestWeight;
	FVector Motion = Run * RestWeight * FVector(1.65 * FMath::Cos(Phase - .2), -1.4 * FMath::Sin(Phase),
		1.1 * FMath::Sin(Phase * 2. - .35));
	if (Run > 0.)
	{
		// The point is slow to follow the hands as they bounce with the stride.
		const FRotator Trail(-1.8 * FMath::Cos(Phase * 2. - .6), 1.5 * FMath::Cos(Phase - .25), 0.);
		Local.SetRotation((Trail * (Run * RestWeight)).Quaternion() * Local.GetRotation());
	}
	if (Walk > 0.)
	{
		const double Cycle = Phase / (2. * UE_DOUBLE_PI);
		const FKeyPose Step = Sample(WalkingGrip, Cycle - FMath::FloorToDouble(Cycle));
		const FTransform Offset = Step.Pose();
		const FTransform Neutral = Forehand[0].Pose();
		Motion += Walk * (Offset.GetLocation() - Neutral.GetLocation());
		const FQuat Tilt = FQuat::Slerp(FQuat::Identity, Offset.GetRotation()*Neutral.GetRotation().Inverse(), Walk);
		Local.SetRotation(Tilt * Local.GetRotation());
		Turn += Walk * (Step.Torso - Forehand[0].Torso);
		Hands.Add(Forehand[0].Hands, Step.Hands, Walk);
	}
	Local.AddToTranslation(Motion + FVector(0, 4. * Down * Draw, Down * 1.5) * (1. - RestWeight));
	const FQuat Facing = FRotator(0, Frame.Rotator().Yaw, 0).Quaternion();
	// Hold the resting blade relative to the chest. Looking up must not
	// swing the point back over the eyes. Low carry takes over below.
	const double Free = Fire->Blend();
	const double AtRest = bFromInspection ? 0. : RestWeight * FMath::SmoothStep(.82, .98, Draw) * (1. - Free);
	const double ArmPitch = FMath::Max(Pitch, FMath::Lerp(-48., -20., RestWeight))
		* (1. - .78 * Run * RestWeight) * (1. - AtRest);
	const double EdgePitch = FMath::Clamp(Pitch - ArmPitch,-32.,20.) * (1.-RestWeight);
	const FQuat ArmFrame = Facing * FRotator(ArmPitch, 0, 0).Quaternion();
	FTransform Goal(ArmFrame * FRotator(EdgePitch,0,0).Quaternion() * Local.GetRotation(), Frame.GetLocation() + ArmFrame.RotateVector(Local.GetLocation()));
	// Reach the low grip before both hands close. Keep it in front of the
	// breastplate even during a draw with the head fully tilted down.
	const double CarryWeight = RestWeight * FMath::SmoothStep(0., .5, Draw);
	const double Relax = FMath::SmoothStep(16., 52., -Pitch) * CarryWeight;
	// Lean past the two-handed grip with the head, independently of the
	// shoulders. Smooth quick changes of pitch and stay inside the capsule.
	const double Drawing = FMath::SmoothStep(.14,.30,Draw) * (1.-FMath::SmoothStep(.79,.95,Draw));
	const double HeadDown = -Walker->GetControlRotation().GetNormalized().Pitch;
	const FVector LowLook = FMath::Lerp(FVector(16., -7., -2.), FVector(24., -6., -6.), FMath::SmoothStep(71.,88.,HeadDown));
	const FVector Lean = FMath::Lerp(LowLook * FMath::SmoothStep(.25,.95,Draw),
		FVector(11.,-9.,1.), Drawing) * FMath::SmoothStep(36.,72.,HeadDown);
	const FVector HandLean = FMath::Lerp(Lean, FVector(22.,-5.,-4.) * FMath::SmoothStep(39.,80.,HeadDown), Fire->Blend());
	LookPastGrip = bSnap ? HandLean : FMath::Lerp(LookPastGrip, HandLean, 1. - FMath::Exp(-17. * Dt));
	FTransform Low = LowCarry.Pose();
	Low.BlendWith(RunningLow.Pose(), Run);
	Low.AddToTranslation(Motion);
	Goal.BlendWith(Low * FTransform(Facing, Frame.GetLocation()), Relax);
	Turn = FMath::Lerp(Turn, FMath::Lerp(LowCarry.Torso, RunningLow.Torso, Run), Relax);
	double Crowded = 0.;
	if (Draw > .55 && Wall > .001)
	{
		double Gather = 1.;
		if (Cut != ECut::None)
		{
			const FStroke& Stroke = Strokes[int32(Cut)];
			// Keep the point high when crossing back to the opposite side
			// for a return cut, then let the full swing clear the guard.
			Gather = bLinked ? 0. : 1. - FMath::SmoothStep(0., .6 * Stroke.Start, Elapsed);
			if (Queued == ECut::None) { Gather += FMath::SmoothStep(Stroke.End, Stroke.Keys.Last().Frame * .01, Elapsed); }
		}
		const FTransform Close = CloseGuard.Pose() * FTransform(Facing, Frame.GetLocation());
		Crowded = Gather * Wall * (1. - Guard) * (1. - Down);
		Goal.BlendWith(Close, Crowded);
	}
	// Both fists follow the same simulated hilt. Suppress drift on cuts and near walls.
	const double Loose = (Cut == ECut::None ? 1.-.42*Guard : RestWeight)*(1.-Wall)*(1.-.23*Gait);
	const FTransform Breath = FellHandMotion::Sway(Time,.36*Loose);
	Goal.AddToTranslation(Facing.RotateVector(Breath.GetLocation()));
	Goal.SetRotation(Facing * Breath.GetRotation() * Facing.Inverse() * Goal.GetRotation());
	if (Entry > 0.)
	{
		// Enter from the actual last pose, including mixed links and a late block.
		Goal.BlendWith(CutEntry * Frame, Entry);
		Turn = FMath::Lerp(Turn, EntryTurn, Entry);
	}
	// Both palms are keyed on the hilt in the two-handed stances. Hand the arms
	// back to the fitted pose wherever no action was authored for them.
	Hands.Keyed = bFromInspection ? 0. :
		(1.-Relax) * (1.-.65*Crowded) * (1.-Free) * FMath::SmoothStep(.82,.98,Draw);
	ReadyWeight = RestWeight * Hands.Keyed;
	Hands.UpperHold = FMath::Max(Hands.UpperHold, FMath::Max3(.86*Run, Free, 1.-FMath::SmoothStep(.74,1.,Draw)));
	Hands.LowerHold = FMath::Max(Hands.LowerHold, .82*Run);
	const double Support = CutGrip.LowerSlide;
	if (Cut != ECut::None)
	{
		CutGrip = Hands;
		CutGrip.BlendWith(EntryGrip, Entry);
	}
	else { CutGrip.BlendWith(Hands, bSnap ? 1. : 1. - FMath::Exp(-22. * Dt)); }
	if (!bSnap)
	{
		// A mixed link may skip the return of the supporting palm. Keep
		// the same maximum speed along the leather at any substep rate.
		CutGrip.LowerSlide = Support + FMath::Clamp(CutGrip.LowerSlide-Support, -7.*Dt, 7.*Dt);
	}
	if (!bFromInspection)
	{
		FFellHarness::LimitGrip(Goal, FTransform(Facing,Frame.GetLocation()), Turn, Down, &CutGrip);
	}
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
		bSnap = bFollowKeys = false;
		return;
	}

	// Speed of the keys themselves, without the stride or the turning view. With it
	// the blade passes through the authored poses instead of trailing behind them.
	const FTransform Posed = Goal.GetRelativeTransform(FTransform(ArmFrame, Frame.GetLocation()));
	FVector Flow = FVector::ZeroVector, Whirl = FVector::ZeroVector;
	if (Cut != ECut::None && bFollowKeys)
	{
		FQuat Step = Posed.GetRotation() * LastGoal.GetRotation().Inverse();
		Step.EnforceShortestArcWith(FQuat::Identity);
		Flow = ArmFrame.RotateVector((Posed.GetLocation() - LastGoal.GetLocation()) / Dt).GetClampedToMaxSize(900.);
		Whirl = ArmFrame.RotateVector(Step.ToRotationVector() / Dt).GetClampedToMaxSize(60.);
	}
	LastGoal = Posed;
	bFollowKeys = true;

	// Drive the hands with a limited force and the blade with a separate torque.
	// Angular velocity survives key changes, including the turn into a return cut.
	const FTransform Before = Grip;
	// Carry the shoulder pivot through a fast turn instead of taking the
	// straight chord through the eyes. The sweep still begins at Before.
	const FVector Pivot = Frame.GetLocation();
	Grip.SetLocation(Pivot + BodyTurn.RotateVector(Grip.GetLocation() + Carry - Pivot));
	Grip.SetRotation(BodyTurn * Grip.GetRotation());
	Travel = BodyTurn.RotateVector(Travel);
	Spin = BodyTurn.RotateVector(Spin);
	const FVector Delta = Goal.GetLocation() - Grip.GetLocation();
	const FVector Accel = Delta * (Omega * Omega) - (Travel - Flow) * (1.84 * Omega);
	Travel += Accel.GetClampedToMaxSize(16500. / Mass) * Dt;

	// A blade is a thin rod. Its inertia resists the swing of the point and hardly any
	// of it the roll, so the wrists can turn the edge sooner than the arms move the steel.
	const FVector Rod = Grip.GetUnitAxis(EAxis::Z);
	const FVector GoalRod = Goal.GetUnitAxis(EAxis::Z);
	double Twirl = Spin.Dot(Rod);
	FVector Swing = Spin - Rod * Twirl;
	const double TwirlAhead = Whirl.Dot(GoalRod);
	const FVector SwingAhead = Whirl - GoalRod * TwirlAhead;
	FQuat Error = Goal.GetRotation() * Grip.GetRotation().Inverse();
	Error.EnforceShortestArcWith(FQuat::Identity);
	FQuat SwingError, RollError;
	Error.ToSwingTwist(Rod, SwingError, RollError);
	SwingError.EnforceShortestArcWith(FQuat::Identity);
	const FVector Torque = (SwingError.ToRotationVector() * (Omega * Omega) - (Swing - SwingAhead) * (1.72 * Omega)) * SwordInertia;
	Swing += Torque.GetClampedToMaxSize(Heavy() ? 69. : 84.) * (Dt / SwordInertia);
	const double Wrists = 2.2 * Omega;
	const double RollPull = Error.GetTwistAngle(Rod) * Wrists * Wrists - (Twirl - TwirlAhead) * (1.9 * Wrists);
	Twirl += FMath::Clamp(RollPull, -1500., 1500.) * Dt;
	Grip.AddToTranslation(Travel * Dt);
	Grip.SetRotation((FQuat::MakeFromRotationVector((Swing + Rod * Twirl) * Dt) * Grip.GetRotation()).GetNormalized());
	const FVector Turned = Grip.GetUnitAxis(EAxis::Z);
	Spin = FVector::VectorPlaneProject(Swing, Turned) + Turned * Twirl;
	// Protect the near plane during a reversal or a steep look past the pommel.
	const FVector Eye = Pivot + Facing.RotateVector(LookPastGrip);
	const FVector Shaft = Grip.GetUnitAxis(EAxis::Z);
	const double Along = FMath::Clamp((Eye-Grip.GetLocation()).Dot(Shaft), -18., TipZ);
	const FVector Gap = Grip.GetLocation() + Shaft*Along - Eye;
	if (Gap.SizeSquared() < FMath::Square(12.))
	{
		const FVector Out = Gap.GetSafeNormal(UE_SMALL_NUMBER, Facing.GetAxisX());
		Grip.AddToTranslation(Out * (12. - Gap.Size()));
		Travel -= Out * FMath::Min(0., Travel.Dot(Out));
	}
	if (bDanger && !PointLeading())
	{
		// Keep the nearest of the two edges in the actual plane of travel.
		// Correct roll only, without changing the point's path or flipping the wrists.
		const FVector Mid(0,0,GuardZ+69.);
		const FVector DeltaEdge = Grip.TransformPosition(Mid) - Before.TransformPosition(Mid);
		const FVector V = Grip.InverseTransformVectorNoScale(DeltaEdge);
		if (V.SizeSquared2D() > FMath::Square(180. * Dt))
		{
			const double Sign = V.Y < 0. ? -1. : 1.;
			const double Roll = FMath::Atan2(-V.X * Sign, FMath::Abs(V.Y));
			// Guide the edge hardest during the accelerating part. On reversal the
			// nearest edge changes sides, so never snap the flats through 180 degrees.
			const double Speed = V.Size2D() / Dt;
			const double Limit = FMath::Lerp(4., 9., FMath::SmoothStep(240., 760., Speed)) * Dt;
			const double Correction = FMath::Clamp(Roll, -Limit, Limit);
			Grip.SetRotation(Grip.GetRotation() * FQuat(FVector::UpVector, Correction));
#if !UE_BUILD_SHIPPING
			EdgeErrorDegrees = FMath::RadiansToDegrees(FMath::Abs(Roll - Correction));
#endif
		}
	}
	const FTransform Proposed = Grip;
	Sweep(Before, Proposed, Dt, bDanger);
	if (Cut != ECut::None)
	{
		const FStroke& Stroke = Strokes[int32(Cut)];
		if (Queued != ECut::None && Elapsed >= Stroke.Link) { StartCut(Queued); }
		else if (Elapsed >= Stroke.Keys.Last().Frame * .01) { Cut = ECut::None; }
	}
}

bool UFellSword::CanExecute(const AFellWight& Target) const
{
	return Walker && !CastingBlend() && !Executing() && bDrawn && Draw >= .999 && Recoil <= 0 && Cut == ECut::None &&
		!Walker->GetCharacterMovement()->IsFalling() && Target.CanFinish();
}

bool UFellSword::TryExecute(AFellWight& Target)
{
	if (!CanExecute(Target) || !Target.TryExecute(*Walker)) { return false; }

	Walker->StopJumping();
	Walker->ConsumeMovementInputVector();
	Walker->GetCharacterMovement()->StopMovementImmediately();
	ResetView();
	Finish.Target = &Target;
	Finish.Seconds = 0;
	Finish.EntryLook = Walker->GetControlRotation().GetNormalized();
	Finish.EntryGrip = Grip;
	Finish.Yaw = Finish.EntryLook.Yaw;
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
	const FKeyPose Key = Sample(ExecutionStroke, Seconds);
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
			FinishPose(*Target, Seconds, Facing);
			PlaceHands(Dt, Facing, Step, 0);
			return;
		}
		// Let the weapon settle from the last recovery key, retaining its world pose.
		ResetView();
		bSnap = false;
		CutGrip.Keyed = 0.;
		PreviousFrame = FTransform(SwordFrame(Walker->GetControlRotation().GetNormalized()), Eye);
	}
	GuardStartWeight = bSnap || FVector::DistSquared(Eye, PreviousFrame.GetLocation()) > FMath::Square(85.) ? -1. : Guard;
	GuardStartGrip = Grip;
	const bool FreeHand = Cut == ECut::None && Recoil <= 0. && !IsLodged() && (Draw == 0. || Draw == 1.);
	if (Fire->Read(Input, Dt, FreeHand, IsLodged()))
	{
		bGuard = false;
		Queued = ECut::None;
		CounterWindow = 0.;
	}
	else { Read(Input); }
	const FRotator Look = Walker->bPushingGate ? FRotator::ZeroRotator : SwordFrame(Walker->GetControlRotation().GetNormalized());
	const FTransform Frame(Look, Eye);
	const bool Turning = !bSnap && Frame.GetRotation().AngularDistance(PreviousFrame.GetRotation()) > 1.2 * Dt;
	UpdateGripShift(Dt, Gait, Turning || Input.Light || Input.Heavy || Input.Block || Input.Draw ||
		Input.MagicPressed || Input.MagicHeld || FMath::Abs(Look.Pitch) > 30.);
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
	const double Yaw = FMath::FindDeltaAngleDegrees(PreviousFrame.Rotator().Yaw, Look.Yaw);
	const double Lag = FMath::Clamp(.18 * Yaw, -50. * Delta, 50. * Delta);
	const FQuat BodyTurn(FVector::UpVector, FMath::DegreesToRadians((Yaw-Lag) / Count));
	for (int32 I = 1; I <= Count; ++I)
	{
		FTransform Substep;
		Substep.Blend(PreviousFrame, Frame, double(I) / Count);
		Simulate(Delta / Count, Substep, Carry, BodyTurn, Step * UE_DOUBLE_PI, Gait);
	}
	PreviousFrame = Frame;
	FTransform BodyBase = Base;
	if (Walker->Story)
	{
		Walker->Story->GuidePickup(Grip);
		Walker->Story->AlignBody(BodyBase);
	}
	PlaceHands(Dt, BodyBase, Step, Gait);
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
		const double Keyed = Side ? CutGrip.LowerHold * (1. - Away) : CutGrip.UpperHold;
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

void UFellSword::PlaceHands(float Dt, const FTransform& Base, double Step, double Gait)
{
	const bool bVisible = !Scabbard.Articulated(Draw);
	const bool bReaching = Finish.Seconds > .70 && Finish.Seconds < 4.2;
	const bool bCasting = Fire && Fire->Blend() > 0. && Glove && !bReaching;
	const bool bSupport = !bCasting && !(Glove && bReaching);
	Blade->SetVisibility(bHasWeapon);
	Right->SetVisibility(bVisible && !Scabbard.Hands[0].IsValid());
	Left->SetVisibility(bVisible && bSupport && !Scabbard.Hands[1].IsValid());
	if (Glove) { Glove->SetVisibility(bCasting || (bVisible && bReaching)); }
	Blade->SetWorldTransform(FTransform(FVector(0,0,GuardZ)) * Grip);
	Blood.Advance(Blade->GetComponentTransform(), FMath::Min(double(Dt), .1), Finish.Penetration);
	const double Combat = bFromInspection ? 0. : FMath::SmoothStep(.82, .98, Draw) * (1. - CastingBlend());
	const FFellCutGrip* Hands = Executing() ? nullptr : &CutGrip;
	TightenGrip(Dt);
	FTransform UpperHand = FFellHarness::GrippingHand(Grip, Base, false, Combat, Hands);
	FTransform LowerHand = FFellHarness::GrippingHand(Grip, Base, true, Combat, Hands);
	if (bVisible && bSupport && !Executing())
	{
		const double StepLimit = FMath::Lerp(6., 20., CutGrip.Keyed) * Dt;
		// Limit pronation in hilt space. The sockets themselves follow the
		// steel immediately, even when the camera turns between substeps.
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FTransform& Hand = Side ? LowerHand : UpperHand;
			const FQuat Target = Grip.GetRotation().Inverse() * Hand.GetRotation();
			FQuat& Palm = PalmRotation[Side];
			const double Angle = Palm.AngularDistance(Target);
			Palm = bPalmsSeated && Angle > StepLimit ? FQuat::Slerp(Palm, Target, StepLimit / Angle) : Target;
			Hand.SetRotation(Grip.GetRotation() * Palm);
		}
		bPalmsSeated = true;
	}
	else { bPalmsSeated = false; }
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
	const bool bOnHilt = bVisible && !bFromInspection;
	const FQuat Hilt = Grip.GetRotation();
	Rig.Pose(Dt, Base, Step, Gait, Walker->GetVelocity(), Walker->GetCharacterMovement()->IsFalling(),
		Twist, Idle, Guard, CastingBlend(), UpperHand, LowerHand, Hands, bOnHilt ? &Hilt : nullptr, bReaching, ReadyWeight);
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
