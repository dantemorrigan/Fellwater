#pragma once

#include "CoreMinimal.h"

class FFellCastHand;
class UMaterialInstanceDynamic;
class UPoseableMeshComponent;
class UPointLightComponent;
struct FMinimalViewInfo;

namespace FellCubeMotion
{
	constexpr double SideCm = 10.;
	constexpr float Contact = .84f;
	constexpr float Pickup = 1.06f;
	constexpr float Upright = 3.58f;
	constexpr float LiftOff = 3.82f;
	constexpr float InspectReady = 4.60f;
	constexpr float GazeDuration = 1.f;
	// The transition track begins at the peak of the star's glow.
	constexpr float Ignition = .89f;

	inline float Bend(float Time)
	{
		return FMath::SmoothStep(0.f,.79f,Time)*(1.f-FMath::SmoothStep(1.17f,Upright,Time));
	}

	void ReflectStarlight(UPointLightComponent& Light, const FVector& Center, const FRotator& View,
		float Inspect, float Burn, float StarGlow, float Visibility);
	void MirrorSurface(UMaterialInstanceDynamic& Surface, const FTransform& Mirror, const FMinimalViewInfo& View,
		float Burn, float StarGlow, float Lift);
	void Dive(FMinimalViewInfo& View, const FVector& Center, float Burn, UMaterialInstanceDynamic* Collapse);
	FTransform Cube(const FTransform& Eye, FVector Ground, double ApproachYaw, FRotator Spin, double Time);
	void Support(FTransform& Left, UPoseableMeshComponent& Glove, const FFellCastHand& Poses,
		const FTransform& Eye, const FTransform& Cube, double ApproachYaw, double Time, double Burn);
}
