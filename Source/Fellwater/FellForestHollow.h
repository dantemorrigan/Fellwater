#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSequence.h"
#include "UObject/StrongObjectPtr.h"

class UPoseableMeshComponent;

// A non-combat performance using the Hollow's existing skeleton and clips.
class FFellForestHollow
{
public:
	bool Create(AActor& Owner, FVector Entry);
	void Pose(FVector Feet, FVector Eye, float Clock, float Weight, float Offer, float Take = -1.f);
	FVector Face() const { return Base.TransformPosition(Joints[Head].GetLocation()); }
	FVector OnPalm() const;
	static FVector ExchangeSlide(float Take);
	FVector Foot(FName Joint) const;
	float Cycle() const { return float(.18 + Distance/113.8); }
	const FTransform& Transform() const { return Base; }

private:
	void RaiseHand(double Lift, double EyeHeight, float Take);
	TWeakObjectPtr<UPoseableMeshComponent> Mesh;
	TStrongObjectPtr<UAnimSequence> Idle, Stalk;
	TArray<FTransform> Bind, Joints;
	FTransform Base;
	FVector PalmOffset, KnuckleAxis, TipsAxis, ThumbAxis;
	FQuat OpenHand;
	double Distance = 0.;
	int32 Head, Arm, Elbow, Hand, Knuckle, Tips, Thumb;
};
