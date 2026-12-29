#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

class AFellwaterWalker;
class FFellSedan;

// First-person traveler. The two lower sleeves hand off to the close-up
// actions from the sedan when he draws the torch or takes the cube.
class FFellWalkerBody
{
public:
	FFellWalkerBody(AFellwaterWalker& Owner, const FFellSedan& Car);
	void Tick(float Dt, double Steps, double Gait, bool HasTorch, bool HasCube);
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
	bool Load(UProceduralMeshComponent& Mesh, bool bGloves);
	void FitGlove(FSection& Part, int32 Wrist);
	void Animate(double Steps, double Gait);
	float Skin(UProceduralMeshComponent& Mesh, int32 Section);

	AFellwaterWalker& Knight;
	TWeakObjectPtr<UProceduralMeshComponent> Body, Lamp;
	FVector3f Bind[Joints];
	FClip Idle, Walk, Run;
	FPose Skinning;
	FSection Sections[3];
	FTransform Socket;
	float Breathing = 0.f;
};
