#include "FellCastHand.h"
#include "FellChapel.h"
#include "FellFire.h"
#include "FellHandMotion.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace
{
	// Eye-space keys in centimetres. Angles stay unwrapped across the palm roll.
	struct FPourKey
	{
		double Time;
		FVector Palm;
		FVector Angles;
		double Open;
	};

	#include "FellTorchPalm.inl"

	const FPourKey PourKeys[] = {
		{0.,   {43,-19,-10}, {12,24,-79}, .86},
		{.42,  {37,-16, -6}, {25,31,-73}, .88},
		{.80,  {37,-17, -5}, {26,32,-72}, .88},
		{1.00, {37,-16, -4}, {25,31,-58}, .85},
		{1.20, {37,-13, -2}, {29,29,-23}, .80},
		{1.27, {38,-11,  0}, {34,27,  1}, .81},
		{1.52, {39, -9,  2}, {47,29, 70}, .74},
		{1.70, {39, -8,  4}, {54,34, 93}, .80},
		{2.04, {39,-10,  2}, {50,33,103}, .76},
		{2.49, {39,-10,  3}, {53,32,101}, .76},
		{2.60, {37,-11,  4}, {55,31, 97}, .78},
		{2.68, {34,-13,  6}, {50,30, 76}, .80},
		{2.79, {30,-18,  4}, {39,31,  4}, .91},
		{2.94, {27,-24, -3}, {41,27,-60}, .99},
		{3.26, {30,-21,-11}, {38,25,-67}, .98},
		ReturnPalm,
		{3.91, {34,-15, -4}, {42,24,-63}, .95},
		{4.10, {39,-17, -8}, {28,21,-62}, .94},
	};

	FPourKey SamplePour(double Seconds)
	{
		constexpr int32 Last = UE_ARRAY_COUNT(PourKeys)-1;
		int32 I = 0;
		while (I < Last-1 && Seconds > PourKeys[I+1].Time) { ++I; }
		const auto& Prev = PourKeys[FMath::Max(0,I-1)];
		const auto& A = PourKeys[I];
		const auto& B = PourKeys[I+1];
		const auto& Next = PourKeys[FMath::Min(Last,I+2)];
		const double Dt = B.Time-A.Time;
		const double T = FMath::Clamp((Seconds-A.Time)/Dt,0.,1.);
		auto Sample = [&](auto Member)
		{
			return FMath::CubicInterp(A.*Member, (B.*Member-Prev.*Member)*(Dt/(B.Time-Prev.Time)),
				B.*Member, (Next.*Member-A.*Member)*(Dt/(Next.Time-A.Time)), T);
		};
		return {Seconds,Sample(&FPourKey::Palm),Sample(&FPourKey::Angles),Sample(&FPourKey::Open)};
	}
}

void FFellCastHand::BendFinger(UPoseableMeshComponent& Glove, double Weight, int32 Finger,
	const FVector4& Angles, double ThumbRoll) const
{
	const auto& Rest = Glove.GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
	for (int32 J = 0; J < 3; ++J)
	{
		const auto& Hinge = Fingers[Finger][J];
		if (Hinge.Bone == INDEX_NONE) { continue; }
		const FQuat Flex(Hinge.Flex,FMath::DegreesToRadians(Angles[J]));
		const FQuat Splay(Hinge.Spread,FMath::DegreesToRadians(J == 0 ? Angles.W : 0.));
		FTransform Bone = Rest[Hinge.Bone];
		FQuat Turn = Flex*Splay;
		if (Finger == 4 && J == 0)
		{
			const FVector Axis = FVector::CrossProduct(Hinge.Spread,Hinge.Flex);
			Turn = FQuat(Axis,FMath::DegreesToRadians(ThumbRoll))*Turn;
		}
		Bone.SetRotation(Bone.GetRotation()*Turn);
		Glove.BoneSpaceTransforms[Hinge.Bone].BlendWith(Bone,Weight);
	}
}

void FFellCastHand::Shape(UPoseableMeshComponent& Glove, double Weight, double Open, double Flat,
	double Spread, double Thumb, double Relax) const
{
	// SK_Gauntlet binds in a closed fist. Straighten the middle joints last.
	constexpr double Cup[5][3] = {{44,70,41},{41,68,40},{36,66,38},{31,62,36},{-19,-22,-14}};
	constexpr double Press[5][3] = {{46,88,50},{47,87,52},{46,86,47},{47,82,44},{35,-11,-4}};
	constexpr double Fan[5] = {-8,-2,4,11,-9};
	// Middle and index touch first, then the heel and little finger.
	constexpr double Delay[] = {.04,0.,.10,.19,.26};
	const FVector4 Arch(-.9,0,1.7,4.4);
	ArchPalm(Glove,Weight,FMath::Lerp(Arch*(1.-Flat),ReturnArch,Relax));
	const double Roll = FMath::Lerp(FMath::Lerp(-34.+15.*Thumb,ReturnRoll,Relax),-42.,Flat);
	for (int32 I = 0; I < 5; ++I)
	{
		FVector4 Angles(0.,0.,0.,FMath::Lerp(Fan[I]*Spread,ReturnDigits[I][3],Relax));
		const double Pressure = FMath::SmoothStep(Delay[I],1.,Flat);
		if (I == 4) { Angles.W = FMath::Lerp(Angles.W,-39.,Flat); }
		for (int32 J = 0; J < 3; ++J)
		{
			const double Flexion = FMath::Lerp(Cup[I][J]*Open,Press[I][J],Pressure);
			Angles[J] = FMath::Lerp(Flexion,ReturnDigits[I][J],Relax);
		}
		BendFinger(Glove,Weight,I,Angles,Roll);
	}
}

