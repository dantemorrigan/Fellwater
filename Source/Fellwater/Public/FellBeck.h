#pragma once

#include "CoreMinimal.h"

// The water strip follows the original survey. Shape the channel underneath
// it and move the shingle with the banks. Dimensions are in metres.
namespace FellBeck
{
	inline double WaterLevel(double X)
	{
		return -0.009 * X - 0.017 * FMath::Sin(0.4 * X);
	}

	// Tools/crater.py joins the flat pool and the flowing beck under the
	// raised lip. At this divide the ground clears both surfaces all around.
	constexpr double ImpactX = 23.;
	constexpr double ImpactY = 7.56;
	constexpr double PoolLevel = -.312;
	inline bool InImpactPool(double X, double Y)
	{
		const double DX = X - ImpactX;
		const double DY = Y - ImpactY;
		return FMath::Square(.93*DX + .039*DY) + FMath::Square(1.06*DY) < FMath::Square(1.07);
	}

	inline double SurveyY(double X)
	{
		static const FVector2D P[] = {
			{-550,27}, {-165,33}, {-73,19}, {-39,8}, {-26,7}, {-9,11}, {2,7.6}, {7,7.3},
			{12,9.15}, {16,9.6}, {23,7.6}, {30,8.8}, {43,15}, {59,14}, {77,20}, {91,34},
			{127,29}, {165,56}, {260,60}, {530,93}
		};
		constexpr int32 Last = UE_ARRAY_COUNT(P)-1;
		int32 I = 0;
		while (I < Last-1 && X > P[I+1].X) { ++I; }
		const auto& A = P[FMath::Max(0,I-1)];
		const auto& B = P[I];
		const auto& C = P[I+1];
		const auto& D = P[FMath::Min(Last,I+2)];
		const double Span = C.X-B.X;
		return FMath::CubicInterp(B.Y, Span*(C.Y-A.Y)/(C.X-A.X), C.Y, Span*(D.Y-B.Y)/(D.X-B.X),
			FMath::Clamp((X-B.X)/Span,0.,1.));
	}

	struct FSection
	{
		double Centre;
		double Radius;
		double Bend;
		double SurveyRadius;

		explicit FSection(double X)
		{
			SurveyRadius = 1.68 + .24*FMath::Cos(.51*X) + .22*FMath::Sin(.83*X) + .083*FMath::Sin(2.7*X);
			// Keep the rocky ford, the impact pool and both ends of the water mesh intact.
			const double Weight = FMath::SmoothStep(11.,21.,FMath::Abs(X-13.)) *
				FMath::SmoothStep(-298.,-284.,X) * (1.-FMath::SmoothStep(402.,418.,X));
			Bend = Weight * (1.01*FMath::Sin(.218*X+.6) + .46*FMath::Cos(.389*X-.8) + .16*FMath::Sin(.706*X));
			const double Pool = .57*FMath::Cos(.161*X+.4) - .27*FMath::Sin(.42*X);
			Radius = FMath::Clamp(SurveyRadius+Weight*Pool, .99, 2.86-FMath::Abs(Bend));
			Centre = SurveyY(X)+Bend;
		}

		double MoveBank(double Y) const
		{
			const double Side = Y-Centre+Bend;
			const double Offset = Bend + (Radius-SurveyRadius)*FMath::Clamp(Side/SurveyRadius,-1.,1.);
			return Y + Offset*(1.-FMath::SmoothStep(2.25,7.8,FMath::Abs(Side)));
		}
	};
}
