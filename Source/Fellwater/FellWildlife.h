#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FellWildlife.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

UENUM(BlueprintType)
enum class EFellGroup : uint8
{
	Leaves,
	Butterflies,
	Midges
};

/** Place in a tree crown or at the desired insect hover height. */
UCLASS()
class FELLWATER_API AFellWildlife : public AActor
{
	GENERATED_BODY()

public:
	AFellWildlife();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wildlife")
	EFellGroup Group = EFellGroup::Leaves;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wildlife", meta=(ClampMin="10", Units="cm"))
	float Radius = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wildlife", meta=(ClampMin="1", ClampMax="32"))
	int32 Count = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wildlife")
	int32 Seed = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wildlife", meta=(EditCondition="Group == EFellGroup::Leaves"))
	TObjectPtr<UStaticMesh> LeafMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wildlife", meta=(EditCondition="Group == EFellGroup::Butterflies"))
	TObjectPtr<UStaticMesh> BodyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wildlife", meta=(EditCondition="Group == EFellGroup::Butterflies"))
	TObjectPtr<UStaticMesh> WingMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Wildlife", meta=(EditCondition="Group == EFellGroup::Midges"))
	TObjectPtr<UStaticMesh> MidgeMesh;

private:
	struct FMember
	{
		FVector Origin = FVector::ZeroVector;
		FVector Landing = FVector::ZeroVector;
		FQuat RestRotation = FQuat::Identity;
		double Phase = 0.0;
		double Heading = 0.0;
		double Speed = 1.0;
		double Scale = 1.0;
		double Age = 0.0;
		double FallTime = 0.0;
		double RestTime = 0.0;
	};

	struct FFrames
	{
		TArray<FTransform> Current;
		TArray<FTransform> Previous;
		void Submit(UInstancedStaticMeshComponent& Batch, bool bRestart);
	};

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Bodies;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Wings;

	FFrames BodyFrames;
	FFrames WingFrames;
	TArray<FMember> Members;
	FRandomStream Random;
	double Time = 0.0;
	double Range = 0.0;
	bool bSleeping = false;
	bool bProfile = false;

	UInstancedStaticMeshComponent* MakeBatch(UStaticMesh* Mesh);
	void BeginFall(FMember& Leaf);
	void AnimateLeaf(FMember& Leaf, double Step, double Fade);
	void AnimateInsect(FMember& Insect, double Step, double Fade);
	void LogMotion();
};
