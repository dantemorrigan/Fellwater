#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "WightRagdoll.generated.h"

class UCapsuleComponent;
class UPhysicsConstraintComponent;
class FWightMotion;

// Poseable meshes normally cull against the standing asset at the spawn point.
// The pelvis, severed shin and dropped weapon can all move independently.
UCLASS()
class UWightMesh : public UPoseableMeshComponent
{
	GENERATED_BODY()
public:
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
	FBox LocalPoseBounds{ForceInit};
};

// The wight uses a poseable mesh, including a knee that can separate. Drive
// the same skin and its attached decals from Chaos after each physics step.
UCLASS()
class UWightRagdoll : public UActorComponent
{
	GENERATED_BODY()
public:
	UWightRagdoll();
	void Sever(UWightMesh& Body, const FWightMotion& Motion);
	void Release(UWightMesh& Body, const FWightMotion& Motion,
		FVector Push, FName StruckBone, FVector Point, bool bKeepGrip = false);
	bool IsReleased() const { return bReleased; }
	bool FindRiseBase(const AActor& Player, FTransform& Base) const;
	void Recover();
	void DropBlade();
	void Strike(FName Bone, FVector Point, FVector Momentum);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
#if !UE_BUILD_SHIPPING
	friend class FWightReview;
	int32 BodyStrikes = 0;
#endif
	struct FLink
	{
		UCapsuleComponent* Shape = nullptr;
		UPhysicsConstraintComponent* Joint = nullptr;
		FTransform Socket;
		FQuat BindRotation;
		bool bFree = false;
	};
	void Bind(UWightMesh& Body);
	UCapsuleComponent* FindSegment(FName Bone) const;
	UCapsuleComponent* Segment(FName Bone, FVector End, float Radius, float Kg, FVector Limits, double Flex = 0.);
	void LowerLeg(const FWightMotion& Motion, bool bDetached);
	void Drape(float Dt);
	UPROPERTY() TObjectPtr<UWightMesh> Skin;
	TArray<FLink> Links;
	int32 ThighL, ThighR, ClothL, ClothR, Apron;
	bool bReleased = false;
	bool bLanded = false;
	float Age = 0;
};
