#pragma once

#include "CoreMinimal.h"

class AActor;
class UProceduralMeshComponent;
class UStaticMeshComponent;

class FFellRoadAir
{
public:
	explicit FFellRoadAir(AActor& Owner, TOptional<FVector> Stag = {});
	void Tick(const FTransform& Body, float Speed, float Dt);

private:
	struct FFleck
	{
		FVector Position = FVector::ZeroVector;
		float Phase = 0.f, Radius = 0.f;
	};

	void Dust(const FTransform& Body, float Speed, float Dt, float Verge);
	void Flies(const FTransform& Body, float Dt, float Fade);
	void Mayfly(const FTransform& Body, float Speed, float Dt);
	void Glass(float Dt);
	void Spot(FVector Center, FVector Across, FVector Along, FColor Tint, float Opacity);

	TWeakObjectPtr<UProceduralMeshComponent> Scatter;
	TWeakObjectPtr<UStaticMeshComponent> Insect;
	TArray<FVector> Corners;
	TArray<FColor> Colors;
	int32 Used = 0;
	FFleck Flecks[36];
	FRandomStream Wind{46217}, Flight{11383};
	float Time = 0.f, Flow = 0.f;
	TOptional<FVector> Carcass;
	float Alarm = -1.f;

	FVector Start, Velocity, LastLocal, Contact;
	float DistanceToFly = 2700.f, DistanceToCluster = 15200.f;
	float Flying = -1.f, SinceHit = -1.f, Skew = 0.f;
};
