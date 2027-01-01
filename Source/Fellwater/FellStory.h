#pragma once

#include "CoreMinimal.h"
#include "FellSword.h"

class FFellStorm;
class FFellCubeAudio;
class FFellChapel;
class FFellFinale;
class AFellCombatHUD;

class FFellStory
{
public:
	explicit FFellStory(AFellwaterWalker& Owner);
	FSwordInput Tick(APlayerController& Pad, float Dt);
	void Camera(FMinimalViewInfo& View) const;
	void GuidePickup(FTransform& Grip) const;
	void AlignBody(FTransform& Base) const;
	void Pose(const FTransform& Base, FTransform& Right, FTransform& Left);
	bool Draw(AFellCombatHUD& Hud, int32 Width, int32 Height) const;
	void Travel(FName Destination);
	bool IsTravelling() const { return bTravel; }
	void LoadingDrawn();
	bool Ended() const { return End >= 0; }
	bool CanMove() const;
	void CancelHeldInput();
	bool InCar() const { return Sedan && !Forest; }
	float PromptHeight() const { return Sedan ? .93f : .865f; }
	float ReservedPromptHeight() const { return InCar() || !Hint.IsEmpty() ? PromptHeight() : 0.f; }

private:
	friend class UFellDialogue;
	void Valley(APlayerController& Pad, float Dt, bool Use);
	void Moonfall(APlayerController& Pad, float Dt, bool Use, FSwordInput& Input);
	bool Near(FVector Point, double Reach) const;
	void Focus(FVector Point, double Alpha);
	void Stop();
	void Review(APlayerController& Pad, float Dt, bool& Use);
#if !UE_BUILD_SHIPPING
	friend struct FFellAuditRoute;
	bool ReviewRoute(APlayerController& Pad, float Dt);
	void ReviewNightTrail(APlayerController& Pad, float Dt, bool& Use);
	TSharedPtr<struct FNightTrailReview> NightTrail;
	void ReviewGreatHall(APlayerController& Pad, float Dt, bool& Use);
	bool ReviewVillage(APlayerController& Pad);
	int32 VillageFrame = 0;
#endif
	TSharedPtr<struct FFellBayReview> BayReview;
	FKey Release;
	TSet<FName> Frames;
	TSharedPtr<struct FFellMeadowReview> MeadowReview;

	AFellwaterWalker& Knight;
	TSharedPtr<class FFellSedan> Sedan;
	TSharedPtr<class FFellForest> Forest, Trail;
	TSharedPtr<class FFellEpilogue> Epilogue;
	TSharedPtr<FFellStorm> Storm;
	TSharedPtr<FFellCubeAudio> CubeAudio;
	TWeakObjectPtr<UStaticMeshComponent> Veil;
	TWeakObjectPtr<class UMaterialInstanceDynamic> EdgeMist, Gloom;
	void UpdateMist();
	TSharedPtr<FFellChapel> House;
	TSharedPtr<FFellFinale> Finale;
	FText Hint;
	FRotator Spin = FRotator(-15,115,0);
	FRotator Entry;
	FVector Start;
	float Age = 0, Weather = -1, Inspect = -1, Burn = -1;
	float FieldSeconds = 0.f;
	float StarHold = 0;
	float Steel = -1, Flame = -1, End = -1;
	bool bLearnedFire = false;
	bool bDoorOpened = false, bWasPushing = false;
	double Execution = -1;
	bool bDoorShot = false;
	FName NextLevel;
	uint64 FirstLoadingFrame = MAX_uint64;
	bool bScene = false, bTravel = false, bReview = false;
	int32 Step = 0;
	float Wait = 0;
};
