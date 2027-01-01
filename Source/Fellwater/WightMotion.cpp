#include "WightMotion.h"

#include "CollisionQueryParams.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace
{
	const FVector BladeOffset(3,99,-73);
	constexpr double GuardFraction = .12;
	constexpr float ClipSeconds[] = {4.f, 1.6f, .8f, 1.4f, 1.f, 1.3f, 1.7f, 1.05f, .55f, 2.8f, 2.f, 4.5f,
		1.f, 1.f, 1.85f, 2.1f};
	static_assert(UE_ARRAY_COUNT(ClipSeconds) == int32(EWightMove::Count));

	// Travel of the free end in bind axes, in degrees. A backed plate can
	// lift away from its support but has very little inward travel.
	struct FAttachment
	{
		const TCHAR* Bone;
		double ReachCm;
		float Hz;
		FVector2D Forward, Right;
		bool Fabric;
	};
	const FAttachment Attachments[] = {
		{TEXT("HemL"),     21., 2.1f, {-22, 22}, {-24,  6}, true},
		{TEXT("HemMid"),   19., 2.4f, { -9, 22}, {-17, 17}, true},
		{TEXT("HemR"),     20., 1.9f, {-22, 22}, { -6, 24}, true},
		{TEXT("SashL"),    26., 1.7f, { -6, 27}, {-28, 19}, true},
		{TEXT("SleeveR"),  13., 2.7f, {-14, 17}, {-12, 18}, true},
		{TEXT("FringeR"),  11., 3.2f, {-25, 25}, {-24, 28}, true},
		{TEXT("LiningR"),  16., 2.6f, { -7, 18}, { -9, 20}, true},
		{TEXT("MantleL"),  22., 4.6f, { -3,  3}, { -8,  1}, false},
		{TEXT("TassetR"),  15., 4.1f, { -1, 10}, { -3,  3}, false},
		{TEXT("Gorget"),    5., 5.4f, { -3,  3}, { -3,  3}, false},
		{TEXT("Pendant"),   9., 2.9f, { -1, 14}, {-21, 21}, false}
	};

	bool IsStride(EWightMove Move)
	{
		return Move == EWightMove::Walk || Move == EWightMove::Run;
	}
}

float FWightMotion::Duration(EWightMove Move)
{
	return Move == EWightMove::Count ? 0.f : ClipSeconds[int32(Move)];
}

bool FWightMotion::Initialize(UPoseableMeshComponent& Body)
{
	Mesh.Reset();
	if (!Body.GetSkinnedAsset()) { return false; }
	const FReferenceSkeleton& Skeleton = Body.GetSkinnedAsset()->GetRefSkeleton();
	bool Complete = true;
	auto Find = [&](FName Name)
	{
		const int32 Index = Skeleton.FindBoneIndex(Name);
		if (Index == INDEX_NONE)
		{
			UE_LOG(LogTemp, Error, TEXT("Wight missing bone %s"), *Name.ToString());
			Complete = false;
		}
		return Index;
	};
	Hips = Find(TEXT("Pelvis"));
	Waist = Find(TEXT("Waist"));
	Chest = Find(TEXT("Chest"));
	Throat = Find(TEXT("Neck1"));
	Nape = Find(TEXT("Neck3"));
	Head = Find(TEXT("Head"));
	Jaw = Find(TEXT("Jaw"));
	Apron = Find(TEXT("TatterMid"));
	SwordIndex = Find(TEXT("Blade"));
	for (FSide* Side : {&Left, &Right})
	{
		const TCHAR* Suffix = Side == &Left ? TEXT("L") : TEXT("R");
		auto Joint = [&](const TCHAR* Name) { return Find(FName(*(FString(Name) + Suffix))); };
		Side->Thigh = Joint(TEXT("Thigh"));
		Side->Shin = Joint(TEXT("Shin"));
		Side->Foot = Joint(TEXT("Foot"));
		Side->Arm = Joint(TEXT("Arm"));
		Side->Elbow = Joint(TEXT("Elbow"));
		Side->Wrist = Joint(TEXT("Wrist"));
		Side->Hand = Joint(TEXT("Hand"));
		Side->Cloth = Joint(TEXT("Tatter"));
		Side->ArmInjury = Side->LegInjury = 0.;
	}
	if (!Complete) { return false; }
	Swings.Reset();
	for (const FAttachment& Part : Attachments)
	{
		Swings.AddDefaulted_GetRef().Joint = Skeleton.FindBoneIndex(Part.Bone);
	}
	BreezeTime = NeckPhase = PeakHeadTravel = 0.;
	RecordSwing = FParse::Param(FCommandLine::Get(), TEXT("WightReview"));

	// Recover the FBX basis from the bind landmarks, including any importer root.
	Rest = Skeleton.GetRefBonePose();
	Parents.SetNum(Rest.Num());
	for (int32 I = 0; I < Rest.Num(); ++I)
	{
		const int32 Parent = Skeleton.GetParentIndex(I);
		Parents[I] = Parent;
		if (Parent != INDEX_NONE) { Rest[I] *= Rest[Parent]; }
	}
	const FVector Across = Rest[Right.Arm].GetLocation() - Rest[Left.Arm].GetLocation();
	const FVector Up = (Rest[Right.Arm].GetLocation() + Rest[Left.Arm].GetLocation()) * .5 - Rest[Hips].GetLocation();
	if (Up.IsNearlyZero() || Across.IsNearlyZero()) { return false; }
	const FQuat Facing = FRotationMatrix::MakeFromZY(Up, Across).ToQuat().Inverse();
	const double Scale = 46. / Up.Length();
	const FVector Offset = FVector(0,5,138) - Facing.RotateVector(Rest[Hips].GetLocation() * Scale);
	MeshToFeet = FTransform(Facing, Offset, FVector(Scale));
	for (FTransform& Bone : Rest) { Bone *= MeshToFeet; }
	Mesh = &Body;
	if (!ReadActions())
	{
		UE_LOG(LogTemp, Error, TEXT("Wight: missing motion data or incompatible skeleton"));
		Mesh.Reset();
		return false;
	}
	Playing = EWightMove::Count;
	Authored.Reset();
	Impacts.Reset();
	HasBase = false;
	UE_LOG(LogTemp, Display, TEXT("Wight: %d bones, %d Blender actions, scale %.4f, yaw %.1f"),
		Rest.Num(), int32(EWightMove::Count), Scale, Facing.Rotator().Yaw);
	return true;
}

