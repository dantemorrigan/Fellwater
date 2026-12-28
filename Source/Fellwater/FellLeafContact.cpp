#include "FellLeafContact.h"
#include "FellSoundscape.h"

#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "StaticMeshResources.h"

DEFINE_LOG_CATEGORY_STATIC(LogFellLeafContact, Log, All);

namespace
{
	constexpr double BrushRadius = 48.;

	FIntPoint CanopyTile(const FVector& P)
	{
		return FIntPoint(FMath::FloorToInt(P.X / 800.), FMath::FloorToInt(P.Y / 800.));
	}
}

AFellLeafContact::AFellLeafContact()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	Batch = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Loose leaves"));
	SetRootComponent(Batch);
	Batch->SetMobility(EComponentMobility::Movable);
	Batch->SetCanEverAffectNavigation(false);
	Batch->SetCollisionProfileName(TEXT("NoCollision"));
	Batch->SetGenerateOverlapEvents(false);
	Batch->SetCastShadow(false);
	Batch->SetVisibleInRayTracing(false);
	Batch->SetReceivesDecals(false);
}

void AFellLeafContact::Start(ACharacter& Walker)
{
	if (Walker.GetNetMode() == NM_DedicatedServer) { return; }
	auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Dale/Wildlife/SM_BirchLeaf.SM_BirchLeaf"));
	auto* Collection = LoadObject<UMaterialParameterCollection>(nullptr,
		TEXT("/Game/Frostscape/WorldSettings/MPC_GlobalWind.MPC_GlobalWind"));
	FActorSpawnParameters Params;
	Params.Owner = &Walker;
	auto* Drift = Walker.GetWorld()->SpawnActor<AFellLeafContact>(Params);
	if (!Drift) { return; }
	if (Collection) { Drift->Wind = Walker.GetWorld()->GetParameterCollectionInstance(Collection); }
	Drift->bReview = FParse::Param(FCommandLine::Get(), TEXT("BrushReview"));
	Drift->LastProbe = Walker.GetActorLocation();
	if (Mesh)
	{
		Drift->Batch->SetStaticMesh(Mesh);
		Drift->IndexPlants();
	}
}

void AFellLeafContact::Bend(const ACharacter& Walker, float Step, bool bReset)
{
	if (!Wind) { return; }
	static const FName Boots(TEXT("BrushBoots")), Stride(TEXT("BrushStride"));
	static const FName Trail(TEXT("BrushTrail")), Motion(TEXT("BrushMotion"));
	if (bReset)
	{
		Path.Reset();
		Push = FVector::ZeroVector;
		Pressure = 1.f;
		Wind->SetVectorParameterValue(Boots, FLinearColor::Transparent);
		return;
	}

	const FVector Feet = Walker.GetActorLocation() - FVector::UpVector * Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Speed = Walker.GetVelocity();
	const bool bGround = Walker.GetCharacterMovement()->IsMovingOnGround();
	const float Weight = bGround ? 1.f + .18f * FMath::Min(1.f, float(Speed.Size2D()/505.)) : .06f;
	Pressure = FMath::Lerp(Pressure, Weight, 1.f - FMath::Exp(-30.f * Step));
	const FVector Horizontal(Speed.X,Speed.Y,0.);
	Push = FMath::Lerp(Push, (Horizontal/250.).GetClampedToMaxSize(1.), 1. - FMath::Exp(-13. * Step));
	const double Now = GetWorld()->GetTimeSeconds();
	const FLinearColor Here(Feet.X,Feet.Y,Feet.Z,Pressure);
	// A short time history keeps the bent strip on the ground through turns.
	// Sample by age, independently of frame rate, and discard it on travel.
	if (Path.IsEmpty() || Now - Path.Last().Time >= 1./40.)
	{
		Path.Add({Now,Here});
		while (Path.Num() > 1 && Path[1].Time < Now - .67) { Path.RemoveAt(0,1,EAllowShrinking::No); }
	}
	auto AtAge = [this, Now, Here](double Age)
	{
		const double At = Now - Age;
		FFootprint Newer{Now,Here};
		for (int32 I = Path.Num()-1; I >= 0; --I)
		{
			const FFootprint& Older = Path[I];
			if (Older.Time <= At)
			{
				const float T = float((At - Older.Time) / (Newer.Time - Older.Time));
				return FMath::Lerp(Older.PositionAndWeight,Newer.PositionAndWeight,T);
			}
			Newer = Older;
		}
		return Path[0].PositionAndWeight;
	};
	Wind->SetVectorParameterValue(Stride, AtAge(.21));
	Wind->SetVectorParameterValue(Trail, AtAge(.67));
	Wind->SetVectorParameterValue(Motion, FLinearColor(Push.X,Push.Y,0.f,0.f));
	const bool bSet = Wind->SetVectorParameterValue(Boots, Here);
	if (bReview && Path.Num() == 1 && Path[0].Time == Now)
	{
		UE_LOG(LogFellLeafContact, Display, TEXT("Brush active=%d at %s"), int32(bSet), *Feet.ToCompactString());
	}
}

