#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class UStaticMeshComponent;
struct FHitResult;

// Lives with the walker so a new viewpoint, map or vehicle exit gets a fresh history.
class FFellWorldBoundary
{
public:
	// Closed by the last-to-first segment. Survey XY in metres.
	static FELLWATER_API TConstArrayView<FVector2D> Contour(FName Level);
	void Tick(AFellwaterWalker& Walker, float Dt);
	bool HeldOutward(const FVector& Direction);
	bool Returning() const { return bReturning; }
	float Fade() const { return .52f * FMath::SmoothStep(0.f, 1.f, Blend); }

private:
	bool Trapped(const AFellwaterWalker& Walker, float Dt);
	bool SurfaceAt(const FVector2D& XY, FHitResult& Hit) const;
	bool Recover(AFellwaterWalker& Walker, const FVector2D& Search, double Inset);

	TConstArrayView<FVector2D> Outline;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Ground;
	FVector StillPoint = FVector::ZeroVector;
	FVector2D Held = FVector2D::ZeroVector;
	FVector2D Outward = FVector2D::ZeroVector;
	double TakeoffZ = 0.;
	float Stalled = 0.f;
	float Blend = 0.f;
	float RecentReturn = 0.f;
	float Retry = 0.f;
	bool bInitialized = false;
	bool bWasFalling = false;
	bool bReturning = false;
};
