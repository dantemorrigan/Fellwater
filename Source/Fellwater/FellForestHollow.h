#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "UObject/StrongObjectPtr.h"

class UPoseableMeshComponent;
class UStaticMeshComponent;

// A non-combat performance using the Hollow's existing skeleton and clips.
class FFellForestHollow
{
public:
	// Seconds on the shared hand animation, before the story time remap.
	static constexpr float ContactTime = .70f;
	bool Create(AActor& Owner, FVector Entry, FVector StartHeading, UStaticMeshComponent* Ground);
	void SetWalkLength(double Length);
	void Pose(FVector Feet, FVector Eye, double PathDistance, float Clock, float Weight, float Offer, float Take = -1.f);
	FVector Face() const { return Base.TransformPosition(Joints[Head].GetLocation()); }
	FVector OnPalm() const;
	FQuat CubeOrientation() const;
	FVector Foot(FName Joint) const;
	float Cycle() const { return float(.25 + Distance/Stride); }
	const FTransform& Transform() const { return Base; }

private:
	struct FSupport
	{
		int32 Upper, Hinge, End, Pad;
		double Strike;
		FVector Sole, Anchor, Goal, First;
		FQuat PlantRotation, Rotation;
		bool bAnchored = false, bLoaded = false;
		double Drift = 0., Error = 0.;
		int32 Contacts = 0, MeasuredContact = 0, Samples = 0;
	};
	void PlantFeet(float DeltaTime);
	void MeasureFooting();
	void BendLimb(int32 Upper, int32 Hinge, int32 End, FVector Target, FVector Pole);
	void RaiseHand(double Lift, float Take);
	FSupport Legs[4];
	TWeakObjectPtr<UStaticMeshComponent> Terrain;
	TWeakObjectPtr<UPoseableMeshComponent> Mesh;
	TStrongObjectPtr<UAnimSequence> Idle, Stalk;
	TArray<FTransform> Bind, Joints;
	FTransform Base;
	FVector PalmOffset, KnuckleAxis, TipsAxis, ThumbAxis;
	FQuat OpenHand;
	double Distance = 0., Stride = 113.8, RootHeight = 0.;
	TOptional<double> PalmHeight;
	float LastClock = -1.f;
	int32 Misses = 0;
	bool bReported = false;
	int32 Head, Arm, Elbow, Hand, Knuckle, Tips, Thumb;
};
