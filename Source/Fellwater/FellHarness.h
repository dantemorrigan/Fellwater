#pragma once

#include "CoreMinimal.h"
#include "FellStandingTurn.h"

class UPoseableMeshComponent;
class AFellLeafContact;

// All joint targets are solved in the walker's yaw frame, in centimetres.
class FFellHarness
{
public:
	void Initialize(UPoseableMeshComponent& Body, AFellLeafContact* Contact, bool bFirstPerson = true);
	FTransform BeltFrame() const;
	// The opponent can finish a pending step after the actor has stopped.
	static double DuelCadence(double Pace, double Lateral);
	int32 DuelFootfall() const { return Feet.Landed; }
	FVector DuelCarry() const { return Feet.Carry; }
	FVector DuelGripOffset = FVector::ZeroVector;
	static FTransform TurnWrap(FTransform Grip, const FTransform& Base, bool bTurning, double Dt, double& PalmTurn);
	double RiseCrouch = 0.;
	FLinearColor Soles[2] = { FLinearColor::Transparent, FLinearColor::Transparent };
	static const FVector Cuff;
	static FTransform GrippingHand(const FTransform& Grip, const FTransform& Base, bool bLeft);
	static double RunBlend(double Gait) { return FMath::SmoothStep(1., 1.85, Gait); }
	static double StepLength(double Walk, double Run, double Lateral)
	{
		return FMath::Lerp(58. + 32. * Walk + 65. * Run, 37. + 21. * Walk + 42. * Run, Lateral);
	}
	static double Support(double Run, double Lateral)
	{
		return FMath::Lerp(.89 - Run * .39, .63 - Run * .23, Lateral);
	}
	static double FootTravel(double Time, double Contact, double Swing)
	{
		return Time < Contact ? .5 - Time / Contact :
			-.5 * FMath::Cos(Swing * UE_DOUBLE_PI) - .14 * FMath::Sin(2. * Swing * UE_DOUBLE_PI);
	}
	static double ArmDrive(FVector Heading, double Phase)
	{
		return Heading.X * FMath::Cos(Phase + .38) + .5 * Heading.Y * FMath::Sin(Phase + .38);
	}
	void BlendRunningHand(FTransform& Hand, int32 Side, double Phase, double Weight) const;
	static void LimitGrip(FTransform& Goal, const FTransform& Eye, double Turn, double Down);
	void Pose(float Dt, const FTransform& Base, double Steps, double Gait, const FVector& Velocity,
		bool bAirborne, double Twist, double AtEase, double Guard, double Casting,
		FTransform& UpperHand, FTransform& LowerHand, bool bOnHilt, bool bReaching, bool FitGrip = false);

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
		FVector GripAxis = FVector::ZeroVector;
		FVector HiltAxis = FVector::ZeroVector;
		double FloorHeight = 0.0;
		double ForearmRoll = 0.0;
		double TurnYaw = 0.0;
		double TurnLift = 0.0;
		double TurnPitch = 0.0;
		bool bLoaded = true;
	};

	void FitDuelArms(const FTransform& Base, FTransform& UpperHand, FTransform& LowerHand, FVector (&Wrists)[2]);
	void FitTrialHand(int32 Index, const FTransform& Base, const FVector& Hilt, FTransform& Hand, double Dt, bool Warp);
	void Solve(const FLimb& Limb, FVector Target, const FVector& Pole, bool bArm, bool bHolding = false);
	double ArmSwing(double Phase) const;
	void Place(int32 Index, const FTransform& Transform);
	bool FindFloor(FSide& Side, const FTransform& Base, const FVector& Sole, const FVector& Toe,
		double Blend, bool bAirborne, FHitResult& Hit);
	int32 UpdateTurn(double Dt, double Yaw, bool bStanding, bool bWarp);
	void UpdateDuelFeet(double Dt, const FTransform& Base, const FVector& Velocity,
		double Steps, double Walk, double Run, bool bWarp);

	struct FBootAnchor
	{
		FVector Sole = FVector::ZeroVector;
		double Yaw = 0.;
	};
	struct FDuelSteps
	{
		FBootAnchor Boots[2], From, Aim;
		FVector Velocity = FVector::ZeroVector;
		FVector Carry = FVector::ZeroVector;
		double Phase = 0., Clock = 0., AngularSpeed = 0., Transfer = 0., Turn = 0., Bob = 0.;
		int32 Swing = INDEX_NONE, Landed = INDEX_NONE, Previous = INDEX_NONE;
		bool bReady = false, bShortStep = false;
	} Feet;
	bool bDuel = false;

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
