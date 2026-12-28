#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class FFellHarness;
class UPoseableMeshComponent;
class USplineMeshComponent;
class UStaticMeshComponent;

// The scabbard follows the belt. Until the point clears, the weapon is
// constrained to its bore. Stowing traverses the same path backwards.
class FFellScabbard
{
public:
	static constexpr double Duration = 1.48;
	void Equip(AFellwaterWalker& Owner, const TArray<FTransform>& OpenPose);
	static void Guide(FTransform& Goal, double& Turn, double Draw, const FTransform& Base, double Phase, double Gait);
	void Pose(const FFellHarness& Rig, const FTransform& Base, double Phase, double Gait, double Draw,
		FTransform& Strong, FTransform& Weak, bool bCasting);
	void FitHangers(const FTransform& Base, const FTransform& Waist);
	bool Articulated(double Draw) const;

private:
	friend class FFellStory;
	friend class UFellSword;
	TWeakObjectPtr<UStaticMeshComponent> Sheath;
	TWeakObjectPtr<UStaticMeshComponent> Belt;
	TWeakObjectPtr<USplineMeshComponent> Straps[2];
	TWeakObjectPtr<UPoseableMeshComponent> Hands[2];
	TArray<FTransform> Open;
};
