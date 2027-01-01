#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "NPCDialogue.h"
#include "RowanMotion.h"
#include "NPCRoom.generated.h"

class USoundWave;
class UPointLightComponent;

UCLASS()
class ANPCRoomMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ANPCRoomMode();
};

enum class ERowanState { Idle, Walk, Run, Panic, Dead, Talk };

UCLASS()
class ARowanNPC : public AActor
{
	GENERATED_BODY()
public:
	ARowanNPC();
	void BeginPlay() override;
	void Tick(float Dt) override;
	void Change(ERowanState Next);
	void Say(FName Line);
	void Reassure();
	FVector Face() const;
#if !UE_BUILD_SHIPPING
	void LogExpression() const;
	float LineSeconds() const { return SpeechTime; }
#endif
	ERowanState State = ERowanState::Idle;
	bool Scared = false;
private:
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Body;
	UPROPERTY() TObjectPtr<UPointLightComponent> SkyFill;
	UPROPERTY() TArray<TObjectPtr<USoundWave>> Footsteps;
	FRowanMotion Motion;
	float Age = 0;
	float SpeechTime = 0;
	float Stride = 0;
	float Relief = 0;
	FVector Goal = FVector::ZeroVector;
	void PickGoal(const FVector& Player);
	ERowanMove FollowLane(float Dt, const FVector& Player);
};

UCLASS()
class ARoomObserver : public ACharacter
{
	GENERATED_BODY()
public:
	ARoomObserver();
	void BeginPlay() override;
	void Tick(float Dt) override;
	void CalcCamera(float Dt, FMinimalViewInfo& Out) override;
	bool CanTalk() const;
	UPROPERTY() TObjectPtr<ARowanNPC> Rowan;
	FNPCDialogue Dialogue;
#if !UE_BUILD_SHIPPING
	bool CleanView() const { return (ReviewTime > .9f && ReviewTime < 1.8f) || ReviewTime > 31.1f; }
#endif
private:
	void Respond(int32 Index);
	void ResetRoom();
	float Closeup = 0;
	FVector Portrait = FVector::ZeroVector;
	FRotator Framing = FRotator::ZeroRotator;
#if !UE_BUILD_SHIPPING
	float ReviewTime = -1;
	float PreviousLineTime = 0.f;
	void Review(float Dt);
#endif
};

UCLASS()
class ANPCRoomHUD : public AHUD
{
	GENERATED_BODY()
public:
	void DrawHUD() override;
};
