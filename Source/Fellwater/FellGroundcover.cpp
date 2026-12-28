#include "FellGroundcover.h"
#include "FellLevel.h"

#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogFellGroundcover, Log, All);

namespace FellGrass
{
#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<int32> Optimize(TEXT("fell.GrassOptimization"), 1,
		TEXT("Compare the saved meadow planting (0) with the gameplay profile (1)."));
#endif
	void ApplyProfile(UInstancedStaticMeshComponent& Batch)
	{
		Batch.SetWorldPositionOffsetDisableDistance(1750);
		Batch.SetLODDistanceScale(.8f);
	}

	// Survey coordinates in metres, as in Tools/topography.py.
	constexpr double CellSize = 4.0;
	constexpr int32 TuftsPerCell = 8 * 7;
	constexpr double Corner = 2.83;
	constexpr double Full = 15.5;
	constexpr double Edge = 21.5;
	constexpr double Preload = 26.5;
	constexpr double ReleaseAt = 29.0;

	FVector2D Center(FIntPoint Key)
	{
		return FVector2D(Key.X + 0.5, Key.Y + 0.5) * CellSize;
	}

	double MeadowDistance(FVector2D P)
	{
		const double X = FMath::Max3(-10.0 - P.X, P.X - 49.0, 0.0);
		const double Y = FMath::Max(FMath::Abs(P.Y - 2.0) - 13.0, 0.0);
		return FMath::Sqrt(X * X + Y * Y);
	}

	// Match the cubic Hermite interpolation used to carve SM_Dale.
	double Beck(double X)
	{
		static const FVector2D Points[] = {
			{-550,27}, {-165,33}, {-73,19}, {-39,8}, {-26,7}, {-9,11}, {2,7.6}, {7,7.3},
			{12,9.15}, {16,9.6}, {23,7.6}, {30,8.8}, {43,15}, {59,14}, {77,20}, {91,34},
			{127,29}, {165,56}, {260,60}, {530,93}
		};
		constexpr int32 Last = UE_ARRAY_COUNT(Points) - 1;
		int32 I = 0;
		while (I < Last - 1 && Points[I + 1].X <= X) { ++I; }
		const FVector2D& A = Points[FMath::Max(0, I - 1)];
		const FVector2D& B = Points[I];
		const FVector2D& C = Points[I + 1];
		const FVector2D& D = Points[FMath::Min(Last, I + 2)];
		const double Span = C.X - B.X;
		const double T = FMath::Clamp((X - B.X) / Span, 0.0, 1.0);
		return FMath::CubicInterp(B.Y, Span * (C.Y - A.Y) / (C.X - A.X),
			C.Y, Span * (D.Y - B.Y) / (D.X - B.X), T);
	}

	FTransform Fade(const FTransform& Plant, const FVector2D& Eye)
	{
		FTransform Result = Plant;
		const double Distance = FVector2D::Distance(FVector2D(Plant.GetLocation()) * 0.01, Eye);
		const double Factor = 1.0 - FMath::SmoothStep(Full, Edge, Distance);
		Result.MultiplyScale3D(FVector(FMath::Max(Factor, 0.01)));
		return Result;
	}
}

void UFellMeadowSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld() || FellLevel::IsHearth(&InWorld) || FellLevel::IsBlackwater(&InWorld)) { return; }
	// Eliminate stacked masked cards once, while the loading screen is up.
	// Keep isolated tufts, including the small clumps along the bare path.
	TMap<FIntPoint,FVector> Occupied;
	int32 Count = 0, Overlaps = 0;
	for (TActorIterator<AActor> Actor(&InWorld); Actor; ++Actor)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Batches(*Actor);
		for (auto* Batch : Batches)
		{
			if (!Batch->GetStaticMesh() || Batch->GetMobility() != EComponentMobility::Static) { continue; }
			const FName Name = Batch->GetStaticMesh()->GetFName();
			if (Name != TEXT("SM_Grass_A") && Name != TEXT("SM_Grass_B")) { continue; }
#if !UE_BUILD_SHIPPING
			auto& Saved = Groups.AddDefaulted_GetRef();
			Saved.Batch = Batch;
			Saved.LodScale = Batch->GetLODDistanceScale();
			Saved.WindDistance = Batch->GetWorldPositionOffsetDisableDistance();
#endif
			TArray<int32> Remove;
			Count += Batch->GetInstanceCount();
			for (int32 I = Batch->GetInstanceCount()-1; I >= 0; --I)
			{
				FTransform Plant;
				if (!Batch->GetInstanceTransform(I,Plant,true)) { continue; }
				const FVector P = Plant.GetLocation();
				const FIntPoint Tile(FMath::FloorToInt(P.X/25.), FMath::FloorToInt(P.Y/25.));
				const FVector* Neighbour = Occupied.Find(Tile);
				if (Neighbour && FVector::DistSquared(P,*Neighbour) < 18.*18.)
				{
					Remove.Add(I);
#if !UE_BUILD_SHIPPING
					Saved.Redundant.Add(Plant);
#endif
				}
				else { Occupied.Add(Tile,P); }
			}
			if (!Remove.IsEmpty())
			{
				Batch->SetRemoveSwap();
				Batch->RemoveInstances(Remove,true);
				Overlaps += Remove.Num();
			}
			FellGrass::ApplyProfile(*Batch);
		}
	}
	UE_LOG(LogFellGroundcover, Display, TEXT("Meadow: %d of %d tufts retained, %d overlaps"),Count-Overlaps,Count,Overlaps);
#if !UE_BUILD_SHIPPING
	auto* Toggle = FellGrass::Optimize.AsVariable();
	Toggle->OnChangedDelegate().AddUObject(this,&UFellMeadowSubsystem::ChangeProfile);
	ChangeProfile(Toggle);
#endif
}

#if !UE_BUILD_SHIPPING
void UFellMeadowSubsystem::ChangeProfile(IConsoleVariable* Variable)
{
	const bool bEnable = Variable->GetInt() != 0;
	if (bOptimized == bEnable) { return; }
	bOptimized = bEnable;
	for (auto& Group : Groups)
	{
		auto* Batch = Group.Batch.Get();
		if (!Batch) { continue; }
		if (bEnable)
		{
			FellGrass::ApplyProfile(*Batch);
			TArray<int32> Tail;
			for (int32 I = 0; I < Group.Redundant.Num(); ++I) { Tail.Add(Batch->GetInstanceCount()-1-I); }
			if (!Tail.IsEmpty()) { Batch->RemoveInstances(Tail,true); }
		}
		else
		{
			Batch->SetLODDistanceScale(Group.LodScale);
			Batch->SetWorldPositionOffsetDisableDistance(Group.WindDistance);
			if (!Group.Redundant.IsEmpty()) { Batch->AddInstances(Group.Redundant,false,true,false); }
		}
	}
	UE_LOG(LogFellGroundcover, Display, TEXT("Meadow: grass optimization %d"),int32(bEnable));
}
#endif

AFellGroundcover::AFellGroundcover()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Fells")));
}