bool FWightMotion::ReadActions()
{
	TArray<uint8> Data;
	if (!FFileHelper::LoadFileToArray(Data, *(FPaths::ProjectContentDir() / TEXT("WightMotion/Actions.bin"))))
	{
		return false;
	}
	FMemoryReader Reader(Data);
	int32 Version = 0, Tracks = 0;
	Reader << Version << Tracks;
	if (Version != 1 || Tracks <= 0 || Tracks > Rest.Num()) { return false; }
	const FReferenceSkeleton& Skeleton = Mesh->GetSkinnedAsset()->GetRefSkeleton();
	TArray<int32> Bones;
	for (int32 I = 0; I < Tracks; ++I)
	{
		ANSICHAR Name[17] = {};
		Reader.Serialize(Name, 16);
		const int32 Bone = Skeleton.FindBoneIndex(FName(ANSI_TO_TCHAR(Name)));
		if (Bone == INDEX_NONE) { return false; }
		Bones.Add(Bone);
	}

	// Each sample is a rigid delta in the Blender bind frame, expressed in
	// Unreal axes. Convert once to this FBX's parent-local bone transforms.
	for (int32 C = 0; C < int32(EWightMove::Count); ++C)
	{
		int32 Count = 0;
		Reader << Count;
		if (Count != 1 + FMath::RoundToInt(ClipSeconds[C] * MotionHz)) { return false; }
		auto& Clip = Clips[C];
		Clip.Reset(Count * Rest.Num());
		for (int32 Frame = 0; Frame < Count; ++Frame)
		{
			const int32 Start = Clip.Num();
			Clip.Append(Skeleton.GetRefBonePose());
			for (const int32 I : Bones)
			{
				float Key[7] = {};
				Reader.Serialize(Key, sizeof(Key));
				if (Reader.IsError()) { return false; }
				const FQuat Delta(Key[0],Key[1],Key[2],Key[3]);
				const FVector Travel(Key[4],Key[5],Key[6]);
				const FQuat Bind = Rest[I].GetRotation();
				const int32 P = Skeleton.GetParentIndex(I);
				const FTransform& Parent = P == INDEX_NONE ? MeshToFeet : Rest[P];
				FTransform& Local = Clip[Start + I];
				Local.SetRotation((Local.GetRotation() * Bind.Inverse() * Delta * Bind).GetNormalized());
				Local.AddToTranslation(Parent.InverseTransformVector(Travel));
			}
		}
	}
	return Reader.AtEnd();
}

void FWightMotion::Stride(const FVector& LocalVelocity, float Dt)
{
	const double Speed = LocalVelocity.Size2D();
	Backwards = LocalVelocity.X < 0.;
	ToLeft = LocalVelocity.Y < 0.;
	MovingWeight = float(FMath::SmoothStep(0., 69., Speed));
	RunWeight = float(FMath::Clamp((LocalVelocity.X - WalkSpeed) / (RunSpeed - WalkSpeed), 0., 1.));

	// Count cycles travelled along each axis. Weight by cycles, not angle:
	// a sideways step covers far less ground than a forward stride.
	const double Length = FMath::Lerp(WalkSpeed * Duration(EWightMove::Walk),
		RunSpeed * Duration(EWightMove::Run), double(RunWeight));
	const double Forward = FMath::Abs(LocalVelocity.X) / Length;
	const double Across = FMath::Abs(LocalVelocity.Y) / (SideSpeed * Duration(EWightMove::StrafeLeft));
	const double Cadence = Forward + Across;
	SideWeight = float(Across / FMath::Max(.001, Cadence));
	Stance = FMath::Lerp(FMath::Lerp(.56, .34, double(RunWeight)), 32./60., double(SideWeight));
	const double Next = Phase + FMath::Min(Cadence, 1.55) * Dt;
	if (MovingWeight > .45f)
	{
		if (Next >= 1.) { Landing = TEXT("FootR"); }
		else if (Phase < .5 && Next >= .5) { Landing = TEXT("FootL"); }
	}
	Phase = FMath::Frac(Next);
}

FTransform FWightMotion::SampleBone(EWightMove Action, double At, int32 Bone) const
{
	const auto& Clip = Clips[int32(Action)];
	const double Frame = At * MotionHz;
	const int32 First = FMath::Min(FMath::FloorToInt(Frame), Clip.Num() / Rest.Num() - 2);
	const int32 Index = First * Rest.Num() + Bone;
	FTransform Result;
	Result.Blend(Clip[Index], Clip[Index + Rest.Num()], float(FMath::Min(Frame - First, 1.)));
	return Result;
}

