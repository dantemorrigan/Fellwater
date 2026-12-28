#pragma once

#include "CoreMinimal.h"

class UDirectionalLightComponent;
class UMaterialInterface;
class UStaticMeshComponent;
class UActorComponent;
class APawn;
class USkyLightComponent;
class UVolumetricCloudComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPostProcessComponent;
class UInstancedStaticMeshComponent;
class UAudioComponent;

class FFellStorm
{
public:
    void Init(APawn* Pawn);
    void Reset();
    // The 10 cm mirror rests on the sloping shelf at Z = -19.575 cm.
    FVector Target() const { return FVector(2300,756,-14.525); }
    FVector Center() const { return CubeCenter; }
    UStaticMeshComponent* GetCube() const;
    void Update(float Delta, float StormSeconds, float InspectSeconds, const FTransform& Held, float BurnSeconds, float StarGlow);

private:
    struct FDrop
    {
        FVector Contact = FVector::ZeroVector;
        bool bWater = false;
        bool bTracked = false;
        bool bLanded = false;
    };
    struct FSplash
    {
        FVector Point;
        float Start;
        float Size;
        bool bWater;
    };
    void BuildImpact();
    void Precipitation(FVector Eye, float Amount, float Age, float Pull);
    void FindContact(FDrop& Drop, FVector Origin, FVector Direction) const;
    void DrawImpacts(float Age, float Amount);
    void Steam(FVector Eye, float Age);
    void StarDust(const FRotator& View, float Lift);

    TWeakObjectPtr<APawn> Walker;
    TWeakObjectPtr<UDirectionalLightComponent> Sun;
    TWeakObjectPtr<USkyLightComponent> Sky;
    TWeakObjectPtr<UVolumetricCloudComponent> Clouds;
    TWeakObjectPtr<UMaterialInterface> ClearSky;
    TWeakObjectPtr<UMaterialInstanceDynamic> Overcast, Obsidian, Collapse;
    TWeakObjectPtr<UPostProcessComponent> Grade;
    TWeakObjectPtr<UPointLightComponent> Flash;
    TWeakObjectPtr<UAudioComponent> RainLoop;
    TWeakObjectPtr<UStaticMeshComponent> Cube;
    TWeakObjectPtr<UInstancedStaticMeshComponent> Bolt, Rain, Smoke, Ripples, Spray, Motes;
    TArray<FDrop> Drops;
    TArray<FSplash> Splashes;
    TArray<TWeakObjectPtr<UActorComponent>> Parts;
    TArray<FTransform> Poses;
    FVector CubeCenter = Target();
    float RainTime = 0;
    float SunPower = 0, SkyPower = 0;
    bool bStruck = false;
};

