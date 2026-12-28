#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WightFX.generated.h"

class UAudioComponent;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USoundAttenuation;
class USoundWave;

enum class EWightCue : uint8
{
	Breath, Notice, Scream, Step, Swing, Block, Flesh, Plate, Sever, Pierce, Fall, Withdraw,
	Knee, Catch, Squeeze, Shove, Drive, Drip, Strain, Extract
};

namespace FWightFX
{
	void Preload(UWorld* World);
	void Emit(UWorld* World, EWightCue Cue, const FVector& Where, const FVector& Direction);
	void Spatter(USceneComponent& Surface, FName Bone, FVector Offset, FRotator Rotation, float Radius, float Lifetime);
	void Wound(USceneComponent& Surface, FName Bone, FVector Point, FVector Normal, FVector Direction, float Damage, bool bArmour);
}

/** One pair of instanced meshes per world, shared by overlapping impacts. */
UCLASS(Transient, NotPlaceable)
class AWightEffects : public AActor
{
	GENERATED_BODY()
public:
	AWightEffects();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void Impact(EWightCue Cue, const FVector& Where, const FVector& Direction);

private:
	struct FDrop
	{
		FVector Origin, Velocity;
		float Age, Life, Width, Trail;
		bool bPaint;
	};
	struct FSpray
	{
		TArray<FDrop> Drops;
		TArray<FTransform> Current, Previous;
	};
	struct FPool
	{
		TWeakObjectPtr<UDecalComponent> Decal;
		float Age;
	};

	void Foley(EWightCue Cue, const FVector& Location);
	void Advance(FSpray& Spray, UInstancedStaticMeshComponent& Batch, float Dt, bool bHot);
	void Stain(const FVector& Where, float Size, bool bPool);

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Sparks;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Blood;
	UPROPERTY() TObjectPtr<UMaterialInterface> StainMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> GougeMaterial;
	UPROPERTY() TObjectPtr<USoundAttenuation> Spatial;
	UPROPERTY() TMap<FName, TObjectPtr<USoundWave>> Clips;
	TWeakObjectPtr<UAudioComponent> Voice;
	bool bSecondFleshHit = false;
	FSpray Flecks, Liquid;
	TArray<FPool> Pools;
};
