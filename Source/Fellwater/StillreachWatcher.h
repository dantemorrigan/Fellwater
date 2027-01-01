#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StillreachWatcher.generated.h"

UCLASS()
class FELLWATER_API AStillreachWatcher : public AActor
{
	GENERATED_BODY()

public:
	AStillreachWatcher();
	virtual void Tick(float DeltaSeconds) override;
	float GestureTime() const;
	FVector Chest() const;
	float Aperture() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<class USkeletalMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UInstancedStaticMeshComponent> Debris;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Disc;
	UPROPERTY(EditInstanceOnly) TObjectPtr<class UAnimSequence> Gesture;

private:
	virtual void BeginPlay() override;
	void Orbit(double T, double Gather);
	void Focus(double Phase);
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Corona;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class UPointLightComponent> Halo;
	TArray<FTransform> Orbits;
	FTransform Rest;
};