void AFellGroundcover::BeginPlay()
{
	Super::BeginPlay();
	if (!Terrain || !Terrain->GetStaticMeshComponent() || !GrassA || !GrassB || GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	bProfile = FParse::Param(FCommandLine::Get(), TEXT("FellProfile"));
	for (UStaticMesh* Mesh : {GrassA.Get(), GrassB.Get()})
	{
		auto* Batch = NewObject<UInstancedStaticMeshComponent>(this);
		Batch->SetupAttachment(GetRootComponent());
		Batch->SetMobility(EComponentMobility::Movable);
		Batch->SetCanEverAffectNavigation(false);
		Batch->SetCollisionProfileName(TEXT("NoCollision"));
		Batch->SetGenerateOverlapEvents(false);
		Batch->SetCastShadow(false);
		Batch->SetVisibleInRayTracing(false);
		Batch->SetStaticMesh(Mesh);
		FellGrass::ApplyProfile(*Batch);
		Batch->SetCullDistances(2600, 3050);
		Batch->RegisterComponent();
		Batches.Add(Batch);
	}
}

void AFellGroundcover::Survey(const FVector2D& Eye)
{
	using namespace FellGrass;
	SurveyCenter = Eye;
	ToPlant.Reset();
	ToRelease.Reset();
	for (const auto& Pair : Cells)
	{
		if (FVector2D::Distance(Center(Pair.Key), Eye) > ReleaseAt)
		{
			ToRelease.Add(Pair.Key);
		}
	}

	const int32 X0 = FMath::FloorToInt((Eye.X - Preload) / CellSize);
	const int32 Y0 = FMath::FloorToInt((Eye.Y - Preload) / CellSize);
	const int32 X1 = FMath::FloorToInt((Eye.X + Preload) / CellSize);
	const int32 Y1 = FMath::FloorToInt((Eye.Y + Preload) / CellSize);
	for (int32 X = X0; X <= X1; ++X)
	{
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			const FIntPoint Key(X, Y);
			const FVector2D Mid = Center(Key);
			if (FVector2D::Distance(Mid, Eye) <= Preload && MeadowDistance(Mid) + Corner > 20.0 && !Cells.Contains(Key))
			{
				ToPlant.Add(Key);
			}
		}
	}
	ToPlant.Sort([Eye](FIntPoint A, FIntPoint B)
	{
		return (FellGrass::Center(A) - Eye).SizeSquared() > (FellGrass::Center(B) - Eye).SizeSquared();
	});
}

void AFellGroundcover::Plant(FIntPoint Key, const FVector2D& Eye)
{
	using namespace FellGrass;
	FCell& Cell = Cells.Add(Key);
	Cell.PreviousEye = Eye;
	Cell.LastDistance = FVector2D::Distance(Center(Key), Eye);
	FRandomStream Random(GetTypeHash(Key));
	UStaticMeshComponent* Ground = Terrain->GetStaticMeshComponent();
	const FBox Bounds = Ground->Bounds.GetBox();
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(FellGroundcover), true);
	// Jittered strata keep the maximum density at 56 tufts / 16 square metres.
	for (int32 I = 0; I < TuftsPerCell; ++I)
	{
		const double X = (Key.X + (I % 8 + Random.FRand()) / 8.0) * CellSize;
		const double Y = (Key.Y + (I / 8 + Random.FRand()) / 7.0) * CellSize;
		const double Density = FMath::SmoothStep(20.0, 45.0, MeadowDistance(FVector2D(X, Y)));
		if (Random.FRand() >= Density || FMath::Abs(Y - Beck(X)) < 3.65)
		{
			continue;
		}

		FHitResult Hit;
		const FVector Top(X * 100.0, Y * 100.0, Bounds.Max.Z + 10.0);
		const FVector Bottom(Top.X, Top.Y, Bounds.Min.Z - 10.0);
		if (!Ground->LineTraceComponent(Hit, Top, Bottom, Query) || Hit.ImpactNormal.Z < 0.65)
		{
			continue;
		}
		const FVector Up = FMath::Lerp(FVector::UpVector, Hit.ImpactNormal, 0.82).GetSafeNormal();
		const FQuat Rotation = FQuat(Up, Random.FRand() * UE_TWO_PI) * FQuat::FindBetweenNormals(FVector::UpVector, Up);
		const double Width = Random.FRandRange(0.92f, 1.36f);
		const double Lush = 1.0 + 0.24 * FMath::Sin(X * 0.68 + Y * 0.94) + 0.15 * FMath::Cos(Y * 0.67);
		const FVector Size(Width, Width, Lush * Random.FRandRange(0.84f, 1.5f));
		FPatch& Patch = Cell.Patches[Random.FRand() < 0.69f ? 0 : 1];
		Patch.Plants.Emplace(Rotation, Hit.ImpactPoint - Up * 3.5, Size);
	}
	TArray<FTransform> Visible;
	for (int32 I = 0; I < 2; ++I)
	{
		FPatch& Patch = Cell.Patches[I];
		if (Patch.Plants.IsEmpty()) { continue; }
		Visible.Reset(Patch.Plants.Num());
		for (const FTransform& Tuft : Patch.Plants) { Visible.Add(Fade(Tuft, Eye)); }
		Patch.Ids = Batches[I]->AddInstancesById(Visible, true, false);
	}
}

