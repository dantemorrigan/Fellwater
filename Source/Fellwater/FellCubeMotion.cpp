#include "FellCubeMotion.h"
#include "FellCastHand.h"
#include "FellHandMotion.h"
#include "Camera/CameraTypes.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"

namespace
{
	struct FCubeKey
	{
		double Time;
		FVector Pivot;
		FRotator Angles;
		FVector WristOffset;
	};

	struct FCubeGrip
	{
		double Time;
		FVector4 Fingers[5];
		double ThumbRoll;
		FVector4 Arch;
	};

	#include "FellCubeHand.inl"

	template <typename T, size_t Count>
	int32 FindKey(const T (&Keys)[Count], double Time)
	{
		int32 Next = 1;
		while (Next < int32(Count)-1 && Time > Keys[Next].Time) { ++Next; }
		return Next;
	}

	FCubeKey HandPose(double Time)
	{
		const int32 Next = FindKey(CubeKeys,Time);
		const FCubeKey& A = CubeKeys[Next-1];
		const FCubeKey& B = CubeKeys[Next];
		const double T = FMath::Clamp((Time-A.Time)/(B.Time-A.Time),0.,1.);
		return {Time, FMath::Lerp(A.Pivot,B.Pivot,T), FMath::Lerp(A.Angles,B.Angles,T),
			FMath::Lerp(A.WristOffset,B.WristOffset,T)};
	}

	const FRotator AtRest(-7,31,4);

	FQuat NearestEdge(double ApproachYaw)
	{
		const double Side = 90. * FMath::RoundToDouble((ApproachYaw-AtRest.Yaw)/90.);
		return FRotator(0,Side,0).Quaternion();
	}

	FQuat PalmFrame(const FTransform& Eye, double ApproachYaw, double Time)
	{
		const FQuat Edge = AtRest.Quaternion()*NearestEdge(ApproachYaw);
		const FQuat Facing = FRotator(0,ApproachYaw,0).Quaternion();
		const FQuat Level = FQuat::Slerp(Edge,Facing,FMath::SmoothStep(1.12,1.76,Time));
		return FQuat::Slerp(Level,Eye.GetRotation(),FMath::SmoothStep(1.43,2.20,Time));
	}

	FTransform SupportMotion(double Time)
	{
		// First seat the fingers, then transfer the load to the forearm.
		const double Carry = FMath::SmoothStep(double(FellCubeMotion::Pickup),1.52,Time);
		const double Release = FMath::SmoothStep(3.82,4.53,Time);
		FTransform Motion = FellHandMotion::Sway(Time,Carry*(.77+.34*Release));
		const double Lift = FMath::Max(0.,Time-3.82);
		const double Rebound = .64*FMath::SmoothStep(0.,.09,Lift)*FMath::Sin(8.*Lift)*FMath::Exp(-3.1*Lift);
		Motion.AddToTranslation(FVector(0,0,Rebound));
		return Motion;
	}

	FVector FloatOffset(double Time)
	{
		const double Rise = FMath::SmoothStep(double(FellCubeMotion::LiftOff),4.43,Time);
		const double Settle = FMath::SmoothStep(4.43,4.83,Time);
		// Move the star onto the sight line without pulling the glove with it.
		const double Center = FMath::SmoothStep(3.98,double(FellCubeMotion::InspectReady),Time);
		return FVector(0,5.5*Center,4.*Rise + Settle*(-.6 + .23*FMath::Sin((Time-4.43)*2.1)));
	}
}

