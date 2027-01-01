#include "FellLeafContact.h"
#include "FellLevel.h"
#include "FellSoundscape.h"

#include "CollisionQueryParams.h"
#include "Components/DecalComponent.h"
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
	constexpr float TrackLifetime = 20.f * 60.f;

	FIntPoint CanopyTile(const FVector& P)
	{
		return FIntPoint(FMath::FloorToInt(P.X / 800.), FMath::FloorToInt(P.Y / 800.));
	}

	bool IsPlant(const UStaticMesh* Mesh)
	{
		if (!Mesh) { return false; }
		const FString Name = Mesh->GetName();
		return Name.StartsWith(TEXT("tree_small_02")) || Name.StartsWith(TEXT("SM_Bush_"))
			|| Name.StartsWith(TEXT("spruce_")) || Name.StartsWith(TEXT("SM_CreeperIvy_"));
	}

	const UStaticMesh* SurfaceMesh(const FHitResult& Hit)
	{
		const auto* Part = Cast<UStaticMeshComponent>(Hit.GetComponent());
		return Part && Part->IsVisible() ? Part->GetStaticMesh() : nullptr;
	}

	void FitFirstWindfall(UWorld& World)
	{
		// The original dressing in blackwater_woods.py follows an approximate
		// straight line. The scanned trunk tapers and bows away from that line.
		UInstancedStaticMeshComponent* Fir = nullptr;
		TArray<UInstancedStaticMeshComponent*> Fringe;
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			for (auto* Group : TInlineComponentArray<UInstancedStaticMeshComponent*>(*It))
			{
				if (!Group->GetStaticMesh()) { continue; }
				const FString Name = Group->GetStaticMesh()->GetName();
				if (Name == TEXT("SM_FallenFirTree"))
				{
					for (int32 I = 0; I < Group->GetInstanceCount(); ++I)
					{
						FTransform Pose;
						if (Group->GetInstanceTransform(I, Pose, true) &&
							Pose.GetLocation().Equals(FVector(723.,338.,414.), 8.)) { Fir = Group; break; }
					}
				}
				else if (Name == TEXT("SM_Branch_00") || Name == TEXT("SM_IcelandicMossClusters_02")
					|| Name.StartsWith(TEXT("SM_CreeperIvy_"))) { Fringe.Add(Group); }
			}
		}
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(WindfallFringe), true);
		const FBox Span(FVector(565.,-390.,275.), FVector(773.,358.,479.));
		int32 Fitted = 0, Removed = 0;
		for (auto* Group : Fringe)
		{
			const FString Name = Group->GetStaticMesh()->GetName();
			const bool Ivy = Name.StartsWith(TEXT("SM_CreeperIvy_"));
			TArray<int32> Loose;
			bool Changed = false;
			for (int32 I = Group->GetInstanceCount() - 1; I >= 0; --I)
			{
				FTransform Pose;
				if (!Group->GetInstanceTransform(I, Pose, true) || !Span.IsInside(Pose.GetLocation())) { continue; }
				const FVector P = Pose.GetLocation();
				const FVector Axis(723. - .105 * (338. - P.Y), P.Y, 414. - .14 * (338. - P.Y));
				const FVector Ray = Ivy ? FVector(-55.,0.,0.) : FVector(0.,0.,55.);
				FHitResult Hit;
				if (!Fir || Name == TEXT("SM_Branch_00") || !Fir->LineTraceComponent(Hit, Axis + Ray, Axis - Ray, Query)
					|| FVector::DistSquared(Hit.ImpactPoint, Axis) > FMath::Square(39.))
				{
					Loose.Add(I);
					continue;
				}
				Pose.SetLocation(Hit.ImpactPoint - Ray.GetSafeNormal() * (Ivy ? 4. : 2.5));
				if (Group->UpdateInstanceTransform(I, Pose, true, false, true)) { Changed = true; ++Fitted; }
			}
			if (!Loose.IsEmpty() && Group->RemoveInstances(Loose, true)) { Removed += Loose.Num(); }
			if (!Changed) { continue; }
			// Wind on inverted ivy cards moves the attached ends instead of the tips.
			if (Ivy) { Group->SetEvaluateWorldPositionOffset(false); }
			Group->MarkRenderStateDirty();
		}
		UE_LOG(LogFellLeafContact, Display, TEXT("Windfall: %d attachments seated, %d loose pieces removed"), Fitted, Removed);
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

