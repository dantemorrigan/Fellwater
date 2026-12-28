#pragma once

#include "CoreMinimal.h"

class UPoseableMeshComponent;
class USkeletalMesh;

// Run on the authored local pose after positioning the wrist and before
// RefreshBoneTransforms. Targets and distances are in world centimetres.
class FFellGripContact
{
public:
	// Measured at the upper and lower leather wraps of SM_Longsword.
	static constexpr double SwordRadius[2] = {1.49,1.37};

	void Bind(const USkeletalMesh& Asset);
	void Cylinder(UPoseableMeshComponent& Hand, FVector Origin, FVector Axis, double Radius, double Weight = 1.) const;
	void Box(UPoseableMeshComponent& Hand, const FTransform& Frame, double HalfExtent, double Weight = 1.) const;
	void Plane(UPoseableMeshComponent& Hand, FVector Point, FVector OutwardNormal, double Weight = 1.) const;

private:
	struct FHinge
	{
		int32 Bone;
		FVector Flex;
		FVector Pad;
	};
	FHinge Fingers[5][3];
	FVector BoxPads[5];
	int32 BoneCount = 0;

	using FSurfaceDistance = TFunctionRef<double(FVector, FVector&)>;
	void Fit(UPoseableMeshComponent& Hand, double Weight, FSurfaceDistance Surface, bool bEdge = false) const;
};