void AFellGroundcover::Release(FIntPoint Key)
{
	FCell& Cell = Cells.FindChecked(Key);
	for (int32 I = 0; I < 2; ++I)
	{
		Batches[I]->RemoveInstancesById(Cell.Patches[I].Ids, false);
	}
	Cells.Remove(Key);
}

void AFellGroundcover::RefreshEdges(const FVector2D& Eye)
{
	using namespace FellGrass;
	if (ToFade.IsEmpty() && FVector2D::Distance(FadeCenter, Eye) > 0.18)
	{
		FadeCenter = Eye;
		for (const auto& Pair : Cells)
		{
			const double Distance = FVector2D::Distance(Center(Pair.Key), Eye);
			const double Last = Pair.Value.LastDistance;
			if (FMath::Max(Last, Distance) + Corner > Full && FMath::Min(Last, Distance) - Corner < Edge)
			{
				ToFade.Add(Pair.Key);
			}
		}
	}
	// Stable instance IDs survive swap-removal in neighbouring cells. Only the
	// transition band changes scale, and only while the camera is travelling.
	TArray<FTransform, TInlineAllocator<TuftsPerCell>> Run;
	for (int32 N = 0; N < 10 && !ToFade.IsEmpty(); ++N)
	{
		const FIntPoint Key = ToFade.Pop(EAllowShrinking::No);
		FCell* Cell = Cells.Find(Key);
		if (!Cell || Cell->PreviousEye == Eye) { continue; }
		const FVector2D PreviousEye = Cell->PreviousEye;
		Cell->PreviousEye = Eye;
		Cell->LastDistance = FVector2D::Distance(Center(Key), Eye);
		for (int32 I = 0; I < 2; ++I)
		{
			const FPatch& Patch = Cell->Patches[I];
			auto* Batch = Batches[I].Get();
			int32 FirstIndex = INDEX_NONE;
			auto Submit = [&]()
			{
				if (Run.IsEmpty()) { return; }
				Batch->BatchUpdateInstancesTransforms(FirstIndex, TConstArrayView<FTransform>(Run), true);
				Run.Reset();
			};
			for (int32 J = 0; J < Patch.Plants.Num(); ++J)
			{
				// A cell straddles both constant-size and fading plants.
				// Only submit transforms for tufts that actually change size.
				const FVector2D At = FVector2D(Patch.Plants[J].GetLocation())*.01;
				const double Now = (At-Eye).SizeSquared();
				const double Old = (At-PreviousEye).SizeSquared();
				if ((Now <= Full*Full && Old <= Full*Full) || (Now >= Edge*Edge && Old >= Edge*Edge)) { continue; }
				// Resolve current indices before batching. A neighbouring cell's
				// removal can split a patch into several non-contiguous runs.
				const int32 Index = Batch->GetInstanceIndexForId(Patch.Ids[J]);
				if (Index != FirstIndex + Run.Num())
				{
					Submit();
					FirstIndex = Index;
				}
				Run.Add(Fade(Patch.Plants[J], Eye));
			}
			Submit();
		}
	}
}

void AFellGroundcover::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->PlayerCameraManager || !IsValid(Terrain)) { return; }
	const FVector2D Eye = FVector2D(Player->PlayerCameraManager->GetCameraLocation()) * 0.01;
	if (FVector2D::Distance(SurveyCenter, Eye) > 1.0) { Survey(Eye); }
	for (int32 I = 0; I < 2; ++I)
	{
		if (!ToRelease.IsEmpty()) { Release(ToRelease.Pop(EAllowShrinking::No)); }
		if (!ToPlant.IsEmpty()) { Plant(ToPlant.Pop(EAllowShrinking::No), Eye); }
	}
	RefreshEdges(Eye);
	if (bProfile && ToPlant.IsEmpty() && ToRelease.IsEmpty() && FellGrass::MeadowDistance(Eye) > 20.0)
	{
		UE_LOG(LogFellGroundcover, Display, TEXT("Upland grass at (%.1f, %.1f) m: %d cells, %d resident tufts"),
			Eye.X, Eye.Y, Cells.Num(), Batches[0]->GetInstanceCount() + Batches[1]->GetInstanceCount());
		bProfile = false;
	}
}