void FWightMotion::Brace(const FVector& Step)
{
	bBracing = true;
	Left.BraceFrom = Point(TEXT("FootL"));
	Right.BraceFrom = Point(TEXT("FootR"));
	bLeftFirst = (Left.BraceFrom - Right.BraceFrom).Dot(Step) > 0.;
}

void FWightMotion::BeginRise(const FTransform& Base)
{
	// Rebase the free pelvis before moving the actor's footprint. This
	// preserves the whole visible hierarchy at the last simulated pose.
	Transition = Mesh->BoneSpaceTransforms;
	const FTransform OldMesh = Mesh->GetComponentTransform();
	const FTransform Parent = Parents[Hips] == INDEX_NONE ? OldMesh : Mesh->GetBoneTransform(Parents[Hips]);
	const FTransform NewParent = Parent.GetRelativeTransform(OldMesh) * MeshToFeet * Base;
	Transition[Hips] = Mesh->GetBoneTransform(Hips).GetRelativeTransform(NewParent);
	Impacts.Reset();
	HasBase = false;
	Playing = EWightMove::Idle;
	RiseTime = BlendTime = 0.f;
}

void FWightMotion::Pose(EWightMove Move, float Seconds, float Dt, const FTransform& Base)
{
	UPoseableMeshComponent* Body = Mesh.Get();
	if (!Body || Move == EWightMove::Count || Body->BoneSpaceTransforms.Num() != Rest.Num()) { return; }
	Body->SetWorldTransform(MeshToFeet * Base);
	auto& Local = Body->BoneSpaceTransforms;
	const bool Moving = IsStride(Move);
	Landing = NAME_None;
	if (Move != EWightMove::Flinch) { bBracing = false; }
	if (Rising()) { RiseTime += Dt; }
	if (Moving)
	{
		const FVector Delta = HasBase ? Base.GetLocation() - PreviousBase.GetLocation() : FVector::ZeroVector;
		const FVector Velocity = Dt > 0.f ? Base.InverseTransformVectorNoScale(Delta) / Dt : FVector::ZeroVector;
		if (!IsStride(Playing))
		{
			const bool LeadLeft = Velocity.Y < -FMath::Abs(Velocity.X) || Velocity.X < 0.;
			Phase = LeadLeft ? .22 : .72;
		}
		Stride(Velocity, Dt);
	}
	if (Move != Playing && !(Moving && IsStride(Playing)))
	{
		// Never feed the previous frame's physical offsets back into a crossfade.
		Transition = Authored.Num() == Local.Num() ? Authored : Local;
		BlendTime = Playing == EWightMove::Count ? 1.f : 0.f;
	}
	Playing = Move;
	const float Fade = Rising() ? .39f : Move == EWightMove::Finish ? .31f :
		Move == EWightMove::Flinch ? .063f : Move == EWightMove::Block ? .12f : .16f;
	BlendTime = FMath::Min(1.f, BlendTime + Dt / Fade);
	const float Blend = FMath::SmoothStep(0.f, 1.f, BlendTime);
	const bool Loop = Move == EWightMove::Idle || Moving || Move == EWightMove::Block;
	const float End = Duration(Move);
	const float Time = Loop ? FMath::Fmod(FMath::Max(0.f, Seconds), End) : FMath::Clamp(Seconds, 0.f, End);
	// A reversed walk starts at toe-off so both feet keep their own contact beat.
	const double WalkPhase = Backwards ? FMath::Frac(1.56 - Phase) : Phase;
	const EWightMove Side = ToLeft ? EWightMove::StrafeLeft : EWightMove::StrafeRight;
	for (int32 I = 0; I < Rest.Num(); ++I)
	{
		FTransform Target = Moving ? SampleBone(EWightMove::Walk, WalkPhase * Duration(EWightMove::Walk), I) :
			SampleBone(Move, Time, I);
		if (Rising())
		{
			// Reuse the heel plant and folded knees from the Blender fall.
			// Curl the shoulders up first, draw the heels in, then raise
			// the pelvis over the feet before opening back to guard.
			const bool Leg = I == Hips || I == Left.Thigh || I == Left.Shin || I == Left.Foot ||
				I == Right.Thigh || I == Right.Shin || I == Right.Foot;
			// Sample the pelvis and both leg chains at the same time so the
			// planted foot height survives the sharp change in hip pitch.
			const float Start = Leg ? .38f : .11f;
			const float Lift = FMath::SmoothStep(Start, Start + .68f, RiseTime);
			FTransform Fold = SampleBone(EWightMove::Death, 1.06 - .55 * Lift, I);
			if (I == Waist || I == Chest || I == Throat || I == Nape || I == Head)
			{
				Fold.BlendWith(SampleBone(EWightMove::Stagger, .64, I), Lift);
			}
			Target.BlendWith(Fold, 1.f - FMath::SmoothStep(.99f, 1.58f, RiseTime));
		}
		if (Moving)
		{
			if (RunWeight > 0.f) { Target.BlendWith(SampleBone(EWightMove::Run, Phase * Duration(EWightMove::Run), I), RunWeight); }
			if (SideWeight > 0.f) { Target.BlendWith(SampleBone(Side, Phase * Duration(Side), I), SideWeight); }
			if (MovingWeight < 1.f) { Target.BlendWith(Clips[int32(EWightMove::Idle)][I], 1.f - MovingWeight); }
		}
		if (Move == EWightMove::Flinch && !Impacts.IsEmpty())
		{
			// Let the incoming cut supply the dominant direction of the recoil.
			const FTransform Reaction = Target;
			Target.Blend(Clips[int32(EWightMove::Idle)][I], Reaction, .36f);
		}
		Local[I].Blend(Transition[I], Target, Blend);
	}
	Authored = Local;
	const bool Reset = !HasBase || Dt <= 0.f ||
		FVector::DistSquared(Base.GetLocation(), PreviousBase.GetLocation()) > FMath::Square(85.);
	Respond(Base, Dt, Time, Reset);
	CoilNeck(Dt, Time);
	SwingAttachments(Base, Dt, Time, Reset);
	Body->RefreshBoneTransforms();
	if (RiseTime >= 1.58f) { RiseTime = -1.f; }
}

