#include "FellGroundcover.h"
#include "FellBeck.h"
#include "FellLevel.h"
#include "FellWoodland.h"

#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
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

	// The dense Hearth planting ends at x=-55/475 and y=+/-74 m.
	// Overlap its edge, leaving the village, road and threshold clear.
	double HearthDensity(FVector2D P)
	{
		const double Outside = FMath::Max3(-55. - P.X, P.X - 475., FMath::Abs(P.Y) - 74.);
		return FMath::SmoothStep(-22., 2., Outside);
	}

	// Match the cubic Hermite interpolation in Tools/topography.py.
	double SurveyY(double X, TConstArrayView<FVector2D> Points)
	{
		const int32 Last = Points.Num() - 1;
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

	// The live grass overlaps the last bend and the stone threshold. Follow
	// Tools/hearth_survey.py's lane per tuft so a whole 4 m cell never vanishes.
	double GateVerge(double X, double Y)
	{
		if (X <= 453. || X >= 480.) { return 1.; }
		static const FVector2D Lane[] = {{402,-15}, {438,10}, {462,0}, {480,0}};
		const double Side = FMath::Abs(Y - SurveyY(X, Lane));
		return FMath::Max(FMath::SmoothStep(2.4, 3.4, Side), FMath::SmoothStep(477., 480., X));
	}

	FTransform Fade(const FTransform& Plant, const FVector2D& Eye, const FVector& RootOffset)
	{
		FTransform Result = Plant;
		const double Distance = FVector2D::Distance(FVector2D(Plant.GetLocation()) * 0.01, Eye);
		const double Factor = 1.0 - FMath::SmoothStep(Full, Edge, Distance);
		Result.MultiplyScale3D(FVector(FMath::Max(Factor, 0.01)));
		// Shrink about the planted centre even when the mesh pivot is off to one side.
		Result.AddToTranslation(-Result.TransformVector(RootOffset));
		return Result;
	}

	// The root bed is nearly a metre wide and can straddle several terrain triangles.
	void VisitRootEdges(const FTransform& Tuft, const FVector& Anchor, const FVector& Extent,
		TFunctionRef<void(const FVector&)> Visit)
	{
		const FVector Across = Tuft.TransformVector(FVector(Extent.X * .8, 0., 0.));
		const FVector Along = Tuft.TransformVector(FVector(0., Extent.Y * .8, 0.));
		Visit(Anchor + Across);
		Visit(Anchor - Across);
		Visit(Anchor + Along);
		Visit(Anchor - Along);
	}

	void SeatTuft(FTransform& Tuft, const FVector& Extent, UStaticMeshComponent& Ground,
		const FCollisionQueryParams& Query)
	{
		const FVector Vertical(0., 0., 125.);
		double Sink = 3.5;
		VisitRootEdges(Tuft, Tuft.GetLocation(), Extent, [&](const FVector& Probe)
		{
			FHitResult Hit;
			if (Ground.LineTraceComponent(Hit, Probe + Vertical, Probe - Vertical, Query))
			{
				Sink = FMath::Max(Sink, Probe.Z - Hit.ImpactPoint.Z + 1.);
			}
		});
		Tuft.AddToTranslation(FVector(0., 0., -Sink));
	}
}

void UFellMeadowSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld() || FellLevel::IsBlackwater(&InWorld)) { return; }
	if (FellLevel::IsHearth(&InWorld))
	{
		// The gate overlooks the village from nearly 500 m away. Keep the ridge
		// shrubs under the tree line, leaving dense pasture cards at local range.
		static const FName RidgeTag(TEXT("HearthRidgeWood"));
		AStaticMeshActor* Ground = nullptr;
		UInstancedStaticMeshComponent* Pasture[2] = {};
		int32 Trees = 0;
		for (TActorIterator<AActor> Actor(&InWorld); Actor; ++Actor)
		{
			if (Actor->ActorHasTag(TEXT("Terrain"))) { Ground = Cast<AStaticMeshActor>(*Actor); }
			TInlineComponentArray<UInstancedStaticMeshComponent*> Batches(*Actor);
			for (auto* Batch : Batches)
			{
				UStaticMesh* Mesh = Batch->GetStaticMesh();
				if (!Mesh) { continue; }
				FellWoodland::TintStand(*Batch);
				const FString Name = Mesh->GetName();
				if (Name == TEXT("SM_Grass_A") || Name == TEXT("SM_Grass_B"))
				{
					auto& Source = Pasture[Name == TEXT("SM_Grass_A") ? 0 : 1];
					if (!Source || (!Source->GetNumOverrideMaterials() && Batch->GetNumOverrideMaterials())) { Source = Batch; }
				}
				if (Name.StartsWith(TEXT("tree_small_02")) || Name.StartsWith(TEXT("spruce_")))
				{
					Trees += Batch->GetInstanceCount();
					Batch->SetCullDistances(0, 0);
					if (!Actor->ActorHasTag(FellLevel::DistantWood)) { Batch->SetForcedLodModel(0); }
				}
				else if (Actor->ActorHasTag(RidgeTag) && Batch->InstanceEndCullDistance > 0 && Batch->InstanceEndCullDistance < 65000)
				{
					Batch->SetCullDistances(51000, 65000);
				}
			}
		}
		UE_LOG(LogFellGroundcover, Display, TEXT("Hearth: %d trees, terrain=%s"), Trees, *GetNameSafe(Ground));
		if (Ground) { FellWoodland::PlantNightBanks(*Ground->GetStaticMeshComponent()); }
		if (Ground && Pasture[0] && Pasture[1])
		{
			auto* Cover = InWorld.SpawnActorDeferred<AFellGroundcover>(AFellGroundcover::StaticClass(), FTransform::Identity);
			if (!Cover) { return; }
			Cover->Terrain = Ground;
			Cover->GrassA = Pasture[0]->GetStaticMesh();
			Cover->GrassB = Pasture[1]->GetStaticMesh();
			Cover->HearthPasture[0] = Pasture[0];
			Cover->HearthPasture[1] = Pasture[1];
			Cover->FinishSpawning(FTransform::Identity);
		}
		return;
	}
	// Eliminate stacked masked cards once, while the loading screen is up.
	// Keep isolated tufts, including the small clumps along the bare path.
	TMap<FIntPoint,FVector> Occupied;
	int32 Count = 0, Overlaps = 0;
	AStaticMeshActor* Ground = nullptr;
	for (TActorIterator<AActor> Actor(&InWorld); Actor; ++Actor)
	{
		if (Actor->ActorHasTag(TEXT("Terrain"))) { Ground = Cast<AStaticMeshActor>(*Actor); }
		TInlineComponentArray<UInstancedStaticMeshComponent*> Batches(*Actor);
		for (auto* Batch : Batches)
		{
			if (!Batch->GetStaticMesh() || Batch->GetMobility() != EComponentMobility::Static) { continue; }
			FellWoodland::TintStand(*Batch);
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
	if (Ground && FellLevel::IsMoonfall(&InWorld)) { FellWoodland::PlantNightBanks(*Ground->GetStaticMeshComponent()); }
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
	bHearth = FellLevel::IsHearth(GetWorld());
#if !UE_BUILD_SHIPPING
	const bool bGrassReview = bHearth && FParse::Param(FCommandLine::Get(), TEXT("HearthGrassReview"));
#endif
	bProfile = FParse::Param(FCommandLine::Get(), TEXT("FellProfile")) ||
		(bHearth && FParse::Param(FCommandLine::Get(), TEXT("HearthReview")));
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
		const FBoxSphereBounds Bounds = Mesh->GetBounds();
		RootOffsets[Batches.Num()] = FVector(Bounds.Origin.X, Bounds.Origin.Y, 0.);
		RootExtents[Batches.Num()] = Bounds.BoxExtent;
		// Match the level's own material overrides without touching the shared grass assets.
		if (auto* Source = HearthPasture[Batches.Num()].Get())
		{
			for (int32 Slot = 0; Slot < Source->GetNumMaterials(); ++Slot)
			{
				Batch->SetMaterial(Slot, Source->GetMaterial(Slot));
#if !UE_BUILD_SHIPPING
				if (bGrassReview)
				{
					UE_LOG(LogFellGroundcover, Display, TEXT("GrassReview: material %s[%d] %s"),
						*Mesh->GetName(), Slot, *GetNameSafe(Batch->GetMaterial(Slot)));
				}
#endif
			}
		}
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
			const bool bPasture = bHearth ? HearthDensity(Mid) > 0. : MeadowDistance(Mid) + Corner > 20.0;
			if (bPasture && FVector2D::Distance(Mid, Eye) <= Preload && !Cells.Contains(Key))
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
		const double Density = bHearth ? HearthDensity({X,Y}) * GateVerge(X,Y)
			: FMath::SmoothStep(20.0, 45.0, MeadowDistance(FVector2D(X, Y)));
		if (Random.FRand() >= Density) { continue; }
		if (!bHearth)
		{
			const FellBeck::FSection Channel(X);
			if (FMath::Abs(Y - Channel.Centre) < Channel.Radius + .86) { continue; }
		}

		FHitResult Hit;
		const FVector Top(X * 100.0, Y * 100.0, Bounds.Max.Z + 10.0);
		const FVector Bottom(Top.X, Top.Y, Bounds.Min.Z - 10.0);
		if (!Ground->LineTraceComponent(Hit, Top, Bottom, Query) || Hit.ImpactNormal.Z < 0.65)
		{
			continue;
		}
		const FVector Normal = Hit.ImpactNormal;
		const FVector Up = Normal;
		const FQuat Rotation = FQuat(Up, Random.FRand() * UE_TWO_PI) * FQuat::FindBetweenNormals(FVector::UpVector, Up);
		const double Width = Random.FRandRange(0.92f, 1.36f);
		const double Lush = 1.0 + 0.24 * FMath::Sin(X * 0.68 + Y * 0.94) + 0.15 * FMath::Cos(Y * 0.67);
		const FVector Size(Width, Width, Lush * Random.FRandRange(0.84f, 1.5f));
		const int32 Kind = Random.FRand() < 0.69f ? 0 : 1;
		FTransform& Tuft = Cell.Patches[Kind].Plants.Emplace_GetRef(Rotation, Hit.ImpactPoint, Size);
		SeatTuft(Tuft, RootExtents[Kind], *Ground, Query);
	}
	TArray<FTransform> Visible;
	for (int32 I = 0; I < 2; ++I)
	{
		FPatch& Patch = Cell.Patches[I];
		if (Patch.Plants.IsEmpty()) { continue; }
		Visible.Reset(Patch.Plants.Num());
		for (const FTransform& Tuft : Patch.Plants) { Visible.Add(Fade(Tuft, Eye, RootOffsets[I])); }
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
				Run.Add(Fade(Patch.Plants[J], Eye, RootOffsets[I]));
			}
			Submit();
		}
	}
}

