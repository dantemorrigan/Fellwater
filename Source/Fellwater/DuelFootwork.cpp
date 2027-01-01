#include "FellHarness.h"

double FFellHarness::DuelCadence(double Pace, double Lateral)
{
	// Footfalls per second. Cross a short distance with a shuffle rather
	// than slowing one long step to a crawl. A sideways step is shorter.
	const double Walk = FMath::SmoothStep(0., 150., Pace);
	const double Run = FMath::SmoothStep(145., 270., Pace);
	const double Forward = 1.81 + .66*Walk + 1.05*Run;
	const double SideStep = 2.36 + .81*FMath::SmoothStep(15.,75.,Pace);
	return FMath::SmoothStep(2., 24., Pace) * FMath::Lerp(Forward, FMath::Max(Forward, SideStep), Lateral);
}

void FFellHarness::UpdateDuelFeet(double Dt, const FTransform& Base, const FVector& Velocity,
	double Steps, double Walk, double Run, bool bWarp)
{
	auto& Step = Feet;
	const double Yaw = Base.Rotator().Yaw;
	const double Pace = Velocity.Size2D();
	const FVector Local = Base.InverseTransformVectorNoScale(Velocity.GetSafeNormal2D());
	const double Sideways = FMath::Abs(Local.Y);
	const double Cadence = FMath::Max(1.8, DuelCadence(Pace, Sideways));
	const bool bMoving = Pace > 13.;
	const double Advance = FMath::Max(0., Steps - Step.Clock);
	const double Follow = 1. - FMath::Exp(-21.*Dt);
	const FVector Pivot = Rest[Hips].GetLocation();
	const FVector Centre = Base.TransformPosition(FVector(Pivot.X, Pivot.Y, 0));
	const auto Mark = [&](int32 Foot, double Bearing)
	{
		// Keep the soles on two narrow tracks under the hip sockets. Side
		// travel is paid for with shorter steps instead of a wider stance.
		const double Sign = Foot ? -1. : 1.;
		const double Width = 12.7 - 2.6*Walk;
		const double Lead = -Sign*(7. - 6.*Walk) + (Foot ? -31. : 21.)*RiseCrouch;
		return FRotator(0, Bearing, 0).RotateVector(FVector(10.+Lead, Sign*Width, 0));
	};
	// The bind pose already splays the toes 16 degrees each way.
	const auto ShoeYaw = [Walk](int32 I) { return (I ? 1. : -1.)*(7. + 4.*Walk); };
	Step.Landed = INDEX_NONE;
	for (auto& Side : Sides) { Side.TurnLift = Side.TurnPitch = 0.; }
	const double Delta = FMath::FindDeltaAngleDegrees(LastYaw, Yaw);
	LastYaw = Yaw;
	Step.Clock = Steps;
	// The first frame after the fall can have a completely new origin.
	// Establish both recovery contacts while the physics pose still owns it.
	if (bWarp || !Step.bReady || Dt <= 0. || RiseCrouch >= .999)
	{
		Step = {};
		Step.bReady = true;
		Step.Clock = Steps;
		for (int32 I = 0; I < 2; ++I)
		{
			Step.Boots[I] = { Centre + Mark(I, Yaw), Yaw + ShoeYaw(I) };
			Sides[I].TurnYaw = ShoeYaw(I);
		}
		return;
	}
	Step.Velocity = FMath::Lerp(Step.Velocity, Velocity.GetClampedToMaxSize2D(285.), Follow);
	Step.AngularSpeed = FMath::Lerp(Step.AngularSpeed, FMath::Clamp(Delta/Dt, -240., 240.), Follow);
	if (Step.Swing == INDEX_NONE && RiseCrouch < .36)
	{
		double Error[2];
		for (int32 I = 0; I < 2; ++I)
		{
			const double Twist = FMath::FindDeltaAngleDegrees(Step.Boots[I].Yaw, Yaw + ShoeYaw(I));
			Error[I] = FVector::Dist2D(Centre + Mark(I, Yaw), Step.Boots[I].Sole) + .39*FMath::Abs(Twist);
		}
		if (bMoving || FMath::Max(Error[0], Error[1]) > 12.)
		{
			int32 First = Error[1] > Error[0] ? 1 : 0;
			if (bMoving)
			{
				First = Sideways > .52 ? int32(Local.Y < 0.) : int32(Local.X > 0.);
				if (Step.Previous != INDEX_NONE) { First = 1 - Step.Previous; }
			}
			Step.bShortStep = Step.Previous == INDEX_NONE || !bMoving;
			Step.Swing = First;
			Step.From = Step.Boots[First];
			Step.Aim = Step.From;
		}
		else
		{
			Step.Previous = INDEX_NONE;
			Step.Phase = 0.;
		}
	}

	double Balance = 0., Lift = 0.;
	if (Step.Swing != INDEX_NONE)
	{
		const int32 I = Step.Swing;
		const double Sign = I ? -1. : 1.;
		auto& Foot = Step.Boots[I];
		const auto& Support = Step.Boots[1-I];
		// Speed up the foot exchange on a tight pivot. A slow circle should
		// never wind the supporting knee through a quarter turn.
		const double Spin = FMath::Abs(Step.AngularSpeed);
		const double Behind = FMath::Max(0., (Centre-Support.Sole).Dot(Velocity.GetSafeNormal2D()));
		const double Urgency = FMath::SmoothStep(22., 42., Behind);
		const double Rhythm = FMath::Max(Cadence, Spin/38.);
		const double Rate = bMoving ? Rhythm*(Step.bShortStep ? 1.7 : 1. + .6*Urgency)
			: 2.8 + Spin*.011;
		// Close a step even if the actor brakes or starts turning in place.
		// Preserve fractional overshoot to keep the footfalls on the gait clock.
		Step.Phase += bMoving ? FMath::Max(1.8*Dt, Advance)*(Rate/Cadence) : Dt*Rate;
		const double T = FMath::Min(1., Step.Phase);
		const double Flight = FMath::SmoothStep(.055, .945, T);
		const double Remaining = (1. - T)/Rate;
		const double Horizon = Remaining + (bMoving ? .46/Rhythm : .045);
		const double Bearing = Yaw + FMath::Clamp(Step.AngularSpeed*Horizon, -29., 29.);
		const FRotator Facing(0, Bearing, 0);
		// Predict the landing along the turning path, not along its tangent.
		// Catch the centre of mass early during a reversal or a hard brake.
		const FVector PaceNow = FMath::Lerp(Step.Velocity, Velocity, .44);
		const FRotator Bend(0, .5*Step.AngularSpeed*Remaining, 0);
		const FVector Drift = bMoving ? Bend.RotateVector(PaceNow)*Remaining : FVector::ZeroVector;
		const FVector Across = Facing.UnrotateVector(PaceNow);
		FVector Reach = Facing.UnrotateVector(Centre + Mark(I, Bearing) + Drift - Support.Sole);
		if (bMoving)
		{
			Reach.X += FMath::Clamp(Across.X*.46/Rhythm, -27., 34.);
			Reach.Y += FMath::Clamp(Across.Y*.42/Rhythm, -7., 7.);
		}
		const double Gap = 14. - 4.*FMath::SmoothStep(18.,45.,FMath::Abs(Reach.X));
		Reach.Y = Sign*FMath::Max(Sign*Reach.Y, Gap);
		const FVector Aim = Support.Sole + Facing.RotateVector(Reach);
		// Track a change of direction early, then commit the heel to one
		// contact patch before touchdown. The other boot never moves here.
		const double Track = (1. - FMath::SmoothStep(.69, .95, T)) * (1. - FMath::Exp(-38.*Dt));
		Step.Aim.Sole = FMath::Lerp(Step.Aim.Sole, Aim, Track);
		const double Point = Bearing + ShoeYaw(I) + FMath::Clamp(Across.Y*.15,-12.,12.);
		Step.Aim.Yaw += FMath::FindDeltaAngleDegrees(Step.Aim.Yaw, Point)*Track;
		Foot.Sole = FMath::Lerp(Step.From.Sole, Step.Aim.Sole, Flight);
		Foot.Yaw = Step.From.Yaw + FMath::FindDeltaAngleDegrees(Step.From.Yaw, Step.Aim.Yaw)*Flight;
		const double Arc = UE_DOUBLE_PI*T;
		Lift = FMath::Square(FMath::Sin(Arc));
		const FVector Travel = Facing.UnrotateVector(Step.Aim.Sole - Step.From.Sole);
		const double Forward = FMath::Clamp(Travel.X/61., -1., 1.);
		const double Height = 3.3 + 4.8*Walk + 7.8*Run;
		Foot.Sole += Facing.RotateVector(FVector(-5.*Run*Forward, Sign*.65, 0))*Lift;
		Sides[I].TurnLift = Height*Lift;
		Sides[I].TurnPitch = -Forward*(21.+21.*Run)*Lift*FMath::Cos(Arc);
		Balance = -Sign*FMath::Sin(Arc);
		if (T >= 1.)
		{
			Step.Landed = Step.Previous = I;
			Step.Swing = INDEX_NONE;
			Step.Phase = FMath::Min(.25, Step.Phase-1.);
		}
	}
	for (int32 I=0; I<2; ++I)
	{
		auto& Side = Sides[I];
		Side.TurnYaw = FMath::FindDeltaAngleDegrees(Yaw, Step.Boots[I].Yaw);
		// At the front of the stride the heel bears the load. At the back
		// the toe takes it. The same geometry rolls in reverse on retreat.
		const double Along = (Step.Boots[I].Sole-Centre).Dot(Base.GetUnitAxis(EAxis::X)) - 10.;
		const double Heel = 9.*FMath::SmoothStep(13.,34.,Along);
		const double Toe = (15.+6.*Run)*FMath::SmoothStep(10.,36.,-Along);
		Side.TurnPitch += (Heel-Toe)*Walk*(1.-FMath::SmoothStep(0.,6.,Side.TurnLift));
	}
	const FVector Split = Base.InverseTransformVectorNoScale(Step.Boots[1].Sole-Step.Boots[0].Sole);
	Step.Turn = FMath::Lerp(Step.Turn, FMath::Clamp(Split.X*.115, -10., 10.), Follow);
	Step.Transfer = FMath::Lerp(Step.Transfer, Balance*(1.13-.42*Run), Follow);
	Step.Bob = FMath::Lerp(Step.Bob, Lift*(1.2+Walk+1.1*Run), Follow);
	Step.Carry = FVector(0., Step.Transfer*1.15, Step.Bob*.55 - Walk*.83);
}