void FFellCastHand::Pour(UPoseableMeshComponent& Glove, UFellFire& Fire, FTransform& Hand,
	const FTransform& Eye, FVector Wick, double Seconds) const
{
	const FPourKey Key = SamplePour(Seconds);
	const double Weight = FMath::SmoothStep(0.,.44,Seconds)*(1.-FMath::SmoothStep(3.63,4.10,Seconds));
	const double OverWick = FMath::SmoothStep(1.24,1.70,Seconds)*(1.-FMath::SmoothStep(2.49,2.83,Seconds));
	const FVector Above = Wick+FVector(0,0,14)+Eye.TransformVectorNoScale(FVector(-15,Key.Palm.Y,Key.Palm.Z));
	const FTransform Breath = FellHandMotion::Sway(Seconds,.8-.54*OverWick);
	const FVector Palm = FMath::Lerp(Eye.TransformPosition(Key.Palm),Above,OverWick)
		+ Eye.TransformVectorNoScale(Breath.GetLocation());
	const FRotator Turn(Key.Angles.X,Key.Angles.Y,Key.Angles.Z);
	const FVector Socket = Hand.InverseTransformPosition(Fire.PalmCenter());
	Hand.BlendWith(FTransform(Eye.GetRotation()*Breath.GetRotation()*Turn.Quaternion(),Palm,Hand.GetScale3D()),Weight);
	Glove.SetWorldTransform(Hand);
	const double Thumb = FMath::SmoothStep(1.06,1.62,Seconds)*(1.-FMath::SmoothStep(2.61,2.92,Seconds));
	const double Relax = .32*(1.-FMath::SmoothStep(.92,1.51,Seconds)) + FMath::SmoothStep(2.57,3.15,Seconds);
	Shape(Glove,Weight,Key.Open,0.,.88,Thumb,Relax);
	FinishPose(Glove);

	if (Seconds < FellKindle::Ignite)
	{
		const double Pass = FMath::SmoothStep(1.44,double(FellKindle::Ignite),Seconds);
		const double Gather = .38*FMath::SmoothStep(0.,1.27,Seconds);
		Fire.SetPalm(FMath::Lerp(Hand.TransformPosition(Socket),Wick+FVector(0,0,4),Pass));
		Fire.SetHandoff(FMath::Lerp(Gather,1.,Pass));
	}
}

FTransform FFellCastHand::PalmOnWood(const FTransform& Contact, double Side, double Meet, double Flat, double Roll)
{
	// Aim the pads at the plank throughout the lift. The left mesh mirrors Y.
	const FVector Back = -Side * FVector::ForwardVector;
	const FQuat Lift = FRotationMatrix::MakeFromXY(FVector(.80,-.46*Side,.72),Back).ToQuat();
	const FQuat Flush = FRotationMatrix::MakeFromXY(FVector(.42-.21*Flat+Roll,-.41*Side,.89),Back).ToQuat();
	// From fingertip contact to the heel of the glove, fitted to the padded mesh in cm.
	const double Depth = FMath::CubicInterp(-3.41,5.07,.36,1.56,Flat)-9.*Roll;
	return FTransform(FQuat::Slerp(Lift,Flush,Meet),FVector(Depth,0,0))*Contact;
}

void FFellCastHand::Push(UPoseableMeshComponent& Glove, FTransform& Hand, const FTransform& Eye,
	const FTransform& Contact, double Side, double Reach, double Flatten) const
{
	const FVector Toward = Contact.GetLocation()-Eye.GetLocation();
	const double Facing = Eye.GetUnitAxis(EAxis::X).Dot(Toward.GetSafeNormal());
	const double Press = FMath::SmoothStep(0.,1.,Flatten);
	const double Approach = FMath::SmoothStep(.50,1.,Reach);
	const double Follow = Approach*(1.-FMath::SmoothStep(65.,85.,Toward.Size()));
	// Once the palm bears weight, looking past the jamb must not pull it off the wood.
	const double Aim = FMath::SmoothStep(.03,.50,Facing);
	const double Raise = FMath::SmoothStep(0.,.74,Reach)*FMath::Lerp(Aim,1.,Press*Follow);
	if (Raise <= 0.) { return; }
	// The tips meet the wood before the palm. Extend along the leaf frame
	// so turning the head cannot slide the fingers across the grain.
	// Rock about the contact, keeping a planted fingertip stationary on the plank.
	const double Roll = .014*FMath::Sin(1.69*Glove.GetWorld()->GetTimeSeconds())*Follow;
	const FTransform Target = PalmOnWood(Contact,Side,Approach,Press,Roll);
	const FVector Arc = Eye.TransformPosition(FVector(28.+11.*Reach,Side*(23.-10.*Reach),-23.+16.*Reach));
	const FVector ReachLimit = Eye.GetLocation()+(Target.GetLocation()-Eye.GetLocation()).GetClampedToMaxSize(51.);
	const FVector Palm = FMath::Lerp(Arc,ReachLimit,Follow);
	Hand.BlendWith(FTransform(Target.GetRotation(),Palm,Hand.GetScale3D()),Raise);
	Glove.SetWorldTransform(Hand);
	Shape(Glove,Raise,.72+.19*Approach,.52*Approach+.48*Press,.47+.48*Press,FMath::SmoothStep(.56,.98,Reach));
	GripContact.Plane(Glove,Contact.GetLocation(),-Contact.GetUnitAxis(EAxis::X),.19*Follow*Raise);
	FinishPose(Glove);
}
