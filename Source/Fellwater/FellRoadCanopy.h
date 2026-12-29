#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;
class UWorld;

void FellRoadCanopy(UWorld& World, TConstArrayView<FVector3f> Road, UStaticMeshComponent* Surface);