AFellLeafContact* AFellLeafContact::Start(ACharacter& Walker)
{
	if (Walker.GetNetMode() == NM_DedicatedServer) { return nullptr; }
	if (FellLevel::IsBlackwater(Walker.GetWorld())) { FitFirstWindfall(*Walker.GetWorld()); }
	auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Dale/Wildlife/SM_BirchLeaf.SM_BirchLeaf"));
	auto* Collection = LoadObject<UMaterialParameterCollection>(nullptr,
		TEXT("/Game/Frostscape/WorldSettings/MPC_GlobalWind.MPC_GlobalWind"));
	FActorSpawnParameters Params;
	Params.Owner = &Walker;
	auto* Drift = Walker.GetWorld()->SpawnActor<AFellLeafContact>(Params);
	if (!Drift) { return nullptr; }
	Drift->BootMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Knight/M_Bootprint.M_Bootprint"));
#if WITH_EDITOR
	// Finish the decal permutation before the first step can show a fallback.
	if (Drift->BootMaterial) { Drift->BootMaterial->EnsureIsComplete(); }
#endif
	if (Collection) { Drift->Wind = Walker.GetWorld()->GetParameterCollectionInstance(Collection); }
	Drift->bReview = FParse::Param(FCommandLine::Get(), TEXT("BrushReview"))
		|| FParse::Param(FCommandLine::Get(), TEXT("HearthReview"))
		|| FParse::Param(FCommandLine::Get(), TEXT("RunReview"));
	Drift->bLeafReview = FParse::Param(FCommandLine::Get(), TEXT("LeafReview"));
	Drift->LastProbe = Walker.GetActorLocation();
	if (Mesh)
	{
		Drift->Batch->SetStaticMesh(Mesh);
		Drift->IndexPlants();
	}
	return Drift;
}

void AFellLeafContact::PlantBoot(const FHitResult& Floor, const FVector& Heading, bool bLeft, float Load, bool bRubber)
{
	if (!BootMaterial || !FellLevel::IsTerrain(Cast<UStaticMeshComponent>(Floor.GetComponent()))) { return; }
	const auto* Survey = GetOwner()->FindComponentByClass<UFellSoundscape>();
	if (!Survey) { return; }

	// The leg solver probes the sole centre and supplies the toe direction.
	const FMatrix Frame = FRotationMatrix::MakeFromXZ(-Floor.ImpactNormal, Heading);
	const FVector Center = Floor.ImpactPoint;
	using EGround = UFellSoundscape::EGround;
	const EGround Ground = Survey->GroundAt(Center);
	if (Ground == EGround::Water) { return; }
	const float Softness = Ground == EGround::Soil ? 1.f : Ground == EGround::Shingle ? .83f :
		Ground == EGround::Litter ? .69f : .42f;
	// Red mirrors the arch, green controls coverage, blue relief. Alpha 1
	// keeps the same leather welt as the hand-placed mountain tracks.
	const FLinearColor BootPressure(bLeft ? 0.f : 1.f, Softness * (.94f + .06f * Load), Softness, bRubber ? 0.f : 1.f);
	static const bool NightReview = !UE_BUILD_SHIPPING && FParse::Param(FCommandLine::Get(), TEXT("NightTrailReview"));
	const bool FirstSole = NightReview && !Tracks.ContainsByPredicate([&](const FBootMark& Other)
	{
		return Other.Pressure.A == BootPressure.A;
	});
	FBootMark& Mark = Tracks.Add_GetRef({Center, Frame.Rotator(), BootPressure, GetWorld()->GetTimeSeconds() + TrackLifetime, {}});
	ProjectBoot(Mark, TrackLifetime);
	if (bReview || FirstSole)
	{
		UE_LOG(LogFellLeafContact, Display, TEXT("Bootprint %s at %s pressure %.2f lifetime %.0fs sole=%s"),
			bLeft ? TEXT("L") : TEXT("R"), *Center.ToCompactString(), BootPressure.G, TrackLifetime,
			bRubber ? TEXT("traveler-rubber") : TEXT("knight-leather"));
	}
}

void AFellLeafContact::ProjectBoot(FBootMark& Mark, float Remaining)
{
	auto* Print = NewObject<UDecalComponent>(this);
	Print->DecalSize = Mark.Pressure.A < .5f ? FVector(3.6, 7.3, 16.4) : FVector(4., 8., 19.);
	Print->SetWorldLocationAndRotation(Mark.Center, Mark.Rotation);
	Print->SetSortOrder(3);
	Print->SetFadeScreenSize(.0045f);
	Print->SetDecalMaterial(BootMaterial);
	// Re-entering a fading track must not reset the clock or its opacity.
	FLinearColor Color = Mark.Pressure;
	Color.G *= FMath::Min(1.f, Remaining / 60.f);
	Print->SetDecalColor(Color);
	Print->RegisterComponent();
	Print->SetFadeOut(FMath::Max(0.f, Remaining - 60.f), FMath::Min(60.f, Remaining), false);
	Mark.Decal = Print;
}

