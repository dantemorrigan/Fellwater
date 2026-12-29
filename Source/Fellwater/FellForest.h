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
class ULightComponent;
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
	bool OffersCube() const { return Encounter >= Offered && Take < 0.f; }
	float CrowTime() const { return Crows; }
	float EncounterTime() const { return Encounter; }
	float TakeTime() const { return Take; }
	float LightPower() const;
	FVector FocusPoint() const;

private:
	static constexpr float WalkStart = 4.8f;
	static constexpr float Fright = WalkStart + .7f;
	static constexpr float Arrive = WalkStart + 6.9f;
	static constexpr float Raise = Arrive + 2.45f;
	static constexpr float Offered = Raise + 2.f;
	static constexpr float Manifest = Raise + 1.22f;
	void ClearBend();
	void GatherClouds(float Amount);
	void UpdateTorch(const FTransform& Eye);
	void PrepareVisitor();
	void BeginApproach();
	void Approach(APlayerController& Pad, float Dt);
	void CarryCube(const FTransform& Eye);
	void DrawStars(const FTransform& Eye, FVector Center);
	float Pull() const;
	FVector OnTrail(FVector Position) const;
	FVector OnPalm() const;

	AFellwaterWalker& Knight;
	const FFellSedan& Car;
	TSharedPtr<FFellForestFlock> Flock;
	TSharedPtr<FFellWalkerBody> Walker;
	TArray<TPair<TWeakObjectPtr<ULightComponent>,float>> Pools;
	TWeakObjectPtr<USkyLightComponent> Sky;
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	TWeakObjectPtr<UMaterialInstanceDynamic> Clouds, RainFront;
	TWeakObjectPtr<UStaticMeshComponent> Terrain;
	TWeakObjectPtr<UProceduralMeshComponent> Flashlight, Reach;
	TWeakObjectPtr<USpotLightComponent> Beam;
	TWeakObjectPtr<UPointLightComponent> Spill, Glow, Rim;
	TSharedPtr<FFellForestHollow> Visitor;
	TSharedPtr<FFellUnderbrush> Brush;
	TWeakObjectPtr<UStaticMeshComponent> Cube;
	TWeakObjectPtr<UInstancedStaticMeshComponent> Stars;
	TArray<FTransform> Orbits;
	TWeakObjectPtr<UMaterialInstanceDynamic> Obsidian;
	FText Hint;
	FVector Entry, Mark, Transfer;
	FQuat Look;
	float SkyPower = 0.f, Crows = -1.f, Draw = -1.f, Encounter = -1.f, Take = -1.f;
	bool bAtBend = false;
};
