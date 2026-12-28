#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FellLeafContact.generated.h"

class ACharacter;
class UInstancedStaticMeshComponent;
class UMaterialParameterCollectionInstance;
class UStaticMesh;

/** Local contact debris, independent of the ambient leaf drifts placed in the level. */
UCLASS(Transient, NotPlaceable)
class AFellLeafContact : public AActor
{
	GENERATED_BODY()

public:
	AFellLeafContact();
	static void Start(ACharacter& Walker);
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FCanopy
	{
		FName Name;
		FBox Bounds{ForceInit};
		TArray<FVector3f> Points;
		bool bNeedles = false;
		void Sample(const UStaticMesh& Mesh);
	};

	struct FPlant
	{
		FTransform Transform;
		FBox Reach;
		int32 Canopy;
		double Ready = 0;
	};

	struct FLeaf
	{
		FVector Velocity = FVector::ZeroVector;
		FVector Scale = FVector::OneVector;
		double Phase = 0;
		double Remaining = 0;
		bool bLanded = false;
	};

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Batch;

	struct FFootprint
	{
		double Time;
		FLinearColor PositionAndWeight;
	};

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollectionInstance> Wind;
	TArray<FFootprint> Path;
	FVector Push = FVector::ZeroVector;
	float Pressure = 1.f;
	void Bend(const ACharacter& Walker, float Step, bool bReset);

	TArray<FCanopy> Canopies;
	TArray<FPlant> Plants;
	TMap<FIntPoint, TArray<int32>> Tiles;
	FVector LastProbe = FVector::ZeroVector;
	double NextBurst = 0;
	FRandomStream Random{731};
	TArray<FLeaf> Leaves;
	TArray<FTransform> Poses;
	TArray<FTransform> Previous;
	int32 Released = 0;
	bool bReview = false;
	bool bReportedLanding = false;

	void IndexPlants();
	void Probe(const FVector& Center, const FVector& Velocity);
	void Release(const FCanopy& Canopy, const FVector& Point, const FVector& Velocity);
	void Animate(double Step, const FVector& Center);
};
