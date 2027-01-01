#pragma once

#include "CoreTypes.h"
#include "Templates/SharedPointer.h"

class ISceneViewExtension;
class UWorld;

namespace FellCalibration
{
	FELLCALIBRATION_API bool SupportsSDR();
	FELLCALIBRATION_API TSharedPtr<ISceneViewExtension> Create(UWorld& World, int32 Black, int32 White, int32 Gamma);
}
