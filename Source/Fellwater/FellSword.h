#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FellHarness.h"
#include "FellCastHand.h"
#include "FellScabbard.h"
#include "BladeFilm.h"
#include "FellSword.generated.h"

class UPoseableMeshComponent;
class UStaticMeshComponent;
class USoundWave;
class UAudioComponent;
class AFellwaterWalker;
class AFellWight;
class UFellFire;
struct FPointDamageEvent;
struct FMinimalViewInfo;

struct FSwordInput
{
	bool Light = false;
	bool Heavy = false;
	bool HeavyHeld = false;
	bool Block = false;
	bool Draw = false;
	bool MagicPressed = false;
	bool MagicHeld = false;
	bool Imbue = false;
	FVector2D Direction = FVector2D::ZeroVector;
};

UCLASS()
class UFellSword : public UActorComponent
{
	GENERATED_BODY()
public:
	void Equip(AFellwaterWalker& Owner, UPoseableMeshComponent& Armour, UStaticMeshComponent& Weapon,
		UStaticMeshComponent& Strong, UStaticMeshComponent& Weak);
	void Advance(float Dt, const FSwordInput& Input, const FVector& Eye, double Step, double Gait);
	void ResetView(bool bKeepBlade = false);
	double Heat() const;
	float Recharge() const;
	bool HasCounter() const { return CounterWindow > 0.; }
	bool IsAttacking() const { return Cut != ECut::None; }
	bool IsHeavyBlow() const { return Heavy() || Cut == ECut::Riposte; }
	bool RaisingHighCut() const;
	bool Charged() const { return Cut == ECut::HighCut && bCharged; }
	float ChargeMeter() const;
	static FTransform DuelStroke(int32 Index, double Seconds, double& Turn);
	void SetStoryWeapon(bool bAcquired);
	double CastingBlend() const;
	double SpeedLimit() const;
	double TurnScale() const;
	FRotator CameraMotion() const;
	FVector HeadLean() const { return LookPastGrip; }
	bool Deflect(const FPointDamageEvent& Hit);
	bool CanParry() const;
	bool CheckGuard(const FVector& Edge, const FVector& Tip, FVector& OnBlade, double FrameFraction = 1.);
	bool IsLodged() const { return Bind.Wood && !Bind.Pulling; }
	bool IsSheathed() const { return !bDrawn && Draw == 0.; }
	void PullFree();
#if !UE_BUILD_SHIPPING
	void ReviewTreeContact();
#endif
	void SeparateFrom(const AFellWight& Enemy);
	bool CanExecute(const AFellWight& Target) const;
	bool TryExecute(AFellWight& Target);
	bool Executing() const;
	void ExecutionView(FMinimalViewInfo& View) const;

private:
	friend class FFellStory;
	friend class FFellFinale;
	friend class FFellSwordReview;
	friend class FFellGripReview;
	friend struct FDuelReview;
	friend class FWightReview;
	friend class FFellFireReview;
	enum class ECut : uint8 { Forehand, Backhand, Descending, HighCut, Rising, Riposte, None };
	enum class EDrive : uint8 { Neutral, Light, Heavy };
	void StartCut(ECut Next, EDrive Drive = EDrive::Neutral);
	ECut ChooseCut(const FSwordInput& Input, ECut Previous, EDrive& Drive) const;
	bool UsePack() const;
	void AdvanceHighCut(double Dt);
	FTransform KitStance(double& Turn) const;
	void Read(const FSwordInput& Input);
	void Simulate(double Dt, const FTransform& Frame, const FVector& Carry, double Phase, double Gait);
	void Sweep(const FTransform& Old, const FTransform& Next, double Dt, bool bStrike);
	void Resist(const FHitResult& Hit, double Radius);
	bool CrossesBody(const AFellWight& Enemy, const FTransform& Pose) const;
	void MarkSurface(const FHitResult& Hit, const FVector& Direction, double Energy, bool Wood);
	void UpdateContact(double Dt);
	void Impact(const FHitResult& Hit, const FVector& Velocity, const FTransform& Contact);
	bool Parry(const FVector& A, const FVector& B, const FVector& Incoming, FVector& OnBlade, double FrameFraction = 1.);
	void FinishPose(AFellWight& Target, double Seconds, const FTransform& Base);
	void DuelFinish(AFellWight& Target, double Seconds, const FTransform& Base);
	void BladeFlame(float Dt, bool bImbue);
	void PlaceHands(float Dt, const FTransform& Base, double Step, double Gait);
	void TightenGrip(double Dt);
	double SeatFingers(UPoseableMeshComponent& Hand, int32 Side, const FTransform& Wrist, double Contact) const;
	void FitGlove(AFellwaterWalker& Owner);
	FTransform ReachHead(const FTransform& Hilt, const FTransform& Base);
	void Play(USoundWave* Clip, float Volume, float Pitch) const;
	void SlideSound(double PreviousDraw);
	bool Heavy() const { return Cut != ECut::None && (Power == EDrive::Heavy ||
		(Power == EDrive::Neutral && (Cut == ECut::HighCut || Cut == ECut::Rising))); }

