#include "FellHarness.h"

#include "CollisionQueryParams.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FellLeafContact.h"
#include "FellJump.h"
#include "Fellwater.h"
#include "FellSoundscape.h"
#include "GameFramework/Actor.h"

namespace
{
	// Keep the cuirass behind the eyes. The shoulder line determines the FBX yaw.
	constexpr double TorsoSetback = 23.0;
	constexpr double HipHeight = 104.5;
	constexpr double ShoulderToHip = 53.4;
	constexpr double SoleClearance = 0.6;
	// The rolled rim of SM_Grip is bevelled six degrees in the palm frame.
	constexpr double CuffBevel = 6.1;
	// SK_Harness bind lengths after scaling the shoulder-to-hip span.
	constexpr double ArmSpan[] = {53.15, 51.80};
	// Where the closed palms sit on the leather, from the middle of the hilt.
	constexpr double UpperPalm = 6.14;
	constexpr double LowerPalm = -4.46;
}

// The wrist ends inside the rim, with enough overlap for a bent elbow.
const FVector FFellHarness::Cuff(-9.4, 3.8, -.9);

// Apply a share of the change between two keyed poses. Keeping it relative
// lets a stride move the palms without replacing the pose they stand in.
void FFellCutGrip::Add(const FFellCutGrip& From, const FFellCutGrip& To, double Share)
{
	// Each Blender action unwraps its own angles. Follow the short arc at a link.
	UpperYaw += FMath::FindDeltaAngleDegrees(From.UpperYaw, To.UpperYaw) * Share;
	LowerYaw += FMath::FindDeltaAngleDegrees(From.LowerYaw, To.LowerYaw) * Share;
	UpperPitch += (To.UpperPitch - From.UpperPitch) * Share;
	LowerPitch += (To.LowerPitch - From.LowerPitch) * Share;
	RightElbow += (To.RightElbow - From.RightElbow) * Share;
	LeftElbow += (To.LeftElbow - From.LeftElbow) * Share;
	UpperSlide += (To.UpperSlide - From.UpperSlide) * Share;
	LowerSlide += (To.LowerSlide - From.LowerSlide) * Share;
	UpperHold += (To.UpperHold - From.UpperHold) * Share;
	LowerHold += (To.LowerHold - From.LowerHold) * Share;
	Keyed += (To.Keyed - From.Keyed) * Share;
}

