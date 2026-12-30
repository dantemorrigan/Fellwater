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
	// Press flattens the palm against a hilt, which lies across it at Tilt degrees.
	void FinishPose(UPoseableMeshComponent& Glove, double Press = 0., double Tilt = 0.) const;
	void BindHinge(int32 Finger, int32 Segment, int32 Index, const FTransform& Rest);
	// Blends from the pose the glove already has on the hilt or beside the thigh.
	void Pose(UPoseableMeshComponent& Glove, UFellFire& Fire, const FTransform& Eye, FTransform& Hand,
		bool bSheathed, double Dt, double Time, double Phase, double Gait);

	// Wrap the digits round a hilt. Tension 0 lets them lie on it, 1 clenches them.
	void Wrap(UPoseableMeshComponent& Glove, double Tilt, const FFellDigits& Tension) const;
	void Unfold(UPoseableMeshComponent& Glove, TConstArrayView<FTransform> Open, const FFellDigits& Amount) const;

	void Pour(UPoseableMeshComponent& Glove, UFellFire& Fire, FTransform& Hand,
		const FTransform& Eye, FVector Wick, double Seconds) const;
	static FTransform PalmOnWood(const FTransform& Contact, double Side, double Meet, double Flat, double Roll = 0.);
	void Push(UPoseableMeshComponent& Glove, FTransform& Hand, const FTransform& Eye,
		const FTransform& Contact, double Side, double Reach, double Flatten) const;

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
	int32 CupIndex = INDEX_NONE, FoldIndex = INDEX_NONE, StraightIndex = INDEX_NONE, SlantIndex = INDEX_NONE;
	double Retract = 0.;
};
