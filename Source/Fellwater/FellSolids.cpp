#include "FellSolids.h"
#include "FellLevel.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
	bool IsSolidProp(FName Name)
	{
		// The chapel and village already use triangle collision for the open
		// doors and interior floors. Keep their profiles and moving parts intact.
		static const TSet<FName> Solids = {
			TEXT("tree_small_02_1k"), TEXT("spruce_full_01"), TEXT("spruce_half_01"),
			TEXT("spruce_half_02"), TEXT("spruce_half_01_low"), TEXT("SM_FallenFirTree"),
			TEXT("SM_ForestRootsA"), TEXT("SM_ForestRootsB"), TEXT("SM_MossyLog"),
			TEXT("SM_BrokenPineAssembly"), TEXT("SM_BrokenPineStump"), TEXT("SM_MossyStoneWallC_01"),
			TEXT("SM_IcelandicBoulder"), TEXT("SM_IcelandicMossyRocks"), TEXT("SM_HovsBeachRock"),
			TEXT("SM_MossyEmbankmentB")
		};
		return Solids.Contains(Name);
	}

	bool IsSteppingStone(const FVector& LocalSize, const FTransform& Pose)
	{
		// The beck uses the same four scans for fine gravel and metre-wide rocks.
		return (LocalSize * Pose.GetScale3D().GetAbs()).GetMax() >= 30.;
	}

	void SeparateStones(UInstancedStaticMeshComponent& Gravel)
	{
		const FVector Size = Gravel.GetStaticMesh()->GetBoundingBox().GetSize() * Gravel.GetComponentScale().GetAbs();
		TArray<FTransform> Stones;
		TArray<int32> Indices;
		for (int32 I = Gravel.GetInstanceCount() - 1; I >= 0; --I)
		{
			FTransform Pose;
			if (Gravel.GetInstanceTransform(I, Pose) && IsSteppingStone(Size, Pose))
			{
				Stones.Add(Pose);
				Indices.Add(I);
			}
		}
		if (Stones.IsEmpty()) { return; }
		if (Stones.Num() == Gravel.GetInstanceCount())
		{
			Gravel.SetCollisionProfileName(TEXT("BlockAll"), false);
			return;
		}

		// Collision applies to the whole ISM. Split mixed batches once, keeping
		// real instances so the story's crater can move the mesh and body together.
		if (!Gravel.RemoveInstances(Indices, true)) { return; }
		auto* Rocks = NewObject<UInstancedStaticMeshComponent>(Gravel.GetOwner());
		Rocks->SetMobility(Gravel.GetMobility());
		Rocks->SetupAttachment(&Gravel);
		Rocks->SetStaticMesh(Gravel.GetStaticMesh());
		for (int32 Slot = 0; Slot < Gravel.GetNumMaterials(); ++Slot)
		{
			Rocks->SetMaterial(Slot, Gravel.GetMaterial(Slot));
		}
		Rocks->SetCullDistances(Gravel.InstanceStartCullDistance, Gravel.InstanceEndCullDistance);
		Rocks->SetCastShadow(Gravel.CastShadow);
		Rocks->SetVisibleInRayTracing(Gravel.bVisibleInRayTracing);
		Rocks->SetCanEverAffectNavigation(false);
		Rocks->SetGenerateOverlapEvents(false);
		Rocks->SetCollisionProfileName(TEXT("BlockAll"), false);
		Rocks->AddInstances(Stones, false, false, false);
		Rocks->RegisterComponent();
	}
}

void FellSolids::Apply(UWorld& World)
{
	for (TActorIterator<AActor> Actor(&World); Actor; ++Actor)
	{
		if (Actor->ActorHasTag(FellLevel::DistantWood)) { continue; }
		TInlineComponentArray<UStaticMeshComponent*> Parts(*Actor);
		for (auto* Part : Parts)
		{
			const UStaticMesh* Mesh = Part->GetStaticMesh();
			if (!Mesh || (Part->IsQueryCollisionEnabled() && Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block))
			{
				continue;
			}
			if (IsSolidProp(Mesh->GetFName()))
			{
				Part->SetCollisionProfileName(TEXT("BlockAll"), false);
			}
			else if (Mesh->GetName().StartsWith(TEXT("SM_MossyStonesPack_")))
			{
				if (auto* Batch = Cast<UInstancedStaticMeshComponent>(Part)) { SeparateStones(*Batch); }
				else if (IsSteppingStone(Mesh->GetBoundingBox().GetSize(), Part->GetComponentTransform()))
				{
					Part->SetCollisionProfileName(TEXT("BlockAll"), false);
				}
			}
		}
	}
}

#if !UE_BUILD_SHIPPING
void FellSolids::Review(UWorld& World)
{
	int32 Tested = 0, Missing = 0, Gravel = 0;
	for (TActorIterator<AActor> Actor(&World); Actor; ++Actor)
	{
		if (Actor->ActorHasTag(FellLevel::DistantWood)) { continue; }
		TInlineComponentArray<UStaticMeshComponent*> Parts(*Actor);
		for (auto* Part : Parts)
		{
			const UStaticMesh* Mesh = Part->GetStaticMesh();
			if (!Mesh) { continue; }
			const bool bLoose = Mesh->GetName().StartsWith(TEXT("SM_MossyStonesPack_"));
			const bool bSolid = bLoose || IsSolidProp(Mesh->GetFName());
			const bool bBlocking = Part->IsQueryCollisionEnabled() && Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
			if (!bSolid && !bBlocking) { continue; }
			const UBodySetup* Setup = Mesh->GetBodySetup();
			const bool bGeometry = Setup && (Setup->AggGeom.GetElementCount() > 0 ||
				(!bSolid && Setup->GetCollisionTraceFlag() == CTF_UseComplexAsSimple));
			const auto* Batch = Cast<UInstancedStaticMeshComponent>(Part);
			const int32 Count = Batch ? Batch->GetInstanceCount() : 1;
			for (int32 I = 0; I < Count; ++I)
			{
				if (bLoose)
				{
					FTransform Pose = Part->GetComponentTransform();
					if (Batch) { Batch->GetInstanceTransform(I, Pose, true); }
					if (!IsSteppingStone(Mesh->GetBoundingBox().GetSize(), Pose)) { ++Gravel; continue; }
				}
				++Tested;
				const FBodyInstance* Body = Part->GetBodyInstance(NAME_None, false, Batch ? I : INDEX_NONE);
				if (!bGeometry || !bBlocking || !Body || !Body->IsValidBodyInstance() || Body->GetResponseToChannel(ECC_Pawn) != ECR_Block)
				{
					if (++Missing <= 5)
					{
						UE_LOG(LogTemp, Error, TEXT("FellSolids: missing pawn collision %s[%d]"), *Mesh->GetName(), I);
					}
				}
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("FellSolids: %s checked=%d missing=%d gravel=%d"), *World.GetMapName(), Tested, Missing, Gravel);
}
#endif
