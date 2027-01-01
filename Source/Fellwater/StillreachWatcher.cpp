#include "StillreachWatcher.h"
#include "Animation/AnimSequence.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// All coordinates share the original centimetre survey in Stillreach.blend.
	const FVector RibCage(249000.,-600.,96200.);
	const FVector BetweenPalms(225000.,0.,94200.);
}

AStillreachWatcher::AStillreachWatcher()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Suspension")));
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Watcher"));
	Debris = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Orbit"));
	Disc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Accretion"));
	Halo = CreateDefaultSubobject<UPointLightComponent>(TEXT("Corona"));
	for (UMeshComponent* Mesh : {static_cast<UMeshComponent*>(Body.Get()),
		static_cast<UMeshComponent*>(Debris.Get()), static_cast<UMeshComponent*>(Disc.Get())})
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionProfileName(TEXT("NoCollision"));
	}
	Disc->SetCastShadow(false);
	Disc->SetVisibility(false);
	Disc->SetVisibleInRayTracing(false);
	Halo->SetupAttachment(RootComponent);
	Halo->SetRelativeLocation(BetweenPalms);
	Halo->SetMobility(EComponentMobility::Movable);
	Halo->SetCastShadows(false);
	Halo->SetIntensity(0.f);
	Halo->SetAttenuationRadius(27800.f);
	Halo->SetLightColor(FLinearColor(.52f,.75f,1.f));
	Halo->SetSourceRadius(2300.f);
}

void AStillreachWatcher::BeginPlay()
{
	Super::BeginPlay();
	Rest = GetActorTransform();
	Corona = Disc->CreateDynamicMaterialInstance(0);
	Body->PlayAnimation(Gesture,true);
	Body->SetPlayRate(0.f);
	Body->AddTickPrerequisiteActor(this);
	Orbits.SetNum(47);
	Orbit(GetWorld()->GetTimeSeconds(),0.);
}

float AStillreachWatcher::GestureTime() const
{
	// Give the arrival a quiet beat. Use the same clock for the wrists, light
	// and orbits so pausing or varying the frame rate cannot shift the contact.
	return FMath::Fmod(GetWorld()->GetTimeSeconds()+20.f,24.f);
}

FVector AStillreachWatcher::Chest() const
{
	return GetActorTransform().TransformPosition(RibCage);
}

float AStillreachWatcher::Aperture() const
{
	return Disc->IsVisible() ? Disc->GetRelativeScale3D().X : 0.f;
}

void AStillreachWatcher::Focus(double Phase)
{
	const double Open = FMath::SmoothStep(8.65,10.65,Phase);
	const double Close = FMath::Clamp((Phase-14.65)/1.4,0.,1.);
	const double Pulse = FMath::Exp(-FMath::Square((Close-.8)/.09));
	const double Size = Open*(.98+.026*FMath::Sin(5.6*Phase));
	const bool bLit = Size > .012 && Close < 1. && Corona;
	Disc->SetVisibility(bLit);
	Halo->SetIntensity(bLit ? float(360000.*Size*(1.-Close) + 1120000.*Pulse) : 0.f);
	if (!bLit) { return; }

	Corona->SetScalarParameterValue(TEXT("BloomPhase"),float(Open));
	Corona->SetScalarParameterValue(TEXT("Collapse"),float(Close));
	Disc->SetRelativeLocation(BetweenPalms);
	Disc->SetRelativeScale3D(FVector(222.*Size));
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		FVector Eye;
		FRotator Look;
		Player->GetPlayerViewPoint(Eye,Look);
		const FVector ToEye = (Eye-Disc->GetComponentLocation()).GetSafeNormal();
		const FVector Across = FVector::CrossProduct(ToEye,FVector::UpVector).GetSafeNormal();
		Disc->SetWorldRotation(FRotationMatrix::MakeFromZX(ToEye,Across).ToQuat());
	}
}

void AStillreachWatcher::Orbit(double T, double Gather)
{
	const UStaticMesh* Rock = Debris->GetStaticMesh();
	if (!Rock) { return; }
	const double Diameter = 2.*Rock->GetBounds().BoxExtent.GetMax();
	for (int32 I=0; I<Orbits.Num(); ++I)
	{
		const double Seed = I*2.39996323;
		const double Mass = .5 + .5*FMath::Cos(Seed*1.37);
		const double Angle = Seed + T*(.127+.113*Mass);
		const double Radius = 18500.+7800.*FMath::Sin(Seed*4.73)+5700.*Mass;
		FVector P = RibCage + FVector(Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle),
			-6900.+29100.*FMath::Cos(Seed*1.41)+5800.*FMath::Sin(Angle+Seed));
		double Width = 425.+1980.*Mass*Mass;
		// Two inclined streams spiral in from the outer belt. Their angular
		// velocity increases during infall. The larger boulders remain aloft.
		if (I%2)
		{
			const double Turn = Seed + T*(.84+.34*Mass);
			const double R = 12900.+5400.*Mass-4500.*Gather;
			const FVector Ring(R*.71*FMath::Sin(Turn), R*FMath::Cos(Turn),
				R*(.33*FMath::Sin(Turn)+.27*FMath::Cos(Turn)*(I%4==1 ? 1. : -1.)));
			P = FMath::Lerp(P,BetweenPalms + Ring,Gather);
			Width *= .69-.31*Gather;
		}
		const FQuat Spin = FRotator(Seed*103.+T*11.,I*67.+T*(4.+13.*Mass),I*17.+T*3.1).Quaternion();
		const FVector Scale = FVector(1.,.67+.32*Mass,.63+.26*FMath::Cos(Seed))*(Width/Diameter);
		Orbits[I] = FTransform(Spin,P - Spin.RotateVector(Rock->GetBounds().Origin*Scale),Scale);
	}
	if (!Debris->GetInstanceCount()) { Debris->AddInstances(Orbits,false,false,false); }
	else { Debris->BatchUpdateInstancesTransforms(0,Orbits,false,true,false); }
}

void AStillreachWatcher::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double T = GetWorld()->GetTimeSeconds();
	const FVector Centre = Rest.TransformPosition(RibCage);
	const FVector Lift(900.*FMath::Sin(.39*T),1650.*FMath::Sin(.34*T),
		4200.*FMath::Sin(.66*T)+570.*FMath::Sin(1.31*T));
	const FQuat Tilt = FRotator(1.3*FMath::Sin(.41*T),3.4*FMath::Sin(.24*T),1.6*FMath::Sin(.51*T)).Quaternion();
	SetActorLocationAndRotation(Centre+Lift+Tilt.RotateVector(Rest.GetLocation()-Centre), Tilt*Rest.GetRotation());
	const double Phase = GestureTime();
	Body->SetPosition(float(Phase),false);
	Orbit(T,FMath::SmoothStep(6.8,10.8,Phase)*(1.-FMath::SmoothStep(15.67,19.4,Phase)));
	Focus(Phase);
}
