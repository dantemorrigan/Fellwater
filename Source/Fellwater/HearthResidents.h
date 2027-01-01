#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HearthWatch.h"
#include "RowanMotion.h"
#include "HearthResidents.generated.h"

struct FHearthNeighbour
{
	TWeakObjectPtr<class UCapsuleComponent> Space;
	TWeakObjectPtr<UPoseableMeshComponent> Body;
	FRowanMotion Motion;
};

UCLASS(Transient, NotPlaceable)
class AHearthResidents : public AActor
{
	GENERATED_BODY()

public:
	AHearthResidents();
	void BeginPlay() override;
	void Tick(float Dt) override;
	bool AimingAt(const FVector& Eye, const FVector& Direction, float Range) const;

#if !UE_BUILD_SHIPPING
	void SetResidentsVisible(bool Visible);
	FVector WatchCenter() const { return Watch.Center(); }
	FVector CarrierPosition() const;
#endif

private:
	FHearthNeighbour Rowan, Bram, Ellis, Abel;
	FHearthWatch Watch;
	TWeakObjectPtr<class UStaticMeshComponent> Crate;
	TWeakObjectPtr<class UAudioComponent> Voice;
	enum class EJob { Waiting, Carrying, SettingDown, Returning, AtFence };
	EJob Job = EJob::Waiting;
	int32 Waypoint = 1;
	float Rest = 0.f, Stride = 0.f, Speed = 0.f;
	float Exchange = 0.f, Time = 0.f;
	bool HeardGreeting = false;
	FVector Delivery = FVector::ZeroVector;
	void Place(FHearthNeighbour& Person, const TCHAR* Model, FVector Feet, float Yaw, ERowanMove First);
	void AtFence(float Dt, const FVector& Viewer);
	void SetUpDelivery();
	void Carry(float Dt, const FVector& Viewer);
	void FitCrate();
#if !UE_BUILD_SHIPPING
	TSharedPtr<struct FHearthResidentsReview> Review;
#endif
};