void AFellLeafContact::FCanopy::Sample(const UStaticMesh& Mesh)
{
	Name = Mesh.GetFName();
	bNeedles = Mesh.GetName().StartsWith(TEXT("spruce_"));
	const FStaticMeshRenderData* Data = Mesh.GetRenderData();
	const FStaticMeshLODResources* Lod = Data ? Data->GetCurrentFirstLOD(0) : nullptr;
	if (!Lod || !Lod->IndexBuffer.GetAllowCPUAccess()) { return; }
	const auto& Positions = Lod->VertexBuffers.PositionVertexBuffer;
	if (!Positions.GetAllowCPUAccess() || !Positions.GetVertexData()) { return; }
	const FIndexArrayView Indices = Lod->IndexBuffer.GetArrayView();
	// A card centre is a better estimate of the painted leaf than its transparent corners.
	// Keep only one sample per small local cell, shared by all instances of this mesh.
	TSet<FIntVector> Occupied;
	for (const auto& Section : Lod->Sections)
	{
		const UMaterialInterface* Mat = Mesh.GetMaterial(Section.MaterialIndex);
		const FString Slot = GetNameSafe(Mat);
		if (!Slot.Contains(TEXT("Leaves")) && !Slot.Contains(TEXT("Leaf")) &&
			!Slot.Contains(TEXT("Ivy")) && !Slot.Contains(TEXT("Canopy"))) { continue; }
		const int32 End = Section.FirstIndex + 3 * Section.NumTriangles;
		if (End > Indices.Num()) { continue; }
		for (int32 I = Section.FirstIndex; I < End; I += 3)
		{
			const FVector3f P = (Positions.VertexPosition(Indices[I]) + Positions.VertexPosition(Indices[I+1])
				+ Positions.VertexPosition(Indices[I+2])) / 3.f;
			const FIntVector Cell(FMath::FloorToInt(P.X / 10.f), FMath::FloorToInt(P.Y / 10.f), FMath::FloorToInt(P.Z / 10.f));
			bool bExists = false;
			Occupied.Add(Cell, &bExists);
			if (bExists) { continue; }
			Points.Add(P);
			Bounds += FVector(P);
		}
	}
}

void AFellLeafContact::IndexPlants()
{
	TMap<UStaticMesh*, int32> Models;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
		for (UStaticMeshComponent* Part : Parts)
		{
			UStaticMesh* Mesh = Part->GetStaticMesh();
			if (!Mesh || !Part->IsVisible()) { continue; }
			const FString Name = Mesh->GetName();
			if (Name != TEXT("tree_small_02_1k") && !Name.StartsWith(TEXT("SM_Bush_")) &&
				!Name.StartsWith(TEXT("spruce_")) && !Name.StartsWith(TEXT("SM_CreeperIvy_"))) { continue; }
			if (!Models.Contains(Mesh))
			{
				Models.Add(Mesh, Canopies.Num());
				FCanopy& Canopy = Canopies.AddDefaulted_GetRef();
				Canopy.Sample(*Mesh);
				if (Canopy.Points.IsEmpty())
				{
					UE_LOG(LogFellLeafContact, Warning, TEXT("No CPU leaf samples for %s"), *Name);
				}
			}
			const int32 Index = Models[Mesh];
			if (Canopies[Index].Points.IsEmpty()) { continue; }
			auto* Group = Cast<UInstancedStaticMeshComponent>(Part);
			const int32 Count = Group ? Group->GetInstanceCount() : 1;
			for (int32 I = 0; I < Count; ++I)
			{
				FTransform Pose = Part->GetComponentTransform();
				if (Group && !Group->GetInstanceTransform(I, Pose, true)) { continue; }
				const FBox Reach = Canopies[Index].Bounds.TransformBy(Pose).ExpandBy(FVector(BrushRadius, BrushRadius, 106.));
				const int32 Plant = Plants.Add({Pose, Reach, Index});
				const FIntPoint Min = CanopyTile(Reach.Min), Max = CanopyTile(Reach.Max);
				for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
				{
					for (int32 X = Min.X; X <= Max.X; ++X) { Tiles.FindOrAdd(FIntPoint(X, Y)).Add(Plant); }
				}
			}
		}
	}
	if (bReview)
	{
		UE_LOG(LogFellLeafContact, Display, TEXT("Indexed plants=%d meshes=%d tiles=%d"), Plants.Num(), Canopies.Num(), Tiles.Num());
	}
}

