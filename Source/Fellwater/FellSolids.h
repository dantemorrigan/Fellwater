#pragma once

#include "CoreMinimal.h"

class UWorld;

namespace FellSolids
{
	void Apply(UWorld& World);
#if !UE_BUILD_SHIPPING
	void Review(UWorld& World);
#endif
}
