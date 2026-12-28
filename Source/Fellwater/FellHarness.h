#pragma once

#include "CoreMinimal.h"

class UPoseableMeshComponent;

// All joint targets are solved in the walker's yaw frame, in centimetres.
class FFellHarness
{
public:
	void Initialize(UPoseableMeshComponent& Body);
	FTransform BeltFrame() const;
	static const FVector Cuff;
	static FTransform GrippingHand(const FTransform& Grip, const FTransform& Base, bool bLeft);
	static void LimitGrip(FTransform& Goal, const FTransform& Eye, double Turn, double Down);
	void Pose(float Dt, const FTransform& Base, double Steps, double Gait, const FVector& Velocity,
		bool bAirborne, double Twist, double AtEase, double Guard, const FTransform& RightWrist, const FTransform& LeftWrist);

private:
	struct FLimb
	{
		int32 Upper, Lower, End;
	};

	struct FSide
	{
		int32 Shoulder;
		FLimb Arm, Leg;
		FVector FloorNormal = FVector::UpVector;
		double FloorHeight = 0.0;
		double ForearmRoll = 0.0;
		double TurnYaw = 0.0;
		double TurnLift = 0.0;
		double TurnPitch = 0.0;
	};

	void Solve(const FLimb& Limb, FVector Target, const FVector& Pole, bool bArm);
	void Place(int32 Index, const FTransform& Transform);
	void FindFloor(FSide& Side, const FTransform& Base, const FVector& Foot, double Blend, bool bAirborne);
	int32 UpdateTurn(double Dt, double Yaw, bool bStanding, bool bWarp);

	TWeakObjectPtr<UPoseableMeshComponent> Mesh;
	FTransform MeshToBase;
	TArray<int32> Parents;
	TArray<FTransform> Rest, Joints;
	int32 Hips, Lumbar, Chest, UpperChest;
	FSide Sides[2];
	FVector Direction = FVector::ForwardVector;
	FVector LastBase = FVector::ZeroVector;
	double LastYaw = 0.;
	double TurnStart = 0.;
	double TurnPhase = 0.;
	int32 SwingFoot = INDEX_NONE;
	double InAir = 0.0;
	double HipDrop = 3.6;
};
