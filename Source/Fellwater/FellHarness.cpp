#include "FellHarness.h"

#include "CollisionQueryParams.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FellLeafContact.h"
#include "FellJump.h"
#include "Fellwater.h"
#include "FellSoundscape.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"

namespace
{
	// Keep the cuirass behind the eyes. The shoulder line determines the FBX yaw.
	constexpr double TorsoSetback = 23.0;
	constexpr double HipHeight = 104.5;
	constexpr double ShoulderToHip = 53.4;
	constexpr double SoleClearance = 0.6;
	// The rolled rim of SM_Grip is bevelled six degrees in the palm frame.
	constexpr double CuffBevel = 6.1;
}

// The wrist ends inside the rim, with enough overlap for a bent elbow.
const FVector FFellHarness::Cuff(-9.4, 3.8, -.9);

void FFellHarness::Initialize(UPoseableMeshComponent& Body, AFellLeafContact* Contact, bool bFirstPerson)
{
	Mesh.Reset();
	GroundContact = Contact;
	bDuel = !bFirstPerson;
	Feet = {};
	if (!Body.GetSkinnedAsset()) { return; }
	const FReferenceSkeleton& Skeleton = Body.GetSkinnedAsset()->GetRefSkeleton();
	bool bComplete = true;
	const auto Bone = [&](FName Name)
	{
		const int32 Index = Skeleton.FindBoneIndex(Name);
		if (Index == INDEX_NONE)
		{
			UE_LOG(LogTemp, Error, TEXT("Harness is missing bone %s"), *Name.ToString());
			bComplete = false;
		}
		return Index;
	};

	Hips = Bone(TEXT("Hips"));
	Lumbar = Bone(TEXT("Spine02"));
	Chest = Bone(TEXT("Spine01"));
	UpperChest = Bone(TEXT("Spine"));
	const int32 Head = Bone(TEXT("Head"));
	for (int32 I = 0; I < 2; ++I)
	{
		const FString Prefix = I == 0 ? TEXT("Right") : TEXT("Left");
		const auto Joint = [&](const TCHAR* Name) { return Bone(FName(*(Prefix + Name))); };
		Sides[I].Shoulder = Joint(TEXT("Shoulder"));
		Sides[I].Arm = { Joint(TEXT("Arm")), Joint(TEXT("ForeArm")), Joint(TEXT("Hand")) };
		Sides[I].Leg = { Joint(TEXT("UpLeg")), Joint(TEXT("Leg")), Joint(TEXT("Foot")) };
	}
	if (!bComplete) { return; }

	Rest = Skeleton.GetRefBonePose();
	Parents.SetNum(Rest.Num());
	for (int32 I = 0; I < Rest.Num(); ++I)
	{
		Parents[I] = Skeleton.GetParentIndex(I);
		if (Parents[I] != INDEX_NONE) { Rest[I] *= Rest[Parents[I]]; }
	}
	const FVector Right = Rest[Sides[0].Arm.Upper].GetLocation();
	const FVector Left = Rest[Sides[1].Arm.Upper].GetLocation();
	const double Height = (Right.Z + Left.Z - Rest[Sides[0].Leg.Upper].GetLocation().Z
		- Rest[Sides[1].Leg.Upper].GetLocation().Z) * 0.5;
	if (!ensure(Height > UE_SMALL_NUMBER)) { return; }
	const FRotator Facing(0, 90.0 - (Right - Left).Rotation().Yaw, 0);
	const double Scale = ShoulderToHip / Height;
	const FVector Offset = FVector(-TorsoSetback, 0, HipHeight) - Facing.RotateVector(Rest[Hips].GetLocation() * Scale);
	MeshToBase = FTransform(Facing, Offset, FVector(Scale));
	for (FTransform& Joint : Rest) { Joint *= MeshToBase; }
	// The first-person harness ends at the gorget. The original helmet
	// completes the silhouette without drawing the visor over the camera.
	auto* Helmet = NewObject<UStaticMeshComponent>(Body.GetOwner(), TEXT("Helm shadow"));
	Helmet->SetupAttachment(&Body, TEXT("Head"));
	Helmet->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Dale/Knight/SM_HelmShadow.SM_HelmShadow")));
	Helmet->SetRelativeRotation(Rest[Head].GetRotation().Inverse() * MeshToBase.GetRotation());
	bool SeatHelmet = !bFirstPerson;
#if !UE_BUILD_SHIPPING
	SeatHelmet |= FParse::Param(FCommandLine::Get(),TEXT("KitArms"));
#endif
	if (SeatHelmet)
	{
		// The shadow-only asset includes the lower rim of the bevor. Seat it
		// under the opening of the cuirass, including when the head turns.
		Helmet->SetRelativeLocation(Rest[Head].InverseTransformVector(FVector(0,0,-6.8)));
	}
	Helmet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Helmet->SetGenerateOverlapEvents(false);
	Helmet->SetCanEverAffectNavigation(false);
	Helmet->SetCastShadow(true);
	Helmet->SetCastHiddenShadow(true);
	Helmet->SetHiddenInGame(bFirstPerson);
	Helmet->RegisterComponent();
	// The inner garment shares the harness bind pose, including the clavicles
	// and thigh roots. Follow the solved joints through falls and recovery.
	auto* Coat = NewObject<USkeletalMeshComponent>(Body.GetOwner(), TEXT("Arming coat"));
	Coat->SetupAttachment(&Body);
	Coat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Coat->SetGenerateOverlapEvents(false);
	Coat->SetCanEverAffectNavigation(false);
	Coat->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Dale/Knight/SK_ArmingCoat.SK_ArmingCoat")));
	Coat->SetLeaderPoseComponent(&Body);
	Coat->RegisterComponent();
	Joints = Rest;
	Mesh = &Body;
	UE_LOG(LogTemp, Display, TEXT("Harness: %d bones, yaw %.1f, scale %.4f, hip to shoulder %.1f cm"),
		Rest.Num(), Facing.Yaw, Scale, Height * Scale);
}

FTransform FFellHarness::BeltFrame() const
{
	// The belt was fitted 5.5 cm above the hip joint, in the walker's axes.
	if (!Mesh.IsValid()) { return FTransform(FVector(-TorsoSetback, 0., HipHeight + 5.5)); }
	const FQuat Turn = Joints[Hips].GetRotation() * Rest[Hips].GetRotation().Inverse();
	return FTransform(Turn, Joints[Hips].GetLocation() + Turn.RotateVector(FVector(0., 0., 5.5)));
}