void FellCubeMotion::ReflectStarlight(UPointLightComponent& Light, const FVector& Center, const FRotator& View,
	float Inspect, float Burn, float StarGlow, float Visibility)
{
	// Carry the reflection around the near bevel as the wrist rolls. The light
	// stays on the palm through release, then follows the rising star.
	const float Roll = FMath::SmoothStep(1.18f, 2.13f, Inspect);
	const float Rise = FMath::SmoothStep(LiftOff, InspectReady, Inspect);
	const float UprightHand = FMath::SmoothStep(2.34f, Upright, Inspect);
	const FVector OnPalm = FMath::Lerp(FVector(-12., 5., 8.), FVector(-11., -3., -1.), Roll);
	const FVector Offset = FMath::Lerp(OnPalm, FVector(-7., -2., -4.), UprightHand)
		+ FVector(0., 0., -5. * Rise);
	const float Glint = FMath::SmoothStep(3.54f, 4.02f, Inspect) * (1.f - Rise);
	const float Star = Burn < 0.f ? StarGlow * StarGlow : 1.f;
	const float Power = FMath::Lerp(.127f + .075f * Roll, .09f, UprightHand) + .12f * Glint + .14f * Star;
	Light.SetIntensityUnits(ELightUnits::Candelas);
	Light.SetWorldLocation(Center + View.RotateVector(Offset));
	Light.SetLightColor(FLinearColor(.45f, .67f, 1.f), false);
	Light.SetAttenuationRadius(48.f);
	Light.SetSourceRadius(4.f);
	Light.SetSpecularScale(0.f);
	Light.SetVolumetricScatteringIntensity(0.f);
	Light.SetIntensity(Power * Visibility * (1.f - FMath::SmoothStep(Ignition, 1.3f, Burn)));
}

void FellCubeMotion::MirrorSurface(UMaterialInstanceDynamic& Surface, const FTransform& Mirror, const FMinimalViewInfo& View,
	float Burn, float StarGlow, float Lift)
{
	const FVector Local = Mirror.InverseTransformPosition(View.Location)/50.;
	Surface.SetVectorParameterValue(TEXT("AxisNegX"),FLinearColor(-Mirror.GetUnitAxis(EAxis::X)));
	Surface.SetVectorParameterValue(TEXT("AxisY"),FLinearColor(Mirror.GetUnitAxis(EAxis::Y)));
	Surface.SetVectorParameterValue(TEXT("LocalEye"),FLinearColor(-Local.X,Local.Y,Local.Z,1));
	// Keep the flash on the sound cue. Let the star field go dark only as the face fills the view.
	const float Phase = Burn < 0.f ? .48f+.05f*StarGlow :
		FMath::Min(.85f,Burn-.36f)+1.30f*FMath::SmoothStep(3.48f,4.88f,Burn);
	Surface.SetScalarParameterValue(TEXT("Burn"),Phase);
	Surface.SetScalarParameterValue(TEXT("Lift"),Lift);
#if !UE_BUILD_SHIPPING
	if (Burn >= Ignition && FParse::Param(FCommandLine::Get(),TEXT("ThresholdReview")))
	{
		const FVector ToCenter = Mirror.GetLocation()-View.Location;
		UE_LOG(LogTemp,Display,TEXT("Cube dive: burn=%.3f distance=%.3f cm fov=%.2f aim=%.5f side=%.1f cm"),
			Burn,ToCenter.Size(),View.FOV,ToCenter.GetSafeNormal().Dot(View.Rotation.Vector()),100.*Mirror.GetScale3D().X);
	}
#endif
}

void FellCubeMotion::Dive(FMinimalViewInfo& View, const FVector& Center, float Burn, UMaterialInstanceDynamic* Collapse)
{
	const float Pull = FMath::SmoothStep(2.6f,4.95f,Burn);
	const float Travel = .18f*FMath::SmoothStep(Ignition,4.95f,Burn)+.82f*Pull;
	const FVector Aim = Center-View.Location;
	// Keep the near plane clear of the closest corner even at the 17 degree gaze limit.
	// The front face covers the frame before the fade finishes.
	View.PerspectiveNearClipPlane = .5f;
	View.Location += (Aim-Aim.GetSafeNormal()*7.5)*Travel;
	View.Rotation += (Aim.Rotation()-View.Rotation).GetNormalized()*FMath::SmoothStep(Ignition,2.6f,Burn);
	View.Rotation.Roll += 7.*Pull;
	View.FOV *= 1.f-.28f*Travel;
	auto& Lens = View.PostProcessSettings;
	Lens.VignetteIntensity = FMath::Lerp(Lens.VignetteIntensity,.99f,Travel);
	if (Pull > 0.f && IsValid(Collapse))
	{
		Collapse->SetScalarParameterValue(TEXT("Power"),.46f*Pull*Pull);
		Lens.WeightedBlendables.Array.Emplace(1.f,Collapse);
	}
}

