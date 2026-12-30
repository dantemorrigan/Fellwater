#pragma once

#include "CoreMinimal.h"
#include "FellStandingTurn.h"

class UPoseableMeshComponent;
class AFellLeafContact;

// Palm angles about the shared hilt and elbow guides from the Blender actions.
struct FFellCutGrip
{
	double UpperYaw = 0., LowerYaw = 0.;
	double UpperPitch = 0., LowerPitch = 0.;
	FVector RightElbow = FVector::ZeroVector;
	FVector LeftElbow = FVector::ZeroVector;
	double UpperSlide = 0., LowerSlide = 0.; // Creep along the leather, in centimetres.
	double UpperHold = 1., LowerHold = 1.;   // Tension of the fingers, 1 is a clenched fist.
	double Keyed = 1.;                       // 0 leaves the palms and elbows to the fitted pose.

	void Add(const FFellCutGrip& From, const FFellCutGrip& To, double Share);
	void BlendWith(const FFellCutGrip& Other, double Share) { Add(*this, Other, Share); }
};

// All joint targets are solved in the walker's yaw frame, in centimetres.
class FFellHarness
{
public:
	void Initialize(UPoseableMeshComponent& Body, AFellLeafContact* Contact);
	FTransform BeltFrame() const;
	FLinearColor Soles[2] = { FLinearColor::Transparent, FLinearColor::Transparent };
	static const FVector Cuff;
	static FTransform GrippingHand(const FTransform& Grip, const FTransform& Base, bool bLeft,
		double Combat = 0., const FFellCutGrip* Cut = nullptr);
	static double RunBlend(double Gait) { return FMath::SmoothStep(1., 1.85, Gait); }
	static double StepLength(double Walk, double Run, double Lateral)
	{
		return FMath::Lerp(58. + 32. * Walk + 65. * Run, 37. + 21. * Walk + 42. * Run, Lateral);
	}
	void BlendRunningHand(FTransform& Hand, int32 Side, double Phase, double Weight) const;
	static void LimitGrip(FTransform& Goal, const FTransform& Eye, double Turn, double Down, const FFellCutGrip* Cut);
	void Pose(float Dt, const FTransform& Base, double Steps, double Gait, const FVector& Velocity,
		bool bAirborne, double Twist, double AtEase, double Guard, double Casting,
		FTransform& UpperHand, FTransform& LowerHand, const FFellCutGrip* Cut, const FQuat* Hilt, bool bReaching, double ReadyWeight);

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
		FVector ElbowPole = FVector::ZeroVector;
		double FloorHeight = 0.0;
		double ForearmRoll = 0.0;
		FQuat PalmInSleeve = FQuat::Identity;
		FRotator PalmOnHilt = FRotator::ZeroRotator;
		FVector LastElbow = FVector::ZeroVector;
		FVector ElbowVelocity = FVector::ZeroVector;
		bool bGripping = false;
		double TurnYaw = 0.0;
		double TurnLift = 0.0;
		double TurnPitch = 0.0;
		bool bLoaded = true;
	};

	static FTransform KeyedHand(const FTransform& Grip, const FTransform& Base, bool bLeft, const FFellCutGrip& Cut);
	static FTransform FittedHand(const FTransform& Grip, const FTransform& Base, bool bLeft, double Combat);
	void Solve(const FLimb& Limb, FVector Target, const FVector& Pole, bool bArm);
	double ArmSwing(double Phase) const;
	void Place(int32 Index, const FTransform& Transform);
	bool FindFloor(FSide& Side, const FTransform& Base, const FVector& Foot, double Blend, bool bAirborne, FHitResult& Hit);
	int32 UpdateTurn(double Dt, double Yaw, bool bStanding, bool bWarp);

	TWeakObjectPtr<UPoseableMeshComponent> Mesh;
	TWeakObjectPtr<AFellLeafContact> GroundContact;
	FTransform MeshToBase;
	TArray<int32> Parents;
	TArray<FTransform> Rest, Joints;
	int32 Hips, Lumbar, Chest, UpperChest;
	FSide Sides[2];
	FFellStandingTurn RelaxedTurn;
	FVector Direction = FVector::ForwardVector;
	FVector LastBase = FVector::ZeroVector;
	double LastYaw = 0.;
	double TurnStart = 0.;
	double TurnPhase = 0.;
	int32 SwingFoot = INDEX_NONE;
	double InAir = 0.0;
	double HipDrop = 3.6;
};