void AFellLeafContact::Probe(const FVector& Center, const FVector& Velocity)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const auto* Nearby = Tiles.Find(CanopyTile(Center));
	if (!Nearby || Now < NextBurst) { return; }
	const FVector Direction = Velocity.GetSafeNormal();
	// Same upright capsule as the walker, extended by 16 cm for the arms and wind.
	double Best = -5.;
	FVector Contact = FVector::ZeroVector;
	FPlant* Touched = nullptr;
	for (const int32 Index : *Nearby)
	{
		FPlant& Plant = Plants[Index];
		if (Now < Plant.Ready || !Plant.Reach.IsInsideOrOn(Center)) { continue; }
		for (const FVector3f& Sample : Canopies[Plant.Canopy].Points)
		{
			const FVector Point = Plant.Transform.TransformPosition(FVector(Sample));
			FVector Offset = Point - Center;
			const double Forward = Offset.Dot(Direction);
			if (Forward <= Best || Offset.Z < -86.) { continue; } // Skip leaves buried at boot level.
			Offset.Z -= FMath::Clamp(Offset.Z, -58., 58.);
			if (Offset.SizeSquared() >= BrushRadius * BrushRadius) { continue; }
			Best = Forward;
			Contact = Point;
			Touched = &Plant;
		}
	}
	if (Touched)
	{
		Touched->Ready = Now + 1.7;
		NextBurst = Now + .30;
		Release(Canopies[Touched->Canopy], Contact, Velocity);
		if (auto* Sound = GetOwner()->FindComponentByClass<UFellSoundscape>())
		{
			Sound->BrushPast(float(Velocity.Size()));
		}
	}
}

void AFellLeafContact::Release(const FCanopy& Canopy, const FVector& Point, const FVector& Velocity)
{
	if (Leaves.IsEmpty())
	{
		Leaves.SetNum(24);
		Poses.Init(FTransform(FQuat::Identity, Point, FVector(.0001)), Leaves.Num());
		Previous = Poses;
	}
	const int32 Count = Random.RandRange(2, Velocity.Size() > 300. ? 5 : 3);
	int32 Spawned = 0;
	for (int32 I = 0; I < Leaves.Num() && Spawned < Count; ++I)
	{
		FLeaf& Leaf = Leaves[I];
		if (Leaf.Remaining > 0.) { continue; }
		++Spawned;
		Leaf.Remaining = 5.;
		Leaf.bLanded = false;
		Leaf.Phase = Random.FRand() * UE_TWO_PI;
		const FVector Side(FMath::Cos(Leaf.Phase), FMath::Sin(Leaf.Phase), 0.);
		Leaf.Velocity = .38 * Velocity + Side * Random.FRandRange(38.f, 125.f) + FVector::UpVector * Random.FRandRange(24.f, 105.f);
		const FVector Shape = Canopy.bNeedles ? FVector(.65, .11, .4) : FVector::OneVector;
		Leaf.Scale = Shape * Random.FRandRange(.67f, 1.05f);
		Poses[I] = FTransform(FQuat::Identity, Point + Side * 4., Leaf.Scale);
		Previous[I] = Poses[I];
	}
	Released += Spawned;
	if (bReview)
	{
		UE_LOG(LogFellLeafContact, Display, TEXT("mesh=%s contact=%s spawned=%d total=%d"),
			*Canopy.Name.ToString(), *Point.ToCompactString(), Spawned, Released);
	}
}

