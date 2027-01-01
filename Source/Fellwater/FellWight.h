#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WightMotion.h"
#include "FellWight.generated.h"

class AFellwaterWalker;
class UCapsuleComponent;
class UWightMesh;
class UWightRagdoll;
class FWightSkin;
enum class EWightSurface : uint8 { Flesh, Armour, Guard };

/** The actor origin is on the ground, directly beneath the pelvis. */
UCLASS()
class FELLWATER_API AFellWight : public AActor
{
	GENERATED_BODY()

public:
	AFellWight();
	static AFellWight* SpawnKnight(AFellwaterWalker& Player);
	bool IsKnight() const { return Rival != nullptr; }
	float PlateFraction() const;
	float BalanceFraction() const;
	bool GuardBroken() const;
	double StrikeLead() const;
	bool Down() const;
	bool IsVerdict() const;
	double FinishLength() const;
	void FinishContact(bool bFinal);
	static TSharedPtr<struct FStreamableHandle> PreloadEncounter(UWorld* World);
	static AFellWight* Spawn(AFellwaterWalker& Player, TOptional<FVector> SpawnPoint = {});
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float Amount, const FDamageEvent& Event, AController* InstigatorController, AActor* Causer) override;

	EWightMove GetMove() const { return Move; }
	float GetMoveTime() const { return Time; }
	bool WasParried() const { return bParried; }
	float GetHealth() const { return Health; }
	FVector Point(FName Bone) const;
	FVector FacePoint(FVector Offset) const { return Motion.Tip(TEXT("Head"), Offset); }
	FVector BoneLocal(FName Bone, const FVector& World) const;
	FVector BoneWorld(FName Bone, const FVector& Local) const;
	bool SweepBlade(const FVector& PrevBase, const FVector& PrevTip, const FVector& NextBase, const FVector& NextTip,
		FHitResult& OutHit, bool bCheckWeapon) const;
	void StrikeCorpse(const FHitResult& Hit, FVector Momentum);
	bool IsDead() const { return Move == EWightMove::Death || Move == EWightMove::Finish; }
	bool CanFinish() const;
	bool TryExecute(AFellwaterWalker& Knight);
	void PierceMask();
	double ExecutionTime() const { return Move == EWightMove::Finish && Time < FinishLength() ? Time : -1.; }

private:
	friend class FFellFinale;
	friend class UFellDuelist;
	UPROPERTY(Transient)
	TObjectPtr<class UFellDuelist> Rival;
	bool bDirected = false;
	bool bMaskPierced = false;
	double RevealSeconds = 0.;
	void PoseReveal();
	void Enter(EWightMove Next);
	FVector Decide(float Dt);
	void TurnTo(FVector Direction, float Degrees);
	FVector Travel(FVector Destination, float Dt, bool bRun, double Reach = 0.);
	void Advance(const FVector& Desired, float Dt);
	bool ClearPath(FVector From, FVector To, double Radius) const;
	bool FindFooting(FVector& Ground) const;
	void Strike(float Previous, float Start, float End);
	void Events(float Previous);
	bool Guarding() const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UWightMesh> Body;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCapsuleComponent> Blocker;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UWightRagdoll> Ragdoll;
	TSharedPtr<FWightSkin> Skin;
	mutable uint32 LastCorpsePose = MAX_uint32;
	UPROPERTY()
	TObjectPtr<AFellwaterWalker> Target;

	FWightMotion Motion;
	EWightMove Move = EWightMove::Idle;
	FVector GroundVelocity = FVector::ZeroVector;
	float Health = 100;
	float Time = 0;
	float FinishElapsed = 0;
	float Pause = 0;
	float RetreatTime = 0;
	float RetreatCooldown = 0;
	float Lost = 0;
	float Breath = 1;
	int32 Waypoint = 0;
	int32 Attack = 0;
	bool bAlert = false;
	bool bConnected = false;
	bool bParried = false;
	FVector LastSeen = FVector::ZeroVector;
	FVector RecoilStep = FVector::ZeroVector;
	float ChainTime = 0.f;
	float BalanceTime = 0.f;
	int32 ChainHits = 0;
};