void FFellHarness::Place(int32 Index, const FTransform& Transform)
{
	Joints[Index] = Transform;
	const FTransform& Parent = Parents[Index] == INDEX_NONE ? MeshToBase : Joints[Parents[Index]];
	Mesh->BoneSpaceTransforms[Index] = Transform.GetRelativeTransform(Parent);
}

// Let the wrap turn through both palms together as the point passes
// the left shoulder. Keep the edge and the two grip centres fixed.
FTransform FFellHarness::TurnWrap(FTransform Grip, const FTransform& Base, bool bTurning, double Dt, double& PalmTurn)
{
	double Roll = 0.;
	if (bTurning)
	{
		const double Across = Grip.GetUnitAxis(EAxis::Y).Dot(Base.GetUnitAxis(EAxis::X));
		const double LeftReach = -Grip.GetUnitAxis(EAxis::Z).Dot(Base.GetUnitAxis(EAxis::Y));
		Roll = 2.53*FMath::SmoothStep(.12,.96,Across)*FMath::SmoothStep(.14,.8,LeftReach);
	}
	PalmTurn = FMath::FInterpConstantTo(PalmTurn,Roll,Dt,15.);
	Grip.SetRotation(Grip.GetRotation()*FQuat(FVector::UpVector,PalmTurn));
	return Grip;
}

FTransform FFellHarness::GrippingHand(const FTransform& Grip, const FTransform& Base, bool bLeft)
{
	const double Sign = bLeft ? -1. : 1.;
	const double Wrap = bLeft ? -62. : -103.;
	const FVector Anchor = Grip.TransformPosition(FVector(0, 0, bLeft ? -6.24 : 6.14));
	const FQuat Neutral = Grip.GetRotation() * FRotator(0, Wrap, 0).Quaternion();
	FTransform Hand(Neutral, Anchor, FVector(1, Sign, 1));

	// Estimate the elbow before solving the arm. Using last frame's elbow
	// would make the glove oscillate on a fast change of direction.
	const FVector Shoulder = Base.TransformPosition(FVector(-17, Sign * 22., 145));
	const FVector Reach = Hand.TransformPosition(Cuff) - Shoulder;
	const FVector Axis = Reach.GetSafeNormal();
	const FVector Pole = Base.TransformVectorNoScale(FVector(-.82, Sign, -.95));
	const double Flex = FMath::Sqrt(FMath::Max(0., 1. - Reach.SizeSquared() / FMath::Square(53.)));
	const FVector Forearm = (Axis - FVector::VectorPlaneProject(Pole, Axis) * Flex).GetSafeNormal();
	const FQuat Rim = Neutral * FRotator(0, Sign * CuffBevel, 0).Quaternion();
	const FVector Aim = Rim.UnrotateVector(Forearm);

	// Turn around the centre of the closed fingers. Limit the rake so the
	// hilt stays inside the fist, even as the blade passes through vertical.
	const double Swivel = FMath::RadiansToDegrees(FMath::Atan2(Aim.Y, FMath::Max(.5, Aim.X)));
	const double Pitch = FMath::Clamp(42. * Aim.Z, -19., 19.);
	const FRotator Palm(Pitch, Wrap + FMath::Clamp(Swivel, -28., 28.), 0);
	Hand.SetRotation(Grip.GetRotation() * Palm.Quaternion());
	return Hand;
}

double FFellHarness::ArmSwing(double Phase) const
{
	// The foot is already travelling back at contact. Reverse the swing
	// when backpedalling and shorten it on a lateral step.
	return ArmDrive(Direction,Phase);
}

void FFellHarness::BlendRunningHand(FTransform& Hand, int32 Side, double Phase, double Weight) const
{
	if (Weight <= 0. || !Mesh.IsValid()) { return; }
	const FLimb& Arm = Sides[Side].Arm;
	const FVector Shoulder = Rest[Arm.Upper].GetLocation();
	const FVector Elbow = Rest[Arm.Lower].GetLocation();
	const double Upper = FVector::Dist(Shoulder, Elbow);
	const double Lower = FVector::Dist(Elbow, Rest[Arm.End].GetLocation());
	const double Sign = Side == 0 ? 1. : -1.;
	const double Drive = -Sign * ArmSwing(Phase);

	// Swing the upper arm from the shoulder. Flexion peaks a little later,
	// bringing the hand up to the ribs before the next backswing.
	const double Swing = -16. + 27. * Drive;
	const double Flexion = 88. - 13. * Sign * ArmSwing(Phase - .42);
	const double Spread = Side == 0 ? 8. : -15.; // Pass outside the sword belt.
	const FVector Hinge = Shoulder + FVector(3.5 + 2.6 * Drive, Spread, -HipDrop)
		+ FRotator(Swing - 90., 0., 0.).Vector() * FMath::Sqrt(Upper * Upper - Spread * Spread);
	const FRotator Sleeve(Swing - 90. + Flexion, Side == 0 ? -13. : -4., 0.);
	const FVector Wrist = Hinge + Sleeve.Vector() * Lower;
	const FQuat Palm = Sleeve.Quaternion() * FRotator(0., -Sign * CuffBevel, Sign * 7.).Quaternion();
	FTransform Pose(Palm, Wrist, FVector(1., Sign, 1.));
	Pose.AddToTranslation(-Pose.TransformVector(Cuff));
	Hand.BlendWith(Pose, Weight);
}

void FFellHarness::LimitGrip(FTransform& Goal, const FTransform& Eye, double Turn, double Down)
{
	if (Down <= 0.) { return; }
	// Project the two cuff sockets as a pair before the blade is simulated.
	// The sweep and both hand transforms keep the same rigid hilt.
	const FTransform Local = Goal.GetRelativeTransform(Eye);
	const FRotator Torso(0, Turn, 0);
	const FTransform FeetFrame(FVector(0, 0, -163.));
	FVector Center = Local.GetLocation();
	for (int32 I = 0; I < 2; ++I)
	{
		const FTransform Hand = GrippingHand(Local, FeetFrame, I == 1);
		const FVector Offset = Hand.TransformPosition(Cuff) - Local.GetLocation();
		const FVector Shoulder = FVector(-17,0,-18) + Torso.RotateVector(FVector(0,I ? -22 : 22,0));
		const FVector Arm = Center + Offset - Shoulder;
		Center += Arm.GetClampedToMaxSize(63.) - Arm;
		// A downward return must pass in front of the breastplate.
		Center.X = FMath::Max(Center.X, 4. - Offset.X);
	}
	Goal.SetLocation(Eye.TransformPosition(FMath::Lerp(Local.GetLocation(), Center, Down)));
}

