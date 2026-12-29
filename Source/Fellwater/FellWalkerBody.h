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
	void Drive(const FTransform& Chassis, float Frame);
	void Tick(float Dt, double Steps, double Gait, bool HasTorch, bool HasCube, float Lean = 0.f);
	void FitSleeves(float Take);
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
		void Sample(float Phase, FPose& Out) const;
	};
	bool Load(UProceduralMeshComponent& Mesh);
	void FitSleeve(FSection& Part, TArray<int32>& Triangles, int32 Wrist);
	void Animate(double Steps, double Gait);
	void Place(int32 Joint, const FVector& Target, const FQuat& Rotation, const FVector& Scale = FVector::OneVector);
	void Link(int32 Joint, const FVector& From, const FVector& To);
	void AimArm(int32 Shoulder, FVector Wrist, double Flare = 0.);
	void ReachKey(const FTransform& Chassis, const FVector& Wrist, const FVector& ToElbow, double Weight);
	void LeanForCube(float Weight);
	void StepInPlace(const FTransform& Frame, int32 Landed);
	void UpdateSleeves(bool Visible);
	float Skin(UProceduralMeshComponent& Mesh, int32 Section);

	AFellwaterWalker& Knight;
	TWeakObjectPtr<UProceduralMeshComponent> Body, Lamp;
	TWeakObjectPtr<UProceduralMeshComponent> Cuffs[2], Hands[2], TorchGrip, CubeGrip;
	FFellStandingTurn Turn;
	FTransform BodyFrame;
	FVector LastWrist[2];
	FVector3f Bind[Joints];
	FClip Idle, Walk, Run;
	FPose Skinning;
	FSection Sections[3];
	FTransform Socket;
	float Breathing = 0.f;
	bool bSeated = false, bDrawing = false, bTaking = false;
};
