#include "FellRoadCanopy.h"

#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

namespace RoadCanopy
{
	struct FPlant
	{
		FName Mesh;
		int32 SavedEnd;
		int32 End;
		int32 Wind;
		UInstancedStaticMeshComponent* Group = nullptr;
		TArray<FTransform> NewRoots;
	};

	// Reserve the view past the front wing when the driver turns back
	// from the path. The projected bounds include wind and leaf overhang.
	int32 TrimBay(UInstancedStaticMeshComponent& Batch)
	{
		const UStaticMesh* Mesh = Batch.GetStaticMesh();
		const FString Name = Mesh->GetName();
		if (!Name.Contains(TEXT("Bush")) && !Name.Contains(TEXT("Fern")) &&
			!Name.Contains(TEXT("Shrub")) && !Name.Contains(TEXT("Sapling"))) { return 0; }
		const FBox Corner(FVector(-612.,-515.,24.),FVector(-52.,-172.,215.));
		const FBox Bounds = Mesh->GetBoundingBox();
		TArray<int32> Trim;
		for (int32 I=0; I<Batch.GetInstanceCount(); ++I)
		{
			FTransform Pose;
			if (!Batch.GetInstanceTransform(I,Pose,true)) { continue; }
			const FVector P = Pose.GetLocation();
			if (FMath::Abs(P.Y+340.) > 800. || FMath::Abs(P.X+280.) > 800.) { continue; }
			if (Corner.Intersect(Bounds.TransformBy(Pose))) { Trim.Add(I); }
		}
		if (!Trim.IsEmpty()) { Batch.RemoveInstances(Trim); }
		return Trim.Num();
	}

	// The car survey ends at the parking space. Continue along the two
	// bends visible beyond it, using the last knots from forest_road.PLAN.
	double SouthBankX(double Y)
	{
		const double S = -Y;
		const double Tangent = -3840. / 18500.;
		return S < 10000.
			? FMath::CubicInterp(-960., 0., -960., 9000. * Tangent, (S - 1000.) / 9000.)
			: FMath::CubicInterp(-960., 9500. * Tangent, -4800., -3840., (S - 10000.) / 9500.);
	}
}