// A third-person wind-up must fit both shoulders. Rotate the clavicles
// within the pauldron and move the whole hilt into the common reach.
void FFellHarness::FitDuelArms(const FTransform& Base, FTransform& UpperHand, FTransform& LowerHand, FVector (&Wrists)[2])
{
	const FVector Hilt = (UpperHand.GetLocation()-LowerHand.GetLocation()).GetSafeNormal();
	double Length[2];
	for (int32 I=0; I<2; ++I)
	{
		const FSide& Side = Sides[I];
		const FLimb& Arm = Side.Arm;
		Length[I] = FVector::Dist(Rest[Arm.Upper].GetLocation(),Rest[Arm.Lower].GetLocation())
			+ FVector::Dist(Rest[Arm.Lower].GetLocation(),Rest[Arm.End].GetLocation()) - .65;
		FTransform Clavicle = Joints[Side.Shoulder];
		FTransform Socket = Joints[Arm.Upper];

		// At the end of a cut, let each fist roll on the leather toward
		// its own shoulder line. Keep the finger centres fixed and allow
		// at most eight degrees of rake across the wrap.
		FTransform& Hand = I==0 ? UpperHand : LowerHand;
		const FVector Palm = (Hand.GetLocation()-Hand.TransformPosition(Cuff)).GetSafeNormal();
		const FVector Line = (Hand.GetLocation()-Base.TransformPosition(Socket.GetLocation())).GetSafeNormal();
		const double Weight = 1.-FMath::SmoothStep(.30,.87,Palm.Dot(Line));
		const FVector Bend = FVector::CrossProduct(Palm,Line)*Weight;
		const double Roll = Bend.Dot(Hilt);
		const FQuat Rake = FQuat::MakeFromRotationVector((Bend-Hilt*Roll)*.139);
		Hand.SetRotation((Rake*FQuat(Hilt,.69*Roll)*Hand.GetRotation()).GetNormalized());
		Wrists[I] = Base.InverseTransformPosition(Hand.TransformPosition(Cuff));

		const FVector Collar = Socket.GetLocation()-Clavicle.GetLocation();
		const FVector Reach = Wrists[I]-Socket.GetLocation();
		const FQuat Aim = FQuat::FindBetweenVectors(Collar,Reach);
		const double Angle = FMath::DegreesToRadians(18.) * FMath::SmoothStep(Length[I]-9.,Length[I]+6.,Reach.Size());
		const FQuat Turn = FQuat::Slerp(FQuat::Identity,Aim,FMath::Min(1.,Angle/FMath::Max(.001,Aim.GetAngle())));
		Clavicle.SetRotation(Turn*Clavicle.GetRotation());
		Socket.SetLocation(Clavicle.GetLocation()+Turn.RotateVector(Collar));
		Place(Side.Shoulder,Clavicle);
		Place(Arm.Upper,Socket);
	}

	DuelGripOffset = FVector::ZeroVector;
	for (int32 Pass=0; Pass<4; ++Pass)
	{
		for (int32 I=0; I<2; ++I)
		{
			const FVector Reach = Wrists[I]+DuelGripOffset-Joints[Sides[I].Arm.Upper].GetLocation();
			DuelGripOffset += Reach.GetClampedToMaxSize(Length[I])-Reach;
		}
	}
	for (FVector& Wrist : Wrists) { Wrist += DuelGripOffset; }
}

// On the two-handed cuts, fit the glove to the forearm coming from the
// turned shoulder. The sword fixes the palm centre and grip axis only.
// Edge roll must not turn both wrists through the same angle as the blade.
void FFellHarness::FitTrialHand(int32 Index, const FTransform& Base, const FVector& Hilt, FTransform& Hand, double Dt, bool Warp)
{
	FSide& Side = Sides[Index];
	const FLimb& Arm = Side.Arm;
	const double Sign = Index ? -1. : 1.;
	const FVector Palm = Base.InverseTransformPosition(Hand.GetLocation());
	const FVector Shoulder = Joints[Arm.Upper].GetLocation();
	const double Upper = FVector::Dist(Rest[Arm.Upper].GetLocation(),Rest[Arm.Lower].GetLocation());
	const double Lower = FVector::Dist(Rest[Arm.Lower].GetLocation(),Rest[Arm.End].GetLocation()) + Cuff.Size();
	const FVector Reach = Palm - Shoulder;
	const FVector Line = Reach.GetSafeNormal();
	const double Length = FMath::Clamp(Reach.Size(),Lower-Upper+1.,Upper+Lower-1.);
	const double Along = (Upper*Upper + Length*Length - Lower*Lower)/(2.*Length);
	const FVector Out(-.7,Sign*.85,Index ? -1.48 : -.88);
	const FVector Pole = FVector::VectorPlaneProject(Out,Line).GetSafeNormal();
	const FVector Elbow = Shoulder + Line*Along + Pole*FMath::Sqrt(FMath::Max(0.,Upper*Upper-Along*Along));
	const FVector Forearm = (Palm-Elbow).GetSafeNormal();

	// When the point lines up with a forearm, its projection onto the
	// guard can vanish. Lead the cuffs out to their own sides before
	// that happens. At the shoulder the elbows trail behind the palms.
	const double Axial = FMath::SmoothStep(.72,.98,Hilt.Dot(Forearm));
	const FVector Guide = FMath::Lerp(FVector(1.,0.,.55),FVector(0,-Sign,.7),
		FMath::SmoothStep(.35,.87,Hilt.X));
	FVector Across = FVector::VectorPlaneProject(Forearm + Guide*(.52*Axial),Hilt);
	if (!Warp && !Side.HiltAxis.IsNearlyZero())
	{
		// Transport the glove around the changing hilt before turning about
		// it. Projecting the old axis directly can reverse it on a long frame.
		const FVector Previous = FQuat::FindBetweenNormals(Side.HiltAxis,Hilt).RotateVector(Side.GripAxis);
		const double Angle = FMath::Atan2(Hilt.Dot(Previous.Cross(Across)),Previous.Dot(Across));
		const double Limit = FMath::Min(13.*Dt,.55);
		Across = FQuat(Hilt,FMath::Clamp(Angle,-Limit,Limit)).RotateVector(Previous);
	}
	Side.HiltAxis = Hilt;
	Side.GripAxis = Across.GetSafeNormal(UE_SMALL_NUMBER,FVector::VectorPlaneProject(-Pole,Hilt).GetSafeNormal());
	const FQuat Frame = FRotationMatrix::MakeFromZX(Hilt,Side.GripAxis).ToQuat();
	// Match the tilt range of the three closed-hand poses in FellCastHand.
	const double Tilt = FMath::Clamp(FMath::Asin(FMath::Clamp(Hilt.Dot(Forearm),-1.,1.))-.09,-.09,.56);
	const double Rake = -Cuff.X*FMath::Cos(Tilt) + Cuff.Z*FMath::Sin(Tilt);
	const double Wrap = FMath::Atan2(Sign*Cuff.Y,Rake);
	Hand.SetRotation((Base.GetRotation()*Frame*FRotator(FMath::RadiansToDegrees(Tilt),
		FMath::RadiansToDegrees(Wrap),0.).Quaternion()).GetNormalized());
}

