#include "FellWoodland.h"
#include "FellLevel.h"

#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FellWoodland
{
	// Only change the named foreground stands. The same scans are used on the
	// modern road, in Blackwater and on thousands of distant ridge instances.
	void TintStand(UInstancedStaticMeshComponent& Stand)
	{
		const AActor* Owner = Stand.GetOwner();
		const bool bVillage = Owner->ActorHasTag(TEXT("HearthVillageBanks"));
		const bool bRoad = Owner->ActorHasTag(TEXT("HearthHighRoadVerge"));
		const bool bBeck = Owner->ActorHasTag(TEXT("FellwaterBeckBanks"));
		if (!bVillage && !bRoad && !bBeck && !Owner->ActorHasTag(TEXT("MoonfallWoodlandBanks"))
			&& !Owner->ActorHasTag(TEXT("Vespers"))) { return; }

		const FName Species = Stand.GetStaticMesh()->GetFName();
		if (Species == TEXT("spruce_full_01") || Species == TEXT("spruce_half_01"))
		{
			// Pale new growth against the older dark-green crowns behind it.
			const FLinearColor Needles = bBeck ? FLinearColor(.83f,1.1f,1.39f,0.f)
				: bRoad ? FLinearColor(1.66f,.97f,1.89f,0.f) : FLinearColor(.56f,1.61f,2.58f,0.f);
			for (int32 Slot = 0; Slot < Stand.GetNumMaterials(); ++Slot)
			{
				const auto* Surface = Stand.GetMaterial(Slot);
				if (!Surface || !Surface->GetName().EndsWith(TEXT("_leaf"))) { continue; }
				if (auto* Leaves = Stand.CreateDynamicMaterialInstance(Slot))
				{
					Leaves->SetVectorParameterValue(TEXT("Leaf Tint"),Needles);
					Leaves->SetScalarParameterValue(TEXT("Leaf Saturation"),bBeck ? .75f : .39f);
					Leaves->SetScalarParameterValue(TEXT("Leaf Brightness"),bBeck ? 1.29f : 1.74f);
				}
			}
		}
		else if (Species == TEXT("SM_Bush_C") || Species == TEXT("SM_Bush_A"))
		{
			// Bark and snow have separate slots in the Frostscape shrubs.
			if (auto* Leaves = Stand.CreateDynamicMaterialInstance(1))
			{
				const FLinearColor Hue = Species == TEXT("SM_Bush_A")
					? FLinearColor(2.85f,.56f,.36f) : FLinearColor(1.65f,.56f,2.04f);
				Leaves->SetVectorParameterValue(TEXT("Color Blend"),Hue);
				Leaves->SetScalarParameterValue(TEXT("Desaturation Amount"),.68f);
				Leaves->SetScalarParameterValue(TEXT("Brightness"),2.18f);
			}
		}
	}

	enum EPlant { SilverFern, RussetFern, Lilac, Honey, Sedge, Pollen, Count };
	struct FBed
	{
		double X, Y, Yaw, Scale;
		bool bCool;
		bool bLuminous = false;
	};

	// Survey metres. Turn each bed along its bank, keeping the taller stems
	// behind the flowers. Leave breaks at the croft paths and chapel steps.
	static constexpr FBed Vale[] = {
		{4.06,-.95,22,1.12,true,true}, {7.88,6.46,197,.97,false},
		{10.9,1.37,-12,.72,true}, {15.68,5.84,162,.84,false},
		{22.06,3.18,149,1.14,true,true}, {25.42,-4.73,-19,.75,false},
		{32.5,-7.7,-16,1.25,false}, {38.34,-3.45,161,.85,true},
		{45.91,-3.98,190,1.22,false,true}, {51.46,-8.11,26,.78,true},
		{59.6,3.06,-146,.93,true}, {69.42,1.73,6,1.18,false},
		{75.56,6.86,170,.76,true}, {93.1,-.73,135,.82,false},
		{104.24,-9.72,144,1.05,true,true}, {137,-11.1,42,.95,false},
		{161,17.2,201,1.1,true}, {195,-13,-51,.85,false},
		{218,-26.68,8,1.08,true,true}, {232,-10.65,225,.78,false},
		{266,20.37,3,1.16,true}, {286,12.02,127,.76,true},
		{310,-27.21,-34,.81,false}, {343,3.01,234,1.24,true},
		{362,15.19,9,1.04,false,true}, {391,-4.18,139,.89,false},
		{429,1.44,47,.81,true}, {449,9.93,149,.94,false},
		{458,-1.49,-20,1.02,true}, {464,2.94,173,.92,true,true}
	};
	static constexpr FBed Chapel[] = {
		{2.63,.88,195,.58,true,true}, {4.69,-1.87,30,.66,false},
		{7.54,3.15,208,.72,true}, {9.62,.45,18,.67,true},
		{12.48,4.36,191,.84,false}, {14.61,1.54,12,.86,true,true},
		{17.31,5.17,174,.71,false}, {18.55,1.83,-9,.54,true}
	};

	static void Illuminate(AActor& Owner, FVector Flower, bool bCool)
	{
		auto* Light = NewObject<UPointLightComponent>(&Owner);
		Light->SetupAttachment(Owner.GetRootComponent());
		Light->SetWorldLocation(Flower + FVector(0,0,24.));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetLightColor(bCool ? FLinearColor(.23f,.81f,1.f) : FLinearColor(1.f,.39f,.12f),false);
		Light->SetIntensity(1.35f);
		Light->SetSourceRadius(26.f);
		Light->SetAttenuationRadius(157.f);
		Light->SetMaxDrawDistance(2800.f);
		Light->SetMaxDistanceFadeRange(1100.f);
		Light->SetCastShadows(false);
		Light->SetVolumetricScatteringIntensity(0.f);
		Light->SetSpecularScale(.12f);
		Light->RegisterComponent();
	}

	static int32 AddGroup(UStaticMeshComponent& Terrain, EPlant Kind, const TArray<FTransform>& Poses,
		const TCHAR* Path, FLinearColor Tint = FLinearColor::White)
	{
		if (Poses.IsEmpty()) { return 0; }
		auto* Mesh = LoadObject<UStaticMesh>(nullptr,Path);
		if (!Mesh) { return 0; }
		auto* Group = NewObject<UInstancedStaticMeshComponent>(Terrain.GetOwner());
		Group->SetupAttachment(&Terrain);
		Group->SetStaticMesh(Mesh);
		Group->SetCanEverAffectNavigation(false);
		Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Group->SetGenerateOverlapEvents(false);
		Group->SetCastShadow(false);
		Group->SetVisibleInRayTracing(false);
		Group->SetReceivesDecals(false);
		Group->SetEvaluateWorldPositionOffset(true);
		Group->SetWorldPositionOffsetDisableDistance(1900);
		if (Kind == Pollen)
		{
			auto* Dust = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Hearth/M_VespersDust.M_VespersDust"));
			if (!Dust) { return 0; }
			Group->SetCullDistances(990,1100);
			if (auto* Motes = Group->CreateDynamicMaterialInstance(0,Dust))
			{
				Motes->SetScalarParameterValue(TEXT("Scattering"),1.32f);
			}
		}
		else
		{
			Group->SetCullDistances(4200,5100);
			if (auto* Leaves = Group->CreateDynamicMaterialInstance(0))
			{
				Leaves->SetVectorParameterValue(TEXT("ALBEDO_Color_Overlay"),Tint);
				Leaves->SetScalarParameterValue(TEXT("ALBEDO_Overlay_Strength"),.87f);
				Leaves->SetScalarParameterValue(TEXT("ALBEDO_Desaturation"),.62f);
				Leaves->SetScalarParameterValue(TEXT("ALBEDO_Intensity"),1.62f);
			}
		}
		Group->RegisterComponent();
		Group->AddInstances(Poses,false,true,false);
		return Group->GetInstanceCount();
	}

	void PlantNightBanks(UStaticMeshComponent& Terrain)
	{
		AActor& Owner = *Terrain.GetOwner();
		if (Owner.GetNetMode() == NM_DedicatedServer) { return; }
		const TConstArrayView<FBed> Beds = FellLevel::IsHearth(Owner.GetWorld())
			? TConstArrayView<FBed>(Vale) : TConstArrayView<FBed>(Chapel);
		TArray<FTransform> Plants[Count];
		const FBox Box = Terrain.Bounds.GetBox();
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(FellNightBanks),true);
		FRandomStream Breeze(3137);
		for (const FBed& Bed : Beds)
		{
			const FVector Along = FRotator(0,Bed.Yaw,0).Vector();
			const FVector Across(-Along.Y,Along.X,0);
			auto Plant = [&](EPlant Kind, double X, double Y, double Yaw, double Size) -> bool
			{
				const FVector P = FVector(Bed.X,Bed.Y,0)*100. + (Along*X+Across*Y)*Bed.Scale;
				FHitResult Hit;
				if (!Terrain.LineTraceComponent(Hit,FVector(P.X,P.Y,Box.Max.Z+20.),FVector(P.X,P.Y,Box.Min.Z-20.),Query)
					|| Hit.ImpactNormal.Z < .65) { return false; }
				const double Scale = Bed.Scale * Size;
				const FVector Up = FMath::Lerp(FVector::UpVector,Hit.ImpactNormal,Kind == Sedge ? .3 : .74).GetSafeNormal();
				const FQuat Turn = FQuat(Up,FMath::DegreesToRadians(Bed.Yaw+Yaw)) * FQuat::FindBetweenNormals(FVector::UpVector,Up);
				const FVector Root = Hit.ImpactPoint - Up * (Scale * 4.8);
				Plants[Kind].Emplace(Turn,Root,FVector(Scale));
				return true;
			};
			if (Bed.bCool)
			{
				Plant(SilverFern,-87,-24,24,.83);
				Plant(SilverFern,64,-41,-109,.71);
				Plant(Sedge,-48,-49,72,1.29);
				Plant(Lilac,-41,18,-128,1.14);
				Plant(Lilac,26,30,179,.87);
				Plant(Lilac,58,16,-55,1.26);
				Plant(Lilac,-103,24,36,.93);
			}
			else
			{
				Plant(RussetFern,45,-45,-71,.93);
				Plant(Sedge,-81,-36,135,1.32);
				Plant(Sedge,-48,-22,21,1.07);
				Plant(Honey,-113,10,29,.94);
				Plant(Honey,-37,22,-91,1.22);
				Plant(Honey,61,11,110,.85);
				Plant(Honey,94,-15,59,1.11);
			}
			const EPlant Bloom = Bed.bCool ? Lilac : Honey;
			if (!Plant(Bloom,0,0,57,1.52) || !Bed.bLuminous) { continue; }
			const FVector Flower = Plants[Bloom].Last().TransformPosition(FVector(0,0,47.));
			Illuminate(Owner,Flower,Bed.bCool);
			// Vespers dust faces the camera and drifts in the material on 2.4 cm quads.
			for (int32 I = 0; I < 17; ++I)
			{
				const FVector Drift = Along*Breeze.FRandRange(-81,81) + Across*Breeze.FRandRange(-42,42)
					+ FVector::UpVector*Breeze.FRandRange(3,72);
				Plants[Pollen].Emplace(FQuat::Identity,Flower+Drift,FVector(.024));
			}
		}

		int32 Planted = 0;
		Planted += AddGroup(Terrain,SilverFern,Plants[SilverFern],
			TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_03.SM_FernB_03"),FLinearColor(.19f,.82f,.91f));
		Planted += AddGroup(Terrain,RussetFern,Plants[RussetFern],
			TEXT("/Game/Megascans/3D_Plants/FernB/SM_FernB_00.SM_FernB_00"),FLinearColor(1.f,.32f,.075f));
		Planted += AddGroup(Terrain,Lilac,Plants[Lilac],
			TEXT("/Game/Megascans/3D_Plants/WhiteEverlasting/SM_WhiteEverlasting_010.SM_WhiteEverlasting_010"),FLinearColor(.72f,.26f,1.f));
		Planted += AddGroup(Terrain,Honey,Plants[Honey],
			TEXT("/Game/Megascans/3D_Plants/WhiteEverlasting/SM_WhiteEverlasting_014.SM_WhiteEverlasting_014"),FLinearColor(1.f,.61f,.12f));
		Planted += AddGroup(Terrain,Sedge,Plants[Sedge],
			TEXT("/Game/Megascans/3D_Plants/ThatchingGrass/SM_ThatchingGrass00_V2.SM_ThatchingGrass00_V2"),FLinearColor(.94f,.71f,.41f));
		const int32 Grains = AddGroup(Terrain,Pollen,Plants[Pollen],TEXT("/Engine/BasicShapes/Plane.Plane"));
		UE_LOG(LogTemp,Display,TEXT("Night banks: %d plants by %s, %d pollen grains"),Planted,*GetNameSafe(Terrain.GetStaticMesh()),Grains);
	}
}