void FWightMotion::Hit(FName Bone, const FVector& WorldPoint, const FVector& WorldDirection, float AppliedDamage, float Strength)
{
	if (!Mesh.IsValid()) { return; }
	int32 Index = Mesh->GetBoneIndex(Bone);
	// Keep limb-specific recoil when a hit lands on its hinged armour.
	for (int32 I = Swings.Num() - 1; I >= 0; --I)
	{
		if (Index != INDEX_NONE && Swings[I].Joint == Index) { Index = Parents[Index]; }
	}
	// The initial flinch decays, but the damaged limb still carries less weight.
	const double Injury = FMath::Clamp((AppliedDamage - 8.) / 42., 0., 1.);
	for (FSide* Side : {&Left, &Right})
	{
		if (Index == Side->Arm || Index == Side->Elbow || Index == Side->Wrist || Index == Side->Hand)
		{
			Side->ArmInjury = FMath::Min(1., Side->ArmInjury + Injury);
		}
		if (Index == Side->Thigh || Index == Side->Shin || Index == Side->Foot)
		{
			Side->LegInjury = FMath::Min(1., Side->LegInjury + Injury);
		}
	}
	if (Impacts.Num() == 3) { Impacts.RemoveAt(0); }
	const bool High = Index == Head || Index == Jaw || (Index != INDEX_NONE &&
		(Parents[Index] == Head || Mesh->GetBoneName(Index).ToString().StartsWith(TEXT("Neck"))));
	// A thrust into the left and right sides of the same breastplate should
	// turn the ribs in opposite directions. The hit point is in world space.
	const FVector Direction = WorldDirection.GetSafeNormal();
	const FVector Lever = WorldPoint - Point(TEXT("Chest"));
	const double Twist = FMath::Clamp(Lever.Cross(Direction).Z / 24., -1., 1.);
	Impacts.Add(FImpact{Index, Direction, .38 + .90 * Strength, Twist, 0., High});
}

void FWightMotion::Place(int32 Joint)
{
	const int32 P = Parents[Joint];
	Mesh->BoneSpaceTransforms[Joint] = Joints[Joint].GetRelativeTransform(P == INDEX_NONE ? MeshToFeet : Joints[P]);
}

