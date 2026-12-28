#pragma once

#include "CoreMinimal.h"
#include "FellGripContact.h"

class UFellFire;
class UPoseableMeshComponent;

// Left gauntlet poses in eye space. The harness solves the elbow and sleeve
// to the resulting cuff, including during release and recovery.
class FFellCastHand
{
public:
	static FTransform Carry(const FTransform& Eye);
	FFellGripContact GripContact;
	void BindPalm(const USkeletalMesh& Asset);
	void ArchPalm(UPoseableMeshComponent& Glove, double Weight, const FVector4& Angles) const;
	void FinishPose(UPoseableMeshComponent& Glove) const;
	void BindHinge(int32 Finger, int32 Segment, int32 Index, const FTransform& Rest);
	void Pose(UPoseableMeshComponent& Glove, UFellFire& Fire, const FTransform& Eye, FTransform& Hand,
		TConstArrayView<FTransform> SheathedOpen, double Dt, double Time, double Phase, double Gait);

	void Pour(UPoseableMeshComponent& Glove, UFellFire& Fire, FTransform& Hand,
		const FTransform& Eye, FVector Wick, double Seconds) const;
	void Push(UPoseableMeshComponent& Glove, FTransform& Hand, const FTransform& Eye,
		const FTransform& Contact, double Reach, double Flatten) const;

	// Apply the three hinge angles and knuckle spread in the glove's palm axes.
	void BendFinger(UPoseableMeshComponent& Glove, double Weight, int32 Finger,
		const FVector4& Angles, double ThumbRoll) const;
	void Shape(UPoseableMeshComponent& Glove, double Weight, double Open, double Flat,
		double Spread, double Thumb, double Relax = 0.) const;

private:
	struct FHinge
	{
		int32 Bone = INDEX_NONE;
		FVector Flex, Spread;
	};
	FHinge Fingers[5][3];
	int32 Metacarpals[4] = {INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE};
	int32 CupIndex = INDEX_NONE, FoldIndex = INDEX_NONE;
	double Retract = 0.;
};
