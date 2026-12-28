#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WightRagdoll.generated.h"

class UCapsuleComponent;
class UPoseableMeshComponent;
class FWightMotion;

// The wight uses a poseable mesh, including a knee that can separate. Drive
// the same skin and its attached decals from Chaos after each physics step.
UCLASS()
class UWightRagdoll : public UActorComponent
{
	GENERATED_BODY()
public:
	UWightRagdoll();
	void Sever(UPoseableMeshComponent& Body, const FWightMotion& Motion);
	void Release(UPoseableMeshComponent& Body, const FWightMotion& Motion,
		FVector Push, FName StruckBone, FVector Point);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;

private:
	struct FLink
	{
		UCapsuleComponent* Shape = nullptr;
		FTransform Socket;
		FQuat BindRotation;
		bool bFree = false;
	};
	void Bind(UPoseableMeshComponent& Body);
	UCapsuleComponent* Segment(FName Bone, FVector End, float Radius, float Kg, FVector Limits, double Flex = 0.);
	void LowerLeg(const FWightMotion& Motion, bool bDetached);
	void Drape(float Dt);
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Skin;
	TArray<FLink> Links;
	int32 ThighL, ThighR, ClothL, ClothR, Apron;
	bool bReleased = false;
	bool bLanded = false;
	float Age = 0;
};
