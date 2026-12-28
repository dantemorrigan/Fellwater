#pragma once

#include "CoreMinimal.h"

class UPoseableMeshComponent;
class USkeletalMesh;
enum class EWightSurface : uint8;

/** LOD 0 geometry. Each page stores conservative bounds in its contributing
 * bones' frames, so only vertices close to a cut need CPU skinning. */
class FWightSkin
{
public:
	bool Bind(const USkeletalMesh& Asset);
	void Invalidate() { ++Pose; }
	bool Sweep(UPoseableMeshComponent& Body, bool bIntercept, const FVector& PrevBase, const FVector& PrevTip,
		const FVector& NextBase, const FVector& NextTip, FHitResult& Hit);

private:
	struct FWeight
	{
		FVector3f Local;
		float Value;
		int32 Bone;
	};
	struct FVertex
	{
		int32 First, Count, Main;
		uint32 Updated = 0;
		FVector3f Position;
	};
	struct FFace
	{
		uint32 A, B, C, Index;
		EWightSurface Surface;
	};
	struct FBound
	{
		int32 Bone;
		FBox3f Local{ForceInit};
	};
	struct FPage
	{
		int32 Start = 0, End = 0;
		TArray<FBound, TInlineAllocator<2>> Bounds;
		FBox3f World{ForceInit};
	};
	FVector3f Skin(uint32 Index);
	TArray<FVertex> Vertices;
	TArray<FWeight> Weights;
	TArray<FFace> Faces;
	TArray<FPage> Pages;
	TArray<FMatrix44f> Bones;
	uint32 Pose = 1, Updated = 0;
};
