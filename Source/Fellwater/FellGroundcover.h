#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "FellGroundcover.generated.h"

class AStaticMeshActor;

/** Shared runtime policy for the planted pasture and chapel trail. */
UCLASS()
class FELLWATER_API UFellMeadowSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

private:
#if !UE_BUILD_SHIPPING
	struct FGrassGroup
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Batch;
		TArray<FTransform> Redundant;
		float LodScale;
		int32 WindDistance;
	};
	TArray<FGrassGroup> Groups;
	bool bOptimized = true;
	void ChangeProfile(class IConsoleVariable* Variable);
#endif
};

/** Fine grass on the fells, outside the permanently planted valley floor. */
UCLASS()
class FELLWATER_API AFellGroundcover : public AActor
{
	GENERATED_BODY()

public:
	AFellGroundcover();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

#if !UE_BUILD_SHIPPING
	static void ReviewRoots(UWorld& World);
#endif

	UPROPERTY(EditInstanceOnly, Category="Groundcover")
	TObjectPtr<AStaticMeshActor> Terrain;

	UPROPERTY(EditAnywhere, Category="Groundcover")
	TObjectPtr<UStaticMesh> GrassA;

	UPROPERTY(EditAnywhere, Category="Groundcover")
	TObjectPtr<UStaticMesh> GrassB;

private:
	friend class UFellMeadowSubsystem;
	TWeakObjectPtr<UInstancedStaticMeshComponent> HearthPasture[2];
	FVector RootOffsets[2] = {FVector::ZeroVector, FVector::ZeroVector};
	FVector RootExtents[2] = {FVector::ZeroVector, FVector::ZeroVector};

	struct FPatch
	{
		TArray<FTransform> Plants;
		TArray<FPrimitiveInstanceId> Ids;
	};

	struct FCell
	{
		FPatch Patches[2];
		FVector2D PreviousEye;
		double LastDistance = 0.0;
	};

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Batches;

	TMap<FIntPoint, FCell> Cells;
	TArray<FIntPoint> ToPlant;
	TArray<FIntPoint> ToRelease;
	TArray<FIntPoint> ToFade;
	FVector2D SurveyCenter = FVector2D(1.e9, 1.e9);
	FVector2D FadeCenter = SurveyCenter;
	bool bProfile = false;
	bool bHearth = false;
#if !UE_BUILD_SHIPPING
	void MeasureRoots(const FVector2D& Eye) const;
#endif

	void Survey(const FVector2D& Eye);
	void Plant(FIntPoint Key, const FVector2D& Eye);
	void Release(FIntPoint Key);
	void RefreshEdges(const FVector2D& Eye);
};
