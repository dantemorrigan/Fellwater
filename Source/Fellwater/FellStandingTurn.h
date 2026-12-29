#pragma once

#include "CoreMinimal.h"

// Shared by the traveler and the sheathed knight. A stance is two world
// bearings around the capsule. Only the swinging boot changes its bearing.
struct FFellStandingTurn
{
	struct FBoot
	{
		double Bearing = 0., Yaw = 0., Lift = 0., Pitch = 0.;
	};
	FBoot Boots[2]; // right, left
	int32 Swing = INDEX_NONE;
	bool bActive = false;

	int32 Update(double Dt, double Yaw, bool Standing)
	{
		if (!Standing || !bActive)
		{
			for (FBoot& Boot : Boots) { Boot = {Yaw,0.,0.,0.}; }
			Swing = INDEX_NONE;
			bActive = Standing;
			return INDEX_NONE;
		}
		if (Swing == INDEX_NONE)
		{
			const double Right = FMath::FindDeltaAngleDegrees(Boots[0].Bearing,Yaw);
			const double Left = FMath::FindDeltaAngleDegrees(Boots[1].Bearing,Yaw);
			if (FMath::Max(FMath::Abs(Right),FMath::Abs(Left)) >= 13.)
			{
				// Open in the direction of the turn, then bring the trailing
				// foot around. Limit the split between feet, never the anchor.
				Swing = FMath::Abs(Right-Left) < 3. ? (Right > 0. ? 0 : 1)
					: (FMath::Abs(Right) > FMath::Abs(Left) ? 0 : 1);
				Start = Boots[Swing].Bearing;
				Phase = 0.;
			}
		}
		int32 Landed = INDEX_NONE;
		if (Swing != INDEX_NONE)
		{
			FBoot& Foot = Boots[Swing];
			const double Support = Boots[1-Swing].Bearing;
			const double Urgency = FMath::SmoothStep(17.,72.,FMath::Abs(FMath::FindDeltaAngleDegrees(Start,Yaw)));
			if (Phase < .66)
			{
				const double Reach = FMath::Clamp(FMath::FindDeltaAngleDegrees(Support,Yaw),-40.,40.);
				Arc = FMath::FindDeltaAngleDegrees(Start,Support+Reach);
			}
			Phase = FMath::Min(1.,Phase+Dt*(4.6+3.2*Urgency));
			Foot.Bearing = FRotator::NormalizeAxis(Start+Arc*FMath::SmoothStep(.09,.91,Phase));
			Foot.Lift = (4.1+1.8*Urgency)*FMath::Square(FMath::Sin(UE_DOUBLE_PI*Phase));
			Foot.Pitch = -1.7*Foot.Lift*FMath::Cos(UE_DOUBLE_PI*Phase);
			if (Phase >= 1.)
			{
				Landed = Swing;
				Swing = INDEX_NONE;
			}
		}
		for (FBoot& Boot : Boots) { Boot.Yaw = FMath::FindDeltaAngleDegrees(Yaw,Boot.Bearing); }
		return Landed;
	}

private:
	double Start = 0., Arc = 0., Phase = 0.;
};
