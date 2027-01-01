#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class APlayerController;
class FFellCastHand;
class FFellChapel;
class FFellCubeAudio;
class UPoseableMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class UStaticMeshComponent;
class UWorld;
struct FMinimalViewInfo;
struct FSwordInput;

float FellMirrorInput(APlayerController& Pad, float Dt, FRotator& Spin, bool& PadInput);
UMaterialInstanceDynamic* FellCloudBank(UWorld* World, FVector Center);

class FFellEpilogue
{
public:
	static void PrepareHearth(UWorld& World);
	explicit FFellEpilogue(AFellwaterWalker& Owner, FFellChapel* Chapel = nullptr);
	void Tick(APlayerController& Pad, float Dt, bool Use, FSwordInput& Input, FText& Hint);
	void Camera(FMinimalViewInfo& View) const;
	void Pose(FTransform& Left, UPoseableMeshComponent& Off, const FFellCastHand& Hands,
		FTransform& Right, UPoseableMeshComponent& Main) const;
	bool Locked() const { return OutsideTime >= 0.f; }
	bool GateOpen() const { return bGateOpen; }
	float Fade() const;
	double GateLean() const;
	void AlignBody(FTransform& Base) const;

#if !UE_BUILD_SHIPPING
	static FVector GateApproach();
	bool WalkToGate(APlayerController& Pad, float Dt);
	float InspectTime() const { return Inspect; }
	float BurnTime() const { return Burn; }
	float OpeningTime() const { return Opening; }
	float GateReach() const { return Reach; }
	const FTransform& GateContact(bool bLeft) const { return Contacts[bLeft ? 0 : 1]; }
	void AlignStar() { Spin = FRotator::ZeroRotator; }
#endif

private:
#if !UE_BUILD_SHIPPING
	FVector2D ReviewStride = FVector2D::ZeroVector;
	double LastStation = -1.;
	float RouteTime = 0, Stalled = 0;
#endif
	void Lock(FSwordInput& Input);
	void PrepareMirror();
	void Lift(APlayerController& Pad, float Dt, FText& Hint);
	void SetMirror(const FMinimalViewInfo& View);
	static void InstallGate(UWorld& World);
	void PrepareGate();
	void Approach(APlayerController& Pad, float Dt, FSwordInput& Input, FText& Hint);
	void Open(float Dt, float Effort);
	void Sound(const TCHAR* Path, float Level, float Pitch) const;

	AFellwaterWalker& Knight;
	FFellChapel* House;
	FRotator Entry = FRotator::ZeroRotator;
	TWeakObjectPtr<UStaticMeshComponent> Cube, Veil;
	TWeakObjectPtr<UMaterialInstanceDynamic> Surface, Clouds, Edge;
	TWeakObjectPtr<UPointLightComponent> Bounce;
	TSharedPtr<FFellCubeAudio> Resonance;
	FRotator Spin = FRotator(-13,102,0);
	float OutsideTime = -1, Inspect = -1, Burn = -1, Hold = 0;
	bool bTravelling = false;

	TWeakObjectPtr<UProceduralMeshComponent> Leaves[2];
	TArray<FTransform> CottageDoors;
	int32 Cottage = INDEX_NONE;
	FTransform Contacts[2];
	float Opening = -1.f, Reach = 0.f;
	double PalmOffset = 0.;
	bool bBracing = false, bGateOpen = false;
};
