#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FellLeafContact.generated.h"

class ACharacter;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMaterialParameterCollectionInstance;
class UStaticMesh;

/** Local contact debris, independent of the ambient leaf drifts placed in the level. */
UCLASS(Transient, NotPlaceable)
class AFellLeafContact : public AActor
{
	GENERATED_BODY()

public:
	AFellLeafContact();
	static AFellLeafContact* Start(ACharacter& Walker);
	static bool CanSettle(const FHitResult& Hit);
	void PressGrass(const FLinearColor& Left, const FLinearColor& Right, FVector Forward);
	void PlantBoot(const FHitResult& Floor, const FVector& Heading, bool bLeft, float Load, bool bRubber = false);
	bool LeavesAtEye(const FVector& Eye) const;
	void StrikeBranch(const UStaticMesh& Mesh, const FVector& Point, const FVector& Velocity);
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
		double RestRemaining = 0;
		double ReleaseZ = 0;
		bool bFlying = false;
		bool bCut = false;
	};

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Batch;

	struct FGrassSample
	{
		double Time;
		FLinearColor PositionAndWeight;
	};

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollectionInstance> Wind;
	TArray<FGrassSample> Path;
	FVector Push = FVector::ZeroVector;
	float Pressure = 1.f;
	void Bend(const ACharacter& Walker, float Step, bool bReset);

	struct FBootMark
	{
		FVector Center;
		FRotator Rotation;
		FLinearColor Pressure;
		double Expires;
		TWeakObjectPtr<UDecalComponent> Decal;
	};
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> BootMaterial;
	TArray<FBootMark> Tracks;
	double NextTrackUpdate = 0.;
	void ProjectBoot(FBootMark& Mark, float Remaining);
	void UpdateTracks(const FVector& Center);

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
	bool bLeafReview = false;
	bool bReportedStep = false;
	bool bReportedLanding = false;

	void IndexPlants();
	void Probe(const FVector& Center, const FVector& Velocity);
	void Release(const FCanopy& Canopy, const FVector& Point, const FVector& Velocity, bool bCut = false);
	void Animate(double Step, const FVector& Center);
};
