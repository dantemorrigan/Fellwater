#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DamageEvents.h"
#include "FellFire.generated.h"

class AFellwaterWalker;
class AFellWight;
class UAudioComponent;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class USoundAttenuation;
class USoundWave;
class UStaticMeshComponent;
struct FSwordInput;

// A burn does not open a sword wound or restart hit stun on every damage tick.
struct FFellBurnDamage : FPointDamageEvent
{
	static constexpr int32 BurnID = 731;
	bool bLingering = false;
	virtual int32 GetTypeID() const override { return BurnID; }
	virtual bool IsOfType(int32 ID) const override { return ID == BurnID || FPointDamageEvent::IsOfType(ID); }
};

UCLASS()
class UFellFire : public UActorComponent
{
	GENERATED_BODY()
public:
	UFellFire();
	void Equip(AFellwaterWalker& Knight);
	void Reset();
	void ConsumeFlame();
	void TransferFlame();
	bool Read(const FSwordInput& Input, float Dt, bool bCanEnter, bool bLodged);
	bool Active() const { return bActive; }
	double Charge() const { return Power; }
	double Blend() const { return FMath::SmoothStep(0., 1., Raise); }
	double ThrowTime() const { return CastTime; }
	FVector PalmCenter() const { return Palm; }
	void SetPalm(const FVector& Center) { Palm = Center; }
	void SetHandoff(double Alpha) { Handoff = Power > 0. ? FMath::Clamp(Alpha, 0., 1.) : 0.; }
	virtual void TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FShot
	{
		FVector Position, Velocity;
		double Strength;
		float Age = 0;
		TWeakObjectPtr<UPointLightComponent> Light;
	};
	struct FBurn
	{
		FVector Center, Normal, Local;
		FName Bone;
		double Strength;
		float Age = 0, NextDamage = .55f;
		TWeakObjectPtr<AFellWight> Victim;
		TWeakObjectPtr<UPointLightComponent> Light;
		TWeakObjectPtr<UMaterialInstanceDynamic> Coals;
		TWeakObjectPtr<UAudioComponent> Crackle;
	};
	enum class ELayer : uint8 { Heart, Flame, Smoke, Ember, Ash, Count };
	struct FMote
	{
		ELayer Layer;
		FVector Origin, Velocity;
		double Size;
		float Life, Age = 0.f;
	};
	struct FBatch
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
		TArray<FTransform> Poses;
		void Flush();
	};

	bool Trace(const FVector& Start, const FVector& End, float Radius, FHitResult& Hit) const;
	void Launch(const FTransform& View);
	void Impact(FShot& Shot, const FHitResult& Hit);
	void Travel(float Dt);
	void Burn(float Dt);
	void SetupFX();
	void DrawBall(const FVector& Center, double Strength, const FVector& Up, bool bFlying);
	void DrawBurn(FBurn& Patch);
	void DrawMotes(float Dt);
	void Sheet(ELayer Layer, const FVector& Center, FVector Axis, double Width, double Height, int32 HandSlot = -1);
	void Emit(ELayer Layer, const FVector& Center, const FVector& Velocity, double Size, float Life);
	UPointLightComponent* Light();
	void Illuminate(UPointLightComponent* Source, const FVector& Center, double PowerScale) const;
	void Play(FName Cue, float Volume, float Pitch = 1.f) const;
	void StopHand();

	UPROPERTY() TObjectPtr<AFellwaterWalker> Walker;
	UPROPERTY() TObjectPtr<UMaterialInterface> Scorch;
	UPROPERTY() TObjectPtr<USoundAttenuation> Spatial;
	UPROPERTY() TMap<FName,TObjectPtr<USoundWave>> Cues;
	UPROPERTY() TObjectPtr<UPointLightComponent> Torch;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> HandFX;
	TWeakObjectPtr<UAudioComponent> Hum, Rise;
	TArray<FShot> Shots;
	TArray<FBurn> Burns;
	TArray<FMote> Motes;
	TArray<TWeakObjectPtr<UDecalComponent>> Marks;
	FBatch Layers[int32(ELayer::Count)];
	FVector Palm = FVector::ZeroVector;
	FVector Viewer = FVector::ZeroVector;
	double Raise = 0., Hold = -1., Power = 0., CastTime = -1.;
	double Handoff = 0.;
	bool bActive = false;
	bool bEnter = false;
	bool bTapToClose = false;
	bool bLaunch = false;
	bool bQueuedThrow = false;
	float Clock = 0.f, Step = 0.f;
};
