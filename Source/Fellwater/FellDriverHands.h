#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

// The sedan and the walking rig share the same glove meshes and material.
class FFellDriverHands
{
public:
	bool Read(const FString& Folder);
	bool Bind(UProceduralMeshComponent& Mesh,FName Name);
	static void TaperCuff(FVector3f& Point, FVector3f& Normal, const FVector3f& Wrist, const FVector3f& Forward);
	void Animate(float Time);
	void OnFoot(float Draw,float Take,double Steps,double Gait);
	void SetLamp(float Power);
	static void Follow(UProceduralMeshComponent* Hand,UProceduralMeshComponent* Prop);

private:
	struct FHand
	{
		TWeakObjectPtr<UProceduralMeshComponent> Mesh;
		TArray<FVector> Vertices, Normals;
		TArray<FProcMeshTangent> Tangents;
		int32 Offset = 0, Count = 0, Frames = 0;
		float LastFrame = -1.f;
	};
	struct FSample { FVector3f Point, Normal; };
	void Pose(FHand& Hand,float Frame);
	void Shade(FHand& Hand);
	TArray<FSample> Samples;
	FHand Left, Right, Torch, Cube;
	TWeakObjectPtr<class UMaterialInstanceDynamic> Material, Lamp;
};
