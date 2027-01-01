#pragma once

#include "CoreMinimal.h"

class AActor;
class UPoseableMeshComponent;

class FHearthWatch
{
public:
	void Create(AActor& Owner);
	void Tick(const FVector& Viewer, float Dt);
	FVector Center() const { return Midpoint; }

private:
	TWeakObjectPtr<UPoseableMeshComponent> Guards[2];
	FVector Midpoint = FVector::ZeroVector;
	int32 Head = INDEX_NONE, Chest = INDEX_NONE;
	FQuat HeadBind = FQuat::Identity, ChestBind = FQuat::Identity;
	float Time = 0.f;
};
