#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class FFellForestHollow;
class FFellSedan;
class FFellForestFlock;
class FFellWalkerBody;
class FFellUnderbrush;
class UInstancedStaticMeshComponent;
class UExponentialHeightFogComponent;
class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class USkyLightComponent;
class USpotLightComponent;
struct FMinimalViewInfo;
struct FStreamableHandle;

// Story-only layer over Blackwater Wood, from the parked car to the handoff.
class FFellForest
{
public:
	FFellForest(AFellwaterWalker& Owner, const FFellSedan& Sedan);
	static TSharedPtr<FStreamableHandle> PreloadVisitor();
	bool Tick(APlayerController& Pad, float Dt, bool Use);
	void Camera(FMinimalViewInfo& View) const;
	bool CanMove() const { return !bAtBend && Encounter < 0.f; }
	const FText& Prompt() const { return Hint; }
	bool WantsLight() const { return Crows >= 3.05f && Draw < 0.f; }
	float RustleTime() const { return Rustle; }
	bool OffersCube() const { return Encounter >= Offered && Take < 0.f; }
	float CrowTime() const { return Crows; }
	float EncounterTime() const { return Encounter; }
	float TakeTime(float Ahead = 0.f) const;
	float LightPower() const;
	FVector FocusPoint() const;

private:
	static constexpr float WalkStart = .84f;
	static constexpr float Fright = WalkStart + 4.8f;
	static constexpr float Arrive = WalkStart + 11.56f;
	static constexpr float Raise = Arrive + 1.15f;
	static constexpr float Gesture = 3.85f;
	static constexpr float Offered = Raise + Gesture;
	static constexpr float Manifest = Raise + .60f*Gesture;
	static constexpr float Solid = Offered - .16f;
	void ClearBend();
	void DressTurn();
	void GatherClouds(float Amount);
	void UpdateGrip(float Dt);
	void UpdateTorch(const FTransform& Eye);
	void PrepareVisitor();
	void BeginApproach();
	void Approach(APlayerController& Pad, float Dt);
	void CarryCube(const FTransform& Eye);
	void DrawStars(const FTransform& Eye, FVector Center);
	float Pull() const;
	float ReachWeight() const;
	FVector OnTrail(FVector Position) const;
	FVector WalkPoint(double Alpha) const;
	FVector OnPalm() const;

	AFellwaterWalker& Knight;
	const FFellSedan& Car;
	TSharedPtr<FFellForestFlock> Flock;
	TSharedPtr<FFellWalkerBody> Walker;
	TWeakObjectPtr<UDirectionalLightComponent> Sun;
	float SunPower = 0.f, DayFogDensity = 0.f;
	FLinearColor DayFogColor = FLinearColor::Black;
	TWeakObjectPtr<USkyLightComponent> Sky;
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	TWeakObjectPtr<UMaterialInstanceDynamic> Clouds, RainFront;
	TWeakObjectPtr<UStaticMeshComponent> Terrain;
	TWeakObjectPtr<UProceduralMeshComponent> Flashlight, Reach;
	TWeakObjectPtr<USpotLightComponent> Beam;
	TWeakObjectPtr<UPointLightComponent> Spill, Glow;
	TSharedPtr<FFellForestHollow> Visitor;
	TSharedPtr<FFellUnderbrush> Brush;
	TWeakObjectPtr<UStaticMeshComponent> Cube;
	TWeakObjectPtr<UInstancedStaticMeshComponent> Stars;
	TArray<FTransform> Orbits;
	TWeakObjectPtr<UMaterialInstanceDynamic> Obsidian;
	FText Hint;
	FVector Entry, Bend, Mark, Transfer;
	TArray<FVector> Route;
	TArray<double> Along;
	double Covered = 0.;
	FVector GripOffset = FVector::ZeroVector, GripSpeed = FVector::ZeroVector;
	FVector Swing = FVector::ZeroVector, SwingSpeed = FVector::ZeroVector;
	FRotator LastAim = FRotator::ZeroRotator;
	float Rustle = -1.f;
#if !UE_BUILD_SHIPPING
	FBox GripRange = FBox(ForceInit);
	double LensError = 0.;
#endif
	FQuat Look;
	float SkyPower = 0.f, Crows = -1.f, Draw = -1.f, Encounter = -1.f, Take = -1.f;
	float ReachSeconds = -1.f;
	bool bAtBend = false;
};