void FFellHarness::Solve(const FLimb& Limb, FVector Target, const FVector& Pole, bool bArm, bool bHolding)
{
	const FVector Upper = Rest[Limb.Lower].GetLocation() - Rest[Limb.Upper].GetLocation();
	const FVector Lower = Rest[Limb.End].GetLocation() - Rest[Limb.Lower].GetLocation();
	const FVector Root = Joints[Limb.Upper].GetLocation();
	const FVector Axis = (Target - Root).GetSafeNormal();
	const double Reach = (Target - Root).Size();
	// A little sleeve travel keeps the wrist inside the gauntlet at full extension.
	const double UpperLength = Upper.Size();
	const double LowerLength = Lower.Size();
	const double Stretch = bHolding ? FMath::Clamp(Reach / (UpperLength + LowerLength) + 0.008, 1.0, 1.065) : 1.0;
	const double A = UpperLength * Stretch;
	const double B = LowerLength * Stretch;
	const double Distance = FMath::Clamp(Reach, FMath::Abs(A - B) + 0.1, A + B - 0.2);
	const double Along = (A * A + Distance * Distance - B * B) / (2.0 * Distance);
	FVector Bend = FVector::VectorPlaneProject(Pole, Axis);
	if (!Bend.Normalize())
	{
		Bend = FVector::VectorPlaneProject(FVector::ForwardVector, Axis).GetSafeNormal();
	}
	const FVector Hinge = Root + Axis * Along + Bend * FMath::Sqrt(FMath::Max(0.0, A * A - Along * Along));
	Target = Root + Axis * Distance;

	FTransform Start = Rest[Limb.Upper];
	Start.SetLocation(Root);
	Start.SetRotation(FQuat::FindBetweenVectors(Upper, Hinge - Root) * Start.GetRotation());
	Place(Limb.Upper, Start);
	const FQuat Swing = FQuat::FindBetweenVectors(Lower, Target - Hinge);
	FTransform Middle = Rest[Limb.Lower];
	Middle.SetLocation(Hinge);
	Middle.SetRotation(Swing * Middle.GetRotation());
	Place(Limb.Lower, Middle);
	FTransform End = Rest[Limb.End];
	End.SetLocation(Target);
	if (bArm) { End.SetRotation(Swing * End.GetRotation()); }
	Place(Limb.End, End);
}

bool FFellHarness::FindFloor(FSide& Side, const FTransform& Base, const FVector& Sole, const FVector& Toe,
	double Blend, bool bAirborne, FHitResult& Hit)
{
	const FVector Sample = Base.TransformPosition(Sole);
	const FCollisionQueryParams Probe(SCENE_QUERY_STAT(HarnessSole), true, Mesh->GetOwner());
	auto Trace = [&](const FVector& At, FHitResult& Contact)
	{
		return Mesh->GetWorld()->LineTraceSingleByChannel(Contact, At + FVector(0,0,42),
			At - FVector(0,0,50), ECC_Visibility, Probe) && Contact.ImpactNormal.Z > .62;
	};
	const bool bSupport = !bAirborne && Trace(Sample, Hit);
	double Floor = bSupport ? Hit.ImpactPoint.Z - Sample.Z : 0.;
	FVector Normal = bSupport ? Base.InverseTransformVectorNoScale(Hit.ImpactNormal) : FVector::UpVector;
	if (bSupport)
	{
		// Fit pitch to the heel and forefoot, retaining the cross-slope under
		// the arch. Do not bridge a high step or a drop with a twisted boot.
		const FVector Span = Base.TransformVectorNoScale(Toe) * 13.;
		FHitResult Heel, Ball;
		if (Trace(Sample - Span, Heel) && Trace(Sample + Span, Ball))
		{
			const double Rise = Ball.ImpactPoint.Z - Heel.ImpactPoint.Z;
			if (FMath::Abs(Rise) < 18.)
			{
				Normal = (Normal - Toe * (Normal.Dot(Toe) + Normal.Z * Rise / 26.)).GetSafeNormal();
				Floor = FMath::Max(Floor, .5 * (Ball.ImpactPoint.Z + Heel.ImpactPoint.Z) - Sample.Z);
			}
		}
	}
	Floor = FMath::Clamp(Floor, -28., 32.);
	Side.FloorNormal = FMath::Lerp(Side.FloorNormal, Normal, Blend).GetSafeNormal();
	Side.FloorHeight += (Floor - Side.FloorHeight) * (bSupport && Floor > Side.FloorHeight ? FMath::Min(1., 2. * Blend) : Blend);
	return bSupport;
}