void AFellLeafContact::UpdateTracks(const FVector& Center)
{
	// Retain the trail on journeys back across the map. Only nearby prints
	// need a render component, with hysteresis to avoid churn at the edge.
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextTrackUpdate) { return; }
	NextTrackUpdate = Now + .75;
	int32 Restored = 0;
	for (int32 I = Tracks.Num() - 1; I >= 0; --I)
	{
		FBootMark& Mark = Tracks[I];
		const double Remaining = Mark.Expires - Now;
		const double DistanceSq = FVector::DistSquared(Center, Mark.Center);
		if (Remaining <= 0. || DistanceSq > FMath::Square(4000.))
		{
			if (auto* Print = Mark.Decal.Get()) { Print->DestroyComponent(); Mark.Decal.Reset(); }
			if (Remaining <= 0.) { Tracks.RemoveAtSwap(I, 1, EAllowShrinking::No); }
		}
		else if (!Mark.Decal.IsValid() && DistanceSq < FMath::Square(3400.))
		{
			ProjectBoot(Mark, float(Remaining));
			++Restored;
		}
	}
	if (bReview && Restored) { UE_LOG(LogFellLeafContact, Display, TEXT("Restored %d bootprints"), Restored); }
}

void AFellLeafContact::PressGrass(const FLinearColor& Left, const FLinearColor& Right, FVector Forward)
{
	if (!Wind) { return; }
	static const FName L(TEXT("BrushLeftSole")), R(TEXT("BrushRightSole")), Motion(TEXT("BrushMotion"));
	const bool bLeft = Wind->SetVectorParameterValue(L, Left);
	const bool bRight = Wind->SetVectorParameterValue(R, Right);
	if (bReview && FMath::Abs(Left.A - Right.A) > .95f && !bReportedStep)
	{
		bReportedStep = true;
		UE_LOG(LogFellLeafContact, Display, TEXT("Boot pressure: left %.2f right %.2f, material inputs %d/%d"),
			Left.A, Right.A, int32(bLeft), int32(bRight));
	}
	Wind->SetVectorParameterValue(Motion, FLinearColor(Push.X, Push.Y, Forward.X, Forward.Y));
}

