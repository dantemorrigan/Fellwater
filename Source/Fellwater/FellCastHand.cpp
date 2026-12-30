#include "FellCastHand.h"

#include "Animation/MorphTarget.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "FellFire.h"
#include "FellHandMotion.h"

namespace
{
	struct FCastingKey
	{
		double Frame;
		FVector Wrist;
		FRotator Turn;
		FVector Flame;
		double ThumbRoll;
		FVector4 Arch;
		FVector4 Digits[5]; // Three joint angles and the spread at the knuckle.
	};

	#include "FellCastHand.inl"
	#include "FellGripHand.inl"

	FCastingKey CastingPose(double Frame)
	{
		int32 Next = 1;
		while (Next + 1 < UE_ARRAY_COUNT(CastingKeys) && CastingKeys[Next].Frame < Frame) { ++Next; }
		const FCastingKey& A = CastingKeys[Next - 1];
		const FCastingKey& B = CastingKeys[Next];
		const double T = FMath::Clamp((Frame - A.Frame) / (B.Frame - A.Frame), 0., 1.);
		FCastingKey Result = A;
		Result.Wrist = FMath::Lerp(A.Wrist, B.Wrist, T);
		Result.Turn = FMath::Lerp(A.Turn, B.Turn, T);
		Result.Flame = FMath::Lerp(A.Flame, B.Flame, T);
		Result.ThumbRoll = FMath::Lerp(A.ThumbRoll, B.ThumbRoll, T);
		Result.Arch = FMath::Lerp(A.Arch, B.Arch, T);
		for (int32 I = 0; I < 5; ++I)
		{
			Result.Digits[I] = FMath::Lerp(A.Digits[I], B.Digits[I], T);
		}
		return Result;
	}
}

FTransform FFellCastHand::Carry(const FTransform& Eye)
{
	const FRotator Look = Eye.Rotator();
	const FQuat Facing = FRotator(0., Look.Yaw, 0.).Quaternion();
	const FQuat Tilt = FRotator(FMath::Clamp(Look.Pitch, -24., 34.), 0., 0.).Quaternion();
	const FQuat Blade = FRotator(-68., 16., 0.).Quaternion() * FQuat(FVector::UpVector, FMath::DegreesToRadians(78.));
	return FTransform(Facing * Tilt * Blade, Eye.GetLocation() + (Facing * Tilt).RotateVector(FVector(34, 29, -27)));
}

void FFellCastHand::BindHinge(int32 Finger, int32 Segment, int32 Index, const FTransform& Rest)
{
	FHinge& Hinge = Fingers[Finger][Segment];
	Hinge.Bone = Index;
	Hinge.Flex = Rest.InverseTransformVectorNoScale(FVector::UpVector);
	Hinge.Spread = Rest.InverseTransformVectorNoScale(FVector::RightVector);
}

void FFellCastHand::BindPalm(const USkeletalMesh& Asset)
{
	const auto& Bones = Asset.GetRefSkeleton();
	for (int32 I = 0; I < 4; ++I)
	{
		Metacarpals[I] = Bones.GetParentIndex(Fingers[I][0].Bone);
	}
	const auto& Shapes = Asset.GetMorphTargets();
	for (int32 I = 0; I < Shapes.Num(); ++I)
	{
		if (Shapes[I]->GetFName() == TEXT("PalmCup")) { CupIndex = I; }
		if (Shapes[I]->GetFName() == TEXT("ThumbFold")) { FoldIndex = I; }
		if (Shapes[I]->GetFName() == TEXT("GripPalm")) { StraightIndex = I; }
		if (Shapes[I]->GetFName() == TEXT("GripSlant")) { SlantIndex = I; }
	}
}

void FFellCastHand::Wrap(UPoseableMeshComponent& Glove, double Tilt, const FFellDigits& Tension) const
{
	Glove.BoneSpaceTransforms = Glove.GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
	// The library holds the hilt at 0, 15 and 30 degrees across the palm.
	const double Slant = FMath::Clamp(Tilt/15.,-.2,2.2);
	const int32 Row = Slant < 1. ? 0 : 1;
	for (int32 I = 0; I < 5; ++I)
	{
		const FVector4 Closed = FMath::Lerp(GripDigits[Row][I],GripDigits[Row+1][I],Slant-Row);
		BendFinger(Glove,1.,I,Closed+LooseDigits[I]*(1.-Tension[I]),0.);
	}
}

