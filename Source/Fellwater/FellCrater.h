#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FellCrater.generated.h"

class APawn;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

namespace FFellCrater
{
	void Prepare(APawn* Walker);
	void Strike(APawn* Walker, FVector Target);
	void Reset(APawn* Walker);
}

// Retain both surveyed states for this play session without duplicating
// the terrain actors, or keeping hard references alive across map travel.
UCLASS(Transient)
class UFellCraterState : public UActorComponent
{
	GENERATED_BODY()
public:
	struct FStone
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Group;
		int32 Index;
		FTransform Rest;
	};
	TArray<FStone> Stones;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Land;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Water;
	UPROPERTY() TObjectPtr<UStaticMesh> OriginalBed;
	UPROPERTY() TObjectPtr<UStaticMesh> OriginalFlow;
	UPROPERTY() TObjectPtr<UStaticMesh> Scar;
	UPROPERTY() TObjectPtr<UStaticMesh> Pool;
	UPROPERTY() TObjectPtr<UDecalComponent> Ash;
};
