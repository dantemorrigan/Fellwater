#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FellHarness.h"
#include "FellDuelist.generated.h"

class AFellWight;
class UCapsuleComponent;
class UPhysicsConstraintComponent;
class UStaticMeshComponent;
class UWightMesh;
class UFellSword;

// The same harness, grips and sword actions as the first-person knight.
// The opponent sets motor targets before Chaos and reads the joints back afterwards.
UCLASS()
class UFellDuelist : public UActorComponent
{
	GENERATED_BODY()
public:
	UFellDuelist();
	bool Equip(AFellWight& Owner);
	void Fight(float Dt);
	void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick) override;
	float Receive(float Amount, const FDamageEvent& Event);
	bool Sweep(FVector A, FVector B, FVector C, FVector D, FHitResult& Hit, bool bSteel) const;
	void StrikeFallen(const FHitResult& Hit, FVector Momentum);
	bool WithinReach() const;
	void BeginFinish();
	void FinishContact(bool bFinal);
	static FName Joint(FName Bone);
	bool bVerdict = false;
	float Armour() const;
	float Balance = 100.f;
	bool IsDown() const { return Fallen >= 0.f; }
	bool GuardBroken() const;
	double StrikeLead() const;

private:
	friend struct FDuelReview;
	struct FLink
	{
		FName Bone;
		int32 Index;
		UCapsuleComponent* Shape;
		UPhysicsConstraintComponent* Joint;
		FTransform Socket;
		bool bFree;
		FTransform Resting = FTransform::Identity;
	};
	void BuildSkeleton();
	void Link(FName Bone, FName Parent, FVector End, float Radius, float Kg, FVector Limits);
	void Drive(float Dt);
	bool Recover(float Dt);
	void Impulse(FName Bone, FVector At, FVector Push);
	void Release(FVector Impulse, FName Bone, FVector At);
	void Sever(FName Bone);
	void DropBlade();
	void Pose(float Dt);
	void Think(float Dt);
	void Attack(float Dt);
	void Recoil(FVector Direction, float Strength, float Duration);
	void Advance(FVector Velocity, float Dt);
	static int32 Zone(FName Bone);

	UPROPERTY() TObjectPtr<AFellWight> Foe;
	UPROPERTY() TObjectPtr<UWightMesh> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Steel;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Hands[2];
	UPROPERTY() TObjectPtr<class UPhysicalMaterial> PlateContact;
	FFellHarness Rig;
	TArray<FLink> Links;
	FTransform Grip = FTransform::Identity;
	FTransform Before = FTransform::Identity;
	FTransform HandToArm[2];
	FTransform SteelToFist;
	FVector Speed = FVector::ZeroVector;
	FVector StrideVelocity = FVector::ZeroVector;
	FVector RiseAnchor = FVector::ZeroVector;
	FVector Deflection = FVector::ZeroVector;
	FVector Push = FVector::ZeroVector;
	float Plates[4] = { 42.f, 78.f, 51.f, 52.f };
	double Steps = 0., Turn = 0., Gait = 0., GuardWeight = 0., PalmTurn = 0.;
	float RiseTime = -1.f;
	float Shock = 0.f, Flinch = 0.f, Delay = 1.7f, Fallen = -1.f;
	float Cooldown = 0.f, GuardDelay = 0.f, Unhurt = 0.f;
	int32 Stroke = 0;
	int32 Bouts = 0;
	bool bReleased = false, bLanded = false, bDropped = false, bHandOff = false;
	bool bSevered = false, bConnected = false;
	bool bHighGuard = false, bGuardBroken = false;
};
