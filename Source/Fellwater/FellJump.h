#pragma once

#include "CoreMinimal.h"

// Relative to a standing ankle in the body frame. The step clock stops
// at takeoff, so the same foot leads until the character lands.
struct FFellJump
{
	FVector Offset;
	double Pitch;

	static FFellJump Boot(int32 Side, double Steps, const FVector& Travel, bool Falling)
	{
		const double Sign = Side == 0 ? 1. : -1.;
		const double Lead = .5 + .5 * Sign * FMath::Clamp(2. * FMath::Cos(UE_DOUBLE_PI * Steps), -1., 1.);
		const double Up = Falling ? Travel.Z : -370.;
		const double Tuck = 1. - FMath::SmoothStep(0., 360., FMath::Abs(Up));
		const double Extend = FMath::SmoothStep(22., 327., -Up);
		const double Forward = FMath::Clamp(Travel.X / 300., -1., 1.);
		const double Across = FMath::Clamp(Travel.Y / 300., -1., 1.);

		// Tuck one knee under the chest. The trailing boot points down on
		// ascent, then swings under the hip as the other heel reaches for ground.
		const double Split = FMath::Lerp(-1., 1., Lead) * (9. + 5. * Tuck - 5. * Extend);
		const double Lift = (1. - Extend) * (7. + 3. * Lead) + Tuck * (10. + 4. * Lead);
		const double Toe = FMath::Lerp(-24. - 6. * Tuck, -16. + 11. * Tuck, Lead);
		return {FVector(Forward * Split, .30 * Across * Split, Lift), Toe * (1. - Extend)};
	}
};
