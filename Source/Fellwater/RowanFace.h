#pragma once

#include "CoreMinimal.h"

class UPoseableMeshComponent;
enum class ERowanMove : uint8;

class FRowanFace
{
public:
	void Initialize(UPoseableMeshComponent& Body, const TArray<FTransform>& Rest, int32 HeadBone);
	void BeginLine(FName Name) { Line = Name; }
	void LookAt(const FVector& WorldPoint) { Focus = WorldPoint; }
	float Perform(UPoseableMeshComponent& Body, ERowanMove Move, float Seconds, float Dt);

private:
	enum EShape
	{
		BlinkL, BlinkR, BrowUpL, BrowUpR, BrowKnit, CheekL, CheekR, Frown, WideEyes, Squint,
		LipSeal, LipWide, LipRound, LipPurse, LipBite, LipOpen, LipTongue, ShapeCount
	};
	struct FSpeech
	{
		TArray<uint8> Levels;
		TArray<TCHAR> Cues;
	};
	struct FEye
	{
		int32 Bone = INDEX_NONE;
		FQuat Bind = FQuat::Identity;
		FVector Pivot = FVector::ZeroVector;
		FRotator Gaze = FRotator::ZeroRotator;
	};
	void Aim(UPoseableMeshComponent& Body, ERowanMove Move, float Dt);
	float Articulate(float Seconds, float& Energy);

	TMap<FName, FSpeech> Speech;
	FName Line;
	int32 Target[ShapeCount];
	float Weight[ShapeCount] = {};
	int32 Head = INDEX_NONE;
	FQuat HeadBind = FQuat::Identity;
	FEye Eyes[2];
	TOptional<FVector> Focus;
	FRandomStream Timing{4731};
	float Time = 0.f, NextBlink = 2.68f, NextGlance = .76f;
	FRotator Glance = FRotator::ZeroRotator;
};
