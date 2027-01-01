#include "FellRoadCanopy.h"

#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"

namespace RoadCanopy
{
	constexpr int32 Stations = 2048;
	// MA_Summer wires these controls to FlattenNormal. Negative flatness
	// extrapolates past the sampled normal (11x on the half_02 needles)
	// and can turn it below the surface. Zero keeps the authored normal map.
	void SpruceDetail(UMaterialInstanceDynamic& Surface)
	{
		for (const FName Parameter : { FName(TEXT("Bark Normal")), FName(TEXT("Moss Normal")),
			FName(TEXT("Branch Normal")), FName(TEXT("Leaf Normal")) })
		{
			float Flatness;
			if (Surface.Parent->GetScalarParameterValue(Parameter, Flatness) && Flatness < 0.f)
			{
				Surface.SetScalarParameterValue(Parameter, 0.f);
			}
		}
		// Match the half_01 needles on the glossy half_02 and young spruce.
		float Specular;
		if (Surface.Parent->GetScalarParameterValue(TEXT("Leaf Specular"), Specular) && Specular > 1.f)
		{
			Surface.SetScalarParameterValue(TEXT("Leaf Specular"), .66f);
			Surface.SetScalarParameterValue(TEXT("Leaf Roughness"), .95f);
		}
	}

	void FitSpruce(UWorld& World)
	{
		// Share one instance per material across the road, slopes and trail.
		TMap<UMaterialInterface*, UMaterialInstanceDynamic*> Surfaces;
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			TInlineComponentArray<UInstancedStaticMeshComponent*> Batches(*It);
			for (auto* Batch : Batches)
			{
				if (!Batch->GetStaticMesh() || !Batch->GetStaticMesh()->GetName().StartsWith(TEXT("spruce_"))) { continue; }
				for (int32 Slot = 0; Slot < Batch->GetNumMaterials(); ++Slot)
				{
					UMaterialInterface* Base = Batch->GetMaterial(Slot);
					if (!Base || !Base->GetName().StartsWith(TEXT("spruce_"))) { continue; }
					auto*& Surface = Surfaces.FindOrAdd(Base);
					if (!Surface)
					{
						Surface = UMaterialInstanceDynamic::Create(Base, &World);
						SpruceDetail(*Surface);
					}
					Batch->SetMaterial(Slot, Surface);
				}
			}
		}
	}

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

	// Windrows at the outer edge of the pull-off. Reuse the same batches
	// and materials as the road, with no new tick or collision primitives.
	struct FLayBy
	{
		enum { Grass, Bush, Leaf, Stick, Paper, Can, Chip, Pebbles, Shale, Grit, Moss, Turf, Twig, Branch, Rush, Count };
		UInstancedStaticMeshComponent* Groups[Count] = {};
		TArray<FTransform> Poses[Count];
		void Find(UInstancedStaticMeshComponent& Batch, int32 End)
		{
			if (Batch.GetCollisionEnabled() != ECollisionEnabled::NoCollision || !Batch.GetInstanceCount()) { return; }
			const FName Name = Batch.GetStaticMesh()->GetFName();
			if (End == 6300 && Name == TEXT("SM_MWAM_GrassB")) { Groups[Grass] = &Batch; }
			if (End == 6300 && Name == TEXT("SM_Bush_C")) { Groups[Bush] = &Batch; }
			if (End == 3100 && Name == TEXT("SM_MossyStonesPack_00")) { Groups[Chip] = &Batch; }
			if (End == 3100 && Name == TEXT("SM_MossyStonesPack_01")) { Groups[Pebbles] = &Batch; }
			if (End == 3100 && Name == TEXT("SM_MossyStonesPack_02")) { Groups[Shale] = &Batch; }
			if (End == 3100 && Name == TEXT("SM_MossyStonesPack_03")) { Groups[Grit] = &Batch; }
			if (End == 2300 && Name == TEXT("SM_IcelandicMossClusters_02")) { Groups[Moss] = &Batch; }
			if (End == 2300 && Name == TEXT("SM_IcelandicMossClusters_06")) { Groups[Turf] = &Batch; }
			if (End == 2150 && Name == TEXT("SM_ThatchingGrass00_V6")) { Groups[Rush] = &Batch; }
			if (End == 2500 && Name == TEXT("SM_BirchLeaf")) { Groups[Leaf] = &Batch; }
			if (End == 2500 && Name == TEXT("SM_DeadBranches_00")) { Groups[Twig] = &Batch; }
			if (End == 2500 && Name == TEXT("SM_DeadBranches_01")) { Groups[Stick] = &Batch; }
			if (End == 6200 && Name == TEXT("SM_Branch_02")) { Groups[Branch] = &Batch; }
			if (End == 3800 && Name == TEXT("Newspaper")) { Groups[Paper] = &Batch; }
			if (End == 3800 && Name == TEXT("Can")) { Groups[Can] = &Batch; }
		}

		void WheelRuts(UStaticMeshComponent& Road)
		{
			FRandomStream Stream(42831);
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(BayGrit), true);
			const FVector Up(0., 0., 500.);
			int32 UnderCar = 0;
			double Highest = 0.;
			auto Settle = [&](int32 Type, double X, double Y, double Length)
			{
				if (!Groups[Type] || X < -602. || X > -252.) { return; }
				const FVector Probe(X, Y, 0.);
				FHitResult Hit;
				if (!Road.LineTraceComponent(Hit, Probe + Up, Probe - Up, Query) || Hit.ImpactNormal.Z < .82) { return; }

				// Fit by measured footprint rather than assuming that the scan's
				// pivot is at ground level. Embed the broken faces in the bank.
				const FBox Box = Groups[Type]->GetStaticMesh()->GetBoundingBox();
				const FVector Size = Box.GetSize();
				const double K = Length / FMath::Max(1., FMath::Max(Size.X, Size.Y));
				const bool Stone = Type >= Chip && Type <= Grit;
				const bool Sod = Type == Moss || Type == Turf;
				const double Thickness = Stone ? Stream.FRandRange(.52, .87) : Sod ? .74 : 1.;
				const FVector Scale(K, K * Stream.FRandRange(.86, 1.09), K * Thickness);
				const double Sink = Stone || Sod ? Stream.FRandRange(.32, .60) : Type == Leaf ? .07 : .19;
				const FVector N = Hit.ImpactNormal;
				const FQuat Rot = FQuat::FindBetweenNormals(FVector::UpVector, N)
					* FQuat(FVector::UpVector, Stream.FRandRange(-UE_PI, UE_PI));
				const FVector Centre = Hit.ImpactPoint + N * (Size.Z * Scale.Z * (.5 - Sink));
				const FTransform Pose(Rot, Centre - Rot.RotateVector(Scale * Box.GetCenter()), Scale);
				const FBox Footprint = Box.TransformBy(Pose);
				if (Footprint.Min.X < -603. || Footprint.Max.X > -250.) { return; }

				// Leave both tyre contact patches and the driver's landing clear.
				// Limit the whole transformed box, including the tips of sticks.
				const bool Swept = Footprint.Min.X < -357. && Footprint.Max.Y > -365.;
				const bool Crossing = Footprint.Max.Y > -115. && Footprint.Min.Y < 138.;
				const double Top = Footprint.Max.Z - Hit.ImpactPoint.Z;
				if (Top > (Swept ? 1.65 : Crossing ? 2.2 : 13.)) { return; }
				if (Swept && Footprint.Min.Y < 155.)
				{
					const bool AtWheel = (Footprint.Min.Y < -209. && Footprint.Max.Y > -255.) ||
						(Footprint.Min.Y < 55. && Footprint.Max.Y > 9.);
					if (AtWheel && ((Footprint.Min.X < -530. && Footprint.Max.X > -564.) ||
						(Footprint.Min.X < -392. && Footprint.Max.X > -426.))) { return; }
					Highest = FMath::Max(Highest, Top);
					++UnderCar;
				}
				Poses[Type].Add(Pose);
			};

			// Eroded aprons viewed over the bonnet, beside the passenger sill
			// and behind the boot. Loose chips fan out from torn, mossy lips.
			struct FWash { double X, Y, Width, Length, Drift; };
			const FWash Patches[] = {
				{-497,-1830,43,120,.19}, {-386,-1448,51,127,-.25}, {-534,-1108,35,84,.13},
				{-423,-909,65,111,-.37}, {-339,-696,43,89,.22}, {-566,-614,18,65,.15},
				{-392,-478,68,85,-.22}, {-311,-360,39,82,.11}, {-362,-256,22,59,.16},
				{-329,-155,37,64,-.24}, {-291,-42,33,54,.13}, {-352,25,29,64,.20},
				{-325,155,41,89,-.17}, {-362,291,32,74,.31}, {-314,499,45,119,-.13},
				{-347,685,42,98,.12}, {-385,894,67,135,-.28}, {-332,1172,51,111,.23},
				{-369,1456,63,160,-.15}, {-448,1867,90,131,.14}
			};
			for (const FWash& Patch : Patches)
			{
				for (int32 I = 0; I < 53; ++I)
				{
					const double Along = Patch.Length * Stream.FRandRange(-1., 1.);
					const double Across = Patch.Width * Stream.FRandRange(-1., 1.);
					const double X = Patch.X + Across + Along * Patch.Drift;
					const double Y = Patch.Y + Along;
					if (I < 5) { Settle(I % 2 ? Moss : Turf, X, Y, Stream.FRandRange(12., 39.)); }
					else if (I < 10) { Settle(Rush, X, Y, Stream.FRandRange(4., 12.)); }
					else if (I < 12) { Settle(I == 10 ? Twig : Stick, X, Y, Stream.FRandRange(13., 32.)); }
					else if (I < 18) { Settle(Leaf, X, Y, Stream.FRandRange(4., 8.)); }
					else { Settle(Stream.RandRange(Chip, Grit), X, Y, Stream.FRandRange(1.8, I < 24 ? 14. : 6.)); }
				}
			}
			Settle(Branch, -366., -771., 56.);
			Settle(Branch, -321., -285., 41.);
			Settle(Branch, -310., 197., 48.);
			Settle(Branch, -333., 840., 73.);

			// Wheels sweep grit aside as the sedan turns off the road. Let
			// the packed strips show through between intermittent raised lips.
			for (double Track : {-69., 69.})
			{
				for (double Y = -284.; Y < 2130.; Y += Stream.FRandRange(28., 86.))
				{
					const double X = -478. + Track - 300. * FMath::SmoothStep(230., 6700., Y);
					const double Lip = Stream.FRand() < .5f ? -1. : 1.;
					for (int32 I = 0; I < 9; ++I)
					{
						const double Offset = Lip * Stream.FRandRange(13., 33.);
						Settle(Stream.RandRange(Chip, Grit), X + Offset, Y + Stream.FRandRange(-38., 38.),
							Stream.FRandRange(1.5, 5.5));
					}
				}
			}
			UE_LOG(LogTemp, Display, TEXT("Highway: bay ruts %d low pieces in parking envelope, peak %.2f cm, %d sod, %d dry tufts"),
				UnderCar, Highest, Poses[Moss].Num() + Poses[Turf].Num(), Poses[Rush].Num());
		}

		void Dress(UStaticMeshComponent& Road, UStaticMeshComponent* Trail)
		{
			FRandomStream Wind(2181);
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(LayBy),true);
			const FVector Up(0.,0.,760.);
			const FBox Car(FVector(-800.,-403.,-600.),FVector(-348.,1300.,600.));
			const FBox Footpath(FVector(-348.,-87.,-600.),FVector(150.,119.,600.));
			const FBox Return(FVector(-349.,73.,-600.),FVector(-133.,354.,600.));
			auto Place = [&](int32 Index, FVector2D At, double Size, double Lift)
			{
				if (!Groups[Index]) { return; }
				auto* Surface = At.X < -250. ? &Road : Trail;
				const FVector P(At,0.);
				FHitResult Ground;
				if (!Surface || !Surface->LineTraceComponent(Ground,P+Up,P-Up,Query)) { return; }
				const FBox Bounds = Groups[Index]->GetStaticMesh()->GetBoundingBox();
				const bool Plant = Index == Grass || Index == Bush;
				const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector,Ground.ImpactNormal)
					* FQuat(FVector::UpVector,Wind.FRandRange(-UE_PI,UE_PI));
				const double Scale = Plant ? Size/FMath::Max(1.,Bounds.GetSize().Z) : Size;
				const FTransform Pose(Rotation,Ground.ImpactPoint+FVector(0.,0.,Lift),FVector(Scale));
				const FBox Occupied = Bounds.TransformBy(Pose).ExpandBy(Plant ? 12. : 2.);
				if (Occupied.Intersect(Car) || Occupied.Intersect(Footpath) || Occupied.Intersect(Return)) { return; }
				Poses[Index].Add(Pose);
			};
			for (const FVector2D& Bank : {FVector2D(-207.,-600.),{-262.,-424.},{-174.,-308.},{-253.,-173.},
				{-44.,194.},{-104.,350.},{-222.,452.},{-197.,565.},{-266.,735.}})
			{
				Place(Bush,Bank,Wind.FRandRange(54.f,91.f),-4.);
				for (int32 I=0; I<36; ++I)
				{
					const double Drift = Wind.FRandRange(-92.f,92.f);
					const FVector2D Near = Bank+FVector2D(Wind.FRandRange(-94.f,39.f)+.19*Drift,Drift);
					if (I < 11) { Place(Grass,Near,Wind.FRandRange(14.f,35.f),-2.3); }
					else if (I < 18) { Place(Pebbles,Near,Wind.FRandRange(.085f,.26f),-.42); }
					else if (I == 18) { Place(Stick,Near,.56,-.32); }
					else { Place(Leaf,Near,Wind.FRandRange(.76f,1.25f),.68); }
				}
			}
			Place(Can,{-309.,-271.},1.,.47);
			Place(Paper,{-291.,-202.},1.,.56);
			Place(Can,{-254.,416.},1.,.52);
			WheelRuts(Road);
			for (int32 I=0; I<Count; ++I)
			{
				if (Poses[I].Num()) { Groups[I]->AddInstances(Poses[I],false,true,false); }
			}
			UE_LOG(LogTemp,Display,TEXT("Highway: bay %d tufts, %d shrubs, %d gravel, %d leaves, %d sticks, %d litter"),
				Poses[Grass].Num()+Poses[Rush].Num(),Poses[Bush].Num(),
				Poses[Chip].Num()+Poses[Pebbles].Num()+Poses[Shale].Num()+Poses[Grit].Num(),Poses[Leaf].Num(),
				Poses[Stick].Num()+Poses[Twig].Num()+Poses[Branch].Num(),Poses[Paper].Num()+Poses[Can].Num());
		}
	};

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

	FVector CentreAt(TConstArrayView<FVector3f> Road, double Y)
	{
		const int32 Index = FMath::Clamp(FMath::RoundToInt((Road[0].Y - Y) / 25.), 0, Road.Num() - 1);
		return FVector(Y < Road.Last().Y ? SouthBankX(Y) : double(Road[Index].X), Y, Road[Index].Z);
	}

	// Keep the roadside firs' collision and shadows off the distant slopes.
	// Both meshes are resident; the young spruce has 147 triangles and four LODs.
	int32 PlantSlope(UStaticMeshComponent& Surface, UStaticMesh& Mesh, const TArray<FTransform>& Roots, int32 End)
	{
		if (Roots.IsEmpty()) { return 0; }
		auto* Stand = NewObject<UInstancedStaticMeshComponent>(Surface.GetOwner(), NAME_None, RF_Transient);
		Stand->SetMobility(EComponentMobility::Static);
		Stand->SetupAttachment(&Surface);
		Stand->SetCanEverAffectNavigation(false);
		Stand->SetCollisionProfileName(TEXT("NoCollision"));
		Stand->SetGenerateOverlapEvents(false);
		Stand->SetCastShadow(false);
		Stand->SetVisibleInRayTracing(false);
		Stand->SetStaticMesh(&Mesh);
		Stand->SetEvaluateWorldPositionOffset(false);
		Stand->SetLODDistanceScale(.8f);
		Stand->SetCullDistances(End * 3 / 4, End);
		Stand->RegisterComponent();
		Stand->AddInstances(Roots, false, true, false);
		return Stand->GetInstanceCount();
	}

	void DressSlopes(TConstArrayView<FVector3f> Road, UStaticMeshComponent& Highway, UStaticMeshComponent* Threshold,
		UStaticMesh& Sapling, UStaticMesh& Fir, UInstancedStaticMeshComponent& Ridge)
	{
		// A coarse survey could mark a whole 20 by 10 m patch as planted
		// because of one sapling. Fill gaps between actual mature crowns.
		auto CellAt = [](const FVector& Point)
		{
			return FIntPoint(FMath::FloorToInt(Point.X / 435.), FMath::FloorToInt(Point.Y / 435.));
		};
		TSet<FIntPoint> Canopy;
		for (int32 I = 0; I < Ridge.GetInstanceCount(); ++I)
		{
			FTransform Pose;
			if (Ridge.GetInstanceTransform(I, Pose, true)) { Canopy.Add(CellAt(Pose.GetLocation())); }
		}
		FRandomStream Random(5629);
		FRandomStream Crown(91827);
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(RoadSlopes), true);
		const FVector Up(0., 0., 2600.);
		TArray<FTransform> Young, Mature, Backdrop;
		const double RidgeHeight = 2. * Ridge.GetStaticMesh()->GetBounds().BoxExtent.Z;
		const double YoungHeight = 2. * Sapling.GetBounds().BoxExtent.Z;
		const double FirHeight = 2. * Fir.GetBounds().BoxExtent.Z;
		int32 ThresholdRoots = 0;
		for (int32 Side : {-1, 1})
		{
			const int32 Before = Young.Num() + Mature.Num() + Backdrop.Num();
			TSet<FIntPoint> Surveyed, Planted;
			for (double Row = 109000.; Row > -16400.; Row -= Random.FRandRange(237.f, 345.f))
			{
				const double Reach = Side > 0 && FMath::Abs(Row) < 9380. ? 7650. : 5790.;
				for (double Band = 1320.; Band < Reach; Band += Random.FRandRange(237.f, 347.f))
				{
					const double Y = Row + Random.FRandRange(-128.f, 128.f);
					const double Depth = Band + Random.FRandRange(-105.f, 105.f);
					// Exclude the trail and its authored encounter, including overhang.
					if (Side > 0 && (FMath::Abs(Y) < 1580. ||
						(FMath::Abs(Y - 67500.) < 960. && Depth < 1830.))) { continue; }
					const FVector Centre = CentreAt(Road, Y);
					FVector P = Centre + FVector(Side * Depth, 0., 0.);
					// At the bay, the highway ends at x=-2.5 m. Continuing to
					// trace only that mesh leaves the entire eastern hill empty.
					const bool InWood = Side > 0 && FMath::Abs(Y) <= 9500. && P.X >= -250.;
					auto* Ground = InWood ? Threshold : &Highway;
					FHitResult Hit;
					if (!Ground || !Ground->LineTraceComponent(Hit, P + Up, P - Up, Query) || Hit.ImpactNormal.Z < .48) { continue; }
					const FIntPoint Cell(FMath::FloorToInt(Y / 2000.), FMath::FloorToInt(Depth / 1000.));
					Surveyed.Add(Cell);
					const double Rise = (Hit.ImpactPoint.Z - Centre.Z - 125.) / Depth;
					const double Facing = -Side * Hit.ImpactNormal.X;
					const double Exposure = FMath::SmoothStep(-.065, .135, Rise + .24 * Facing);
					bool Occupied = true;
					if (Depth >= 1930.) { Canopy.Add(CellAt(P), &Occupied); }
					if (!Occupied)
					{
						const double Height = Crown.FRandRange(1030.f, 2190.f);
						const double Scale = Height / RidgeHeight;
						const double Width = Scale * Crown.FRandRange(1.01f, 1.36f);
						const FVector Root = Hit.ImpactPoint - FVector(0.,0., Height * (.047 + .085 * (1. - Hit.ImpactNormal.Z)));
						const FRotator Turn(Crown.FRandRange(-4.f,4.f), Crown.FRandRange(-180.f,180.f), Crown.FRandRange(-4.f,4.f));
						Backdrop.Emplace(Turn, Root, FVector(Width,Width,Scale));
						Planted.Add(Cell);
						if (InWood) { ++ThresholdRoots; }
						continue;
					}
					// Low skirts hide the exposed soil below the canopy. Keep
					// full-detail firs sparse on slopes hidden by the ridge.
					if (Random.FRand() > .76 + .24 * Exposure) { continue; }
					const bool Tall = Random.FRand() < (Depth > 2250. ? .089f : .055f);
					const double Height = Tall ? Random.FRandRange(640.f, 1120.f) :
						Random.FRandRange(170.f, 338.f) * (.87 + .48 * Exposure);
					const double Scale = Height / (Tall ? FirHeight : YoungHeight);
					const double Width = Scale * Random.FRandRange(.94f, 1.36f);
					// Sink the root below the downhill lip, without tilting the trunk into the bank.
					P.Z = Hit.ImpactPoint.Z - Height * (.043 + .10 * (1. - Hit.ImpactNormal.Z));
					const FRotator Lean(Random.FRandRange(-4.f, 4.f), Random.FRandRange(-180.f, 180.f), Random.FRandRange(-5.f, 5.f));
					(Tall ? Mature : Young).Emplace(Lean, P, FVector(Width, Width, Scale));
					Planted.Add(Cell);
					if (InWood) { ++ThresholdRoots; }
				}
			}
			UE_LOG(LogTemp, Display, TEXT("Highway: %s slope %d roots in %d/%d traced 20x10m cells"),
				Side < 0 ? TEXT("west") : TEXT("east"), Young.Num() + Mature.Num() + Backdrop.Num() - Before, Planted.Num(), Surveyed.Num());
		}
		const int32 Small = PlantSlope(Highway, Sapling, Young, 19600);
		const int32 Large = PlantSlope(Highway, Fir, Mature, 26900);
		const int32 Filled = PlantSlope(Highway, *Ridge.GetStaticMesh(), Backdrop, 26900);
		UE_LOG(LogTemp, Display, TEXT("Highway: slope instances %d young spruce, %d full fir, %d on GreenThreshold, %d gaps filled"),
			Small, Large, ThresholdRoots, Filled);
	}
}

