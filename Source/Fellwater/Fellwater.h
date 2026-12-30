#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "Scalability.h"
#include "FellWorldBoundary.h"
#include "Fellwater.generated.h"

class FFellProfile;
class FFellFireReview;
class FMoonfallReview;
class FFellSwordReview;
class FWightFootworkReview;
class FWightReview;
class SFellMenu;
struct FFellSettings;
class AFellWight;
class UFellSword;
class AFellLeafContact;
class UPoseableMeshComponent;
struct FSwordInput;
class UFellSoundscape;

UCLASS()
class FELLWATER_API AFellwaterGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFellwaterGameMode();
};

UCLASS()
class FELLWATER_API AFellwaterWalker : public ACharacter
{
	GENERATED_BODY()

public:
	AFellwaterWalker();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp,
		bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;
	bool GoToView(FName Tag);
	bool IsExploringSheathed() const;
	void ExecutionFeedback(double Before, double Now);

private:
	friend class AFellCombatHUD;
	friend class FFellStory;
	friend class UFellDialogue;
	friend class FFellForest;
	friend class FFellWorldBoundary;
	friend class FFellEpilogue;
	friend class FFellSedan;
	friend class FFellWarmup;
	TSharedPtr<class FFellStory> Story;
	TSharedPtr<class FFellWarmup> Warmup;
	TSharedPtr<struct FStreamableHandle> EncounterMesh;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> NaveEffect;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> ForestCollapse;
	void StartStory();
	void Pulse(float Low, float High, float Duration);
	friend class UFellSword;
	friend class UFellFire;
	friend class FFellFireReview;
	friend class FFellProfile;
	friend class FMoonfallReview;
	friend class FFellSwordReview;
	friend class FFellGripReview;
	friend class FWightFootworkReview;
	friend class FWightReview;
	friend class SFellMenu;
	friend void StartMenuReview(AFellwaterWalker& Walker, bool bMoonfall);
	void LoadSettings();
	void OpenMenu(APlayerController& Player, bool bTitle);
	void CloseMenu(bool bTravelling = false);
	void ClearDuel();
	bool SpawnOpponent();
	void ReadControls(APlayerController& Player, float DeltaSeconds, FSwordInput& Combat);
	void Move(const FVector2D& Input, bool bRun, bool bJump);
	void UpdateHeadMotion(float DeltaSeconds);
	void ResetFooting();
	void UpdateFooting(float Dt);
	bool HasFirmGround(const FVector& Center) const;
	bool HasOpenView(const FVector& Center) const;
	bool CanRecover() const;
	bool RecoverFooting();
	bool ReturnToFooting(int32 Index);
	FFellWorldBoundary Boundary;

	struct FFooting
	{
		TArray<FVector> Safe;
		FVector LastProbe = FVector::ZeroVector;
		float Pause = 0.f;
	} Footing;

	UPROPERTY(VisibleAnywhere, Category = "Audio")
	TObjectPtr<UFellSoundscape> Soundscape;
	TWeakObjectPtr<AFellLeafContact> LeafContact;

	UPROPERTY(VisibleAnywhere, Category = "Knight")
	TObjectPtr<UFellSword> Sword;
	UPROPERTY(VisibleAnywhere, Category = "Knight")
	TObjectPtr<UPoseableMeshComponent> Armour;
	UPROPERTY(VisibleAnywhere, Category = "Knight")
	TObjectPtr<UStaticMeshComponent> Weapon;
	UPROPERTY(VisibleAnywhere, Category = "Knight")
	TObjectPtr<UStaticMeshComponent> StrongHand;
	UPROPERTY(VisibleAnywhere, Category = "Knight")
	TObjectPtr<UStaticMeshComponent> WeakHand;

	struct FHeadMotion
	{
		FVector LastPosition = FVector::ZeroVector;
		FVector FilteredVelocity = FVector::ZeroVector;
		FVector Offset = FVector::ZeroVector;
		FRotator Tilt = FRotator::ZeroRotator;
		double Steps = 0.0;
		double Gait = 0.0;
		float TravelerFootfall = 0.f;
		double GroundLag = 0.0;
		double Compression = 0.0;
		double SpringVelocity = 0.0;
		double Bob = 0.0;
	} Head;
	bool bPushingGate = false;
	double GuardLean = 0.;

	bool bPadInput = false;
	bool bStickRun = false;
	bool bTriggerDown = false;
	bool bInitializedView = false;
	uint8 FramesBeforeInterpolation = 0;
	bool bMoonfall = false;
	bool bHearth = false;
	bool bBlackwater = false;
	TSharedPtr<struct FValeMist> ValeMist;
	bool IsExplorationOnly() const { return bHearth || bBlackwater; }
	bool IsNight() const { return bMoonfall || bHearth; }
	FName ViewTag(int32 Index) const;
#if !UE_BUILD_SHIPPING
	friend struct FEnvironmentReview;
	TSharedPtr<struct FEnvironmentReview> EnvironmentReview;
	friend struct FContactReview;
	TSharedPtr<struct FContactReview> ContactReview;
	friend struct FBlackwaterReview;
	TSharedPtr<struct FBlackwaterReview> BlackwaterReview;
	friend struct FVespersReview;
	TSharedPtr<struct FVespersReview> VespersReview;
#endif
	TSharedPtr<struct FHearthReview> HearthReview;
	friend struct FHearthReview;
	bool bAtTitle = false;
	FRotator MenuView = FRotator::ZeroRotator;
	TSharedPtr<SFellMenu> Menu;
	TSharedPtr<FFellSettings> Settings;
	TOptional<Scalability::FQualityLevels> EditorQuality;
	TSharedPtr<FFellProfile> Profile;
	TSharedPtr<FMoonfallReview> MoonfallReview;
	TSharedPtr<FFellFireReview> FireReview;
	TSharedPtr<FFellSwordReview> Review;
	TSharedPtr<FWightFootworkReview> FootworkReview;
	TSharedPtr<FWightReview> DuelReview;
	UPROPERTY()
	TObjectPtr<AFellWight> Opponent;
	float Health = 100.f;
	float Hurt = 0.f;
	float Fallen = 0.f;
};