void FFellCastHand::Unfold(UPoseableMeshComponent& Glove, TConstArrayView<FTransform> Open, const FFellDigits& Amount) const
{
	for (int32 I = 0; I < 5; ++I)
	{
		for (const FHinge& Hinge : Fingers[I])
		{
			Glove.BoneSpaceTransforms[Hinge.Bone].BlendWith(Open[Hinge.Bone],Amount[I]);
		}
	}
}

void FFellCastHand::ArchPalm(UPoseableMeshComponent& Glove, double Weight, const FVector4& Angles) const
{
	const auto& Rest = Glove.GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
	for (int32 I = 0; I < 4; ++I)
	{
		const int32 Index = Metacarpals[I];
		FTransform Bone = Rest[Index];
		// All four palm pivots share the proximal hinges' reference axes.
		Bone.SetRotation(Bone.GetRotation()*FQuat(Fingers[I][0].Flex,FMath::DegreesToRadians(Angles[I])));
		Glove.BoneSpaceTransforms[Index].BlendWith(Bone,Weight);
	}
}

void FFellCastHand::FinishPose(UPoseableMeshComponent& Glove, double Press, double Tilt) const
{
	// Poseable meshes have no AnimInstance to transfer their corrective curves.
	const auto& Shapes = Glove.GetSkinnedAsset()->GetMorphTargets();
	if (!Shapes.IsEmpty())
	{
		const auto& Rest = Glove.GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
		const auto Angle = [&](int32 Bone)
		{
			const auto& Local = Glove.BoneSpaceTransforms[Bone];
			return FMath::RadiansToDegrees(Local.GetRotation().AngularDistance(Rest[Bone].GetRotation()));
		};
		Glove.ActiveMorphTargets.Reset();
		Glove.MorphTargetWeights.SetNumZeroed(Shapes.Num());
		const auto Apply = [&](int32 Index, double Weight)
		{
			if (!Shapes.IsValidIndex(Index)) { return; }
			Glove.MorphTargetWeights[Index] = float(Weight);
			Glove.ActiveMorphTargets.Add(Shapes[Index].Get(),Index);
		};
		const double Slant = FMath::Clamp((Tilt-6.)/24.,0.,1.);
		Apply(CupIndex,1.-FMath::SmoothStep(12.,80.,Angle(Fingers[1][1].Bone)));
		Apply(FoldIndex,(1.-Press)*FMath::SmoothStep(8.,44.,Angle(Fingers[4][0].Bone)));
		Apply(StraightIndex,Press*(1.-Slant));
		Apply(SlantIndex,Press*Slant);
	}
	Glove.RefreshBoneTransforms();
}

