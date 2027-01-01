#include "FellScabbard.h"

#include "Components/PoseableMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "FellHarness.h"
#include "Fellwater.h"

namespace
{
	// The ferrule sits 4.7 cm past the crossguard, over the gilded blade collar.
	constexpr double GripToMouth = 14.1 + 4.7;

	struct FDrawKey
	{
		double Time, X, Y, Z, Elevation, Yaw, Edge, Slide, Turn;

		FTransform Frame() const
		{
			const FQuat Aim = FRotator(Elevation - 90., Yaw, 0).Quaternion();
			return FTransform(Aim * FQuat(FVector::UpVector, FMath::DegreesToRadians(Edge)), FVector(X,Y,Z));
		}
	};

	#include "FellDraw.inl"

	FDrawKey DrawKey(TConstArrayView<FDrawKey> Keys, double Seconds)
	{
		int32 I = 1;
		while (I+1 < Keys.Num() && Seconds > Keys[I].Time) { ++I; }
		const auto& A = Keys[I-1];
		const auto& B = Keys[I];
		const double Span = B.Time - A.Time;
		const double T = FMath::Clamp((Seconds - A.Time) / Span, 0., 1.);
		const auto Curve = [&](double FDrawKey::*Channel)
		{
			const auto Tangent = [&](int32 K)
			{
				if (K == 0 || K+1 == Keys.Num()) { return 0.; }
				const auto& P = Keys[K-1];
				const auto& Q = Keys[K];
				const auto& R = Keys[K+1];
				const double In = (Q.*Channel - P.*Channel) / (Q.Time - P.Time);
				const double Out = (R.*Channel - Q.*Channel) / (R.Time - Q.Time);
				return In * Out > 0 ? Span * 2. * In * Out / (In + Out) : 0.;
			};
			return FMath::CubicInterp(A.*Channel, Tangent(I-1), B.*Channel, Tangent(I), T);
		};
		return {Seconds, Curve(&FDrawKey::X), Curve(&FDrawKey::Y), Curve(&FDrawKey::Z),
			Curve(&FDrawKey::Elevation), Curve(&FDrawKey::Yaw), Curve(&FDrawKey::Edge),
			Curve(&FDrawKey::Slide), Curve(&FDrawKey::Turn)};
	}

	FDrawKey BeltPose(double Seconds, double Phase, double Gait)
	{
		FDrawKey Key = DrawKey(SheathTrack, Seconds);
		const double Loose = 1. - FMath::SmoothStep(.05,.30,Seconds) + FMath::SmoothStep(1.15,1.48,Seconds);
		const double Swing = Loose * Gait * FMath::Sin(Phase);
		Key.X += Swing * 1.4;
		Key.Y += Swing * 1.2;
		Key.Z -= Loose * Gait * (2.5 + .7*FMath::Cos(Phase*2.));
		Key.Elevation += Swing * 3.5;
		Key.Yaw += Swing * 2.;
		return Key;
	}

	template<class T>
	T* Accessory(AFellwaterWalker& Owner, FName Label)
	{
		T* Part = NewObject<T>(&Owner, Label);
		Part->SetupAttachment(Owner.GetRootComponent());
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(true);
		Part->SetCastContactShadow(true);
		Part->SetVisibleInRayTracing(true);
		return Part;
	}
}

void FFellScabbard::Equip(AFellwaterWalker& Owner, int32 HandBones)
{
	auto* Case = Accessory<UStaticMeshComponent>(Owner, TEXT("Sword scabbard"));
	Case->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Dale/Knight/SM_Scabbard.SM_Scabbard")));
	Case->RegisterComponent();
	Sheath = Case;

	auto* Waist = Accessory<UStaticMeshComponent>(Owner, TEXT("Sword belt"));
	Waist->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Dale/Knight/SM_SwordBelt.SM_SwordBelt")));
	Waist->RegisterComponent();
	Belt = Waist;

	auto* Leather = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Dale/Knight/SM_Hanger.SM_Hanger"));
	auto* Asset = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Dale/Knight/SK_Gauntlet.SK_Gauntlet"));
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Strap = Accessory<USplineMeshComponent>(Owner, I == 0 ? TEXT("Leading hanger") : TEXT("Trailing hanger"));
		Strap->SetStaticMesh(Leather);
		Strap->SetForwardAxis(ESplineMeshAxis::Z, false);
		// Show the stitched, riveted face and taper the leather into the small lower eye.
		Strap->SetSplineUpDir(FVector(-.872, I == 0 ? -.49 : .49, 0.), false);
		Strap->SetStartScale(FVector2D(1.45, 1.12), false);
		Strap->SetEndScale(FVector2D(1.25, .72), false);
		Strap->RegisterComponent();
		Straps[I] = Strap;
		if (Asset && Asset->GetRefSkeleton().GetNum() == HandBones)
		{
			auto* Hand = Accessory<UPoseableMeshComponent>(Owner, I == 0 ? TEXT("Drawing hand") : TEXT("Steadying hand"));
			Hand->SetSkinnedAssetAndUpdate(Asset);
			Hand->SetBoundsScale(2.f);
			Hand->SetVisibility(false);
			Hand->RegisterComponent();
			Hands[I] = Hand;
		}
	}
}

