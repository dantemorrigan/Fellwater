#pragma once

#include "CoreMinimal.h"
#include "FellStandingTurn.h"
#include "ProceduralMeshComponent.h"

class AFellwaterWalker;
class FFellSedan;

// One jacket and pair of boots from the driver's seat to the forest.
class FFellWalkerBody
{
public:
	FFellWalkerBody(AFellwaterWalker& Owner, const FFellSedan& Car);
	static double StepLength(double Walk, double Run, double Lateral);
	void Drive(const FTransform& Chassis, float Frame, const FVector& Contact);
	void Tick(float Dt, double Steps, double Gait, bool HasTorch, bool HasCube, float Lean = 0.f);
	void FitSleeves(float Take);
	FVector BootContact(bool Left) const;
	const FTransform& Holster() const { return Socket; }

private:
	static constexpr int32 Joints = 20;
	struct FVertex
	{
		FVector3f Position, Normal, Tangent;
		FVector2f UV;
		uint8 R, G, B, Flip;
		uint8 Joint[4], Weight[4];
	};
	struct FSection
	{
		TArray<FVertex> Rest;
		TArray<FVector> Positions, Normals;
		TArray<FProcMeshTangent> Tangents;
	};
	struct FPose { FTransform3f Bone[Joints]; };
	struct FClip
	{
		TArray<FPose> Keys;
		void Sample(float Phase, FPose& Out, int32 First = 0, int32 End = Joints) const;
	};
	bool Load(UProceduralMeshComponent& Mesh);
	void FitSleeve(FSection& Part, TArray<int32>& Triangles, int32 Wrist);
	struct FPlant
	{
		FVector Ball;
		double Clearance;
	};
	FPlant Plants[2];
	void Animate(double Steps, double Gait);
	void Place(int32 Joint, const FVector& Target, const FQuat& Rotation, const FVector& Scale = FVector::OneVector);
	void Link(int32 Joint, const FVector& From, const FVector& To);
	void AimArm(int32 Shoulder, FVector Wrist, double Flare = 0.);
	void ReachKey(const FTransform& Chassis, const FVector& Wrist, const FVector& ToElbow, double Weight);
	void LeanForCube(float Weight);
	void AdjustFooting(float Dt, double Steps, double Gait, bool Standing, int32 Landed);
	FTransform BeltLampPose() const;
	void UpdateSleeves(bool Visible);
	void Skin(UProceduralMeshComponent& Mesh, int32 Section);

	AFellwaterWalker& Knight;
	TWeakObjectPtr<UProceduralMeshComponent> Body, Lamp;
	TWeakObjectPtr<UProceduralMeshComponent> Cuffs[2], Hands[2], TorchGrip, CubeGrip;
	FFellStandingTurn Turn;
	FVector StrideAxis = FVector::ForwardVector;
	double SideFraction = 0.;
#if !UE_BUILD_SHIPPING
	struct FSideSamples
	{
		int32 Left = 0, Right = 0;
		double Width = 0., HipDrop = 0., KneeStep = 0., Interval = 0.;
		FVector LastKnee[2] = { FVector::ZeroVector, FVector::ZeroVector };
		bool bContinuous = false;
	} SideSamples;
#endif
	FVector GroundUp[2] = { FVector::UpVector, FVector::UpVector };
	double GroundHeight[2] = {};
	double InAir = 0., TakeoffStep = 0.;
	FTransform BodyFrame;
	FVector LastWrist[2];
	FVector LastPedal = FVector::ZeroVector;
	FVector3f Bind[Joints];
	FClip Idle, Walk, Run;
	FPose Skinning;
	FSection Sections[3];
	FTransform Socket;
	int32 LampAnchor = INDEX_NONE;
	float Breathing = 0.f;
	bool bSeated = false, bDrawing = false, bTaking = false;
};
