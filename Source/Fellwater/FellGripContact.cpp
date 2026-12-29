#include "FellGripContact.h"

#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace
{
	// Leather cross-sections in SK_Gauntlet bind space (X, Y, Z, radius).
	// The rigid plates on the back of the fingers do not seat on the grip.
	const FVector4 GripPads[5][3] = {
		{FVector4{1.98,2.05, 3.56,1.03}, FVector4{2.38,-1.47, 3.55,.93}, FVector4{-.68,-2.25, 3.35,.81}},
		{FVector4{2.02,2.03, 1.17,1.06}, FVector4{2.40,-1.49, 1.16,.96}, FVector4{-.90,-2.25, 1.08,.82}},
		{FVector4{1.87,1.95,-1.18, .98}, FVector4{2.29,-1.43,-1.20,.90}, FVector4{-.81,-2.25,-1.34,.79}},
		{FVector4{1.64,1.73,-3.47, .88}, FVector4{1.96,-1.34,-3.50,.80}, FVector4{-.48,-2.14,-3.59,.69}},
		{FVector4{-4.1,-.61, 3.68,1.04}, FVector4{-1.41,-3.06, 3.28,.88}, FVector4{.84,-3.55, 2.35,.77}},
	};

	// Box edges bear on the actual distal leather instead of the centre of a
	// cylinder. Measured in the bind frame from the seated pose at frame 84.
	const FVector EdgePoints[] = {
		{-1.53,-1.85,3.83}, {-.90,-1.20,1.01}, {-1.37,-1.67,-.99},
		{-.35,-1.69,-3.09}, {1.52,-3.04,1.80}
	};

	FFellDigits Even(double Weight) { return {{Weight, Weight, Weight, Weight, Weight}}; }
}

void FFellGripContact::Bind(const USkeletalMesh& Asset)
{
	BoneCount = 0;
	const auto& Skeleton = Asset.GetRefSkeleton();
	const auto& Rest = Skeleton.GetRefBonePose();
	const TCHAR* Names[] = {TEXT("Index"),TEXT("Middle"),TEXT("Ring"),TEXT("Little"),TEXT("Thumb")};
	for (int32 I = 0; I < 5; ++I)
	{
		for (int32 J = 0; J < 3; ++J)
		{
			FHinge& Hinge = Fingers[I][J];
			Hinge.Bone = Skeleton.FindBoneIndex(*FString::Printf(TEXT("%s%d"), Names[I], J+1));
			if (Hinge.Bone == INDEX_NONE || (J && Skeleton.GetParentIndex(Hinge.Bone) != Fingers[I][J-1].Bone))
			{
				UE_LOG(LogTemp, Warning, TEXT("Grip contact requires the %s chain in SK_Gauntlet"), Names[I]);
				return;
			}
			FTransform Joint = Rest[Hinge.Bone];
			for (int32 P = Skeleton.GetParentIndex(Hinge.Bone); P != INDEX_NONE; P = Skeleton.GetParentIndex(P))
			{
				Joint *= Rest[P];
			}
			Hinge.Flex = Joint.InverseTransformVectorNoScale(FVector::UpVector);
			Hinge.Pad = Joint.InverseTransformPosition(FVector(GripPads[I][J]));
			if (J == 2) { BoxPads[I] = Joint.InverseTransformPosition(EdgePoints[I]); }
		}
	}
	BoneCount = Rest.Num();
}