// The point slows down to find the mouth and the last inch is pressed home.
// The arms make up the time in between, so stowing takes as long as the draw.
double FFellScabbard::StowPace(double Draw)
{
	const double Seconds = Draw * Duration;
	const auto Pause = [Seconds](double At, double Width) { return FMath::Exp(-FMath::Square((Seconds-At)/Width)); };
	return 1.095 * (1. - .46*Pause(.95,.085) - .30*Pause(.335,.05));
}

bool FFellScabbard::Articulated(double Draw) const
{
	return Draw < .985 && Hands[0].IsValid() && Hands[1].IsValid();
}

void FFellScabbard::Guide(FTransform& Goal, double& Turn, double Draw, const FTransform& Base,
	double Phase, double Gait)
{
	if (Draw >= 1.) { return; }
	const double Seconds = Draw * Duration;
	const FDrawKey Key = BeltPose(Seconds, Phase, Gait);
	FTransform Local = Key.Frame();
	if (Seconds <= ClearTrack[0].Time)
	{
		Local.AddToTranslation(Local.GetUnitAxis(EAxis::Z) * (-GripToMouth - Key.Slide));
	}
	else
	{
		// Lift the point once it is clear. Swinging low across the forearm
		// forces the drawing hand to fold back over its own cuff.
		FDrawKey Clear = DrawKey(ClearTrack, Seconds);
		Clear.Elevation += 44. * FMath::SmoothStep(1., 1.21, Seconds)
			* (1. - FMath::SmoothStep(1.28, Duration, Seconds));
		Local = Clear.Frame();
	}
	const double Weight = 1. - FMath::SmoothStep(1.21,Duration,Seconds);
	Goal.BlendWith(Local * Base, Weight);
	Turn = FMath::Lerp(Turn, Key.Turn, Weight);
}

void FFellScabbard::FitHangers(const FTransform& Base, const FTransform& Waist)
{
	if (!Belt.IsValid() || !Sheath.IsValid()) { return; }
	Belt->SetWorldTransform(Waist * Base);
	const FTransform Mouth = Sheath->GetComponentTransform().GetRelativeTransform(Base);
	// Fixed crossbars on the two folded belt tabs, in SM_SwordBelt space.
	const FVector Bars[] = {FVector(9.46,-20.31,-3.24), FVector(-9.46,-21.26,-3.24)};
	for (int32 I = 0; I < 2; ++I)
	{
		if (auto* Strap = Straps[I].Get())
		{
			const FVector Bar = Waist.TransformPosition(Bars[I]);
			// Find the loaded edge of the oval brass eye in SM_Scabbard space.
			const FVector Eye = I == 0 ? FVector(-1.98,0.,13.) : FVector(-1.89,0.,30.);
			const FVector Pull = Mouth.InverseTransformPosition(Bar) - Eye;
			const double Angle = FMath::Atan2(Pull.Z / 1.34, Pull.X / 1.13);
			const FVector Ring = Mouth.TransformPosition(Eye + FVector(1.13*FMath::Cos(Angle),0.,1.34*FMath::Sin(Angle)));
			const FVector Line = Ring - Bar;
			const FVector Bow(0., -12. * (1. - FMath::SmoothStep(25., 42., Line.Size())), 0.);
			Strap->SetWorldTransform(Base);
			if (!Bar.Equals(Strap->GetStartPosition(), .01) || !Ring.Equals(Strap->GetEndPosition(), .01))
			{
				Strap->SetStartAndEnd(Bar, Line+Bow, Ring, Line-Bow);
			}
		}
	}
}