void AFellLeafContact::Bend(const ACharacter& Walker, float Step, bool bReset)
{
	if (!Wind) { return; }
	static const FName Boots(TEXT("BrushBoots")), Stride(TEXT("BrushStride"));
	static const FName Trail(TEXT("BrushTrail"));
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
		FGrassSample Newer{Now,Here};
		for (int32 I = Path.Num()-1; I >= 0; --I)
		{
			const FGrassSample& Older = Path[I];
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
		if (It->ActorHasTag(FellLevel::DistantWood)) { continue; }
		TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
		for (UStaticMeshComponent* Part : Parts)
		{
			UStaticMesh* Mesh = Part->GetStaticMesh();
			if (!Part->IsVisible() || !IsPlant(Mesh)) { continue; }
			if (!Models.Contains(Mesh))
			{
				Models.Add(Mesh, Canopies.Num());
				FCanopy& Canopy = Canopies.AddDefaulted_GetRef();
				Canopy.Sample(*Mesh);
				if (Canopy.Points.IsEmpty())
				{
					UE_LOG(LogFellLeafContact, Warning, TEXT("No CPU leaf samples for %s"), *Mesh->GetName());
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

bool AFellLeafContact::LeavesAtEye(const FVector& Eye) const
{
	const auto* Nearby = Tiles.Find(CanopyTile(Eye));
	if (!Nearby) { return false; }
	for (const int32 Index : *Nearby)
	{
		const FPlant& Plant = Plants[Index];
		if (!Plant.Reach.IsInsideOrOn(Eye)) { continue; }
		for (const FVector3f& Point : Canopies[Plant.Canopy].Points)
		{
			if (FVector::DistSquared(Eye, Plant.Transform.TransformPosition(FVector(Point))) < FMath::Square(BrushRadius))
			{
				return true;
			}
		}
	}
	return false;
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

void AFellLeafContact::StrikeBranch(const UStaticMesh& Mesh, const FVector& Point, const FVector& Velocity)
{
	for (const FCanopy& Canopy : Canopies)
	{
		if (Canopy.Name != Mesh.GetFName()) { continue; }
		Release(Canopy, Point, Velocity.GetClampedToMaxSize(640.), true);
		NextBurst = GetWorld()->GetTimeSeconds() + .3;
		if (auto* Sound = GetOwner()->FindComponentByClass<UFellSoundscape>())
		{
			Sound->BrushPast(500.f);
		}
		return;
	}
}

void AFellLeafContact::Release(const FCanopy& Canopy, const FVector& Point, const FVector& Velocity, bool bCut)
{
	if (Leaves.IsEmpty())
	{
		Leaves.SetNum(24);
		Poses.Init(FTransform(FQuat::Identity, Point, FVector(.0001)), Leaves.Num());
		Previous = Poses;
	}
	const int32 Count = bCut ? Random.RandRange(6, 9) : Random.RandRange(2, Velocity.Size() > 300. ? 5 : 3);
	int32 Spawned = 0;
	for (int32 I = 0; I < Leaves.Num() && Spawned < Count; ++I)
	{
		FLeaf& Leaf = Leaves[I];
		if (Leaf.bFlying || Leaf.RestRemaining > 0.) { continue; }
		++Spawned;
		Leaf.bFlying = true;
		Leaf.bCut = bCut;
		Leaf.ReleaseZ = Point.Z;
		Leaf.Phase = Random.FRand() * UE_TWO_PI;
		const FVector Side(FMath::Cos(Leaf.Phase), FMath::Sin(Leaf.Phase), 0.);
		Leaf.Velocity = .38 * Velocity + Side * Random.FRandRange(38.f, 125.f) + FVector::UpVector * Random.FRandRange(24.f, 105.f);
		const FVector Shape = Canopy.bNeedles ? FVector(.65, .11, .4) : FVector::OneVector;
		Leaf.Scale = Shape * Random.FRandRange(.67f, 1.05f);
		Poses[I] = FTransform(FQuat::Identity, Point + Side * 4., Leaf.Scale);
		Previous[I] = Poses[I];
	}
	Released += Spawned;
	if (bLeafReview && bCut)
	{
		UE_LOG(LogFellLeafContact, Display, TEXT("LeafReview: cut %s spawned=%d at %s"),
			*Canopy.Name.ToString(), Spawned, *Point.ToCompactString());
	}
	if (bReview)
	{
		UE_LOG(LogFellLeafContact, Display, TEXT("mesh=%s contact=%s spawned=%d total=%d"),
			*Canopy.Name.ToString(), *Point.ToCompactString(), Spawned, Released);
	}
}

bool AFellLeafContact::CanSettle(const FHitResult& Hit)
{
	const UStaticMesh* Mesh = SurfaceMesh(Hit);
	return Mesh && !Hit.bStartPenetrating && Hit.ImpactNormal.Z >= .64 && !IsPlant(Mesh);
}

void AFellLeafContact::Animate(double Step, const FVector& Center)
{
	if (Leaves.IsEmpty()) { return; }
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(FellContactLeaf), true, GetOwner());
	const FCollisionQueryParams Trunks(SCENE_QUERY_STAT(FellContactTrunk), false, GetOwner());
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	bool bActive = false;
	for (int32 I = 0; I < Leaves.Num(); ++I)
	{
		FLeaf& Leaf = Leaves[I];
		FTransform& Pose = Poses[I];
		// Let long drops finish at full size. Retire debris that leaves the
		// local area (for example over a cliff or beyond the map edge).
		if (FVector::DistSquared(Pose.GetLocation(), Center) > FMath::Square(3000.)) { Leaf.bFlying = false; }
		if (!Leaf.bFlying)
		{
			Leaf.RestRemaining -= Step;
			if (Leaf.RestRemaining > 0.)
			{
				bActive = true;
				Pose.SetScale3D(Leaf.Scale * FMath::SmoothStep(0., .5, Leaf.RestRemaining));
			}
			else { Pose = FTransform(FQuat::Identity, Center, FVector(.0001)); }
			continue;
		}
		bActive = true;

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
		bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Static, Query);
		// Painted leaf cards can face up and their transparent parts also hit.
		// Retry only those contacts against the fitted trunk collision.
		if (bHit && IsPlant(SurfaceMesh(Hit)))
		{
			bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Static, Trunks);
		}
		if (!bHit || Hit.bStartPenetrating || !SurfaceMesh(Hit))
		{
			Pose.SetLocation(End);
			continue;
		}
		Pose.SetLocation(Hit.ImpactPoint + Hit.ImpactNormal * .35);
		if (Leaf.Velocity.Z > 0. || !CanSettle(Hit))
		{
			Leaf.Velocity = FVector::VectorPlaneProject(Leaf.Velocity, Hit.ImpactNormal);
			continue;
		}
		Leaf.bFlying = false;
		Leaf.RestRemaining = Random.FRandRange(1.3f, 2.6f);
		Pose.SetRotation(FRotationMatrix::MakeFromZX(Hit.ImpactNormal, FRotator(0., Yaw, 0.).Vector()).ToQuat());
		if (bLeafReview && Leaf.bCut)
		{
			UE_LOG(LogFellLeafContact, Display, TEXT("LeafReview: landed slot=%d surface=%s drop=%.1fcm normalZ=%.2f at %s"),
				I, *GetNameSafe(SurfaceMesh(Hit)),
				Leaf.ReleaseZ - Hit.ImpactPoint.Z, Hit.ImpactNormal.Z, *Hit.ImpactPoint.ToCompactString());
		}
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
	UpdateTracks(Center);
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
