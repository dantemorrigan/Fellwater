#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;
class UTexture2D;
class UWorld;

// Highway.bin and the original grid describe the foundation. The wearing
// course rolls into the gravel outside the white line. Units are cm.
inline double FellRoadLift(double Offset)
{
	return 7. * (1. - FMath::SmoothStep(375., 415., FMath::Abs(Offset)));
}

// The road material reads one tyre pair per half metre of the drive.
// The shader interpolates the two paths across the paved edge and gravel.
struct FFellTyreTracks
{
	void Prepare(UStaticMeshComponent& Road);
	void Record(double Station, double Left, double Right);

private:
	TWeakObjectPtr<UTexture2D> Strip;
	int32 LastIndex = INDEX_NONE;
	FVector2D LastOffsets = FVector2D::ZeroVector;
};

void FellRoadCanopy(UWorld& World, TConstArrayView<FVector3f> Road, UStaticMeshComponent* Surface);
