#pragma once

#include "CoreMinimal.h"
#include "FellRoadCanopy.h"

class AFellwaterWalker;
class APlayerController;
class UAudioComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
struct FMinimalViewInfo;

UMaterialInterface* FellDriveMaterial();

class FFellSedan
{
public:
	explicit FFellSedan(AFellwaterWalker& Owner);
	bool Tick(APlayerController& Pad, float Dt, FText& Hint);
	void Camera(FMinimalViewInfo& View) const;
	void OnFoot(float Dt,float LightPower);
	void AnimateGrips(float Draw,float Take) const;
	TSharedPtr<class FFellWalkerBody> Traveler;
#if !UE_BUILD_SHIPPING
	float PassingTime() const { return float(Passing); }
	void ReviewStation(double Time);
	double ReviewClock() const { return Clock; }
	FIntVector ReviewCaptures() const
	{
		FIntVector Count = FIntVector::ZeroValue;
		for (int32 I=0; I<Mirrors.Num() && I<3; ++I) { Count[I] = Mirrors[I].Captures; }
		return Count;
	}
	void ReviewLook(double Yaw, double Tilt = 0.) { LookYaw = Yaw; LookPitch = Tilt; }
#endif
	float PromptAlpha() const { return HintAlpha; }
	float AnimationTime() const { return ExitTime; }
	double DriveTime() const { return Clock; }
	double UntilStag() const { return Passing - Clock; }
	float ExitFade() const;
	bool Parked() const { return Clock >= 90. && !bLeaving; }
	UProceduralMeshComponent* Find(FName Name) const;
	FTransform Pose(FName Name, float Time) const;

private:
	struct FPart
	{
		TWeakObjectPtr<UProceduralMeshComponent> Mesh;
		TArray<FTransform> Samples;
		bool bSteered = false;
		bool bSleeve = false;
	};
	struct FSpring
	{
		double Position = 0., Velocity = 0.;
		void Follow(double Target, double Frequency, double Damping, double Dt, double MaxRate = DBL_MAX);
	};
	struct FMirror
	{
		TWeakObjectPtr<UProceduralMeshComponent> Surface;
		TWeakObjectPtr<class USceneCaptureComponent2D> Rear;
		FVector Normal, LastAim = FVector::ZeroVector;
		float Age = 0.f, VisibleTime = 0.f, Gap = 0.f, LongestGap = 0.f;
		int32 Captures = 0;
		bool bInView = false;
	};

	bool LoadCar();
	void FitMirrors();
	void SplitPedal(struct FProcMeshSection& Trim, int32 Index, UMaterialInterface* Finish);
	FVector UpdatePedals();
	void Reflect(FVector Viewer, FRotator Rotation, float Field, float Dt);
	double StationAt(double Along) const;
	FVector RoadPoint(double Station, double Offset) const;
	void Advance(double Dt, double Steer);
	void Present();
	void FollowSeat(APlayerController& Pad);
	void Disembark(APlayerController& Pad);

	AFellwaterWalker& Driver;
	TMap<FName,FPart> Parts;
	TWeakObjectPtr<UProceduralMeshComponent> Pedals[2];
	double BrakeReach = 0.;
	TSharedPtr<class FFellDriverHands> Hands;
	TSharedPtr<class FFellRoadAir> Air;
	TArray<FVector3f> Road;
	TArray<double> Arc;
	double StartArc = 0., Travelled = 0., Passing = 0.;
	TArray<FMirror> Mirrors;
	TWeakObjectPtr<class UStaticMeshComponent> RoadSurface;
	FFellTyreTracks TyreTracks;
	TWeakObjectPtr<class UExponentialHeightFogComponent> Mist;
	int32 MirrorUpdates = 0, RoadContacts = 0, DriveFrames = 0;
	double StartTime = 0., MaxRelief = 0.;
	double InnerTrack = DBL_MAX, OuterTrack = 0.;
	TWeakObjectPtr<UAudioComponent> Engine;
	TWeakObjectPtr<class UPointLightComponent> Dash;
	TWeakObjectPtr<class USpotLightComponent> Lamps[2];
	FTransform Body, Eye;
	FVector Feet[4];
	FSpring Correction, Lane, Heave, Pitch, Roll, Helm, HeadPitch, HeadRoll;
	double MotorPhase = 0.;
	double Clock = 0., Speed = 0., Distance = 0., WheelAngle = 0.;
	double LookYaw = 0., LookPitch = 0.;
	TOptional<FVector> Stag;
	double Glance = 0., Forewarning = 0., Attention = 1.;
	float ExitTime = 0.f, OutsideTime = 0.f, HintAlpha = 0.f, BrakePressure = 0.f, DeviceTime = 0.f, ParkTime = 0.f;
	bool bReferenceMirrors = false;
	bool bLoaded = false, bLeaving = false, bStarted = false;
};
