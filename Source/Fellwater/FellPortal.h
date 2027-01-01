#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

class FFellPortal
{
public:
	void Ignite(AFellwaterWalker& Knight, FVector Centre);
	bool Tick(AFellwaterWalker& Knight, float Dt, bool Free, bool Pad, FText& Hint);
	bool Ready() const { return Age >= Ignition && !bCrossed; }
	float Time() const { return Age; }

private:
	static constexpr float Ignition = 3.6f;
	void Illuminate(FVector Eye);
	void Snow(FVector Eye, float Opening);

	float Age = -1.f;
	bool bCrossed = false;
	FVector Origin = FVector::ZeroVector;
	FVector Previous = FVector::ZeroVector;
	TWeakObjectPtr<UStaticMeshComponent> Disc;
	TWeakObjectPtr<UMaterialInstanceDynamic> Sky;
	TWeakObjectPtr<UInstancedStaticMeshComponent> Script, Motes;
	TWeakObjectPtr<UPointLightComponent> Light;
	TWeakObjectPtr<UAudioComponent> Wind, Chime;
	TArray<FTransform> Strokes, Flecks;
};