void FWightMotion::Respond(const FTransform& Base, float Dt, float Time, bool Reset)
{
	const bool Falling = Playing == EWightMove::Finish || Playing == EWightMove::Death;
	const bool Attacking = Playing == EWightMove::Chop || Playing == EWightMove::Slash || Playing == EWightMove::Stab ||
		Playing == EWightMove::Feint || Playing == EWightMove::DoubleCut;
	// Fade out before authored weapon or execution contacts. Neither actor's
	// transform is edited here. All offsets are relative to the current stance.
	const double Weight = Falling || Attacking ? 1. - FMath::SmoothStep(0.f, .16f, Time) : 1.;
	if (Reset)
	{
		PreviousBase = Base;
		Momentum = FVector::ZeroVector;
		Turn = Left.Floor = Right.Floor = 0.;
		Left.Planted = Right.Planted = false;
		HasBase = true;
	}
	const double Step = FMath::Max(.001, double(Dt));
	const FVector Speed = ((Base.GetLocation()-PreviousBase.GetLocation()) / Step).GetClampedToMaxSize(430.);
	const double Spin = FMath::FindDeltaAngleDegrees(PreviousBase.Rotator().Yaw, Base.Rotator().Yaw) / Step;
	PreviousBase = Base;
	const double Alpha = 1. - FMath::Exp(-10. * Step);
	Momentum += (Speed - Momentum) * Alpha;
	Turn += (FMath::Clamp(Spin / 220., -1., 1.) - Turn) * Alpha;
	const FVector Lag = Base.InverseTransformVectorNoScale(Momentum - Speed).GetClampedToMaxSize(370.) / 370.;
	for (auto& Impact : Impacts) { Impact.Age += Dt; }
	Impacts.RemoveAll([](const FImpact& Contact) { return Contact.Age > .92; });
	// The loose parts still need their mount positions during the execution.
	Joints = Authored;
	for (int32 I = 0; I < Joints.Num(); ++I)
	{
		Joints[I] *= Parents[I] == INDEX_NONE ? MeshToFeet : Joints[Parents[I]];
	}
	if (Falling && Weight == 0.) { return; }

	TArray<FRotator, TInlineAllocator<52>> Bend;
	Bend.Init(FRotator::ZeroRotator, Rest.Num());
	FVector Shift = Lag * 3.;
	Bend[Waist] = FRotator(-4.*Lag.X, -2.*Turn, 3.*Lag.Y);
	Bend[Chest] = FRotator(-3.*Lag.X, -4.*Turn, 4.*Lag.Y);
	Bend[Throat] = FRotator(5.*Lag.X, -5.*Turn, -6.*Lag.Y);
	Bend[Nape] = FRotator(3.*Lag.X, -3.*Turn, -3.*Lag.Y);
	Bend[Head] = FRotator(-3.*Lag.X, 7.*Turn, 2.*Lag.Y);
	Bend[Jaw].Pitch = -2.*Lag.Z;
	Bend[Apron] = FRotator(16.*Lag.X, -9.*Turn, -9.*Lag.Y);
	// Drive the ribs into a push-off, then let the hips catch the mass under
	// bent knees on braking. The weapon and loose panels still trail the body.
	const FVector Drive = FVector(-Lag.X, -Lag.Y, 0.).GetClampedToMaxSize(.22) / .22;
	Shift += FVector(2.5*Drive.X, 3.*Drive.Y, -4.5*Drive.Size2D());
	Bend[Hips] = FRotator(-2.*Drive.X, 0., 2.*Drive.Y);
	Bend[Waist] += FRotator(-6.*Drive.X, 0., 4.*Drive.Y);
	Bend[Chest] += FRotator(-3.*Drive.X, 0., 2.*Drive.Y);
	Bend[Throat] += FRotator(5.*Drive.X, 0., -5.*Drive.Y);
	Bend[Head] += FRotator(4.*Drive.X, 0., -2.*Drive.Y);
	for (FSide* Side : {&Left, &Right})
	{
		const double Sign = Side == &Right ? 1. : -1.;
		Bend[Side->Cloth] = FRotator(11.*Lag.X + 5.*Sign*Turn, -10.*Turn, -13.*Lag.Y);
		const double Loose = Side == &Right ? 1. : .34;
		Bend[Side->Arm] = FRotator(9.*Lag.X, -6.*Turn, -9.*Lag.Y) * Loose;
		Bend[Side->Elbow] = FRotator(4.*Lag.X, -4.*Turn, -5.*Lag.Y) * Loose;
		Bend[Side->Wrist] = FRotator(-3.*Lag.X, -7.*Turn, -6.*Lag.Y) * Loose;
		Bend[Side->Hand] = FRotator(4.*Lag.X, 4.*Turn, -7.*Lag.Y) * Loose;
		const double Strain = FMath::SmoothStep(0.f, .22f, Time);
		const double Limp = Side->LegInjury * Strain;
		Shift += FVector(0., -3.5*Sign, -3.2) * Limp;
		Bend[Hips].Roll += 5.*Sign*Limp;
		Bend[Side->Arm].Pitch -= 12.*Side->ArmInjury*Strain;
		Bend[Side->Elbow].Pitch += 17.*Side->ArmInjury*Strain;
		Bend[Side->Wrist].Roll += 9.*Sign*Side->ArmInjury*Strain;
	}

	double LeftKnee = 0., RightKnee = 0.;
	FRotator MaskFlinch = FRotator::ZeroRotator;
	for (const auto& Contact : Impacts)
	{
		const int32 Bone = Contact.Joint;
		const FVector Dir = Base.InverseTransformVectorNoScale(Contact.Direction);
		// Closed-form damped springs keep the same time to peak at different
		// frame rates. The ribs, jaw and loose strips each trail the struck part.
		const auto Pulse = [&](double Delay, double Damping, double Frequency)
		{
			const double T = FMath::Max(0., Contact.Age - Delay);
			return Contact.Strength * 1.9 * FMath::Exp(-Damping*T) * FMath::Sin(Frequency*T);
		};
		const double Strike = Pulse(0., 10., 19.);
		const double Push = Pulse(.022, 7., 13.);
		const double Buckle = FMath::Max(0., Pulse(.012, 5.6, 9.5));
		const double Echo = Pulse(.065, 6., 14.);
		if (Bone == SwordIndex)
		{
			// Catch the bind at the sword wrist before the shoulder takes its weight.
			Bend[Left.Wrist] += FRotator(6.*Dir.Z, 7.*Dir.Y, 5.*Contact.Twist) * Strike;
			Bend[Left.Elbow] += FRotator(8., 4.*Dir.Y, -3.*Dir.Y) * Push;
			Bend[Left.Arm] += FRotator(-4., 3.*Contact.Twist, 3.) * Echo;
			Bend[Chest].Yaw += 3.*Contact.Twist * Push;
			continue;
		}
		if (Attacking)
		{
			// During a committed swing, leave the weapon path intact but let the mask react.
			MaskFlinch += FRotator(4.+2.*Dir.Z, 6.*Dir.Y, 3.*Dir.Y) * (Contact.High ? Strike : .6 * Push);
		}
		const bool Low = Bone == Left.Thigh || Bone == Right.Thigh || Bone == Left.Shin || Bone == Right.Shin;
		double Away = FMath::Clamp(Dir.Y, -1., 1.);
		for (FSide* Side : {&Left, &Right})
		{
			const double SidePush = Side == &Left ? 1. : -1.;
			if (Bone == Side->Thigh || Bone == Side->Shin)
			{
				Away = .91*SidePush + .19*Dir.Y;
				double& Knee = Side == &Left ? LeftKnee : RightKnee;
				Knee += SidePush * (Bone == Side->Shin ? .83 : .54) * Strike;
				Bend[Side->Cloth].Roll -= 26.*SidePush*Echo;
				Bend[Side->Arm].Roll += 13.*SidePush*Echo;
			}
			if (Bone == Side->Arm || Bone == Side->Elbow || Bone == Side->Wrist || Bone == Side->Hand)
			{
				const double Distal = Bone == Side->Arm ? .48 : 1.;
				Away = .62*SidePush + .42*Dir.Y;
				Bend[Side->Arm] += FRotator(-18., 10.*SidePush, 13.*SidePush) * Strike;
				Bend[Side->Elbow] += FRotator(29., 14.*SidePush, -8.*Dir.Y) * (Push*Distal);
				Bend[Side->Wrist] += FRotator(11.*Dir.Z, -17.*SidePush, 19.*SidePush) * (Strike*Distal);
				Bend[Side->Hand].Pitch -= 17.*Echo*Distal;
			}
		}
		Shift += FVector(-5.+4.*Dir.X, (Low ? 16. : 7.)*Away, 2.*Dir.Z) * Push;
		Shift.Z -= (Low ? 18. : 3.) * Buckle;
		Bend[Hips] += FRotator(2., -9.*Away, (Low ? -14. : 3.)*Away) * Buckle;
		Bend[Waist] += FRotator(4.-5.*Dir.X, 8.*Away + 3.*Contact.Twist, 9.*Away) * Push;
		Bend[Chest] += FRotator(6.+4.*Dir.Z, 8.*Away + 7.*Contact.Twist, 10.*Away) * (Low ? Echo : Strike);
		Bend[Throat] += FRotator(9., 10.*Away, -8.*Away) * (Contact.High ? Strike : Echo);
		Bend[Nape] += FRotator(-8., -16.*Away, 11.*Away) * Echo;
		Bend[Head] += FRotator(16.+7.*Dir.Z, 23.*Dir.Y, 16.*Dir.Y) * (Contact.High ? Strike : .5*Echo);
		Bend[Jaw].Pitch -= 10.*Echo;
		Bend[Apron].Roll -= 17.*Away*Echo;
	}

	FTransform L = Joints[Left.Foot], R = Joints[Right.Foot];
	if (Rising())
	{
		const double Plant = FMath::SmoothStep(0.f, .32f, RiseTime);
		for (FTransform* Boot : {&L, &R})
		{
			FVector Ankle = Boot->GetLocation();
			Ankle.Z = FMath::Lerp(Ankle.Z, FMath::Clamp(Ankle.Z, 9., 12.), Plant);
			Boot->SetLocation(Ankle);
		}
	}
	if (bBracing && Time < .49f)
	{
		// The leading boot catches the body. The other remains planted in
		// world space until the first one has taken the weight.
		const auto Catch = [&](FSide& Side, FTransform& Boot, bool First)
		{
			const double Start = First ? .01 : .23;
			const double T = FMath::SmoothStep(Start, Start + .24, double(Time));
			if (T >= 1.) { return; }
			Side.Planted = false;
			FVector Local = FMath::Lerp(Base.InverseTransformPosition(Side.BraceFrom), Boot.GetLocation(), T);
			Local.Z = Boot.GetTranslation().Z + (First ? 6. : 4.) * FMath::Sin(UE_DOUBLE_PI * T);
			Boot.SetLocation(Local);
		};
		Catch(Left, L, bLeftFirst);
		Catch(Right, R, !bLeftFirst);
	}
	const FVector LK = Joints[Left.Shin].GetLocation(), RK = Joints[Right.Shin].GetLocation();
	for (int32 I = 0; I < Joints.Num(); ++I)
	{
		const FTransform& Parent = Parents[I] == INDEX_NONE ? MeshToFeet : Joints[Parents[I]];
		Joints[I] = Authored[I] * Parent;
		if (I == Hips) { Joints[I].AddToTranslation(Shift.GetClampedToMaxSize(30.) * Weight); }
		FRotator Offset = Bend[I] * Weight;
		if (I == Head) { Offset += MaskFlinch * (1. - Weight); }
		if (I != Hips && Offset.IsNearlyZero()) { continue; }
		Joints[I].SetRotation(Offset.Quaternion() * Joints[I].GetRotation());
		Place(I);
	}
	const double SupportWeight = Falling ? Weight : 1.;
	Support(Left, Base, L, LK, LeftKnee*Weight, SupportWeight, Dt);
	Support(Right, Base, R, RK, RightKnee*Weight, SupportWeight, Dt);
}