#if !UE_BUILD_SHIPPING
void AFellGroundcover::ReviewRoots(UWorld& World)
{
	const APlayerController* Player = World.GetFirstPlayerController();
	if (!Player || !Player->PlayerCameraManager)
	{
		UE_LOG(LogFellGroundcover, Error, TEXT("GrassReview: no player camera"));
		return;
	}
	const FVector2D Eye = FVector2D(Player->PlayerCameraManager->GetCameraLocation()) * .01;
	for (TActorIterator<AFellGroundcover> It(&World); It; ++It)
	{
		if (!It->bHearth || !IsValid(It->Terrain) || It->Batches.Num() != 2) { continue; }
		It->MeasureRoots(Eye);
		return;
	}
	UE_LOG(LogFellGroundcover, Error, TEXT("GrassReview: no active Hearth ground cover"));
}

void AFellGroundcover::MeasureRoots(const FVector2D& Eye) const
{
	if (FellGrass::HearthDensity(Eye) < .9 ||
		(!ToPlant.IsEmpty() && FVector2D::Distance(FellGrass::Center(ToPlant.Last()), Eye) < 10.))
	{
		UE_LOG(LogFellGroundcover, Error, TEXT("GrassReview: slope unavailable near (%.1f, %.1f) m"), Eye.X, Eye.Y);
		return;
	}
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(GrassReview), true);
	const FVector Vertical(0.,0.,160.);
	int32 Tufts = 0, Missing = 0;
	double MaxGap = 0., MaxEdgeGap = 0.;
	auto Measure = [&](const FVector& Point, double& Maximum)
	{
		FHitResult Hit;
		if (Terrain->GetStaticMeshComponent()->LineTraceComponent(Hit, Point+Vertical, Point-Vertical, Query))
		{
			Maximum = FMath::Max(Maximum, Point.Z - Hit.ImpactPoint.Z);
		}
		else { ++Missing; }
	};
	for (const auto& Batch : Batches)
	{
		const FBoxSphereBounds Bounds = Batch->GetStaticMesh()->GetBounds();
		const FVector Middle(Bounds.Origin.X, Bounds.Origin.Y, 0.);
		for (int32 Index = 0; Index < Batch->GetInstanceCount(); ++Index)
		{
			FTransform Pose;
			if (!Batch->GetInstanceTransform(Index, Pose, true)) { ++Missing; continue; }
			const FVector Point = Pose.TransformPosition(Middle);
			if (FVector2D::Distance(FVector2D(Point) * .01, Eye) > 6.) { continue; }
			++Tufts;
			Measure(Point, MaxGap);
			FellGrass::VisitRootEdges(Pose, Point, Bounds.BoxExtent, [&](const FVector& Edge)
			{
				Measure(Edge, MaxEdgeGap);
			});
		}
	}
	const bool bSupported = Tufts > 0 && Missing == 0 && FMath::Max(MaxGap, MaxEdgeGap) <= .1;
	UE_LOG(LogFellGroundcover, Display, TEXT("GrassReview: live tufts=%d near (%.1f, %.1f) m, missing=%d, max centre gap=%.2f cm, max edge gap=%.2f cm, supported=%d"),
		Tufts, Eye.X, Eye.Y, Missing, MaxGap, MaxEdgeGap, int32(bSupported));
}
#endif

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
	if (bProfile && ToPlant.IsEmpty() && ToRelease.IsEmpty() && !Cells.IsEmpty() && FellGrass::MeadowDistance(Eye) > 20.0)
	{
		UE_LOG(LogFellGroundcover, Display, TEXT("Upland grass at (%.1f, %.1f) m: %d cells, %d resident tufts"),
			Eye.X, Eye.Y, Cells.Num(), Batches[0]->GetInstanceCount() + Batches[1]->GetInstanceCount());
		bProfile = false;
	}
}
