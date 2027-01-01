#pragma once

#include "CoreMinimal.h"
#include "FellPortal.h"

class AFellwaterWalker;
class USceneComponent;
class USkyLightComponent;
struct FMinimalViewInfo;

class FGreatHall
{
public:
	explicit FGreatHall(AFellwaterWalker& Owner);
	~FGreatHall();
	// The portal requires a deliberate interaction in either mode.
	bool Tick(float Dt, bool Use);
	const FText& Prompt() const { return Hint; }
	float OpeningTime() const { return Elapsed; }
	static constexpr float LeverTime = 1.3f;
	bool IsOpen() const { return Elapsed >= OpenTime; }
	bool PortalSeen() const { return bSeen; }
	bool PortalReady() const { return Gate.Ready(); }
	float PortalTime() const { return Gate.Time(); }
	static bool AboveHatch(const FVector& Position);
	static const FVector Pivot;
	static const FVector Portal;
	static const FVector HearthOrigin;
	FVector ToWorld(FVector Local) const { return Local+Origin; }
	void Shade(FMinimalViewInfo& View) const;

private:
	struct FPart
	{
		TWeakObjectPtr<USceneComponent> Component;
		FTransform Rest;
	};
	static constexpr float OpenTime = 7.3f;
	void Advance(float Dt);
	bool LookingAt(const FVector& Target, double Reach) const;

	AFellwaterWalker& Knight;
	FVector Origin;
	TWeakObjectPtr<USkyLightComponent> Sky;
	float OutsideSky = 0.f;
	float VaultDepth = 0.f;
	TArray<FPart> Lever, North, South, Rail;
	float Elapsed = -1.f;
	float Inspection = 0.f;
	bool bSeen = false;
	FFellPortal Gate;
	FText Hint;
};