void FWightMotion::CoilNeck(float Dt, float Time)
{
	// One continuous travelling bend, independent of clip loops and crossfades.
	// Use absolute segment angles so the four bends never add up at the mask.
	const double Speed = Momentum.Size2D() / RunSpeed;
	NeckPhase += Dt * (3.85 + 1.7*Speed + .65*FMath::Sin(BreezeTime*1.81));
	double Strength = 1.;
	if (Rising()) { Strength = FMath::SmoothStep(.50f, 1.15f, RiseTime); }
	if (Playing == EWightMove::Finish)
	{
		Strength -= .92*FMath::SmoothStep(.48, 1.50, double(Time));
		Strength *= 1. - FMath::SmoothStep(3.10, 3.54, double(Time));
	}
	const int32 Chain[] = {Throat, Parents[Nape], Nape, Parents[Head], Head};
	const FVector Start = Joints[Head].GetLocation();
	for (int32 I = 0; I < UE_ARRAY_COUNT(Chain); ++I)
	{
		const int32 Bone = Chain[I];
		FTransform& Joint = Joints[Bone];
		const FTransform& Parent = Joints[Parents[Bone]];
		const double PhaseAtJoint = NeckPhase - 1.19*I;
		const double Side = FMath::Sin(PhaseAtJoint) + .16*FMath::Sin(2.13*PhaseAtJoint);
		const double Reach = FMath::Cos(PhaseAtJoint + .45*FMath::Sin(BreezeTime*1.37));
		const FRotator Wave = Bone == Head ? FRotator(1.5*Reach, -2.*Side, 3.*Side) :
			FRotator(7.*Reach, 8.*Reach, 13.*Side + 3.*FMath::Sin(BreezeTime*2.2));
		Joint.SetLocation(Parent.TransformPosition(Mesh->BoneSpaceTransforms[Bone].GetLocation()));
		Joint.SetRotation(((Wave*Strength).Quaternion() * Joint.GetRotation()).GetNormalized());
		Place(Bone);
	}
	if (RecordSwing)
	{
		PeakHeadTravel = FMath::Max(PeakHeadTravel, FVector::Distance(Start, Joints[Head].GetLocation()));
	}
}