	UPROPERTY() TObjectPtr<AFellwaterWalker> Walker;
	UPROPERTY() TObjectPtr<UFellFire> Fire;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Blade;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Right;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Left;
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Glove;
	TArray<FTransform> FingersOpen;
	TArray<double> FingerDelay;
	TArray<double> FingerHold;
	UPROPERTY() TObjectPtr<USoundWave> DrawSound;
	UPROPERTY() TObjectPtr<USoundWave> StowSound;
	UPROPERTY() TObjectPtr<USoundWave> SwingA;
	UPROPERTY() TObjectPtr<USoundWave> SwingB;
	UPROPERTY() TObjectPtr<USoundWave> CutSound;
	UPROPERTY() TObjectPtr<USoundWave> ClashSound;
	UPROPERTY() TObjectPtr<USoundWave> StoneSound;
	UPROPERTY() TObjectPtr<USoundWave> WoodSound;
	UPROPERTY() TObjectPtr<USoundWave> PullWoodSound;
	TWeakObjectPtr<UAudioComponent> SlideVoice;
	bool bWasDrawing = true;

	FFellHarness Rig;
	FFellCastHand CastHand;
	FFellScabbard Scabbard;
	FBladeFilm Blood;
	ECut Cut = ECut::None;
	ECut Queued = ECut::None;
	ECut LastImpact = ECut::None;
	ECut LastCut = ECut::None;
	EDrive Power = EDrive::Neutral;
	EDrive QueuedPower = EDrive::Neutral;
	bool LastPack = false;
	UPROPERTY() TObjectPtr<UMaterialInterface> Bark;
	UPROPERTY() TObjectPtr<UMaterialInterface> Stone;
	UPROPERTY() TObjectPtr<UMaterialInterface> Earth;
	TArray<TWeakObjectPtr<class UDecalComponent>> Marks;
	int32 NextMark = 0;
	bool bDrawn = true;
	bool bHasWeapon = true;
	bool bGuard = false;
	bool bSnap = true;
	bool bSwingSound = false;
	bool bWinding = false;
	bool bCharged = false;
	double LoadTime = 0.;
	bool bGrazed = false;
	bool bShedLeaves = false;
	bool bLinked = false;
	bool bFromInspection = false;
#if !UE_BUILD_SHIPPING
	double EdgeErrorDegrees = -1.;
#endif
	FFellDigits Tension[2];
	double Squeeze[2] = {};

	struct FCutContact
	{
		TWeakObjectPtr<AFellWight> Victim;
		FName Bone;
		FVector LocalPoint, Direction;
		bool bBleeding = false;
	} CutContact;
	bool bSecondSwing = false;
	double Draw = 1;
	double Guard = 0;
	double ParryLeft = 0.;
	double Elapsed = 0;
	double Time = 0;
	double Twist = 0;
	double Kick = 0;
	double Recoil = 0;
	double Wall = 0;
	FVector LookPastGrip = FVector::ZeroVector;
	FTransform Grip;
	FTransform PreviousFrame;
	FTransform GuardStartGrip = FTransform::Identity;
	double GuardStartWeight = 0.;
	double PalmTurn = 0.;
	FVector2D CuffTurn = FVector2D::ZeroVector;
	double CounterWindow = 0;
	struct FBladeContact
	{
		bool Wood = false;
		bool Pulling = false;
		bool Released = false;
		double Age = 0;
		double Depth = 0;
		double Strength = 0;
		double Duration = 0;
		double BodyYaw = 0;
		FTransform Entry;
		FVector Strike, Normal, Point;
		TWeakObjectPtr<AFellWight> Victim;
	} Bind;
	FVector Travel = FVector::ZeroVector;
	FVector Spin = FVector::ZeroVector;

	struct FExecution
	{
		TWeakObjectPtr<AFellWight> Target;
		double Seconds = -1;
		double Penetration = 0.;
		FRotator EntryLook = FRotator::ZeroRotator;
		FTransform EntryGrip = FTransform::Identity;
		double Yaw = 0;
		FVector Focus = FVector::ZeroVector;
		FVector Mark = FVector::ZeroVector;
		FVector Head = FVector::ZeroVector;
		FVector Cheek = FVector::ZeroVector;
		FVector Slide = FVector::ZeroVector;
	} Finish;
};
