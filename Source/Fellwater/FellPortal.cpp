#include "FellPortal.h"

#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "FellSoundscape.h"
#include "Fellwater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

#define LOCTEXT_NAMESPACE "BlackspirePortal"

namespace
{
	void Present(UInstancedStaticMeshComponent& Group, const TArray<FTransform>& Transforms)
	{
		if (Group.GetInstanceCount() == 0) { Group.AddInstances(Transforms,false,false,false); }
		else { Group.BatchUpdateInstancesTransforms(0,Transforms,false,true,true); }
	}
}

void FFellPortal::Ignite(AFellwaterWalker& Knight, FVector Centre)
{
	if (Age >= 0.f) { return; }
	Age = 0.f;
	Origin = Centre;
	auto Surface = [&](UStaticMeshComponent* Part, const TCHAR* Mesh, const TCHAR* Material)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->SetVisibleInRayTracing(false);
		Part->SetReceivesDecals(false);
		Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Mesh));
		Part->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,Material));
		Part->SetWorldLocation(Origin);
		Part->RegisterComponent();
	};
	Disc = NewObject<UStaticMeshComponent>(&Knight);
	Disc->SetVisibility(false);
	Surface(Disc.Get(), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Game/Dale/Storm/M_Obsidian.M_Obsidian"));
	Disc->SetWorldLocationAndRotation(Origin+FVector(16,0,0),FRotationMatrix::MakeFromZ(FVector::ForwardVector).ToQuat());
	Sky = Disc->CreateDynamicMaterialInstance(0);
	Script = NewObject<UInstancedStaticMeshComponent>(&Knight);
	Surface(Script.Get(), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Game/Dale/Storm/M_Arc.M_Arc"));
	Motes = NewObject<UInstancedStaticMeshComponent>(&Knight);
	Surface(Motes.Get(), TEXT("/Engine/BasicShapes/Plane.Plane"), TEXT("/Game/Dale/Storm/M_StarDust.M_StarDust"));

	Light = NewObject<UPointLightComponent>(&Knight);
	Light->SetLightColor(FLinearColor(.27f,.62f,1.f));
	Light->SetWorldLocation(Origin+FVector(85,0,-25));
	Light->SetAttenuationRadius(570.f);
	Light->SetSourceRadius(64.f);
	Light->SetCastShadows(true);
	Light->SetIntensity(0.f);
	Light->RegisterComponent();

	auto Voice = [&](const TCHAR* Path, float Pitch)
	{
		auto* Sound = NewObject<UAudioComponent>(&Knight);
		Sound->SetAutoActivate(false);
		Sound->SetSound(LoadObject<USoundWave>(nullptr,Path));
		Sound->SetPitchMultiplier(Pitch);
		Sound->SetWorldLocation(Origin+FVector(29,0,-28));
		FSoundAttenuationSettings Range;
		Range.AttenuationShapeExtents = FVector(180,0,0);
		Range.FalloffDistance = 620.f;
		Range.StereoSpread = 120.f;
		Sound->AdjustAttenuation(Range);
		Sound->RegisterComponent();
		return Sound;
	};
	Wind = Voice(TEXT("/Game/Dale/Audio/FellWind.FellWind"),1.11f);
	Chime = Voice(TEXT("/Game/Dale/Storm/CubeFlash.CubeFlash"),.65f);
	Chime->SetVolumeMultiplier(.36f*UFellSoundscape::EffectsVolumeFor(Knight.GetWorld()));
	Chime->Play();
	UE_LOG(LogTemp,Display,TEXT("Blackspire: portal ignition at %s"),*Centre.ToCompactString());
}

void FFellPortal::Illuminate(FVector Eye)
{
	// Trace the actual brass inlays on the 24 keystones in hall_crypt.portal.
	// Two fronts meet at the crown, then the surface grows out from the star.
	if (Strokes.IsEmpty() || Age < 2.4f)
	{
		Strokes.Reset(72);
		for (int32 I=0; I<24; ++I)
		{
			const double Angle = (I+.5)*UE_DOUBLE_PI/12.;
			const double Start = .17*FMath::Min((I+6)%24,(41-I)%24);
			const double Glow = FMath::SmoothStep(Start,Start+.36,double(Age));
			const FVector Radial(0,FMath::Cos(Angle),FMath::Sin(Angle));
			const FVector Tangent(0,-Radial.Z,Radial.Y);
			const FVector Root = FVector(26.65,0,0)+Radial*195.;
			auto Stroke = [&](FVector A, FVector B)
			{
				const FVector Line = B-A;
				const double Width = .007*Glow;
				Strokes.Emplace(FRotationMatrix::MakeFromZ(Line).ToQuat(),Root+A+Line*(.5*Glow),
					FVector(Width,Width,Line.Size()*.01*Glow));
			};
			Stroke(-14.*Radial,14.*Radial);
			Stroke(-10.*Tangent-6.*Radial,7.*Radial);
			Stroke(-4.*Radial,11.*Tangent+(I%2 ? 10. : -12.)*Radial);
		}
		Present(*Script.Get(),Strokes);
	}
	const float Opening = FMath::SmoothStep(1.24f,Ignition,Age);
	const float Pulse = FMath::Exp(-FMath::Square((Age-3.12f)*3.2f));
	Light->SetIntensity(FMath::SmoothStep(0.f,2.f,Age)*105.f + Opening*(490.f+44.f*FMath::Sin(2.f*Age))+450.f*Pulse);
	if (Opening > .001f && Sky.IsValid())
	{
		const double Radius = 166.*Opening;
		Disc->SetWorldScale3D(FVector(Radius*.02,Radius*.02,.04));
		Disc->SetVisibility(true);
		// Project the cube's existing parallax sky onto the face of the iris.
		const double Turn = .083*Age;
		const FVector Across(0,-FMath::Cos(Turn),FMath::Sin(Turn));
		const FVector Up = Across.Cross(FVector::ForwardVector);
		Sky->SetVectorParameterValue(TEXT("AxisNegX"),FLinearColor(1,0,0));
		Sky->SetVectorParameterValue(TEXT("AxisY"),FLinearColor(Across));
		Sky->SetVectorParameterValue(TEXT("LocalEye"),FLinearColor(1.+(Eye.X-18.)/Radius,Eye.Dot(Across)/Radius,Eye.Dot(Up)/Radius));
		Sky->SetScalarParameterValue(TEXT("Burn"),.38f+.16f*Pulse);
	}
	Snow(Eye,Opening);
}

void FFellPortal::Snow(FVector Eye, float Opening)
{
	Flecks.Reset(352);
	FRandomStream Seed(285);
	for (int32 I=0; I<352; ++I)
	{
		const double Angle = I*2.399963;
		FVector Place;
		double Size;
		if (I < 144)
		{
			// Counter-rotating eddies pull away from the rune sockets.
			const double A = Angle+(I%2 ? .69 : -.87)*Age;
			const double R = (166.+10.*FMath::Sin(3.*A+Age)+Seed.FRandRange(-11,11))*Opening;
			Place = FVector(22.+6.*FMath::Cos(Age+I),R*FMath::Cos(A),R*FMath::Sin(A));
			Size = Opening*(.065+.14*FMath::Square(FMath::Sin(4.*Age+I)));
		}
		else
		{
			// Stagger births at the aperture. Gravity bends the gust down the steps.
			const double Life = Seed.FRandRange(.88f,1.74f);
			const double AgeInAir = FMath::Max(0.,Age-1.82-Seed.FRand()*Life);
			const double T = FMath::Frac(AgeInAir/Life);
			const double R = 149.*Opening*FMath::Sqrt(Seed.FRand());
			const double X = 25.+T*Seed.FRandRange(320.f,635.f);
			Place = FVector(X,R*FMath::Cos(Angle)+T*65.*FMath::Sin(Angle+Age*2.),
				FMath::Max(-226.,R*FMath::Sin(Angle)-146.*T*T+19.*T*FMath::Sin(Angle+Age*5.)));
			Size = Seed.FRandRange(.027f,.084f)*FMath::Sin(T*UE_DOUBLE_PI)*Opening*
				FMath::SmoothStep(24.,96.,FVector::Distance(Eye,Place));
		}
		Flecks.Emplace(FRotationMatrix::MakeFromZ(Eye-Place).ToQuat(),Place,FVector(Size,Size,1.));
	}
	Present(*Motes.Get(),Flecks);
}

bool FFellPortal::Tick(AFellwaterWalker& Knight, float Dt, bool Free, bool Pad, FText& Hint)
{
	if (bCrossed) { return false; }
	const bool WasReady = Ready();
	const FVector Here = Knight.GetActorLocation()-Origin;
	const FVector Last = Previous;
	Previous = Here;
	Age += Dt;
	const float Mix = UFellSoundscape::EffectsVolumeFor(Knight.GetWorld());
	const float Gust = FMath::SmoothStep(1.6f,3.24f,Age)*(.32f+.09f*FMath::Sin(Age*1.34f));
	Wind->SetVolumeMultiplier(Gust*Mix);
	if (Gust*Mix > .001f && Here.SizeSquared() < 800.*800. && !Wind->IsPlaying()) { Wind->Play(); }
	Chime->SetVolumeMultiplier(.36f*Mix);
	if (Here.SizeSquared() < 1450.*1450.) { Illuminate(Knight.GetPawnViewLocation()-Origin); }
	if (!WasReady && Ready())
	{
		Chime->SetPitchMultiplier(1.23f);
		Chime->Play();
		UE_LOG(LogTemp,Display,TEXT("Blackspire: portal ready, awaiting crossing at %.2fs"),Age);
	}
	if (!WasReady || !Free || Here.X < 0. || Here.SizeSquared2D() > 330.*330. || FMath::Abs(Here.Z) > 195.) { return false; }

	// The capsule front reaches the light just above the third tread. Sample
	// both sides after ignition so waiting against the stone cannot teleport.
	constexpr double Threshold = 53.;
	if (Last.X > Threshold && Here.X <= Threshold && FMath::Abs(Here.Y) < 95. &&
		Knight.GetCharacterMovement()->IsMovingOnGround() && Knight.GetVelocity().X < 0. &&
		FVector::DistSquared2D(Last,Here) < 120.*120.)
	{
		bCrossed = true;
		UE_LOG(LogTemp,Display,TEXT("Blackspire: crossed portal at %s"),*Here.ToCompactString());
		return true;
	}
	if (Here.X <= Threshold)
	{
		Hint = LOCTEXT("Withdraw","Step back from the threshold");
	}
	else if (Knight.GetControlRotation().Vector().X < -.44)
	{
		Hint = Pad ? LOCTEXT("WalkPad","Walk through the portal  [Left Stick]") : LOCTEXT("Walk","Walk through the portal  [W]");
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