void FFellScabbard::Pose(const FFellHarness& Rig, const FTransform& Base, double Phase, double Gait, double Draw,
	const FQuat& Hilt, FTransform& Strong, FTransform& Weak, bool bCasting)
{
	const double Seconds = Draw * Duration;
	const auto Ease = [Seconds](double A, double B) { return FMath::SmoothStep(A,B,Seconds); };
	const FTransform Mouth = BeltPose(Seconds, Phase, Gait).Frame();
	if (Sheath.IsValid()) { Sheath->SetWorldTransform(Mouth * Base); }

	for (FFellDigits& Hand : Extension) { Hand = {}; }
	if (Draw >= 1.) { return; }

	const double Swing = FMath::Min(Gait, 1.) * FMath::Cos(Phase);
	// The right thumb turns inward. Follow the wider back of the thigh
	// plate on the backswing. The left palm passes outside the scabbard.
	const double Lift = 2.5 * Swing * Swing;
	FTransform RestRight(FRotator(-76,-6,4), FVector(-15.-13.*Swing,31.+1.5*Swing,87.+Lift));
	FTransform RestLeft(FRotator(-66,-38,1), FVector(-10.+12.*Swing,-37.-2.*Gait,91.+Lift), FVector(1,-1,1));
	const double Run = FFellHarness::RunBlend(Gait);
	Rig.BlendRunningHand(RestRight, 0, Phase, Run);
	Rig.BlendRunningHand(RestLeft, 1, Phase, Run);
	FTransform Reach(FRotator(-38,-54,-12), FVector(17,6,107));
	Reach.BlendWith(RestRight, 1.-Ease(0,.17));
	const double Take = Ease(.13,.31);
	// Hold the upper wrap throughout the pull. Turn the wrist in hilt
	// space, then hand the same socket back to the two-handed stance.
	const double Rake = FMath::Lerp(-5., 31., Ease(1.,1.18));
	const double Wrap = 8. + 22.*Ease(.96,1.12) - 95.*Ease(1.14,1.38);
	const FQuat Drawing = Hilt * FRotator(Rake, Wrap, 0.).Quaternion();
	Strong.SetRotation(FQuat::Slerp(Drawing, Strong.GetRotation(), Ease(1.28,1.45)));
	Strong.BlendWith(Reach * Base, 1.-Take);

	// The mirrored glove approaches the throat from outside the hip.
	// Roll the heel of the hand back as the sheath travels behind the body.
	const double Push = Ease(.56,.91) * (1.-Ease(.98,1.16));
	const FRotator Brace(-5. + 34.*Push, -93. + 18.*Push, 0.);
	FTransform Steady(Brace, FVector(0,0,6.), FVector(1,-1,1));
	Steady *= Mouth;
	Steady.BlendWith(RestLeft, 1.-Ease(0,.25));
	const FTransform Return(FRotator(-18,-7,-8), FVector(14,-18,108), FVector(1,-1,1));
	Steady.BlendWith(Return, Ease(1.02,1.28));
	Weak.BlendWith(Steady * Base, 1.-Ease(1.22,1.43));

	if (!Articulated(Draw)) { return; }
	Hands[0]->SetVisibility(true);
	Hands[1]->SetVisibility(!bCasting);
	// The little finger closes first and lets go last. The thumb locks the fist
	// at the end. At rest the hand hangs with the fingers curling towards it.
	constexpr double Lag[] = {.018,.006,-.006,-.018,.026};
	constexpr double Hang[] = {.62,.56,.51,.46,.60};
	constexpr double Running[] = {.38,.34,.29,.23,.33};
	for (int32 I = 0; I < 5; ++I)
	{
		const double Curl = (Hang[I] - Running[I]) * Run * (1. - Ease(0., .12));
		const auto Close = [&](double A, double B) { return Ease(A+Lag[I],B+Lag[I]); };
		const auto Part = [&](double A, double B) { return Ease(A-Lag[I],B-Lag[I]); };
		Extension[0][I] = FMath::Lerp(Hang[I],.97,Part(0.,.19)) * (1.-Close(.21,.32)) - Curl;
		Extension[1][I] = FMath::Lerp(Hang[I],.96,Part(0.,.12)) - .56*Close(.14,.29)
			+ .56*Part(.99,1.11) - .96*Close(1.25,1.43) - Curl;
	}
}
