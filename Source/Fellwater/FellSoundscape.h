#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FellSoundscape.generated.h"

class UAudioComponent;
class UStaticMeshComponent;
class USoundAttenuation;
class USoundWave;

UCLASS()
class FELLWATER_API UFellSoundscape : public UActorComponent
{
	GENERATED_BODY()

public:
	UFellSoundscape();
	void SetVolumes(float Ambience, float Effects, float Music, float Voice, float Radio);
	float MusicVolume() const { return MusicLevel; }
	float VoiceVolume() const { return VoiceLevel; }
	float RadioVolume() const { return RadioLevel; }
	void PauseTitleAmbience(bool bPause);
	void MenuClick(bool bConfirm);
	static float EffectsVolumeFor(UWorld* World);
	float StoryAmbience = 1.f;
	float StormGust = 0.f;
	void Footfall(float Intensity, const FVector& Foot, const FHitResult* Landing = nullptr);
	void StrikeGround(const FVector& Point, float Strength);
	void BrushPast(float Speed);
	enum class EGround { Turf, Soil, Litter, Shingle, Water };
	EGround GroundAt(const FVector& Point) const;

#if !UE_BUILD_SHIPPING
	bool ReviewWalk(FVector2D& Input, bool& bRun, bool& bJump);
#endif

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	struct FBank
	{
		int32 First = 0;
		int32 Count = 0;
		int32 Last = -1;
	};

	enum ELayer { Meadow, Stream, Wind, Canopy, Riffle, Insects, LayerCount };
	struct FGroundPatch
	{
		FVector Centre;
		double RadiusSquared;
		EGround Surface;
	};

	FBank AddBank(const TCHAR* Name, int32 Count);
	USoundWave* Pick(FBank& Bank);
	void Play(FBank& Bank, float Gain, float Pitch = 1.0f, bool bUI = false);
	void FindHabitats();
	void UpdateBeds(const FVector& Listener, float Dt);
	void UpdateTraveller(float Dt);
	void Birdsong(const FVector& Listener);
	void Ripple(const FVector& Point, float Force, bool bLanding);

	UPROPERTY()
	TArray<TSoftObjectPtr<USoundWave>> Sources;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundWave>> Clips;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> Beds;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> BirdRange;

	FBank Grass, Gravel, Splash, Boots, Brush, Gear, Breath, Birds;
	FBank ArmourWalk, ArmourRun, Earth, LeafStep, MenuLeaf, MenuClasp;
	double NextMenuMove = 0;
	float AmbienceVolume = 1.f;
	float EffectsVolume = 1.f;
	float MusicLevel = 1.f;
	float VoiceLevel = 1.f;
	float RadioLevel = 1.f;
	float BedLevels[LayerCount] = {};
	TWeakObjectPtr<UAudioComponent> BirdVoice;
	float BirdLevel = 0.f;
	TArray<FVector> Crowns, Flowers, Rapids;
	TArray<FGroundPatch> GroundPatches;
	TWeakObjectPtr<UStaticMeshComponent> WaterSurface;
	int32 NextRipple = 0;
	FVector LastListener = FVector::ZeroVector;
	float HabitatTime = 0;
	float BirdTime = 0;
	float BreathTime = 0;
	float Exertion = 0;
	float GearTime = 0;
	float BrushTime = 0;
	bool bInAir = false;
	bool bNight = false;
	bool bBlackwater = false;
	bool bGreenForest = false;
	bool bHearth = false;
	bool bTraceAudio = false;

#if !UE_BUILD_SHIPPING
	bool bReview = false;
	int32 Segment = -1;
	double SegmentStart = 0;
#endif
};
