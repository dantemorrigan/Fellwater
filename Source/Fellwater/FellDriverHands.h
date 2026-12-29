#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

// Optional local fitting take. The distributed car has its own hands.
// Neither the knight's skeleton nor the packaged game depends on this take.
class FFellDriverHands
{
public:
	static FString SelectTake(const FString& Folder,TSharedPtr<FFellDriverHands>& Out);
	static void TaperCuff(FVector3f& Point, FVector3f& Normal, const FVector3f& Wrist, const FVector3f& Forward);
	void Bind(UProceduralMeshComponent& Mesh,FName Name);
	void Animate(float Time);
	void SetLamp(float Power);
	static void Follow(UProceduralMeshComponent* Hand,UProceduralMeshComponent* Prop);

private:
	struct FHand
	{
		TWeakObjectPtr<UProceduralMeshComponent> Mesh;
		TArray<FVector> Vertices, Normals;
		TArray<FProcMeshTangent> Tangents;
		TArray<FIntPoint> Edges;
		int32 Offset = 0, Count = 0;
	};
	struct FSample { FVector3f Point, Normal; };
	bool Read(const FString& Folder);
	void Refine(FHand& Hand);
	void Shade(FHand& Hand);
	TArray<FSample> Samples;
	FHand Left, Right;
	int32 Frames = 0;
	TWeakObjectPtr<class UMaterialInstanceDynamic> Material, Lamp;
};
