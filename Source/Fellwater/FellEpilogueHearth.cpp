#include "FellEpilogue.h"

#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// Follow the six nosings from vespers_paving.py. Start below the lane
	// so a capsule cannot catch a chipped edge on the lowest step.
	void SupportVespersSteps(AActor& Portal)
	{
		const FVector Bottom(-286., 0., -97.82);
		const FVector Sill(-42., 0., 0.);
		const FRotator Slope = (Sill - Bottom).Rotation();
		const FVector Centre = (Sill + Bottom) * .5 - Slope.RotateVector(FVector(0., 0., 8.));
		auto* Ramp = NewObject<UBoxComponent>(&Portal);
		Ramp->SetupAttachment(Portal.GetRootComponent());
		Ramp->SetMobility(EComponentMobility::Static);
		Ramp->SetRelativeLocationAndRotation(Centre, Slope);
		Ramp->InitBoxExtent(FVector((Sill - Bottom).Size() * .5, 116., 8.));
		Ramp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Ramp->SetCollisionObjectType(ECC_WorldStatic);
		Ramp->SetCollisionResponseToAllChannels(ECR_Ignore);
		Ramp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Ramp->SetGenerateOverlapEvents(false);
		Ramp->SetCanEverAffectNavigation(false);
		Ramp->RegisterComponent();
	}
}

void FFellEpilogue::PrepareHearth(UWorld& World)
{
	InstallGate(World);
	// Both story and free exploration share this map. Do the move before
	// the walker caches the positions of the trees for leaf contact.
	UStaticMeshComponent* Terrain = nullptr;
	UInstancedStaticMeshComponent* Firs = nullptr;
	UInstancedStaticMeshComponent* Oaks = nullptr;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("VespersPortal"))) { SupportVespersSteps(**It); }
		if (It->ActorHasTag(TEXT("Vespers")))
		{
			auto* Batch = It->FindComponentByClass<UInstancedStaticMeshComponent>();
			if (Batch && Batch->GetStaticMesh())
			{
				const FName TreeName = Batch->GetStaticMesh()->GetFName();
				if (TreeName == TEXT("spruce_full_01")) { Firs = Batch; }
				if (TreeName == TEXT("tree_small_02_1k")) { Oaks = Batch; }
			}
		}
		auto* Surface = Cast<UStaticMeshComponent>(It->GetRootComponent());
		if (!Surface || !Surface->GetStaticMesh()) { continue; }
		const FName Name = Surface->GetStaticMesh()->GetFName();
		if (Name == TEXT("Cottage") || Name == TEXT("TallCroft"))
		{
			// A chest stop over the second tread leaves room to bend the elbows.
			// Only the pawn needs it. Blades and traces still hit the actual wood.
			auto* Stop = NewObject<UBoxComponent>(*It);
			Stop->SetupAttachment(Surface);
			Stop->SetMobility(EComponentMobility::Static);
			Stop->SetRelativeLocation(FVector(0.,-381.,118.));
			Stop->InitBoxExtent(FVector(53.,11.,71.));
			Stop->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Stop->SetCollisionObjectType(ECC_WorldStatic);
			Stop->SetCollisionResponseToAllChannels(ECR_Ignore);
			Stop->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
			Stop->SetGenerateOverlapEvents(false);
			Stop->SetCanEverAffectNavigation(false);
			Stop->RegisterComponent();
		}
		if (Name == TEXT("SM_HearthVale")) { Terrain = Surface; }
		if (Name == TEXT("Sphere") && Surface->GetMaterial(0) &&
			Surface->GetMaterial(0)->GetFName() == TEXT("M_BlackspireVeil"))
		{
			// This translucent sphere surrounds the camera on the upper road.
			// Always draw it behind the other translucent effects, even when
			// its centre is closer to the camera than their bounds.
			Surface->SetTranslucentSortPriority(-100);
		}
	}

	// Vespers has a nonzero planting origin. Match the two trunks in world
	// space so reordering the churchyard or planting new trees is safe.
	auto MoveTree = [Terrain](UInstancedStaticMeshComponent* Batch, const TCHAR* Species, FVector From, FVector Bank)
	{
		if (!Terrain || !Batch)
		{
			UE_LOG(LogTemp, Warning, TEXT("Hearth: Vespers %s planting or terrain missing"), Species);
			return;
		}
		const FVector Up(0., 0., 900.);
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(VespersBank), true);
		for (int32 Index = 0; Index < Batch->GetInstanceCount(); ++Index)
		{
			FTransform Tree;
			if (!Batch->GetInstanceTransform(Index, Tree, true)) { continue; }
			const FVector Root = Tree.GetLocation();
			if (FVector::DistSquared2D(Root, From) > 4.) { continue; }
			FHitResult OldSoil, NewSoil;
			if (!Terrain->LineTraceComponent(OldSoil, From + Up, From - Up, Query) ||
				!Terrain->LineTraceComponent(NewSoil, Bank + Up, Bank - Up, Query))
			{
				UE_LOG(LogTemp, Warning, TEXT("Hearth: missing ground at Vespers bend"));
				return;
			}
			const double Burial = OldSoil.ImpactPoint.Z - Root.Z;
			Tree.SetLocation(NewSoil.ImpactPoint - FVector(0., 0., Burial));
			// Update the existing instance and its physics body together.
			if (Batch->UpdateInstanceTransform(Index, Tree, true, true, true))
			{
				UE_LOG(LogTemp, Display, TEXT("Hearth: Vespers %s %d moved %s to %s, burial %.1f cm, pawn block %d"),
					Species, Index, *Root.ToCompactString(), *Tree.GetLocation().ToCompactString(), Burial,
					int32(Batch->IsQueryCollisionEnabled() && Batch->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block));
			}
			else { UE_LOG(LogTemp, Warning, TEXT("Hearth: failed to move Vespers %s %d"), Species, Index); }
			return;
		}
	};
	MoveTree(Firs, TEXT("fir"), FVector(10089., -1103., 0.), FVector(9900., -1250., 0.));
	MoveTree(Oaks, TEXT("oak"), FVector(9670., -778., 0.), FVector(9450., -872., 0.));
}