FTransform FellCubeMotion::Cube(const FTransform& Eye, FVector Ground, double ApproachYaw, FRotator Spin, double Time)
{
	if (Time <= Pickup) { return FTransform(AtRest,Ground); }

	const FCubeKey Pose = HandPose(FMath::Min(Time,double(LiftOff)));
	const double Carry = FMath::SmoothStep(double(Pickup),1.40,Time);
	const FTransform Motion = SupportMotion(Time);
	const double FreeWeight = FMath::SmoothStep(3.96,double(InspectReady),Time);
	const FVector Center = FMath::Lerp(Ground,Eye.TransformPosition(Pose.Pivot),Carry)
		+ Eye.GetRotation().RotateVector(FloatOffset(Time)+Motion.GetLocation()*(1.-FreeWeight));

	// Keep the same two faces between thumb and fingertips until the grip opens.
	static const FQuat Grip = HandPose(Contact).Angles.Quaternion();
	const FQuat Wrist = PalmFrame(Eye,ApproachYaw,Time)*Motion.GetRotation()*Pose.Angles.Quaternion();
	const FQuat Held = Wrist*Grip.Inverse()*NearestEdge(ApproachYaw).Inverse();
	// The hand has already turned the mirror over. Keep that roll during inspection.
	const FQuat Free = Eye.GetRotation()*Spin.Quaternion()*FRotator(0,0,180).Quaternion();
	return FTransform(FQuat::Slerp(Held,Free,FreeWeight),Center);
}

void FellCubeMotion::Support(FTransform& Left, UPoseableMeshComponent& Glove, const FFellCastHand& Poses,
	const FTransform& Eye, const FTransform& Cube, double ApproachYaw, double Time, double Burn)
{
	const FCubeKey Pose = HandPose(Time);
	const double Reach = FMath::SmoothStep(.07,.64,Time);
	const double Weight = Reach*(1.-FMath::SmoothStep(3.41,4.73,Burn));
	const FTransform Motion = SupportMotion(Time);
	const double FreeWeight = FMath::SmoothStep(3.96,double(InspectReady),Time);
	const FQuat Wrist = PalmFrame(Eye,ApproachYaw,Time)*Motion.GetRotation()*Pose.Angles.Quaternion();
	const FVector Pivot = Cube.GetLocation()+Eye.GetRotation().RotateVector(Motion.GetLocation()*FreeWeight-FloatOffset(Time));
	const FVector Anchor = Pivot + Wrist.RotateVector(Pose.WristOffset);
	Left.BlendWith(FTransform(Wrist,Anchor,FVector(1,-1,1)),Weight);
	Glove.SetWorldTransform(Left);

	const int32 Next = FindKey(GripKeys,Time);
	const FCubeGrip& A = GripKeys[Next-1];
	const FCubeGrip& B = GripKeys[Next];
	const double T = FMath::Clamp((Time-A.Time)/(B.Time-A.Time),0.,1.);
	const double Roll = FMath::Lerp(A.ThumbRoll,B.ThumbRoll,T);
	Poses.ArchPalm(Glove,Weight,FMath::Lerp(A.Arch,B.Arch,T));
	for (int32 I = 0; I < 5; ++I)
	{
		FVector4 Angles = FMath::Lerp(A.Fingers[I],B.Fingers[I],T);
		FellHandMotion::Relax(Angles,I,Time,FreeWeight);
		Poses.BendFinger(Glove,Weight,I,Angles,Roll);
	}
	// The authored grip seats the leather first. Release before the mirror floats.
	const double Seat = FMath::SmoothStep(.73,double(Contact),Time)*(1.-FMath::SmoothStep(double(LiftOff),3.98,Time));
	Poses.GripContact.Box(Glove,Cube,SideCm*.5,Seat*Weight);
	Poses.FinishPose(Glove);
}