void FFellHarness::Initialize(UPoseableMeshComponent& Body, AFellLeafContact* Contact)
{
	Mesh.Reset();
	GroundContact = Contact;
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
	Helmet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Helmet->SetGenerateOverlapEvents(false);
	Helmet->SetCanEverAffectNavigation(false);
	Helmet->SetCastShadow(true);
	Helmet->SetCastHiddenShadow(true);
	Helmet->SetHiddenInGame(true);
	Helmet->RegisterComponent();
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

FTransform FFellHarness::GrippingHand(const FTransform& Grip, const FTransform& Base, bool bLeft,
	double Combat, const FFellCutGrip* Cut)
{
	if (!Cut || Cut->Keyed <= 0.) { return FittedHand(Grip, Base, bLeft, Combat); }
	FTransform Hand = KeyedHand(Grip, Base, bLeft, *Cut);
	if (Cut->Keyed < 1.) { Hand.BlendWith(FittedHand(Grip, Base, bLeft, Combat), 1. - Cut->Keyed); }
	return Hand;
}

// The palm keeps the angle it was given in Blender. Only a wrist about to fold
// past its joint turns the glove about the leather, and only by the excess.
FTransform FFellHarness::KeyedHand(const FTransform& Grip, const FTransform& Base, bool bLeft, const FFellCutGrip& Cut)
{
	const double Sign = bLeft ? -1. : 1.;
	const double Height = bLeft ? LowerPalm + Cut.LowerSlide : UpperPalm + Cut.UpperSlide;
	const FQuat Palm = FRotator(bLeft ? Cut.LowerPitch : Cut.UpperPitch, bLeft ? Cut.LowerYaw : Cut.UpperYaw, 0).Quaternion();
	FTransform Hand(Grip.GetRotation() * Palm, Grip.TransformPosition(FVector(0, 0, Height)), FVector(1, Sign, 1));

	const FVector Elbow = Base.TransformPosition(bLeft ? Cut.LeftElbow : Cut.RightElbow);
	const FVector Forearm = Hand.InverseTransformVectorNoScale(Hand.TransformPosition(Cuff) - Elbow);
	const double Flexion = FMath::RadiansToDegrees(FMath::Atan2(Forearm.Y * Sign, Forearm.X)) - CuffBevel;
	const double Excess = FMath::Clamp(Flexion - FMath::Clamp(Flexion, -50., 24.), -40., 40.);
	const FQuat Give(FVector::UpVector, FMath::DegreesToRadians(Excess * Sign));
	Hand.SetRotation(Grip.GetRotation() * Give * Palm);
	return Hand;
}

// No key poses the hands on the run, in the low carry, against a wall or with a
// single hand on the hilt. Fit each palm to the reach of its arm instead.
FTransform FFellHarness::FittedHand(const FTransform& Grip, const FTransform& Base, bool bLeft, double Combat)
{
	const double Sign = bLeft ? -1. : 1.;
	// Keep the pickup and scabbard positions until the support hand seats.
	const double Height = bLeft ? FMath::Lerp(-6.24, LowerPalm, Combat) : UpperPalm;
	const FVector Anchor = Grip.TransformPosition(FVector(0, 0, Height));
	const double Wrap = bLeft ? -62. : -103.;
	const FQuat Neutral = Grip.GetRotation() * FRotator(0, Wrap, 0).Quaternion();
	FTransform Hand(Neutral, Anchor, FVector(1, Sign, 1));

	// Estimate the elbow before solving the arm. Using last frame's elbow
	// would make the glove oscillate on a fast change of direction.
	const FVector Shoulder = Base.TransformPosition(FVector(-17, Sign * 22., 145));
	const FVector Reach = Hand.TransformPosition(Cuff) - Shoulder;
	const FVector Axis = Reach.GetSafeNormal();
	const FVector Pole = Base.TransformVectorNoScale(FVector(-.82, Sign, -.95));
	// Keep a bend at full reach. A square-root falloff here used to snap
	// the wrist as the cuff crossed the straight-arm distance.
	const double Relaxed = FMath::Sqrt(FMath::Max(0., 1. - Reach.SizeSquared() / FMath::Square(53.)));
	const double Flex = FMath::Lerp(Relaxed, 1. - .81 * FMath::SmoothStep(25., 53., Reach.Size()), Combat);
	const FVector Forearm = (Axis - FVector::VectorPlaneProject(Pole, Axis) * Flex).GetSafeNormal();
	const FQuat Rim = Neutral * FRotator(0, Sign * CuffBevel, 0).Quaternion();
	const FVector Aim = Rim.UnrotateVector(Forearm);

	// Turn around the centre of the closed fingers. Limit the rake so the
	// hilt stays inside the fist, even as the blade passes through vertical.
	// The lower hand wraps farther round the leather in the right guard.
	// Keep the angular reference on the same side of the atan2 seam.
	const double Swivel = FMath::RadiansToDegrees(FMath::Atan2(Aim.Y, FMath::Max(bLeft ? .5-.2*Combat : .5, Aim.X)));
	const double Rake = FMath::Lerp(19., 7., Combat);
	const double Pitch = FMath::Clamp(42. * Aim.Z, -Rake, Rake);
	// As the flat faces down in a lateral cut, separate the cuffs on
	// opposite sides of the tang before the blade crosses the sight line.
	const double Across = FMath::SmoothStep(.45, .93, -Grip.GetUnitAxis(EAxis::X).Dot(Base.GetUnitAxis(EAxis::Z)));
	const double RestYaw = Wrap + FMath::Clamp(Swivel, bLeft ? 20. : -18., bLeft ? 66. : 28.);
	const double FightingYaw = FMath::Lerp(RestYaw, bLeft ? 40. : -100., Across);
	const FRotator Palm(Pitch, FMath::Lerp(Wrap + FMath::Clamp(Swivel,-28.,28.), FightingYaw, Combat), 0);
	Hand.SetRotation(Grip.GetRotation() * Palm.Quaternion());
	return Hand;
}

double FFellHarness::ArmSwing(double Phase) const
{
	// The foot is already travelling back at contact. Reverse the swing
	// when backpedalling and shorten it on a lateral step.
	return Direction.X * FMath::Cos(Phase + .38) + .5 * Direction.Y * FMath::Sin(Phase + .38);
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

void FFellHarness::LimitGrip(FTransform& Goal, const FTransform& Eye, double Turn, double Down, const FFellCutGrip* Cut)
{
	// Constrain the shared hilt before the sweep. Re-evaluate both cuffs
	// after the first correction because each palm swivels with its reach.
	FTransform Local = Goal.GetRelativeTransform(Eye);
	const FRotator Torso(0, Turn, 0);
	const FTransform Feet(FVector(0, 0, -163.));
	const double Clearance = FMath::Lerp(2., 4., Down);
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		bool bMoved = false;
		for (int32 I = 0; I < 2; ++I)
		{
			const FVector Wrist = GrippingHand(Local, Feet, I == 1, 1., Cut).TransformPosition(Cuff);
			const FVector Shoulder = FVector(-17,0,-18) + Torso.RotateVector(FVector(0,I ? -22 : 22,0));
			const FVector Arm = Wrist - Shoulder;
			// The clavicle and upper back can still reach four centimetres
			// beyond the forward shoulder estimate during a committed cut.
			FVector Shift = Arm.GetClampedToMaxSize(ArmSpan[I] + 4.) - Arm;
			Shift.X = FMath::Max(Shift.X, Clearance - Wrist.X);
			Local.AddToTranslation(Shift);
			bMoved |= !Shift.IsNearlyZero();
		}
		if (!bMoved) { break; }
	}
	Goal.SetLocation(Eye.TransformPosition(Local.GetLocation()));
}

void FFellHarness::Solve(const FLimb& Limb, FVector Target, const FVector& Pole, bool bArm)
{
	const FVector Upper = Rest[Limb.Lower].GetLocation() - Rest[Limb.Upper].GetLocation();
	const FVector Lower = Rest[Limb.End].GetLocation() - Rest[Limb.Lower].GetLocation();
	const FVector Root = Joints[Limb.Upper].GetLocation();
	const FVector Axis = (Target - Root).GetSafeNormal();
	const double Reach = (Target - Root).Size();
	const double A = Upper.Size();
	const double B = Lower.Size();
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

bool FFellHarness::FindFloor(FSide& Side, const FTransform& Base, const FVector& Foot, double Blend, bool bAirborne, FHitResult& Hit)
{
	const FVector Sample = Base.TransformPosition(FVector(Foot.X, Foot.Y, 0));
	const FCollisionQueryParams Probe(SCENE_QUERY_STAT(HarnessSole), false, Mesh->GetOwner());
	const bool bSupport = !bAirborne && Mesh->GetWorld()->LineTraceSingleByChannel(Hit,
		Sample + FVector(0, 0, 42), Sample - FVector(0, 0, 50), ECC_Visibility, Probe) && Hit.ImpactNormal.Z > 0.62;
	const double Floor = bSupport ? FMath::Clamp(Hit.ImpactPoint.Z - Sample.Z, -28.0, 32.0) : 0.0;
	const FVector Normal = bSupport ? Base.InverseTransformVectorNoScale(Hit.ImpactNormal) : FVector::UpVector;
	Side.FloorNormal = FMath::Lerp(Side.FloorNormal, Normal, Blend).GetSafeNormal();
	Side.FloorHeight += (Floor - Side.FloorHeight) * Blend;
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

// Only the two rotations of the palm socket are free. Find their neutral angles
// from the actual elbow, keeping the palm centre seated and the cuff bevel intact.
static bool EaseWrist(FTransform& Hand, const FQuat& Hilt, const FVector& Elbow)
{
	const FVector Wrist = Hand.TransformPosition(FFellHarness::Cuff);
	const FVector Palm = Hand.GetLocation();
	const double Bend = FMath::RadiansToDegrees(FMath::Acos(
		(Wrist - Elbow).GetSafeNormal().Dot((Palm - Wrist).GetSafeNormal())));
	if (Bend <= 28.) { return false; }
	const FVector Axis = Hilt.UnrotateVector((Palm - Elbow).GetSafeNormal());
	const FVector Rim = -FFellHarness::Cuff * Hand.GetScale3D();
	const double Radius = FMath::Sqrt(Rim.X*Rim.X + Rim.Z*Rim.Z);
	const double Tilt = FMath::Asin(FMath::Clamp(Axis.Z * Rim.Size() / Radius, -1., 1.));
	const double Pitch = FMath::RadiansToDegrees(Tilt - FMath::Atan2(Rim.Z,Rim.X));
	const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Axis.Y,Axis.X) - FMath::Atan2(Rim.Y,Radius*FMath::Cos(Tilt)));
	FRotator Socket = (Hilt.Inverse() * Hand.GetRotation()).Rotator();
	const double Give = .92 * FMath::SmoothStep(28.,55.,Bend);
	const double Swivel = FMath::Lerp(32.,95.,FMath::SmoothStep(44.,105.,Bend));
	// A forearm parallel to the handle gives no reliable swivel direction.
	const double DirectionWeight = FMath::SmoothStep(.12,.45,Axis.Size2D());
	Socket.Yaw += DirectionWeight * Give * FMath::Clamp(FMath::FindDeltaAngleDegrees(Socket.Yaw,Yaw), -Swivel,Swivel);
	Socket.Pitch = FMath::Lerp(Socket.Pitch,FMath::Clamp(Pitch,-3.,33.),Give);
	Socket.Roll = 0.;
	Hand.SetRotation(Hilt * Socket.Quaternion());
	return true;
}

void FFellHarness::Pose(float Dt, const FTransform& Base, double Steps, double Gait, const FVector& Velocity,
	bool bAirborne, double Twist, double AtEase, double Guard, double Casting,
	FTransform& UpperHand, FTransform& LowerHand, const FFellCutGrip* Cut, const FQuat* Hilt, bool bReaching, double ReadyWeight)
{
	UPoseableMeshComponent* Body = Mesh.Get();
	if (!Body || !Body->GetSkinnedAsset() || Body->BoneSpaceTransforms.Num() != Rest.Num()) { return; }
	Body->SetWorldTransform(MeshToBase * Base);
	Body->BoneSpaceTransforms = Body->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
	const bool bWarp = FVector::DistSquared(Base.GetLocation(), LastBase) > FMath::Square(125.0);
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
	int32 Landed = RelaxedTurn.Update(Dt,Yaw,Relaxed);
	if (Relaxed)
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
	const double Sway = Walk * FMath::Sin(Phase) + (Sides[1].TurnLift - Sides[0].TurnLift) * .18;
	const double HipTurn = Twist * .22 - Stride * 6. + .24 * (Sides[0].TurnYaw + Sides[1].TurnYaw);
	const FQuat Tilt = FRotator(0, HipTurn, Sway * 2.0).Quaternion();
	const double StandingRest = AtEase * (1. - Walk);

	// One step is the interval between successive footfalls, shared with the camera.
	const double Lateral = FMath::Square(Direction.Y);
	const double StepDistance = StepLength(Walk, Run, Lateral);
	const double Contact = FMath::Lerp(.89 - Run * .39, .63 - Run * .23, Lateral);
	// Leave space for the trailing boot to move inwards. Clipping a
	// forward stride at the midline drags it along with the capsule.
	const double StanceWidth = FMath::Max(16. - 3. * StandingRest, 8. + .5 * FMath::Abs(Direction.Y) * StepDistance * Contact * Walk);
	FVector Ankles[2];
	double ToePitch[2];
	const auto* Walker = InAir > .001 ? Cast<AFellwaterWalker>(Body->GetOwner()) : nullptr;
	const bool FreeJump = Walker && Walker->IsExploringSheathed() && AtEase >= .999
		&& !Hilt && !bReaching && Guard < .001 && Casting < .001;
	double PelvisDrop = 1.25 + Walk * (3.9 + 1.3 * FMath::Cos(Phase * 2.0));
	if (FreeJump && !bAirborne) { PelvisDrop += 5.5 * InAir; }
	for (int32 I = 0; I < 2; ++I)
	{
		FSide& Side = Sides[I];
		const double Sign = I == 0 ? 1.0 : -1.0;
		const double Time = FMath::Fmod(Steps + I, 2.0);
		const double Swing = FMath::Max(0.0, (Time - Contact) / (2.0 - Contact));
		const double Forward = Time < Contact ? 0.5 - Time / Contact :
			-0.5 * FMath::Cos(Swing * UE_DOUBLE_PI) - 0.14 * FMath::Sin(2.0 * Swing * UE_DOUBLE_PI);
		const double Lift = FMath::Square(FMath::Sin(Swing * UE_DOUBLE_PI)) * Walk;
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

		FHitResult Hit;
		const int32 Lifted = Relaxed ? RelaxedTurn.Swing : SwingFoot;
		const bool bSupport = FindFloor(Side, Base, Foot, bStanding && I != Lifted ? 1. : Blend, bAirborne, Hit);
		const FVector Ground = Base.TransformPosition(FVector(Foot.X, Foot.Y, Side.FloorHeight));
		const double Raised = Lift * (10.0 + Run * 13.0) + Side.TurnLift;
		const float Load = bAirborne ? 0.f : float(1. - FMath::SmoothStep(.5, 6., Raised));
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
				const FVector Heading = Base.TransformVectorNoScale(FRotator(0., Side.TurnYaw, 0.).Vector());
				ContactFX->PlantBoot(Hit, Heading, I == 1, float(FMath::Max(Run, InAir)));
			}
		}
		Foot.Z += Side.FloorHeight + SoleClearance + Lift * (10.0 + Run * 13.0) + Side.TurnLift;
		ToePitch[I] = Side.TurnPitch + InAir * AirPitch - Lift * (14.0 + Run * 26.0) * FMath::Cos(Swing * UE_DOUBLE_PI);
		Ankles[I] = Foot;

		const FVector Hip = Rest[Side.Leg.Upper].GetLocation();
		const FVector Knee = Rest[Side.Leg.Lower].GetLocation();
		const double Length = FVector::Dist(Hip, Knee) + FVector::Dist(Knee, RestFoot) - 0.4;
		const FVector Pivot = Rest[Hips].GetLocation();
		const FVector Socket = bStanding ? Pivot + Tilt.RotateVector(Hip - Pivot) + FVector(0,Sway * 1.9,0) : Hip;
		const double Available = FMath::Sqrt(FMath::Max(0.0, Length * Length - (Socket - Foot).SizeSquared2D()));
		PelvisDrop = FMath::Max(PelvisDrop, Socket.Z - Foot.Z - Available);
	}

	// Carry the pelvis over the planted foot. Split the wind-up across the spine.
	// Lower enough to reach the supporting ankle, then ease back up.
	HipDrop += (FMath::Min(PelvisDrop, 17.0) - HipDrop) * (bStanding && HipDrop < PelvisDrop ? 1. : Blend);
	const double Pump = AtEase * RunBlend(Gait);
	const double SpineTurn = Twist - HipTurn + Pump * 7. * ArmSwing(Phase);
	const FVector Wrists[] = {Base.InverseTransformPosition(UpperHand.TransformPosition(Cuff)),
		Base.InverseTransformPosition(LowerHand.TransformPosition(Cuff))};
	const double ReachDown = 1. - FMath::SmoothStep(98., 132., FMath::Min(Wrists[0].Z, Wrists[1].Z));
	// Move the upper back into an extended cut before asking the clavicles
	// for the last few centimetres. Keep the belt and casting poses independent.
	const double Drive = (1. - AtEase) * (1. - Casting) * FMath::SmoothStep(30., 45., FMath::Max(Wrists[0].X, Wrists[1].X));
	const double Lean = FMath::Lerp(4. - Walk * (4. + Run * 3.) - 8. * ReachDown, 1., StandingRest) - 10. * Drive;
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

	for (int32 I = 0; I < 2; ++I)
	{
		FSide& Side = Sides[I];
		const double Sign = I == 0 ? 1.0 : -1.0;
		const FVector Knee = FRotator(0, Side.TurnYaw * .68, 0).RotateVector(FVector(1, Sign * .22, 0));
		Solve(Side.Leg, Ankles[I], Knee, false);
		FTransform Foot = Joints[Side.Leg.End];
		const FQuat Slope = FQuat::FindBetweenNormals(FVector::UpVector, Side.FloorNormal);
		Foot.SetRotation(Slope * FRotator(ToePitch[I], Side.TurnYaw, 0).Quaternion() * Foot.GetRotation());
		Place(Side.Leg.End, Foot);
		if (I == Landed)
		{
			if (auto* Soundscape = Body->GetOwner()->FindComponentByClass<UFellSoundscape>())
			{
				Soundscape->Footfall(.20f, Base.TransformPosition(Foot.GetLocation()));
			}
		}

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
		const FVector Shift = Forward + Reach.GetSafeNormal() * Advance + FVector(4,-5,-9) * Cross;
		FTransform Clavicle = Joints[Side.Shoulder];
		const FVector Collar = Socket.GetLocation() - Clavicle.GetLocation();
		// Rotate the collar before allowing the shoulder pad to travel. Moving
		// the entire socket with the target used to pull it out of the cuirass.
		const FQuat Protract = FQuat::FindBetweenVectors(Collar, Collar + Shift.GetClampedToMaxSize(15.));
		Clavicle.SetRotation(Protract * Clavicle.GetRotation());
		const FVector Pivot = Clavicle.GetLocation() + Protract.RotateVector(Collar);
		const FVector Residual = Wrist - Pivot;
		// Let the collar follow a low, close grip rather than locking the
		// leading elbow at its reach limit. Release the reserve on extension.
		const double Gather = Cut && Hilt && !bReaching ? ReadyWeight : 0.;
		const double Reserve = 1. + 2.6 * Gather;
		const FVector Slide = Residual - Residual.GetClampedToMaxSize(Length - Reserve);
		FTransform& Hand = I == 0 ? UpperHand : LowerHand;
		FQuat Glove = Base.GetRotation().Inverse() * Hand.GetRotation();
		Clavicle.AddToTranslation(Slide);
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
		// The running glove already points along the forearm. Keep the elbow
		// behind its cuff, releasing the left arm as the spell takes over.
		Pole = FMath::Lerp(Pole, -CuffAxis, I == 0 ? Pump : Pump * (1. - Casting));
		const double Keyed = Cut ? Cut->Keyed : 0.;
		if (Keyed > 0.)
		{
			const FVector Guide = I == 0 ? Cut->RightElbow : Cut->LeftElbow;
			const FVector Bend = FVector::VectorPlaneProject(Guide - Socket.GetLocation(), Line).GetSafeNormal();
			Pole = FMath::Lerp(FVector::VectorPlaneProject(Pole, Line).GetSafeNormal(), Bend, Keyed);
		}
		// Transport the bend plane through a reversal without delaying the
		// hand. Only the elbow can lag when a cut changes direction abruptly.
		const FVector Previous = FVector::VectorPlaneProject(Side.ElbowPole, Line).GetSafeNormal();
		Side.ElbowPole = FVector::VectorPlaneProject(Pole, Line).GetSafeNormal();
		if (!bWarp && !Previous.IsNearlyZero())
		{
			const double Angle = FMath::Atan2(Line.Dot(FVector::CrossProduct(Previous, Side.ElbowPole)),
				Previous.Dot(Side.ElbowPole));
			const double Limit = FMath::Lerp(11., 18., Keyed) * Dt;
			Side.ElbowPole = FQuat(Line, FMath::Clamp(Angle, -Limit, Limit)).RotateVector(Previous);
		}
		Solve(Arm, Wrist, Side.ElbowPole, true);
		const bool bHolding = Hilt && (I == 0 || (Casting <= 0. && !bReaching));
		const bool bContinuous = bHolding && Side.bGripping && !bWarp;
		bool bRefit = bHolding && EaseWrist(Hand, *Hilt, Base.TransformPosition(Joints[Arm.Lower].GetLocation()));
		if (bHolding)
		{
			// Limit the final socket after elbow compensation. Keep the hand seated
			// while the blade and camera turn, with no roll across the fingers.
			FRotator Palm = (Hilt->Inverse() * Hand.GetRotation()).Rotator();
			if (bContinuous && Cut && Cut->Keyed > 0.)
			{
				const FRotator Delta = (Palm - Side.PalmOnHilt).GetNormalized();
				const double Travel = FMath::Sqrt(Delta.Yaw * Delta.Yaw + Delta.Pitch * Delta.Pitch);
				const double Step = FMath::RadiansToDegrees(13. * Dt);
				if (Travel > Step)
				{
					Palm = Side.PalmOnHilt + Delta * (Step / Travel);
					Palm.Roll = 0.;
					Hand.SetRotation(*Hilt * Palm.Quaternion());
					bRefit = true;
				}
			}
			Side.PalmOnHilt = Palm.GetNormalized();
		}
		if (bRefit)
		{
			// Re-seat the vambrace after the small turn. Preserve the elbow plane,
			// using the clavicle only if the new wrist is outside reach.
			const FVector Target = Base.InverseTransformPosition(Hand.TransformPosition(Cuff));
			const FVector Extension = Target - Socket.GetLocation();
			const FVector Extra = Extension - Extension.GetClampedToMaxSize(Length - .5 - 3.1 * Gather);
			if (!Extra.IsNearlyZero())
			{
				Clavicle.AddToTranslation(Extra);
				Socket.AddToTranslation(Extra);
				Place(Side.Shoulder, Clavicle);
				Place(Arm.Upper, Socket);
			}
			Solve(Arm, Target, Side.ElbowPole, true);
			Glove = Base.GetRotation().Inverse() * Hand.GetRotation();
		}
		// The final wrist fit can move the hinge past the pole's angular
		// limit. Ease the actual hinge in body space, then recover both lengths.
		const double ArmDt = FMath::Max(.001, double(Dt));
		if (bHolding)
		{
			const FVector Target = Joints[Arm.End].GetLocation();
			const FVector PalmPoint = Base.InverseTransformPosition(Hand.GetLocation());
			FVector Hinge = Joints[Arm.Lower].GetLocation();
			if (I == 0 && Cut)
			{
				const double AcrossView = FMath::SmoothStep(0.,12.,-PalmPoint.Y) *
					FMath::SmoothStep(146.,161.,Hinge.Z) * (1.-Guard);
				Hinge += FVector(0,7,-12)*AcrossView;
			}
			if (bContinuous)
			{
				const FVector DesiredSpeed = (Hinge-Side.LastElbow)/ArmDt;
				const FVector Change = (DesiredSpeed-Side.ElbowVelocity).GetClampedToMaxSize(11500.*ArmDt);
				Hinge = Side.LastElbow + (Side.ElbowVelocity+Change).GetClampedToMaxSize(360.)*ArmDt;
			}
			if (I == 1)
			{
				const FLimb& Other = Sides[0].Arm;
				FVector A, B;
				FMath::SegmentDistToSegmentSafe(Hinge, Target, Joints[Other.Lower].GetLocation(),
					Joints[Other.End].GetLocation(), A, B);
				const FVector Gap = A-B;
				const double Penetration = 7.5-Gap.Size();
				if (Penetration > 0.) { Hinge += Gap.GetSafeNormal(UE_SMALL_NUMBER,FVector(0,-1,0))*Penetration*1.8; }
			}
			const FVector Aim = (PalmPoint-Target).GetSafeNormal();
			FVector SleeveAxis = (Target-Hinge).GetSafeNormal();
			const double Bend = FMath::Acos(SleeveAxis.Dot(Aim));
			const double Limit = FMath::DegreesToRadians(48.);
			if (Bend > Limit)
			{
				const FQuat Swing = FQuat::FindBetweenNormals(Aim,SleeveAxis);
				SleeveAxis = FQuat::Slerp(FQuat::Identity,Swing,Limit/Bend).RotateVector(Aim);
			}
			Hinge = Target-SleeveAxis*LowerLength;
			const FVector Upper = Hinge-Socket.GetLocation();
			const FVector ShiftHinge = Upper-Upper.GetSafeNormal()*UpperLength;
			Clavicle.AddToTranslation(ShiftHinge);
			Socket.AddToTranslation(ShiftHinge);
			Place(Side.Shoulder,Clavicle);
			Place(Arm.Upper,Socket);
			Solve(Arm,Target,Hinge-Socket.GetLocation(),true);
		}
		const FVector Solved = Joints[Arm.Lower].GetLocation();
		Side.ElbowVelocity = bContinuous ? (Solved-Side.LastElbow)/ArmDt : FVector::ZeroVector;
		Side.LastElbow = Solved;
		const FVector Axis = (Joints[Arm.End].GetLocation() - Solved).GetSafeNormal();
		const FVector Palm = FVector::VectorPlaneProject(Glove.GetAxisY() * Sign, Axis);
		const FVector Outside = FVector::VectorPlaneProject(FVector(0,Sign,0), Axis);
		const double Roll = FMath::Clamp(FMath::Atan2(FVector::DotProduct(Axis,FVector::CrossProduct(Outside,Palm)),
			FMath::Max(.3, FVector::DotProduct(Outside,Palm))), -.66, .66);
		double& Sleeve = Side.ForearmRoll;
		Sleeve += (Roll - Sleeve) * Blend;
		FTransform Elbow = Joints[Arm.Lower];
		const FQuat Neutral = Elbow.GetRotation();
		Elbow.SetRotation(FQuat(Axis, Sleeve) * Neutral);
		if (Side.bGripping && bHolding && !bWarp)
		{
			// Let the vambrace turn with a rapid pronation. Measure relative
			// rotation so turning the player cannot add twist to the wrist.
			const FQuat Delta = Elbow.GetRotation().Inverse() * Glove * Side.PalmInSleeve.Inverse();
			const double TwistStep = Delta.GetTwistAngle(Neutral.UnrotateVector(Axis));
			const double FreeRoll = 15.*Dt;
			Sleeve = FMath::Clamp(Sleeve + TwistStep - FMath::Clamp(TwistStep,-FreeRoll,FreeRoll), -1.2, 1.2);
			Elbow.SetRotation(FQuat(Axis, Sleeve) * Neutral);
		}
		Side.PalmInSleeve = Elbow.GetRotation().Inverse() * Glove;
		Side.bGripping = bHolding;
		Place(Arm.Lower, Elbow);
		Place(Arm.End, Joints[Arm.End]);
		Body->BoneSpaceTransforms[Arm.End].SetScale3D(FVector::ZeroVector);
	}
	Body->RefreshBoneTransforms();
}
