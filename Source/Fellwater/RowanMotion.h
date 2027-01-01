#pragma once

#include "CoreMinimal.h"
#include "RowanFace.h"

class UPoseableMeshComponent;
struct FReferenceSkeleton;

// Rowan.bin, then HearthFolk.bin, then the carrier's fitted release pose.
enum class ERowanMove : uint8 { Idle, Walk, Run, Flinch, Fall, Speak, Wary, Relieved, Vigil, Cradle, Portage, SetDown, Count };

class FRowanMotion
{
public:
	bool Initialize(UPoseableMeshComponent& Body, ERowanMove First = ERowanMove::Idle);
	void FitStandingBoots(double LeftHeight, double RightHeight);
	void BeginLine(FName Line);
	void LookAt(const FVector& WorldPoint) { Face.LookAt(WorldPoint); }
	void Pose(ERowanMove Move, float Seconds, float Dt);
	FVector Eyes() const;

private:
	bool ReadActions(const FReferenceSkeleton& Skeleton, const TArray<FTransform>& Rest, const FTransform& MeshToFeet, bool Work);
	TWeakObjectPtr<UPoseableMeshComponent> Mesh;
	TArray<FTransform> Clips[int32(ERowanMove::Count)];
	TArray<FTransform> Transition;
	ERowanMove Playing = ERowanMove::Count;
	float BlendTime = 0.f, Fade = .16f;
	int32 Head = INDEX_NONE;
	int32 Jaw = INDEX_NONE;
	FRowanFace Face;
	bool Expressive = false;
	FVector EyeOffset = FVector::ZeroVector;
};
