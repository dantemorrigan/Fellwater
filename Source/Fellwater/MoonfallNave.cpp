#include "MoonfallNave.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

void LightMoonfallNave(AActor& House)
{
	// In Chapel.blend the two lancets open at Y=144. Start just inside
	// their deep reveals so the mullions don't swallow the whole beam.
	TArray<FTransform> Flecks;
	FRandomStream Air(6581);
	auto Lancet = [&](FVector Sill, FVector Pool, float Candela)
	{
		auto* Light = NewObject<USpotLightComponent>(&House);
		Light->SetupAttachment(House.GetRootComponent());
		Light->SetRelativeLocationAndRotation(Sill, (Pool - Sill).Rotation());
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(Candela);
		Light->SetLightColor(FLinearColor(.49f,.72f,1.f), false);
		Light->SetInnerConeAngle(8.f);
		Light->SetOuterConeAngle(19.f);
		Light->SetSourceRadius(12.f);
		Light->SetAttenuationRadius(502.f);
		Light->SetCastShadows(true);
		Light->SetCastRaytracedShadows(ECastRayTracedShadow::UseProjectSetting);
		Light->SetCastVolumetricShadow(true);
		Light->SetVolumetricScatteringIntensity(6.f);
		Light->RegisterComponent();

		// The shared dust material animates unrotated 2.4 cm planes in world space.
		for (int32 Index = 0; Index < 105; ++Index)
		{
			const double T = Air.FRandRange(.11f,.96f);
			const FVector Local = FMath::Lerp(Sill, Pool, T) + Air.VRand() * (14. + T * 41.) * Air.FRand();
			Flecks.Emplace(FQuat::Identity, House.GetActorTransform().TransformPosition(Local), FVector(.024));
		}
	};
	Lancet(FVector(480,125,203), FVector(296,-135,79), 74.f);
	Lancet(FVector(560,125,203), FVector(685,-127,84), 64.f);

	// Diffuse return from the pale stones opposite the windows keeps the
	// mask and blade readable when the knight steps between the shafts.
	auto* Bounce = NewObject<UPointLightComponent>(&House);
	Bounce->SetupAttachment(House.GetRootComponent());
	Bounce->SetRelativeLocation(FVector(304,-115,179));
	Bounce->SetIntensityUnits(ELightUnits::Candelas);
	Bounce->SetIntensity(10.f);
	Bounce->SetSourceRadius(51.f);
	Bounce->SetAttenuationRadius(370.f);
	Bounce->SetLightColor(FLinearColor(.61f,.76f,1.f), false);
	Bounce->SetCastShadows(false);
	Bounce->SetVolumetricScatteringIntensity(.1f);
	Bounce->RegisterComponent();

	auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	auto* Dust = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Hearth/M_VespersDust.M_VespersDust"));
	if (!Plane || !Dust) { return; }
	auto* Motes = NewObject<UInstancedStaticMeshComponent>(&House);
	Motes->SetupAttachment(House.GetRootComponent());
	Motes->SetStaticMesh(Plane);
	Motes->SetMaterial(0, Dust);
	Motes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Motes->SetCanEverAffectNavigation(false);
	Motes->SetCastShadow(false);
	Motes->SetVisibleInRayTracing(false);
	Motes->SetEvaluateWorldPositionOffset(true);
	Motes->RegisterComponent();
	Motes->AddInstances(Flecks, false, true, false);
}
