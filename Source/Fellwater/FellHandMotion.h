#pragma once

#include "CoreMinimal.h"

// Local offsets in centimetres. Sample at the object's pivot when both hands
// carry its weight. The elbow solver follows the displaced cuffs.
namespace FellHandMotion
{
	inline FTransform Sway(double Seconds, double Amount)
	{
		const double Phase = 1.69*Seconds + .13*FMath::Sin(.79*Seconds);
		const double Breath = FMath::Sin(Phase) + .11*FMath::Sin(2.*Phase-.5);
		const double Shift = FMath::Sin(1.23*Seconds+.61);
		const double Settle = FMath::Sin(3.62*Seconds-.37);
		const FVector Offset(.31*FMath::Sin(Phase-.74),.49*Shift+.08*Settle,.72*Breath+.09*Settle);
		const FRotator Turn(.82*FMath::Sin(Phase-.39),.64*Shift,1.17*FMath::Sin(Phase-.86)+.19*Settle);
		return FTransform(Turn*Amount,Offset*Amount);
	}

	inline void Relax(FVector4& Angles, int32 Digit, double Seconds, double Weight)
	{
		const double Flex = Weight*FMath::Sin(2.14*Seconds-.43*Digit);
		Angles.X += .6*Flex;
		Angles.Y += (Digit == 4 ? -.75 : 1.45)*Flex;
		Angles.Z += .8*Flex;
		Angles.W += Weight*.42*FMath::Sin(1.53*Seconds+.69*Digit);
	}
}
