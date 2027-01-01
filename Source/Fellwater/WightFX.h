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
	Knee, Catch, Squeeze, Shove, Drive, Drip, Strain, Extract, Wood, Stone
};

namespace FWightFX
{
	void Preload(UWorld* World, bool bEncounter = true);
	float BladeStrength(float RawDamage);
	void Emit(UWorld* World, EWightCue Cue, const FVector& Where, const FVector& Direction, float Strength = .75f);
	void Spatter(USceneComponent& Surface, FName Bone, FVector Offset, FRotator Rotation, float Radius, float Lifetime);
	void Wound(USceneComponent& Surface, FName Bone, FVector Point, FVector Normal, FVector Direction, float Damage,
		bool bArmour, float MetalDepth = 1.7f);
}

/** Particle batches shared by all impacts in the world. */
UCLASS(Transient, NotPlaceable)
class AWightEffects : public AActor
{
	GENERATED_BODY()
public:
	AWightEffects();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	void PrepareEncounter();
	void Impact(EWightCue Cue, const FVector& Where, const FVector& Direction, float Strength);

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

	void Foley(EWightCue Cue, const FVector& Location, float Strength);
	void Advance(FSpray& Spray, UInstancedStaticMeshComponent& Batch, float Dt);
	void Stain(const FVector& Where, float Size, bool bPool);

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Sparks;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Blood;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Splinters;
	UPROPERTY() TObjectPtr<UMaterialInterface> StainMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> GougeMaterial;
	UPROPERTY() TObjectPtr<USoundAttenuation> Spatial;
	UPROPERTY() TMap<FName, TObjectPtr<USoundWave>> Clips;
	TWeakObjectPtr<UAudioComponent> Voice;
	bool bSecondFleshHit = false;
	FSpray Flecks, Liquid, Chips;
	TArray<FPool> Pools;
};