void FellRoadCanopy(UWorld& World, TConstArrayView<FVector3f> Road, UStaticMeshComponent* Surface)
{
	using namespace RoadCanopy;
	if (Road.IsEmpty() || UGameplayStatics::GetCurrentLevelName(&World, true) != TEXT("GreenForest")) { return; }

	// GreenForest uses ordinary ISMs. The spruce masters don't consume
	// PerInstanceFadeAmount, so the old 115/157 m limits cut whole silhouettes.
	// Stagger the limits in the mist and leave the outer belt on its low mesh.
	enum { Spruce, Fir, Oak, Distant, Thorn, Bush, Fern, Bracken };
	FPlant Plants[] = {
		{ TEXT("spruce_half_01"),     11500, 25300, 7900 },
		{ TEXT("spruce_full_01"),     11500, 26400, 7900 },
		{ TEXT("tree_small_02_1k"),   11500, 23700, 7000 },
		{ TEXT("spruce_half_01_low"), 15700, 29500, 5400 },
		{ TEXT("SM_Bush_A"),           6300,  9100, 3200 },
		{ TEXT("SM_Bush_C"),           6300,  9800, 3200 },
		{ TEXT("SM_FernB_00"),         6300,  6300, 2500 },
		{ TEXT("SM_FernB_03"),         6300,  6300, 2500 }
	};
	int32 Groups = 0, Trimmed = 0;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Batches(*It);
		for (auto* Batch : Batches)
		{
			if (!Batch->GetStaticMesh()) { continue; }
			Trimmed += TrimBay(*Batch);
			int32 Start, End;
			Batch->GetCullDistances(Start, End);
			for (auto& Plant : Plants)
			{
				if (Plant.Mesh != Batch->GetStaticMesh()->GetFName() ||
					End != Plant.SavedEnd || Start != End * 3 / 4) { continue; }
				Plant.Group = Batch;
				if (Plant.End != End) { Batch->SetCullDistances(Plant.End * 3 / 4, Plant.End); }
				const int32 Wind = Batch->GetWorldPositionOffsetDisableDistance();
				if (Wind == 0 || Wind > Plant.Wind) { Batch->SetWorldPositionOffsetDisableDistance(Plant.Wind); }
				++Groups;
				break;
			}
		}
	}
	if (!Surface || !Plants[Distant].Group)
	{
		UE_LOG(LogTemp, Warning, TEXT("Highway: canopy found %d groups, missing road or outer spruce belt"), Groups);
		return;
	}

	// Fill gaps in the saved planting, rather than stacking a second forest
	// on the same roots. All work including the bank traces is done at load.
	FRandomStream Random(27413);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(RoadCanopy), true);
	const FVector Up(0., 0., 2100.);
	auto Fill = [&](int32 First, int32 Last, double Cell, double Step, double Inner, double Outer)
	{
		TSet<FIntPoint> Occupied;
		auto Tile = [Cell](const FVector& P)
		{
			return FIntPoint(FMath::FloorToInt(P.X / Cell), FMath::FloorToInt(P.Y / Cell));
		};
		for (int32 I = First; I <= Last; ++I)
		{
			auto* Batch = Plants[I].Group;
			if (!Batch) { continue; }
			for (int32 J = 0; J < Batch->GetInstanceCount(); ++J)
			{
				FTransform Root;
				if (Batch->GetInstanceTransform(J, Root, true)) { Occupied.Add(Tile(Root.GetLocation())); }
			}
		}
		const bool Ridge = First == Distant;
		const bool Trees = First == Spruce || Ridge;
		for (int32 Side : {-1, 1})
		{
			for (double Y = 109000.; Y > -16000.;)
			{
				const bool AboveBay = Side < 0 && FMath::Abs(Y) < 9300.;
				Y -= Step * Random.FRandRange(.63f, 1.37f) * (AboveBay && (Trees || First == Thorn) ? .55 : 1.);
				// East bank narrows into the original trail. Leave the bay,
				// the stag and each sign's approach clear on the driver's right.
				if (Side > 0 && ((Y > -1900. && Y < 8200.) || FMath::Abs(Y - 67500.) < 960.)) { continue; }
				const double Depth = FMath::Lerp(Inner, Outer, double(Random.FRand()));
				if (Side > 0 && Depth < 930. &&
					(FMath::Abs(Y - 74600.) < 650. || FMath::Abs(Y - 28700.) < 650.)) { continue; }
				const int32 Sample = FMath::Clamp(FMath::RoundToInt((Road[0].Y - Y) / 25.), 0, Road.Num() - 1);
				FVector P(Y < Road.Last().Y ? SouthBankX(Y) : double(Road[Sample].X), Y, Road[Sample].Z);
				P.X += Side * Depth;
				const FIntPoint Key = Tile(P);
				if (Occupied.Contains(Key)) { continue; }
				FHitResult Hit;
				if (!Surface->LineTraceComponent(Hit, P + Up, P - Up, Query) || Hit.ImpactNormal.Z < .58) { continue; }
				const int32 Type = Ridge ? Distant : Trees ? (Random.FRand() < .68f ? Distant : Oak) : Random.RandRange(First, Last);
				FPlant& Plant = Plants[Type];
				if (!Plant.Group) { continue; }
				const double Height = Ridge ? Random.FRandRange(1100.f, 1830.f) : Trees ? Random.FRandRange(380.f, 785.f) :
					First == Thorn ? Random.FRandRange(118.f, 268.f) : Random.FRandRange(46.f, 97.f);
				const auto Bounds = Plant.Group->GetStaticMesh()->GetBounds();
				const double Scale = Height / FMath::Max(1., 2. * Bounds.BoxExtent.Z);
				const double Radius = FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) * Scale;
				if (Depth < 525. + 1.2 * Radius) { continue; }
				P.Z = Hit.ImpactPoint.Z - Height * .055 - (1. - Hit.ImpactNormal.Z) * Radius * .35;
				const double Width = Scale * Random.FRandRange(.83f, 1.f);
				Plant.NewRoots.Emplace(FRotator(0., Random.FRandRange(-180.f, 180.f), 0.), P, FVector(Width, Width, Scale));
				Occupied.Add(Key);
			}
		}
	};
	Fill(Spruce, Distant, 242., 286., 1030., 2270.);
	// The cut widens to 59 m on the far side. Continue the low-detail
	// spruce belt over the crest, with a tighter stand opposite the bay.
	Fill(Distant, Distant, 316., 288., 2050., 3270.);
	Fill(Distant, Distant, 389., 327., 3260., 4400.);
	Fill(Distant, Distant, 461., 404., 4400., 5650.);
	Fill(Thorn, Bush, 114., 102., 695., 1490.);
	Fill(Thorn, Bush, 198., 244., 1510., 2640.);
	Fill(Fern, Bracken, 76., 78., 606., 940.);
	int32 Added = 0;
	for (auto& Plant : Plants)
	{
		if (Plant.NewRoots.IsEmpty()) { continue; }
		const int32 Before = Plant.Group->GetInstanceCount();
		Plant.Group->AddInstances(Plant.NewRoots, false, true, false);
		Added += Plant.Group->GetInstanceCount() - Before;
	}
	UE_LOG(LogTemp, Display, TEXT("Highway: canopy %d groups, %d bank plants added, outer belt 295m, %d shrubs cleared at apron"), Groups, Added, Trimmed);
}
