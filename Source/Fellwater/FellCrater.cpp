#include "FellCrater.h"

#include "ComponentReregisterContext.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
	void SetSurvey(UStaticMeshComponent* Surface, UStaticMesh* Mesh)
	{
		// Static actors cannot change their geometry while registered.
		// Registration rebuilds Chaos collision from the new triangle mesh.
		FComponentReregisterContext Reregister(Surface);
		Surface->SetStaticMesh(Mesh);
	}

	void SettleStones(UFellCraterState& State, FVector Target)
	{
		// The original beck contains a large boulder at (23,7.1) and
		// scattered shingle. Re-seat the actual instances on the new bed.
		TSet<UInstancedStaticMeshComponent*> Changed;
		for (TActorIterator<AActor> Actor(State.GetWorld()); Actor; ++Actor)
		{
			TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(*Actor);
			for (auto* Group : Groups)
			{
				const UStaticMesh* Mesh = Group->GetStaticMesh();
				if (!Mesh || !Mesh->GetName().StartsWith(TEXT("SM_MossyStonesPack"))) { continue; }
				for (int32 I : Group->GetInstancesOverlappingSphere(Target,240.f,true))
				{
					FTransform Rest;
					if (!Group->GetInstanceTransform(I,Rest,true)) { continue; }
					FVector At = Rest.GetLocation();
					const FVector Offset = At-Target;
					if (Offset.Size2D() > 230.) { continue; }
					const double Span = Mesh->GetBoundingBox().GetSize().Y*Rest.GetScale3D().Y;
					// Leave the upstream approach and the slope around the pool
					// clear. The displaced boulder rests beyond the downstream lip.
					if (Span > 60.) { At = Target + FVector(225,-104,0); }
					else if (Offset.Size2D() < 44.)
					{
						At += FVector(Offset.X,Offset.Y,0).GetSafeNormal(UE_SMALL_NUMBER,FVector::ForwardVector)*53.;
					}
					FHitResult Contact;
					if (!State.Land->LineTraceComponent(Contact,At+FVector(0,0,210),At-FVector(0,0,210),
						FCollisionQueryParams(SCENE_QUERY_STAT(BedContact),true))) { continue; }
					State.Stones.Add({Group,I,Rest});
					FTransform Pose = Rest;
					const double Burial = Span > 20. ? .29 : .16;
					Pose.SetLocation(Contact.ImpactPoint-FVector(0,0,Span*Burial));
					Group->UpdateInstanceTransform(I,Pose,true,false,true);
					Changed.Add(Group);
				}
			}
		}
		for (auto* Group : Changed) { Group->MarkRenderStateDirty(); }
	}
}

void FFellCrater::Prepare(APawn* Walker)
{
	if (!Walker || Walker->FindComponentByClass<UFellCraterState>()) { return; }
	auto* State = NewObject<UFellCraterState>(Walker);
	State->RegisterComponent();
	for (TActorIterator<AStaticMeshActor> Actor(Walker->GetWorld()); Actor; ++Actor)
	{
		auto* Part = Actor->GetStaticMeshComponent();
		if (!Part->GetStaticMesh()) { continue; }
		const FName Name = Part->GetStaticMesh()->GetFName();
		if (Name == TEXT("SM_Dale")) { State->Land = Part; }
		if (Name == TEXT("SM_Beck")) { State->Water = Part; }
	}
	if (!State->Land || !State->Water) { return; }
	State->OriginalBed = State->Land->GetStaticMesh();
	State->OriginalFlow = State->Water->GetStaticMesh();
	State->Scar = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Dale/SM_DaleCrater.SM_DaleCrater"));
	State->Pool = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Dale/SM_BeckCrater.SM_BeckCrater"));
	if (State->Scar && State->Scar->GetBodySetup())
	{
		State->Scar->GetBodySetup()->CreatePhysicsMeshes();
	}
}

void FFellCrater::Strike(APawn* Walker, FVector Target)
{
	auto* State = Walker ? Walker->FindComponentByClass<UFellCraterState>() : nullptr;
	if (!State || !State->Scar || !State->Pool || !IsValid(State->Land) || !IsValid(State->Water))
	{
		UE_LOG(LogTemp,Error,TEXT("FellCrater: missing valley survey or impact meshes"));
		return;
	}
	if (State->Land->GetStaticMesh() == State->Scar) { return; }
	SetSurvey(State->Land,State->Scar);
	SetSurvey(State->Water,State->Pool);
	SettleStones(*State,Target);
	auto* Surface = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Fire/M_Ash.M_Ash"));
	State->Ash = UGameplayStatics::SpawnDecalAtLocation(Walker,Surface,FVector(61,132,119),
		Target-FVector(0,0,33),FRotator(-90,0,23));
	if (State->Ash)
	{
		State->Ash->SetFadeScreenSize(.0005f);
		if (auto* Ash = State->Ash->CreateDynamicMaterialInstance())
		{
			Ash->SetScalarParameterValue(TEXT("Heat"),0.f);
		}
	}
	UE_LOG(LogTemp,Display,TEXT("FellCrater: %s, %s, %d stones reseated"),
		*GetNameSafe(State->Land->GetStaticMesh()),*GetNameSafe(State->Water->GetStaticMesh()),State->Stones.Num());
}

void FFellCrater::Reset(APawn* Walker)
{
	auto* State = Walker ? Walker->FindComponentByClass<UFellCraterState>() : nullptr;
	if (!State) { return; }
	if (IsValid(State->Land) && State->OriginalBed && State->Land->GetStaticMesh() == State->Scar)
	{
		SetSurvey(State->Land,State->OriginalBed);
	}
	if (IsValid(State->Water) && State->OriginalFlow && State->Water->GetStaticMesh() == State->Pool)
	{
		SetSurvey(State->Water,State->OriginalFlow);
	}
	for (const auto& Stone : State->Stones)
	{
		if (Stone.Group.IsValid()) { Stone.Group->UpdateInstanceTransform(Stone.Index,Stone.Rest,true,true,true); }
	}
	if (IsValid(State->Ash)) { State->Ash->DestroyComponent(); }
	State->DestroyComponent();
}
