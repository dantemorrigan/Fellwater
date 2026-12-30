#pragma once

#include "CoreMinimal.h"

class APawn;
class UAudioComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class USceneComponent;

namespace FellKindle
{
	inline constexpr float Ignite = 1.95f;
	inline constexpr float Latch = 2.45f;
	inline constexpr float Unlock = 2.86f;
	inline constexpr float Lower = 4.10f;
	inline constexpr float Done = 4.50f;
}

class FFellChapel
{
public:
	void Init(APawn* Pawn);
	void Clear();
	FVector Sword() const;
	double InspectionYaw() const;
	void ClearFacade(FTransform& Pose) const;
	FVector Torch() const;
	FVector Door() const;
	FVector Monster() const;
	bool Inside() const;
	bool Outside() const;
	FVector ExitApproach() const;
	FVector LeafCenter() const;
	void PushDoor(float Delta, bool Unlatched);
	bool Pushing() const { return bPushing; }
	// Physical contact on the wood. +X points into the leaf, +Z is up.
	FTransform HandContact(double Side) const;
	float Reach() const { return ArmReach; }
	float Flatten() const { return PalmSpread; }
	float Brace() const { return Pressure; }
	float Swing() const { return Angle; }
	FTransform SwordGrip() const { return Grip; }
	void Update(float Delta, float SwordSeconds, float TorchSeconds);

private:
	void Inspect(float Seconds);
	void TendFire(float Seconds);
	void Sound(const TCHAR* Clip, FVector At, float Volume, float Pitch) const;

	TWeakObjectPtr<APawn> Knight;
	TWeakObjectPtr<AActor> Props;
	USceneComponent* Hinge = nullptr;
	USceneComponent* Ring = nullptr;
	bool bPushing = false;
	float ArmReach = 0, PalmSpread = 0, AnchorY = -36;
	float Angle = 0, Speed = 0, Pressure = 0, PushSide = 1;
	float NextKnock = 0, NextCreak = 0;
	UPointLightComponent* Bounce = nullptr;
	UStaticMeshComponent* Blade = nullptr;
	UStaticMeshComponent* Smoke = nullptr;
	UStaticMeshComponent* Flame[3] = {};
	UPointLightComponent* Glow = nullptr;
	UAudioComponent* FireAudio = nullptr;
	FTransform Grip;
	float Time = 0.f;
	float LastTorch = -1.f, LastSword = -1.f;
};