void FWightMotion::SwingAttachments(const FTransform& Base, float Dt, float Time, bool Reset)
{
	BreezeTime += Dt;
	const double Follow = 1. - FMath::Exp(-12.*Dt);
	const double Weight = Playing == EWightMove::Finish ? 1. - FMath::SmoothStep(3.15f, 3.54f, Time) : 1.;
	for (int32 I = 0; I < Swings.Num(); ++I)
	{
		FSwing& S = Swings[I];
		const int32 Bone = S.Joint;
		if (Bone == INDEX_NONE) { continue; }
		const FAttachment& Part = Attachments[I];
		// Sample a point below the pivot before its own swing. A rotating
		// shoulder drives the plate even when the shoulder centre stands still.
		FTransform& Pose = Joints[Bone];
		Pose = Authored[Bone] * Joints[Parents[Bone]];
		const FQuat BindToWorld = Base.GetRotation() * Pose.GetRotation() * Rest[Bone].GetRotation().Inverse();
		const FVector TipWorld = Base.TransformPosition(Pose.GetLocation()) - BindToWorld.GetAxisZ()*Part.ReachCm;
		const FVector Travel = TipWorld - S.Previous;
		S.Previous = TipWorld;
		if (Reset || Travel.SizeSquared() > FMath::Square(85.))
		{
			S.Velocity = S.Angle = S.Rate = FVector::ZeroVector;
			continue;
		}
		const FVector Speed = (Travel / Dt).GetClampedToMaxSize(750.);
		const FVector Lag = S.Velocity - Speed;
		S.Velocity -= Lag * Follow;
		// Estimate the acceleration over the velocity filter's time scale.
		// Gravity biases a tilted mount back towards vertical.
		FVector Load = Lag * 12. + FVector(0,0,-980.);
		if (Part.Fabric)
		{
			const double PhaseAtTip = BreezeTime*4.2 - TipWorld.Dot(FVector(.026,.017,.031));
			const FVector Wind(34. + 24.*FMath::Sin(PhaseAtTip), 45.*FMath::Sin(1.7*PhaseAtTip + I), 0.);
			Load += (Wind - S.Velocity) * 3.6;
		}
		const double Gain = Part.Fabric ? .009 : .0035;
		const auto Limit = [&](FVector Value)
		{
			return FVector(FMath::Clamp(Value.X, Part.Forward.X, Part.Forward.Y),
				FMath::Clamp(Value.Y, Part.Right.X, Part.Right.Y), 0.);
		};
		const FVector Target = Limit(BindToWorld.UnrotateVector(Load)*Gain);
		FMath::SpringDamper(S.Angle, S.Rate, Target, FVector::ZeroVector, Dt, Part.Hz, Part.Fabric ? .58f : .39f);
		const FVector Bounded = Limit(S.Angle);
		if (Bounded.X != S.Angle.X) { S.Rate.X = 0.; }
		if (Bounded.Y != S.Angle.Y) { S.Rate.Y = 0.; }
		S.Angle = Bounded;
		const FVector Axis = FVector::DownVector.Cross(S.Angle) * FMath::DegreesToRadians(Weight);
		const FQuat Swing = FQuat::MakeFromRotationVector(Axis);
		const FQuat Bind = Rest[Bone].GetRotation();
		Pose.SetRotation((Pose.GetRotation() * Bind.Inverse() * Swing * Bind).GetNormalized());
		Place(Bone);
		if (RecordSwing) { S.Peak = FMath::Max(S.Peak, Weight * S.Angle.Size()); }
	}
	if (RecordSwing && (Playing == EWightMove::Finish || BreezeTime >= 20.))
	{
		FString Peaks;
		for (int32 I = 0; I < Swings.Num(); ++I)
		{
			Peaks += FString::Printf(TEXT(" %s=%.1f"), Attachments[I].Bone, Swings[I].Peak);
		}
		UE_LOG(LogTemp, Display, TEXT("WightReview peak swing (degrees):%s, neck displacement %.1f cm"), *Peaks, PeakHeadTravel);
		RecordSwing = false;
	}
}