int32 FFellHarness::UpdateTurn(double Dt, double Yaw, bool bStanding, bool bWarp)
{
	const double Delta = FMath::FindDeltaAngleDegrees(LastYaw, Yaw);
	LastYaw = Yaw;
	if (bWarp || !bStanding)
	{
		SwingFoot = INDEX_NONE;
		const double Fade = bWarp ? 0. : FMath::Exp(-24. * Dt);
		for (FSide& Side : Sides)
		{
			Side.TurnYaw *= Fade;
			Side.TurnLift *= Fade;
			Side.TurnPitch *= Fade;
		}
		return INDEX_NONE;
	}

	// The capsule pivots under the eyes. Undo its yaw on both the ankle
	// position and the boot rotation until that foot leaves the ground.
	// Bound the twist on instantaneous mouse flicks to avoid crossing legs.
	for (FSide& Side : Sides)
	{
		Side.TurnYaw = FMath::Clamp(Side.TurnYaw - Delta, -55., 55.);
	}
	if (SwingFoot == INDEX_NONE)
	{
		const double Right = FMath::Abs(Sides[0].TurnYaw);
		const double Left = FMath::Abs(Sides[1].TurnYaw);
		if (FMath::Max(Right, Left) < 14.) { return INDEX_NONE; }
		// Open the stance into the turn. The trailing boot follows.
		SwingFoot = Sides[0].TurnYaw < 0. ? 0 : 1;
		if (FMath::Abs(Right - Left) >= 4.) { SwingFoot = Right > Left ? 0 : 1; }
		TurnPhase = 0.;
		TurnStart = Sides[SwingFoot].TurnYaw;
	}
	else
	{
		TurnStart = FMath::Clamp(TurnStart - Delta, -55., 55.);
	}

	FSide& Foot = Sides[SwingFoot];
	const double Speed = FMath::Abs(Delta) / FMath::Max(Dt, .001);
	const double Urgency = FMath::SmoothStep(28., 53., FMath::Abs(TurnStart));
	const double Cadence = 4.4 + 3.6 * FMath::SmoothStep(45., 240., Speed) + 3. * Urgency;
	TurnPhase = FMath::Min(1., TurnPhase + Dt * Cadence);
	Foot.TurnYaw = TurnStart * (1. - FMath::SmoothStep(.05, .96, TurnPhase));
	Foot.TurnLift = (3.6 + 2.1 * Urgency) * FMath::Square(FMath::Sin(UE_DOUBLE_PI * TurnPhase));
	Foot.TurnPitch = -2.1 * Foot.TurnLift * FMath::Cos(UE_DOUBLE_PI * TurnPhase);
	if (TurnPhase < 1.) { return INDEX_NONE; }

	const int32 Landed = SwingFoot;
	TurnStart = Sides[1 - Landed].TurnYaw;
	SwingFoot = FMath::Abs(TurnStart) > 10. ? 1 - Landed : INDEX_NONE;
	TurnPhase = 0.;
	return Landed;
}

