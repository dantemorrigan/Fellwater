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
    FVector Target() const;
    FVector Center() const { return CubeCenter; }
    UStaticMeshComponent* GetCube() const;
    void Update(float Delta, float StormSeconds, float InspectSeconds, const FTransform& Held, float BurnSeconds, float StarGlow);

private:
    struct FDrop
    {
        // The wind and the streak dimensions stay fixed through each wrap.
        FVector Offset, Direction;
        FQuat Tilt;
        double Speed, Length;
        float Mass;
        FVector TraceStart, Contact;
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
    void FindContact(FDrop& Drop, FVector Origin) const;
    void RefreshCraterContacts();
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

