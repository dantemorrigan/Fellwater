#pragma once

#include "CoreMinimal.h"

class UPoseableMeshComponent;

enum class EWightMove : uint8
{
	Idle, Walk, Run, Alert, Block, Slash, Chop, Stab, Flinch, Stagger, Death, Finish,
	StrafeLeft, StrafeRight, Feint, DoubleCut, Count
};

// Combat uses the actor clock. Both feet share a distance-driven gait cycle.
class FWightMotion
{
public:
	static constexpr int32 MotionHz = 60;
	static constexpr double WalkSpeed = 95., RunSpeed = 365., SideSpeed = 72.;
	bool Initialize(UPoseableMeshComponent& Body);
	static float Duration(EWightMove Move);
	void Hit(FName Bone, const FVector& WorldPoint, const FVector& WorldDirection, float AppliedDamage, float Strength);
	void Brace(const FVector& Step);
	void BeginRise(const FTransform& Base);
	bool Rising() const { return RiseTime >= 0.f; }
	void Pose(EWightMove Move, float Seconds, float Dt, const FTransform& Base);
	FName Footfall() const { return Landing; }
	FVector Point(FName Bone) const;
	FVector Tip(FName Bone, FVector BindOffset) const;
	FVector BladeTip() const;
	FVector BladeGuard() const;
	void StrikeBlade(double Frame, FVector& Guard, FVector& TipPosition) const;

private:
	struct FSide
	{
		int32 Thigh, Shin, Foot, Arm, Elbow, Wrist, Hand, Cloth;
		FVector Contact = FVector::ZeroVector;
		FVector BraceFrom = FVector::ZeroVector;
		FVector Normal = FVector::UpVector;
		double Floor = 0.;
		double ArmInjury = 0., LegInjury = 0.;
		bool Planted = false;
	};
	struct FImpact
	{
		int32 Joint;
		FVector Direction;
		double Strength;
		double Twist;
		double Age;
		bool High;
	};
	struct FSwing
	{
		int32 Joint = INDEX_NONE;
		FVector Previous = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FVector Angle = FVector::ZeroVector;
		FVector Rate = FVector::ZeroVector;
		double Peak = 0.;
	};
	bool ReadActions();
	FTransform SampleBone(EWightMove Action, double At, int32 Bone) const;
	void Stride(const FVector& LocalVelocity, float Dt);
	void Respond(const FTransform& Base, float Dt, float Time, bool Reset);
	void CoilNeck(float Dt, float Time);
	void SwingAttachments(const FTransform& Base, float Dt, float Time, bool Reset);
	void Support(FSide& Side, const FTransform& Base, const FTransform& Ankle,
		const FVector& Knee, double Deflection, double Weight, double Dt);
	void Place(int32 Joint);
	TWeakObjectPtr<UPoseableMeshComponent> Mesh;
	TArray<FTransform> Rest, Transition, Authored, Joints;
	TArray<int32> Parents;
	TArray<FImpact, TInlineAllocator<3>> Impacts;
	TArray<FSwing> Swings;
	double BreezeTime = 0.;
	double NeckPhase = 0., PeakHeadTravel = 0.;
	bool RecordSwing = false;
	FSide Left, Right;
	bool bBracing = false, bLeftFirst = false;
	float RiseTime = -1.f;
	int32 Hips, Waist, Chest, Throat, Nape, Head, Jaw, Apron;
	FTransform PreviousBase;
	FVector Momentum = FVector::ZeroVector;
	FName Landing;
	double Phase = 0., Stance = .56;
	float RunWeight = 0.f, SideWeight = 0.f, MovingWeight = 0.f;
	bool Backwards = false, ToLeft = false;
	double Turn = 0.;
	bool HasBase = false;
	FTransform MeshToFeet;
	TArray<FTransform> Clips[int32(EWightMove::Count)];
	int32 SwordIndex = INDEX_NONE;
	float BlendTime = 0.f;
	EWightMove Playing = EWightMove::Count;
};