void FFellHarness::Pose(float Dt, const FTransform& Base, double Steps, double Gait, const FVector& Velocity,
	bool bAirborne, double Twist, double AtEase, double Guard, double Casting,
	FTransform& UpperHand, FTransform& LowerHand, bool bOnHilt, bool bReaching, bool FitGrip)
{
	UPoseableMeshComponent* Body = Mesh.Get();
	if (!Body || !Body->GetSkinnedAsset() || Body->BoneSpaceTransforms.Num() != Rest.Num()) { return; }
	Body->SetWorldTransform(MeshToBase * Base);
	Body->BoneSpaceTransforms = Body->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
	const bool bWarp = FVector::DistSquared(Base.GetLocation(), LastBase) > FMath::Square(125.0);
	const bool TrialGrip = bOnHilt && FitGrip;
	LastBase = Base.GetLocation();
	const double Blend = bWarp ? 1.0 : 1.0 - FMath::Exp(-19.0 * Dt);
	InAir += ((bAirborne ? 1.0 : 0.0) - InAir) * Blend;
	const FVector LocalVelocity = Base.InverseTransformVectorNoScale(Velocity);
	if (LocalVelocity.SizeSquared2D() > 25.0)
	{
		Direction = FMath::Lerp(Direction, LocalVelocity.GetSafeNormal2D(), Blend);
	}
	const double Walk = FMath::Clamp(Gait, 0.0, 1.0);
	const double Breath = FMath::Sin(1.69*Body->GetWorld()->GetTimeSeconds())*(1.-.62*Walk);
	const double Run = FMath::Clamp((Gait - 1.0) / 0.85, 0.0, 1.0);
	const double Phase = Steps * UE_DOUBLE_PI;
	const double Stride = Walk * FMath::Cos(Phase);
	const bool bStanding = !bAirborne && Walk < .04 && LocalVelocity.SizeSquared2D() < 1. && Base.GetUnitAxis(EAxis::Z).Z > .9999;
	const bool Relaxed = bStanding && !bWarp && AtEase >= .999 && Guard < .001 && Casting < .001;
	const double Yaw = Base.Rotator().Yaw;
	int32 Landed = bDuel ? INDEX_NONE : RelaxedTurn.Update(Dt,Yaw,Relaxed);
	if (bDuel)
	{
		UpdateDuelFeet(Dt, Base, Velocity, Steps, Walk, Run, bWarp);
	}
	else if (Relaxed)
	{
		LastYaw = Yaw;
		SwingFoot = INDEX_NONE;
		for (int32 I=0; I<2; ++I)
		{
			Sides[I].TurnYaw = RelaxedTurn.Boots[I].Yaw;
			Sides[I].TurnLift = RelaxedTurn.Boots[I].Lift;
			Sides[I].TurnPitch = RelaxedTurn.Boots[I].Pitch;
		}
	}
	else { Landed = UpdateTurn(Dt,Yaw,bStanding,bWarp); }
	const double Sway = bDuel ? Feet.Transfer : Walk * FMath::Sin(Phase) + (Sides[1].TurnLift - Sides[0].TurnLift) * .18;
	const double HipTurn = Twist * .22 + (bDuel ? Feet.Turn : -Stride * 6.) + .24 * (Sides[0].TurnYaw + Sides[1].TurnYaw);
	const FQuat Tilt = FRotator(0, HipTurn, Sway * 2.0).Quaternion();
	const double StandingRest = AtEase * (1. - Walk);

	// One step is the interval between successive footfalls, shared with the camera.
	const double Lateral = FMath::Square(Direction.Y);
	const double StepDistance = StepLength(Walk, Run, Lateral);
	const double Contact = Support(Run,Lateral);
	// Leave space for the trailing boot to move inwards. Clipping a
	// forward stride at the midline drags it along with the capsule.
	const double StanceWidth = FMath::Max(16. - 3. * StandingRest, 8. + .5 * FMath::Abs(Direction.Y) * StepDistance * Contact * Walk);
	FVector Ankles[2];
	double ToePitch[2];
	FQuat RollOver[2] = { FQuat::Identity, FQuat::Identity };
	const auto* Walker = InAir > .001 ? Cast<AFellwaterWalker>(Body->GetOwner()) : nullptr;
	const bool FreeJump = Walker && Walker->IsExploringSheathed() && AtEase >= .999
		&& !bOnHilt && !bReaching && Guard < .001 && Casting < .001;
	double PelvisDrop = bDuel ? 4.4 + 2.45*Walk + 2.1*Run - Feet.Bob + 39.*RiseCrouch
		: 1.25 + Walk * (3.9 + 1.3 * FMath::Cos(Phase * 2.0));
	if (FreeJump && !bAirborne) { PelvisDrop += 5.5 * InAir; }
	for (int32 I = 0; I < 2; ++I)
	{
		FSide& Side = Sides[I];
		const double Sign = I == 0 ? 1.0 : -1.0;
		const double Time = FMath::Fmod(Steps + I, 2.0);
		const double Swing = FMath::Max(0.0, (Time - Contact) / (2.0 - Contact));
		const double Forward = FootTravel(Time,Contact,Swing);
		const double Lift = bDuel ? 0. : FMath::Square(FMath::Sin(Swing * UE_DOUBLE_PI)) * Walk;
		const FVector RestFoot = Rest[Side.Leg.End].GetLocation();
		// Bring the feet back under the hips when the sword is on the belt.
		const double Stance = FMath::Lerp(2. - Sign * 11., -TorsoSetback + 8. - Sign * 4., AtEase);
		FVector Foot(FMath::Lerp(Stance, -TorsoSetback + 8., Walk), Sign * StanceWidth, RestFoot.Z);
		Foot += Direction * (Forward * StepDistance * Contact * Walk);
		Foot.Y = Sign * FMath::Max(7.5, Sign * Foot.Y);
		FVector AirFoot(-TorsoSetback + Sign * 13., Sign * 15., RestFoot.Z + 12. - Sign * 4.);
		double AirPitch = -18.;
		if (FreeJump)
		{
			const FFellJump Jump = FFellJump::Boot(I, Steps, LocalVelocity, bAirborne);
			AirFoot = FVector(-TorsoSetback + 8. - Sign * 4., Sign * 13., RestFoot.Z) + Jump.Offset;
			AirPitch = Jump.Pitch;
		}
		Foot = FMath::Lerp(Foot, AirFoot, InAir);
		Foot = FRotator(0, Side.TurnYaw, 0).RotateVector(Foot);

		// Measured from each SK_Harness ankle to the centre of its 34.55 cm sole.
		const FRotator Shoe(0., Side.TurnYaw + Sign * 16., 0.);
		const FVector Toe = Shoe.Vector();
		const FVector Offset = Shoe.RotateVector(FVector(I ? 6.84 : 13.27, I ? -1.8 : -1.4, -RestFoot.Z));
		if (bDuel)
		{
			Foot = Base.InverseTransformPosition(Feet.Boots[I].Sole) - Offset;
			Foot.Z = RestFoot.Z;
		}
		const FVector Sole(Foot.X + Offset.X, Foot.Y + Offset.Y, 0.);
		FHitResult Hit;
		const int32 Lifted = Relaxed ? RelaxedTurn.Swing : SwingFoot;
		const bool bSupport = FindFloor(Side, Base, Sole, Toe, bStanding && I != Lifted ? 1. : Blend, bAirborne, Hit);
		const double Raised = Lift * (10.0 + Run * 13.0) + Side.TurnLift;
		// Brush contact spans -5..15 cm in the body's forward direction.
		// Its vertical response is 55% per unit of pressure.
		const FVector Ground = Base.TransformPosition(Sole + FVector(-5., 0., Side.FloorHeight));
		const float Load = bSupport ? float(1.55 * (1. - FMath::SmoothStep(.5, 6., Raised))) : 0.f;
		Soles[I] = FLinearColor(Ground.X, Ground.Y, Ground.Z, Load);
		// Stamp once as the boot settles. Use the actual triangle hit, not
		// the smoothed ankle height or the capsule centre from last frame.
		if (bWarp) { Side.bLoaded = true; }
		else if (bAirborne || Raised > 2.) { Side.bLoaded = false; }
		else if (!Side.bLoaded && Raised < .5 && bSupport)
		{
			Side.bLoaded = true;
			if (AFellLeafContact* ContactFX = GroundContact.Get())
			{
				ContactFX->PlantBoot(Hit, Base.TransformVectorNoScale(Toe), I == 1, float(FMath::Max(Run, InAir)));
			}
		}
		// The left heel shares 52% of its weight with the shin. Counter its
		// measured drop on extension by rocking about the planted toe.
		const double Heel = I == 1 && bSupport ? FMath::Clamp((Foot.X + 14.) * .04, 0., 1.12) * (1. - InAir) : 0.;
		Foot += Offset - FQuat::FindBetweenNormals(FVector::UpVector, Side.FloorNormal).RotateVector(Offset);
		Foot.Z += Side.FloorHeight + SoleClearance + Raised + Heel;
		ToePitch[I] = Side.TurnPitch + InAir * AirPitch - Lift * (14.0 + Run * 26.0) * FMath::Cos(Swing * UE_DOUBLE_PI);
		if (bDuel)
		{
			// Rock around the loaded end of the sole, never around mid-air
			// at the ankle. Fade the pivot away once the boot clears the floor.
			const FVector Axis = FVector::CrossProduct(Toe, FVector::UpVector);
			RollOver[I] = FQuat(Axis, FMath::DegreesToRadians(Side.TurnPitch));
			const FVector GroundPivot = Offset + Toe*(Side.TurnPitch < 0. ? 15.8 : -15.2);
			Foot += (GroundPivot - RollOver[I].RotateVector(GroundPivot)) *
				(1. - FMath::SmoothStep(1., 7., Raised));
			ToePitch[I] = 0.;
		}
		ToePitch[I] -= FMath::RadiansToDegrees(Heel / 23.);
		Ankles[I] = Foot;

		const FVector Hip = Rest[Side.Leg.Upper].GetLocation();
		const FVector Knee = Rest[Side.Leg.Lower].GetLocation();
		const double Length = FVector::Dist(Hip, Knee) + FVector::Dist(Knee, RestFoot) - 0.4;
		const FVector Pivot = Rest[Hips].GetLocation();
		const FVector Socket = (bStanding || bDuel) ? Pivot + Tilt.RotateVector(Hip - Pivot) + FVector(0,Sway * 1.9,0) : Hip;
		const double Available = FMath::Sqrt(FMath::Max(0.0, Length * Length - (Socket - Foot).SizeSquared2D()));
		PelvisDrop = FMath::Max(PelvisDrop, Socket.Z - Foot.Z - Available);
	}

	// Carry the pelvis over the planted foot. Split the wind-up across the spine.
	// Lower enough to reach the supporting ankle, then ease back up.
	const double MaxDrop = bDuel ? 19. + RiseCrouch*39. : 17.;
	HipDrop += (FMath::Min(PelvisDrop, MaxDrop) - HipDrop) * ((bStanding || bDuel) && HipDrop < PelvisDrop ? 1. : Blend);
	const double Pump = AtEase * RunBlend(Gait);
	const double SpineTurn = Twist - HipTurn + Pump * 7. * ArmSwing(Phase);
	FVector Wrists[] = {Base.InverseTransformPosition(UpperHand.TransformPosition(Cuff)),
		Base.InverseTransformPosition(LowerHand.TransformPosition(Cuff))};
	const double ReachDown = 1. - FMath::SmoothStep(98., 132., FMath::Min(Wrists[0].Z, Wrists[1].Z));
	// Keep the forward lean for reaching the boards. The cuts already turn the torso.
	const double Drive = bOnHilt ? 0. : (1. - AtEase) * (1. - Casting)
		* FMath::SmoothStep(30., 45., FMath::Max(Wrists[0].X, Wrists[1].X));
	const double Lean = bDuel ? FMath::Lerp(-2. - Direction.X*Walk*(3. + 5.*Run), -24., RiseCrouch)
		: FMath::Lerp(4. - Walk * (4. + Run * 3.) - 8. * ReachDown, 1., StandingRest) - 10. * Drive;
	for (int32 I = 0; I < Joints.Num(); ++I)
	{
		const FTransform& Parent = Parents[I] == INDEX_NONE ? MeshToBase : Joints[Parents[I]];
		FTransform Joint = Body->BoneSpaceTransforms[I] * Parent;
		if (I == Hips)
		{
			Joint.AddToTranslation(FVector(0, Sway * 1.9, -HipDrop));
			Joint.SetRotation(Tilt * Joint.GetRotation());
		}
		else if (I == Lumbar || I == Chest || I == UpperChest)
		{
			Joint.SetRotation(FRotator(Lean / 3.0+.21*Breath, SpineTurn / 3.0, -Sway * 0.8).Quaternion() * Joint.GetRotation());
		}
		else
		{
			Joints[I] = Joint;
			continue;
		}
		Place(I, Joint);
	}

	if (bDuel) { FitDuelArms(Base,UpperHand,LowerHand,Wrists); }
	if (TrialGrip)
	{
		const FVector Hilt = Base.InverseTransformVectorNoScale(UpperHand.GetLocation()-LowerHand.GetLocation()).GetSafeNormal();
		FitTrialHand(0,Base,Hilt,UpperHand,Dt,bWarp);
		FitTrialHand(1,Base,Hilt,LowerHand,Dt,bWarp);
		Wrists[0] = Base.InverseTransformPosition(UpperHand.TransformPosition(Cuff));
		Wrists[1] = Base.InverseTransformPosition(LowerHand.TransformPosition(Cuff));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		FSide& Side = Sides[I];
		const double Sign = I == 0 ? 1.0 : -1.0;
		const double KneeYaw = bDuel ? .76*(Side.TurnYaw + Sign*16.) : Side.TurnYaw*.68;
		const FVector Knee = FRotator(0, KneeYaw, 0).RotateVector(FVector(1, bDuel ? 0. : Sign*.22, 0));
		Solve(Side.Leg, Ankles[I], Knee, false);
		FTransform Foot = Joints[Side.Leg.End];
		const FQuat Slope = FQuat::FindBetweenNormals(FVector::UpVector, Side.FloorNormal);
		const FQuat FootAlignment = bDuel ? Slope*RollOver[I] : Slope;
		Foot.SetRotation(FootAlignment * FRotator(ToePitch[I], Side.TurnYaw, 0).Quaternion() * Foot.GetRotation());
		Place(Side.Leg.End, Foot);
		if (I == Landed)
		{
			if (auto* Soundscape = Body->GetOwner()->FindComponentByClass<UFellSoundscape>())
			{
				Soundscape->Footfall(.20f, Base.TransformPosition(Foot.GetLocation()));
			}
		}

		const bool bHolding = bOnHilt && (I == 0 || (Casting <= 0. && !bReaching));
		const FLimb& Arm = Side.Arm;
		FTransform Socket = Joints[Arm.Upper];
		const FVector& Wrist = Wrists[I];

		// Follow the actual wrist as the sword settles. Bringing the left
		// shoulder forward first keeps the elbow outside the cuirass.
		const double Across = I == 1 ? FMath::SmoothStep(-12., 8., Wrist.Y)
			* (1. - FMath::SmoothStep(126., 141., Wrist.Z)) * (1. - FMath::SmoothStep(20., 32., Wrist.X)) : 0.;
		const FVector Forward(10. * Across, 0., 0.);
		const FVector Reach = Wrist - (Socket.GetLocation() + Forward);
		const double UpperLength = FVector::Dist(Rest[Arm.Upper].GetLocation(), Rest[Arm.Lower].GetLocation());
		const double LowerLength = FVector::Dist(Rest[Arm.Lower].GetLocation(), Rest[Arm.End].GetLocation());
		const double Length = UpperLength + LowerLength;
		const double Advance = FMath::Clamp(Reach.Size() - Length + 1.5, 0.0, 34.0);
		// As the right hand crosses to the left, tuck its elbow below
		// the line of sight. Follow the actual wrist as the blade lags behind.
		const double Cross = I == 0 ? Guard * FMath::SmoothStep(0., 12., -Wrist.Y) : 0.;
		const FVector Shift = bDuel ? FVector::ZeroVector : Forward + Reach.GetSafeNormal() * Advance + FVector(4,-5,-9) * Cross;
		FTransform Clavicle = Joints[Side.Shoulder];
		const FVector Collar = Socket.GetLocation() - Clavicle.GetLocation();
		// Rotate the collar before allowing the shoulder pad to travel. Moving
		// the entire socket with the target used to pull it out of the cuirass.
		const FQuat Protract = FQuat::FindBetweenVectors(Collar, Collar + Shift.GetClampedToMaxSize(bHolding ? 13. : 15.));
		Clavicle.SetRotation(Protract * Clavicle.GetRotation());
		const FVector Pivot = Clavicle.GetLocation() + Protract.RotateVector(Collar);
		const FVector Residual = Wrist - Pivot;
		const double Extension = bHolding ? Length * 1.04 : Length - 1.;
		FVector Slide = Residual - Residual.GetClampedToMaxSize(Extension);
		if (TrialGrip)
		{
			// Ease into extension before the elbow goes straight. Keeping a
			// little bend avoids crossing the IK singularity on a reversal.
			const double Excess = Residual.Size() - (Length - 1.5);
			Slide = Residual.GetSafeNormal() * (.5 * (Excess + FMath::Sqrt(Excess*Excess + 9.)));
		}
		const FQuat Glove = Base.GetRotation().Inverse() * (I == 0 ? UpperHand : LowerHand).GetRotation();
		Clavicle.AddToTranslation(bHolding ? Slide * .44 : Slide);
		Place(Side.Shoulder, Clavicle);
		Socket.SetLocation(Pivot + Slide);
		Place(Arm.Upper, Socket);
		FVector Pole(-0.82, Sign * .95, -0.95);
		// Widen the elbow plane on low cuts. This also keeps the elbow
		// away from the scabbard when the support hand pushes it back.
		Pole.Y += Sign * .40 * ReachDown;
		Pole.Y += Sign * .034 * Breath;
		Pole = FMath::Lerp(Pole, FVector(.78,-1.,-.66), Across);
		// Bias the elbow towards the glove's axis without flipping its bend
		// plane or letting the left vambrace cut through the breastplate.
		const FVector Line = (Wrist - Socket.GetLocation()).GetSafeNormal();
		Pole = FVector::VectorPlaneProject(FMath::Lerp(Pole, FVector(-.58,.12,-1), Cross), Line).GetSafeNormal();
		const FVector CuffAxis = Glove.RotateVector(FRotator(0, Sign * CuffBevel, 0).Vector());
		Pole -= CuffAxis * (.76 * (1. - Across) * (1. - Cross));
		// At rest the elbow bends behind the wrist. Release each arm
		// independently as a spell or a story interaction lifts its hand.
		const double Relax = AtEase * (1. - FMath::SmoothStep(104., 124., Wrist.Z));
		Pole = FMath::Lerp(Pole, FVector(-1., Sign * .12, 0.), Relax);
		// The original cuts solve the elbow directly from the current wrist.
		// A second shoulder offset can push the left elbow through the camera.
		if (bDuel)
		{
			// The elbows hang beside the ribs. Open slightly on a cross-body
			// cut to leave room for the lower vambrace and the breastplate.
			const double Open = FMath::SmoothStep(2.,26.,-Sign*Wrist.Y);
			Pole = FVector(-.82,Sign*(.29+.42*Open),-1.23) - .28*CuffAxis;
		}
		if (TrialGrip)
		{
			// Aim the forearm at the centre of the palm through the fitted
			// cuff. Keep the elbow on its own side when the arms cross.
			const FVector Palm = Base.InverseTransformPosition((I ? LowerHand : UpperHand).GetLocation());
			const FVector ThroughCuff = (Palm-Wrist).GetSafeNormal();
			const FVector Out(-.70, Sign * (.74 + .30 * ReachDown), I ? -1.48 : -.88);
			const FVector RestPlane = FVector::VectorPlaneProject(Out,Line).GetSafeNormal();
			const FVector Aligned = FVector::VectorPlaneProject(-ThroughCuff,Line);
			const double Angle = FMath::Atan2(Line.Dot(RestPlane.Cross(Aligned)),RestPlane.Dot(Aligned));
			const double Bias = FMath::SmoothStep(.04,.32,Aligned.Size());
			Pole = FQuat(Line,FMath::Clamp(Angle,-.85,.85)*Bias).RotateVector(RestPlane);
		}
		if (bHolding && !bDuel && !TrialGrip)
		{
			Side.ElbowPole = Pole;
		}
		else
		{
			// The running glove already points along the forearm. Keep the elbow
			// behind its cuff, releasing the left arm as the spell takes over.
			Pole = FMath::Lerp(Pole, -CuffAxis, I == 0 ? Pump : Pump * (1. - Casting));
			// Transport the bend plane through a reversal without delaying the
			// hand. Only the elbow can lag when a cut changes direction abruptly.
			const FVector Previous = FVector::VectorPlaneProject(Side.ElbowPole, Line).GetSafeNormal();
			Side.ElbowPole = FVector::VectorPlaneProject(Pole, Line).GetSafeNormal();
			if (!bWarp && !Previous.IsNearlyZero())
			{
				const double Angle = FMath::Atan2(Line.Dot(FVector::CrossProduct(Previous, Side.ElbowPole)),
					Previous.Dot(Side.ElbowPole));
				const double Limit = 11. * Dt;
				Side.ElbowPole = FQuat(Line, FMath::Clamp(Angle, -Limit, Limit)).RotateVector(Previous);
			}
		}
		Solve(Arm, Wrist, Side.ElbowPole, true, bHolding);
		const FVector Axis = (Joints[Arm.End].GetLocation() - Joints[Arm.Lower].GetLocation()).GetSafeNormal();
		const FVector Palm = FVector::VectorPlaneProject(Glove.GetAxisY() * Sign, Axis);
		const FVector Outside = FVector::VectorPlaneProject(FVector(0,Sign,0), Axis);
		const double Alignment = FVector::DotProduct(Outside,Palm);
		const double Roll = FMath::Clamp(FMath::Atan2(FVector::DotProduct(Axis,FVector::CrossProduct(Outside,Palm)),
			bHolding ? Alignment : FMath::Max(.3, Alignment)), -.66, .66);
		double& Sleeve = Sides[I].ForearmRoll;
		Sleeve += (Roll - Sleeve) * Blend;
		FTransform Elbow = Joints[Arm.Lower];
		Elbow.SetRotation(FQuat(Axis, Sleeve) * Elbow.GetRotation());
		Place(Arm.Lower, Elbow);
		Place(Arm.End, Joints[Arm.End]);
		Body->BoneSpaceTransforms[Arm.End].SetScale3D(FVector::ZeroVector);
	}
	Body->RefreshBoneTransforms();
}