void FFellTyreTracks::Prepare(UStaticMeshComponent& Road)
{
	auto* Surface = Road.CreateDynamicMaterialInstance(0);
	if (!Surface) { return; }
	TArray64<uint8> Empty;
	Empty.SetNumZeroed(RoadCanopy::Stations * sizeof(FFloat16Color));
	UTexture2D* Map = UTexture2D::CreateTransient(RoadCanopy::Stations, 1, PF_FloatRGBA, NAME_None, Empty);
	if (!Map) { return; }
	Map->NeverStream = true;
	Map->SRGB = false;
	Map->Filter = TF_Bilinear;
	Map->AddressX = Map->AddressY = TA_Clamp;
	Map->UpdateResource();
	Surface->SetTextureParameterValue(TEXT("TyreStrip"), Map);
	Surface->SetScalarParameterValue(TEXT("TyreWeight"), 1.f);
	Strip = Map;
}

void FFellTyreTracks::Record(double Station, double Left, double Right)
{
	// UV.y runs south from -1351 m to +1 m. The front axle stops at +2.32.
	const int32 Index = FMath::FloorToInt((Station + 102000.) / 50.);
	if (Index <= LastIndex || Index >= RoadCanopy::Stations || !Strip.IsValid() || !Strip->GetResource()) { return; }
	// Never paint across a camera review jump. Interpolate small gaps on slow frames.
	const int32 Count = LastIndex == INDEX_NONE || Index - LastIndex > 10 ? 1 : Index - LastIndex;
	const FVector2D Offsets(Left * .01, Right * .01);
	auto* Pixels = new FFloat16Color[Count];
	for (int32 I = 0; I < Count; ++I)
	{
		const FVector2D Pair = FMath::Lerp(LastOffsets, Offsets, double(I + 1) / Count);
		Pixels[I] = FFloat16Color(FLinearColor(float(Pair.X), float(Pair.Y), 1.f, 1.f));
	}
	const auto* Region = new FUpdateTextureRegion2D(Index - Count + 1, 0, 0, 0, Count, 1);
	Strip->UpdateTextureRegions(0, 1, Region, Count * sizeof(FFloat16Color), sizeof(FFloat16Color),
		reinterpret_cast<uint8*>(Pixels), [](uint8* Data, const FUpdateTextureRegion2D* Area)
		{
			delete[] reinterpret_cast<FFloat16Color*>(Data);
			delete Area;
		});
	LastIndex = Index;
	LastOffsets = Offsets;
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
	FLayBy Bay;
	int32 Groups = 0, Trimmed = 0;
	UStaticMesh* Sapling = nullptr;
	UStaticMeshComponent* Threshold = nullptr;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		auto* Ground = Cast<UStaticMeshComponent>(It->GetRootComponent());
		if (Ground && Ground->GetStaticMesh() && Ground->GetStaticMesh()->GetFName() == TEXT("SM_GreenThreshold"))
		{
			Threshold = Ground;
		}
		TInlineComponentArray<UInstancedStaticMeshComponent*> Batches(*It);
		for (auto* Batch : Batches)
		{
			// Only Dale's plain, saved planting actors. Contact and wildlife
			// components maintain independent current/previous transform buffers.
			if (!Batch->GetStaticMesh() || Batch->GetMobility() != EComponentMobility::Static ||
				Batch->HasAnyFlags(RF_Transient) || It->GetClass() != AActor::StaticClass()) { continue; }
			if (Batch->GetStaticMesh()->GetFName() == TEXT("spruce_small_02")) { Sapling = Batch->GetStaticMesh(); }
			Trimmed += TrimBay(*Batch);
			int32 Start, End;
			Batch->GetCullDistances(Start, End);
			if (Start == End * 3 / 4) { Bay.Find(*Batch,End); }
			// The arch fringe shares its mesh with ground moss (2300 cm).
			// Keep the scan's albedo and match the fallen fir's normal strength.
			if (End == 4100 && Batch->GetStaticMesh()->GetFName() == TEXT("SM_IcelandicMossClusters_02"))
			{
				if (auto* Moss = Batch->CreateDynamicMaterialInstance(0))
				{
					Moss->SetScalarParameterValue(TEXT("ALBEDO_Contrast"), 1.f);
					Moss->SetScalarParameterValue(TEXT("ALBEDO_Intensity"), 1.f);
					Moss->SetScalarParameterValue(TEXT("NORMAL_Strength"), 1.2f);
				}
			}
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

	Bay.Dress(*Surface,Threshold);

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
				FVector P = CentreAt(Road, Y);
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
	if (Sapling && Plants[Fir].Group)
	{
		DressSlopes(Road, *Surface, Threshold, *Sapling, *Plants[Fir].Group->GetStaticMesh(), *Plants[Distant].Group);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Highway: missing hill planting mesh, sapling=%s fir=%s"),
			*GetNameSafe(Sapling), *GetNameSafe(Plants[Fir].Group));
	}
	FitSpruce(World);
}