void FFellGripContact::Fit(UPoseableMeshComponent& Hand, const FFellDigits& Weights, FSurfaceDistance Surface, bool bEdge) const
{
	auto& Pose = Hand.BoneSpaceTransforms;
	if (!BoneCount || Pose.Num() != BoneCount) { return; }
	const auto& Skeleton = Hand.GetSkinnedAsset()->GetRefSkeleton();
	const FTransform& Wrist = Hand.GetComponentTransform();
	for (int32 I = 0; I < 5; ++I)
	{
		const double Weight = FMath::Min(Weights[I],1.);
		if (Weight <= 0.) { continue; }
		const auto& Digit = Fingers[I];
		FTransform Base = FTransform::Identity;
		for (int32 P = Skeleton.GetParentIndex(Digit[0].Bone); P != INDEX_NONE; P = Skeleton.GetParentIndex(P))
		{
			Base *= Pose[P];
		}

		// Fit the distal joint first. Each hinge then sees the updated pads
		// downstream, so a fingertip can settle without lifting its neighbours.
		double Bend[3] = {};
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			FVector Pivot[3], Axis[3], Centre[3];
			FTransform Joint = Base;
			for (int32 J = 0; J < 3; ++J)
			{
				const FHinge& Hinge = Digit[J];
				FTransform Local = Pose[Hinge.Bone];
				Local.SetRotation(Local.GetRotation()*FQuat(Hinge.Flex,Bend[J]));
				Joint = Local * Joint;
				Pivot[J] = Joint.GetLocation();
				Axis[J] = Joint.TransformVectorNoScale(Hinge.Flex);
				Centre[J] = Joint.TransformPosition(bEdge && J == 2 ? BoxPads[I] : Hinge.Pad);
			}
			for (int32 J = 2; J >= 0; --J)
			{
				double Slope = 0., Curvature = .65;
				for (int32 K = bEdge ? 2 : J; K < 3; ++K)
				{
					FVector Normal;
					const double Radius = bEdge ? .045 : GripPads[I][K].W;
					const double Gap = Surface(Wrist.TransformPosition(Centre[K]),Normal)-Radius;
					// The thumb web is already planted. Pulling the pad closer would
					// drag it through the bevel. Let it back off under pressure only.
					if (bEdge && I == 4 && Gap >= 0.) { continue; }
					// Ease off the pull outside contact. Never chase a distant surface.
					const double Influence = 1.-FMath::SmoothStep(.03,.65,Gap);
					if (Influence <= 0.) { continue; }
					// Rotate in hand space before reflecting the tangent for the left glove.
					const FVector Tangent = FVector::CrossProduct(Axis[J], Centre[K]-Pivot[J]);
					const double Rate = Normal.Dot(Wrist.TransformVector(Tangent));
					Slope += Influence * Gap * Rate;
					Curvature += Influence * Rate * Rate;
				}
				constexpr double LimitDegrees[] = {4.,7.,9.};
				const double Limit = FMath::DegreesToRadians(LimitDegrees[J]);
				const double Next = FMath::Clamp(Bend[J] - Slope/Curvature, -Limit, Limit);
				const FQuat Delta(Axis[J],Next-Bend[J]);
				for (int32 K = J; K < 3; ++K)
				{
					Centre[K] = Pivot[J] + Delta.RotateVector(Centre[K]-Pivot[J]);
				}
				Bend[J] = Next;
			}
		}
		for (int32 J = 0; J < 3; ++J)
		{
			FTransform& Bone = Pose[Digit[J].Bone];
			Bone.SetRotation(Bone.GetRotation()*FQuat(Digit[J].Flex,Weight*Bend[J]));
		}
	}
}

void FFellGripContact::Cylinder(UPoseableMeshComponent& Hand, FVector Origin, FVector Axis, double Radius, double Weight) const
{
	Cylinder(Hand,Origin,Axis,Radius,Even(Weight));
}

FFellDigits FFellGripContact::Clearance(const UPoseableMeshComponent& Hand, FVector Origin, FVector Axis, double Radius) const
{
	FFellDigits Gaps;
	if (!BoneCount || !Axis.Normalize()) { return Gaps; }
	for (int32 I = 0; I < 5; ++I)
	{
		Gaps[I] = UE_BIG_NUMBER;
		for (int32 J = 0; J < 3; ++J)
		{
			const FHinge& Hinge = Fingers[I][J];
			const FVector Pad = Hand.GetBoneTransform(Hinge.Bone).TransformPosition(Hinge.Pad);
			const double Distance = FVector::VectorPlaneProject(Pad-Origin,Axis).Size();
			Gaps[I] = FMath::Min(Gaps[I],Distance-Radius-GripPads[I][J].W);
		}
	}
	return Gaps;
}

void FFellGripContact::Cylinder(UPoseableMeshComponent& Hand, FVector Origin, FVector Axis, double Radius, const FFellDigits& Weights) const
{
	if (!Axis.Normalize() || Radius <= 0.) { return; }
	Fit(Hand,Weights,[&](FVector Position, FVector& Normal)
	{
		const FVector Radial = FVector::VectorPlaneProject(Position-Origin,Axis);
		Normal = Radial.GetSafeNormal();
		return Radial.Size()-Radius;
	});
}

void FFellGripContact::Box(UPoseableMeshComponent& Hand, const FTransform& Frame, double HalfExtent, double Weight) const
{
	if (HalfExtent <= 0.) { return; }
	Fit(Hand,Even(Weight),[&](FVector Position, FVector& Normal)
	{
		const FVector Local = Frame.InverseTransformPositionNoScale(Position);
		const FVector Offset = Local - Local.BoundToCube(HalfExtent);
		if (!Offset.IsNearlyZero())
		{
			Normal = Frame.TransformVectorNoScale(Offset.GetSafeNormal());
			return Offset.Size();
		}
		// Inside the box, escape through the nearest face.
		const FVector Distance = Local.GetAbs();
		int32 Face = Distance.X >= Distance.Y ? 0 : 1;
		if (Distance.Z > Distance[Face]) { Face = 2; }
		FVector Out = FVector::ZeroVector;
		Out[Face] = Local[Face] < 0. ? -1. : 1.;
		Normal = Frame.TransformVectorNoScale(Out);
		return Distance[Face]-HalfExtent;
	},true);
}

void FFellGripContact::Plane(UPoseableMeshComponent& Hand, FVector Point, FVector OutwardNormal, double Weight) const
{
	if (!OutwardNormal.Normalize()) { return; }
	Fit(Hand,Even(Weight),[&](FVector Position, FVector& Normal)
	{
		Normal = OutwardNormal;
		return Normal.Dot(Position-Point);
	});
}