void FFellCastHand::Pose(UPoseableMeshComponent& Glove, UFellFire& Fire, const FTransform& Eye, FTransform& Hand,
	bool bSheathed, double Dt, double Time, double Phase, double Gait)
{
	const double Blend = Fire.Blend();
	// Every finger has let go before the palm lifts. On the way back the palm
	// lies on the leather again before the first of them closes.
	const double Ready = bSheathed ? Blend : FMath::SmoothStep(.16, .50, Blend);
	const double Cast = Fire.ThrowTime();
	const double Frame = Cast >= 0. ? 140. + 100. * Cast
		: 40. * (bSheathed ? 1. : Blend) + 100. * Fire.Charge() * FMath::SmoothStep(.25, 1., Blend);
	FCastingKey Key = CastingPose(Frame);
	if (Cast >= 0. && Cast < .14 && Fire.Charge() < 1.)
	{
		// A short charge starts lower. Join the common wind-up at the wrist reversal.
		const FCastingKey Start = CastingPose(40.+100.*Fire.Charge());
		const double Join = FMath::SmoothStep(0.,.14,Cast);
		Key.Wrist = FMath::Lerp(Start.Wrist,Key.Wrist,Join);
		Key.Flame = FMath::Lerp(Start.Flame,Key.Flame,Join);
		Key.Turn = FMath::Lerp(Start.Turn,Key.Turn,Join);
		Key.ThumbRoll = FMath::Lerp(Start.ThumbRoll,Key.ThumbRoll,Join);
		Key.Arch = FMath::Lerp(Start.Arch,Key.Arch,Join);
		for (int32 I = 0; I < 5; ++I)
		{
			Key.Digits[I] = FMath::Lerp(Start.Digits[I],Key.Digits[I],Join);
		}
	}
	// Follow the opposite foot. The wrist rolls later than the arm and steadies for release.
	const double Throw = FMath::SmoothStep(0.,.17,Cast) * (1.-FMath::SmoothStep(.39,.68,Cast));
	const double Weight = (Gait-.44*FMath::Max(0.,Gait-1.)) * (1.-.21*Fire.Charge()) * (1.-Throw);
	const double Swing = Weight * FMath::Cos(Phase-.38);
	const double Sway = Weight * FMath::Sin(Phase-.22);
	const double Bounce = Weight * FMath::Sin(2.*Phase-.68);
	const double Loose = Ready*(1.-Throw)*(1.-.28*Weight);
	const FTransform Motion = FellHandMotion::Sway(Time,Loose);
	const FVector Drift = Motion.GetLocation() + FVector(2.8*Swing,1.85*Sway,1.36*Bounce+.64*Swing);
	const FQuat Roll = Motion.GetRotation()*FRotator(2.*Swing+1.3*Bounce,2.2*Sway,4.3*Weight*FMath::Sin(Phase-.71)).Quaternion();
	FTransform Target = FTransform(Roll*Key.Turn.Quaternion(), Key.Wrist + Drift, FVector(1., -1., 1.)) * Eye;
	FVector Center = Eye.TransformPosition(Key.Wrist + Drift + Roll.RotateVector(Key.Flame-Key.Wrist));
	const FRotator Look = Eye.Rotator();
	const FQuat Facing = FRotator(0., Look.Yaw, 0.).Quaternion();
	const double Down = bSheathed ? FMath::SmoothStep(31., 76., -Look.Pitch) : 0.;
	// Pass inside the pommel at the left hip. Keep the flame on the same palm socket.
	const FVector Clearance = Facing.RotateVector(FVector(15., 13., 5.)) * Down;
	Target.AddToTranslation(Clearance);
	Center += Clearance;
	// Let the hot core lift clear of the fingertips as its radius grows.
	const double Lift = FMath::SmoothStep(.2,1.,Fire.Charge()) * (1.-FMath::SmoothStep(.14,.27,Cast));
	Center += Eye.GetUnitAxis(EAxis::Z) * Lift * (2.65+.33*FMath::Sin(Time*4.7));

	// Keep the gauntlet and its light together when approaching a wall.
	const FVector Reach = Center - Eye.GetLocation();
	FHitResult Hit;
	const bool bWall = Glove.GetWorld()->SweepSingleByChannel(Hit, Eye.GetLocation(), Center, FQuat::Identity,
		ECC_Visibility, FCollisionShape::MakeSphere(12.f),
		FCollisionQueryParams(SCENE_QUERY_STAT(CastHand), false, Glove.GetOwner()));
	const double Shorten = bWall ? FMath::Clamp(Reach.Size() - Hit.Distance, 0., 14.) : 0.;
	Retract = FMath::Lerp(Retract, Shorten, 1. - FMath::Exp(-21. * Dt));
	const FVector Pull = -Reach.GetSafeNormal() * Retract;
	Target.AddToTranslation(Pull);
	Hand.BlendWith(Target, Ready);
	if (bSheathed)
	{
		// Lift over the guard in body space, even when the camera points at the boots.
		const FVector Arc = Facing.RotateVector(FVector(11.+6.*Down,-10.,22.+12.*Down));
		Hand.AddToTranslation(Arc * (4. * Ready * (1. - Ready)));
	}
	Fire.SetPalm(FMath::Lerp(Hand.GetLocation(), Center + Pull, Ready));
	Glove.SetWorldTransform(Hand);

	// Index and thumb open first and the little finger last, all towards the
	// hand as it is once clear of the hilt.
	constexpr double Release[] = {0.,.03,.05,.07,.015};
	const auto Freed = [&](double Start) { return bSheathed ? Ready : FMath::SmoothStep(Start,Start+.10,Blend); };
	const FCastingKey Open = !bSheathed && Cast < 0. ? CastingPose(FMath::Max(Frame,12.)) : Key;
	ArchPalm(Glove,Freed(.05),Open.Arch);
	for (int32 I = 0; I < 5; ++I)
	{
		FVector4 Digit = Open.Digits[I];
		FellHandMotion::Relax(Digit,I,Time,Loose);
		BendFinger(Glove,Freed(Release[I]),I,Digit,Open.ThumbRoll);
	}
}