void FWightMotion::Support(FSide& Side, const FTransform& Base, const FTransform& Ankle,
	const FVector& Knee, double Deflection, double Weight, double Dt)
{
	const bool Moving = IsStride(Playing);
	const double FootPhase = FMath::Frac(Phase + (&Side == &Left ? .5 : 0.));
	const FVector Foot = Ankle.GetLocation();
	const FVector Sole = Base.TransformPosition(FVector(Foot.X, Foot.Y, 0.));
	const bool Loaded = (!Moving || FootPhase <= Stance) && Foot.Z < 13. && BlendTime > .72f;
	if (!Loaded) { Side.Planted = false; }
	if (Side.Planted)
	{
		// Let the boot pivot on long turns rather than popping to a fresh anchor.
		const double Slip = FMath::SmoothStep(7., 19., FVector::Dist2D(Sole, Side.Contact));
		Side.Contact = FMath::Lerp(Side.Contact, Sole, Slip*(1.-FMath::Exp(-18.*Dt)));
	}
	if (Loaded && !Side.Planted)
	{
		Side.Contact = Sole;
		Side.Planted = true;
	}
	const double Plant = Moving ? FMath::SmoothStep(0., .07, Stance-FootPhase) : 1.;
	const FVector Sample = Side.Planted ? FMath::Lerp(Sole, Side.Contact, Plant*Weight) : Sole;
	const FVector Up(0,0,24);
	FHitResult FloorHit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WightFoot), false, Mesh->GetOwner());
	const bool Ground = Mesh->GetWorld()->LineTraceSingleByChannel(FloorHit, Sample+Up, Sample-Up,
		ECC_Visibility, Params) && FloorHit.ImpactNormal.Z > .65;
	const double Height = Ground ? FMath::Clamp(FloorHit.ImpactPoint.Z-Base.GetLocation().Z, -14., 14.) : 0.;
	const double Blend = 1. - FMath::Exp(-27.*Dt);
	const FVector Normal = Ground ? Base.InverseTransformVectorNoScale(FloorHit.ImpactNormal) : FVector::UpVector;
	Side.Floor += (Height - Side.Floor)*Blend;
	Side.Normal = FMath::Lerp(Side.Normal, Normal, Blend).GetSafeNormal();

	// Fold around the performed knee plane. Both boot pivots stay on the
	// ground during a leg hit, but only the struck knee changes its pole.
	FTransform& Hip = Joints[Side.Thigh];
	FTransform& Shin = Joints[Side.Shin];
	const FVector A = Hip.GetLocation();
	const FVector Upper = Shin.GetLocation()-A;
	const FVector Lower = Joints[Side.Foot].GetLocation()-Shin.GetLocation();
	const double U = Upper.Size(), V = Lower.Size();
	FVector Goal = Base.InverseTransformPosition(Sample);
	Goal.Z = Foot.Z + Side.Floor*Weight;
	const FVector Axis = (Goal-A).GetSafeNormal();
	const double Span = FMath::Clamp((Goal-A).Size(), FMath::Abs(U-V)+.1, U+V-.1);
	const double Along = (U*U - V*V + Span*Span)/(2.*Span);
	const FVector Pole = Knee-A + FVector(0., Deflection*31., 0.);
	const FVector Plane = FVector::VectorPlaneProject(Pole, Axis).GetSafeNormal();
	const FVector Pivot = A + Axis*Along + Plane*FMath::Sqrt(FMath::Max(0., U*U-Along*Along));
	Hip.SetRotation(FQuat::FindBetweenVectors(Upper, Pivot-A)*Hip.GetRotation());
	Place(Side.Thigh);
	Shin.SetRotation(FQuat::FindBetweenVectors(Lower, A+Axis*Span-Pivot)*Shin.GetRotation());
	Shin.SetLocation(Pivot);
	Place(Side.Shin);
	FTransform& Boot = Joints[Side.Foot];
	Boot.SetLocation(A+Axis*Span);
	const double Flat = 1.-FMath::SmoothStep(11.,24.,Foot.Z);
	const FVector Slope = FMath::Lerp(FVector::UpVector, Side.Normal, Flat*Weight).GetSafeNormal();
	Boot.SetRotation(FQuat::FindBetweenNormals(FVector::UpVector, Slope)*Ankle.GetRotation());
	Place(Side.Foot);
}

FVector FWightMotion::Point(FName Bone) const
{
	return Mesh.IsValid() ? Mesh->GetBoneLocation(Bone, EBoneSpaces::WorldSpace) : FVector::ZeroVector;
}

FVector FWightMotion::Tip(FName Bone, FVector BindOffset) const
{
	const int32 Index = Mesh.IsValid() ? Mesh->GetBoneIndex(Bone) : INDEX_NONE;
	if (Index == INDEX_NONE) { return FVector::ZeroVector; }
	return Mesh->GetBoneTransform(Index).TransformPosition(Rest[Index].InverseTransformVector(BindOffset));
}

FVector FWightMotion::BladeTip() const
{
	return Tip(TEXT("Blade"), BladeOffset);
}

FVector FWightMotion::BladeGuard() const
{
	return FMath::Lerp(Point(TEXT("Blade")), BladeTip(), GuardFraction);
}

void FWightMotion::StrikeBlade(double Frame, FVector& Guard, FVector& TipPosition) const
{
	// Attack windows begin after the stance blend and upper-body offsets have
	// faded. Resolve only the weapon chain, leaving the rendered pose untouched.
	const double At = Frame / MotionHz;
	FTransform Blade = SampleBone(Playing, At, SwordIndex);
	for (int32 Bone = Parents[SwordIndex]; Bone != INDEX_NONE; Bone = Parents[Bone])
	{
		Blade *= SampleBone(Playing, At, Bone);
	}
	Blade *= MeshToFeet * PreviousBase;
	TipPosition = Blade.TransformPosition(Rest[SwordIndex].InverseTransformVector(BladeOffset));
	Guard = FMath::Lerp(Blade.GetLocation(), TipPosition, GuardFraction);
}