void AFellLeafContact::Animate(double Step, const FVector& Center)
{
	if (Leaves.IsEmpty()) { return; }
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(FellContactLeaf), true, GetOwner());
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	bool bActive = false;
	for (int32 I = 0; I < Leaves.Num(); ++I)
	{
		FLeaf& Leaf = Leaves[I];
		FTransform& Pose = Poses[I];
		Leaf.Remaining -= Step;
		if (Leaf.Remaining <= 0.)
		{
			Pose = FTransform(FQuat::Identity, Center, FVector(.0001));
			continue;
		}
		bActive = true;
		Pose.SetScale3D(Leaf.Scale * FMath::SmoothStep(0., .5, Leaf.Remaining));
		if (Leaf.bLanded) { continue; }

		// Drag blends the shoulder impulse into a fluttering descent along the valley wind.
		Leaf.Phase += Step * 6.;
		const double Sway = FMath::Sin(Leaf.Phase);
		const FVector Drift(26. + 40. * FMath::Cos(Leaf.Phase), 9.4 + 67. * Sway, -98. + 18. * Sway);
		Leaf.Velocity = Drift + (Leaf.Velocity - Drift) * FMath::Exp(-7.5 * Step);
		const FVector Start = Pose.GetLocation();
		const FVector End = Start + Leaf.Velocity * Step;
		const double Yaw = 38. * Leaf.Phase;
		Pose.SetRotation(FRotator(41. * Sway, Yaw, 59. * FMath::Cos(Leaf.Phase * 1.7)).Quaternion());
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Static, Query))
		{
			Pose.SetLocation(End);
			continue;
		}
		Pose.SetLocation(Hit.ImpactPoint + Hit.ImpactNormal * .8);
		if (Hit.ImpactNormal.Z < .35)
		{
			Leaf.Velocity = FVector::VectorPlaneProject(Leaf.Velocity, Hit.ImpactNormal);
			continue;
		}
		Leaf.bLanded = true;
		Leaf.Remaining = FMath::Min(Leaf.Remaining, double(Random.FRandRange(1.3f, 2.6f)));
		Pose.SetRotation(FRotationMatrix::MakeFromZX(Hit.ImpactNormal, FRotator(0., Yaw, 0.).Vector()).ToQuat());
		if (bReview && !bReportedLanding)
		{
			UE_LOG(LogFellLeafContact, Display, TEXT("First landing at %s"), *Hit.ImpactPoint.ToCompactString());
			bReportedLanding = true;
		}
	}
	if (!bActive)
	{
		Batch->ClearInstances();
		Leaves.Reset();
		return;
	}
	if (!Batch->GetInstanceCount())
	{
		Batch->AddInstances(Poses, false, false, false);
		Batch->SetHasPerInstancePrevTransforms(true);
	}
	else { Batch->BatchUpdateInstancesTransforms(0, Poses, Previous); }
	Previous = Poses;
}

void AFellLeafContact::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* Walker = Cast<ACharacter>(GetOwner());
	if (!IsValid(Walker)) { Destroy(); return; }
	const FVector Center = Walker->GetActorLocation();
	const double Travel = FVector::DistSquared(LastProbe, Center);
	const bool bReset = Walker->GetCharacterMovement()->MovementMode == MOVE_None || Travel > 100. * 100.;
	Bend(*Walker, DeltaSeconds, bReset);
	if (bReset)
	{
		// Viewpoint travel and the loading cameras are not steps through the plants.
		if (!Leaves.IsEmpty()) { Batch->ClearInstances(); Leaves.Reset(); }
		LastProbe = Center;
		NextBurst = 0.;
		return;
	}
	if (Travel >= 7. * 7.)
	{
		LastProbe = Center;
		const FVector Velocity = Walker->GetVelocity();
		if (!Velocity.IsNearlyZero()) { Probe(Center, Velocity); }
	}
	Animate(FMath::Min(.05, double(DeltaSeconds)), Center);
}
