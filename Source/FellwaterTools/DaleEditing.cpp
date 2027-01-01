#include "DaleEditing.h"
#include "FellBeck.h"
#include "Fellwater/FellRoadCanopy.h"
#include "Fellwater/FellWorldBoundary.h"
#include "Algo/BinarySearch.h"
#include "StaticMeshCompiler.h"
#include "UObject/MetaData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescriptionBuilder.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"

TArray<FVector2D> UDaleEditing::WalkingContour(FName Level)
{
    const auto Points = FFellWorldBoundary::Contour(Level);
    return TArray<FVector2D>(Points.GetData(), Points.Num());
}

// Lower only the survey under the nave. Retain the sculpted road,
// its vertex paint and the full continuous collision below the crypt.
int32 UDaleEditing::ExcavateBlackspire(UStaticMesh* Terrain)
{
    if (!Terrain || Terrain->GetPathName() != TEXT("/Game/Dale/SM_HearthVale.SM_HearthVale")) return -1;
    FStaticMeshCompilingManager::Get().FinishCompilation({Terrain});
    FMeshDescription* Source = Terrain->GetMeshDescription(0);
    if (!Source || !Terrain->GetBodySetup() ||
        Terrain->GetBodySetup()->CollisionTraceFlag != CTF_UseComplexAsSimple) return -1;
    auto Positions = Source->GetVertexPositions();
    TArray<FVertexID> Floor;
    for (FVertexID Id : Source->Vertices().GetElementIDs())
    {
        const FVector3f P = Positions[Id];
        if (P.X < 47000.f || P.X > 54350.f || FMath::Abs(P.Y) > 1630.f) continue;
        if (P.Z == 11800.f) continue;
        if (FMath::Abs(P.Z - 12900.f) > 8.f) return -1;
        Floor.Add(Id);
    }
    if (!Floor.IsEmpty())
    {
        Terrain->Modify();
        for (FVertexID Id : Floor) Positions[Id].Z = 11800.f;
        Terrain->CommitMeshDescription(0);
        Terrain->PostEditChange();
        Terrain->MarkPackageDirty();
    }
    return Floor.Num();
}

// Local centimetres from light() in hearth_blender.py. The four thin bars
// per pane are separate timbers. Keep the outer frame, shutters and sill.
static bool IsWindowBarVertex(FVector3f Point)
{
    const bool bGable = FMath::Abs(Point.X) > 500.f;
    const float Depth = bGable ? FMath::Abs(Point.X) - 500.f : FMath::Abs(Point.Y) - 350.f;
    const float Span = FMath::Abs(bGable ? FMath::Abs(Point.Y) - 132.f : FMath::Abs(Point.X) - 181.f);
    const float Height = Point.Z - (bGable ? 130.f : 119.f);
    if (Depth < 17.99f || Depth > 24.01f || Height < -.01f || Height > 122.01f) return false;
    return Span <= 3.01f || FMath::Abs(Span - 20.f) <= 1.51f ||
        (Span <= 41.01f && FMath::Abs(Height - 64.f) <= 2.51f);
}

bool UDaleEditing::AddCottageWindowLOD(UStaticMesh* Cottage)
{
    if (!Cottage || Cottage->GetPathName() != TEXT("/Game/Hearth/Cottage.Cottage")
        || Cottage->GetNumSourceModels() != 1) return false;
    const FMeshDescription* Original = Cottage->GetMeshDescription(0);
    if (!Original) return false;
    TArray<FTriangleID> Bars;
    for (FTriangleID Tri : Original->Triangles().GetElementIDs())
    {
        const auto Verts = Original->GetTriangleVertices(Tri);
        if (IsWindowBarVertex(Original->GetVertexPosition(Verts[0])) &&
            IsWindowBarVertex(Original->GetVertexPosition(Verts[1])) &&
            IsWindowBarVertex(Original->GetVertexPosition(Verts[2])))
        {
            Bars.Add(Tri);
        }
    }
    // Each octagonal timber has 16 side triangles and two six-triangle caps.
    UE_LOG(LogTemp, Display, TEXT("Cottage: %d window bar triangles"), Bars.Num());
    if (Bars.Num() != 8 * 4 * 28) return false;
    FMeshDescription Distant(*Original);
    Distant.DeleteTriangles(Bars);
    FElementIDRemappings Remap;
    Distant.Compact(Remap);
    Cottage->Modify();
    Cottage->SetAutoComputeLODScreenSize(false);
    Cottage->GetSourceModel(0).ScreenSize = 1.f;
    FStaticMeshSourceModel& Far = Cottage->AddSourceModel();
    Far.BuildSettings = Cottage->GetSourceModel(0).BuildSettings;
    Far.ReductionSettings.BaseLODModel = 1;
    Far.ScreenSize = .24f;
    Cottage->CreateMeshDescription(1, MoveTemp(Distant));
    Cottage->CommitMeshDescription(1);
    for (int32 Section = 0; Section < Cottage->GetNumSections(0); ++Section)
    {
        Cottage->GetSectionInfoMap().Set(1, Section, Cottage->GetSectionInfoMap().Get(0, Section));
        Cottage->GetOriginalSectionInfoMap().Set(1, Section, Cottage->GetOriginalSectionInfoMap().Get(0, Section));
    }
    Cottage->PostEditChange();
    Cottage->MarkPackageDirty();
    return true;
}

UStaticMesh* UDaleEditing::ImportGrid(FName Name, UMaterialInterface* Surface, bool bWater)
{
    const FString File = FPaths::ProjectSavedDir() / TEXT("Work") / (Name.ToString() + TEXT(".grid"));
    TUniquePtr<FArchive> In(IFileManager::Get().CreateFileReader(*File));
    if (!In || !Surface) return nullptr;

    int32 Rows, Cols;
    *In << Rows << Cols;
    if (Rows < 2 || Cols < 2 || Rows > 4096 || Cols > 4096 ||
        In->TotalSize() != 8 + Rows * Cols * 9 * sizeof(float)) return nullptr;

    const FString Path = TEXT("/Game/Dale/") + Name.ToString();
    if (FindObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Name.ToString()))) return nullptr;
    UPackage* Package = CreatePackage(*Path);
    UStaticMesh* Mesh = NewObject<UStaticMesh>(Package, Name, RF_Public | RF_Standalone | RF_Transactional);
    Mesh->InitResources();
    auto& Settings = Mesh->AddSourceModel().BuildSettings;
    Settings.bRecomputeNormals = true;
    Settings.bRecomputeTangents = true;
    Settings.bUseFullPrecisionUVs = true;
    Settings.bGenerateLightmapUVs = false;
    Settings.bUseMikkTSpace = false;
    Mesh->GetStaticMaterials().Emplace(Surface, FName("Surface"), FName("Surface"));

    FMeshDescription Desc;
    FStaticMeshAttributes(Desc).Register();
    FMeshDescriptionBuilder Builder;
    Builder.SetMeshDescription(&Desc);
    Builder.SetNumUVLayers(1);
    Builder.SuspendMeshDescriptionIndexing();
    const auto Group = Builder.AppendPolygonGroup(TEXT("Surface"));
    TArray<FVertexInstanceID> Verts;
    Verts.Reserve(Rows * Cols);
    for (int32 Index = 0; Index < Rows * Cols; ++Index)
    {
        float V[9];
        In->Serialize(V, sizeof(V));
        const auto Vertex = Builder.AppendVertex(FVector(V[0], V[1], V[2]));
        const auto Corner = Builder.AppendInstance(Vertex);
        Builder.SetInstanceUV(Corner, FVector2D(V[3], V[4]));
        Builder.SetInstanceColor(Corner, FVector4f(V[5], V[6], V[7], V[8]));
        Verts.Add(Corner);
    }
    for (int32 Row = 1; Row < Rows; ++Row)
    {
        for (int32 Col = 1; Col < Cols; ++Col)
        {
            const int32 I = Row * Cols + Col;
            Builder.AppendTriangle(Verts[I-Cols-1], Verts[I-Cols], Verts[I], Group);
            Builder.AppendTriangle(Verts[I-Cols-1], Verts[I], Verts[I-1], Group);
        }
    }
    Builder.ResumeMeshDescriptionIndexing();
    Mesh->CreateMeshDescription(0, MoveTemp(Desc));
    Mesh->CommitMeshDescription(0);
    Mesh->CreateBodySetup();
    Mesh->GetBodySetup()->CollisionTraceFlag = CTF_UseComplexAsSimple;
    if (bWater) Mesh->GetBodySetup()->DefaultInstance.SetCollisionProfileName(TEXT("NoCollision"));
    Mesh->Build(false);
    FAssetRegistryModule::AssetCreated(Mesh);
    Mesh->MarkPackageDirty();
    return Mesh;
}

int32 UDaleEditing::ResurfaceHighway(UStaticMesh* Mesh)
{
    if (!Mesh || Mesh->GetPathName() != TEXT("/Game/Dale/SM_GreenHighway.SM_GreenHighway")) return -1;
    FStaticMeshCompilingManager::Get().FinishCompilation({Mesh});
    const FMeshDescription* Source = Mesh->GetMeshDescription(0);
    if (!Source || Source->Vertices().Num() != Source->VertexInstances().Num() ||
        !Mesh->GetBodySetup() || Mesh->GetBodySetup()->CollisionTraceFlag != CTF_UseComplexAsSimple) return -1;

    // UV.x is the signed offset in survey metres. Keep repairs, verge and
    // shared trail boundary intact, including when the pass is run again.
    static const FName Tag(TEXT("FellwaterAsphalt7cm"));
    if (Mesh->GetPackage()->GetMetaData().HasValue(Mesh, Tag)) return 0;
    FMeshDescription Edited(*Source);
    const auto UVs = FStaticMeshAttributes(Edited).GetVertexInstanceUVs();
    auto Positions = Edited.GetVertexPositions();
    int32 Count = 0;
    for (FVertexInstanceID Corner : Edited.VertexInstances().GetElementIDs())
    {
        const double Lift = FellRoadLift(100. * UVs[Corner].X);
        if (Lift <= 0.) continue;
        Positions[Edited.GetVertexInstanceVertex(Corner)].Z += float(Lift);
        ++Count;
    }
    if (Count == 0 || Count == Source->Vertices().Num()) return -1;
    Mesh->Modify();
    Mesh->CreateMeshDescription(0, MoveTemp(Edited));
    Mesh->CommitMeshDescription(0);
    Mesh->GetPackage()->GetMetaData().SetValue(Mesh, Tag, TEXT("1"));
    Mesh->PostEditChange();
    FStaticMeshCompilingManager::Get().FinishCompilation({Mesh});
    Mesh->MarkPackageDirty();
    return Count;
}

bool UDaleEditing::ShapeBeck(UStaticMesh* Mesh)
{
    if (!Mesh || (Mesh->GetPathName() != TEXT("/Game/Dale/SM_Dale.SM_Dale") &&
        Mesh->GetPathName() != TEXT("/Game/Dale/SM_DaleCrater.SM_DaleCrater"))) return false;
    const FMeshDescription* Original = Mesh->GetMeshDescription(0);
    if (!Original || Original->Vertices().Num() != Original->VertexInstances().Num()) return false;

    // UV0 stores the original survey in 2.45 m units, including the extra rows of
    // the crater. Leave it untouched, so reapplying the pass cannot move a bank twice.
    FMeshDescription Edited(*Original);
    const auto UVs = FStaticMeshAttributes(Edited).GetVertexInstanceUVs();
    auto Positions = Edited.GetVertexPositions();
    int32 Changed = 0;
    for (FVertexInstanceID Corner : Edited.VertexInstances().GetElementIDs())
    {
        const FVertexID Vertex = Edited.GetVertexInstanceVertex(Corner);
        FVector3f P = Positions[Vertex];
        const FVector2f UV = UVs[Corner];
        if (FMath::Abs(P.X-245.f*UV.X) > .05f) return false;
        const double X = .01*P.X;
        if (X <= -298. || X >= 418. || (X >= 2. && X <= 24.)) continue;
        const double OriginalY = 245.*UV.Y;
        const double NewY = 100.*FellBeck::FSection(X).MoveBank(.01*OriginalY);
        if (FMath::Abs(NewY-OriginalY) < .01 || FMath::Abs(NewY-P.Y) < .01) continue;
        if (FMath::Abs(OriginalY-P.Y) > .05) return false;
        P.Y = float(NewY);
        Positions[Vertex] = P;
        ++Changed;
    }
    if (Changed)
    {
        Mesh->Modify();
        Mesh->CreateMeshDescription(0, MoveTemp(Edited));
        Mesh->CommitMeshDescription(0);
        Mesh->PostEditChange();
        Mesh->MarkPackageDirty();
    }
    UE_LOG(LogTemp, Display, TEXT("Beck: %d vertices moved on %s"), Changed, *Mesh->GetName());
    return true;
}

int32 UDaleEditing::PressTrail(UStaticMesh* Mesh, const TArray<FVector4>& Stations, UStaticMeshComponent* Ground)
{
    if (!Mesh || Stations.Num() < 2 || !Mesh->GetPackage()->GetName().StartsWith(TEXT("/Game/Dale/"))) return -1;
    const FName Name = Mesh->GetFName();
    const bool bCart = Name == TEXT("SM_HearthVale");
    if (!bCart && Name != TEXT("SM_Dale") && Name != TEXT("SM_DaleCrater") &&
        Name != TEXT("SM_Moonfall") && Name != TEXT("SM_GreenThreshold") && Name != TEXT("SM_Blackwater")) return -1;
    if (Ground ? Ground->GetStaticMesh() != Mesh : Name != TEXT("SM_DaleCrater")) return -1;

    constexpr double FullDepth = 4.;
    for (int32 I = 0; I < Stations.Num(); ++I)
    {
        const FVector4& S = Stations[I];
        if (S.ContainsNaN() || S.Z < .15 || S.Z > 1.5 || S.W < 0. || S.W > FullDepth ||
            (I && S.X <= Stations[I-1].X)) return -1;
    }

    FStaticMeshCompilingManager::Get().FinishCompilation({Mesh});
    FMeshDescription* Source = Mesh->GetMeshDescription(0);
    if (!Source || Source->Vertices().Num() != Source->VertexInstances().Num() ||
        !Mesh->GetBodySetup() || Mesh->GetBodySetup()->CollisionTraceFlag != CTF_UseComplexAsSimple) return -1;
    auto Colors = FStaticMeshAttributes(*Source).GetVertexInstanceColors();
    auto Positions = Source->GetVertexPositions();
    // Alpha was white on all six surveys. Storing the quantized cut in this
    // channel both drives the surface and allows an editor to lift the old cut.
    static const FName Tag(TEXT("FellwaterTrailDepth"));
    const bool bEdited = Mesh->GetPackage()->GetMetaData().HasValue(Mesh, Tag);
    struct FChange
    {
        FVertexInstanceID Corner;
        float Alpha;
    };
    TArray<FChange> Changes;
    for (FVertexInstanceID Corner : Source->VertexInstances().GetElementIDs())
    {
        const float Old = Colors[Corner].W;
        if (!bEdited && Old != 1.f) return -1;
        const FVector3f P = Positions[Source->GetVertexInstanceVertex(Corner)];
        const double X = P.X * .01;
        double Depth = 0.;
        if (X >= Stations[0].X && X < Stations.Last().X)
        {
            const int32 I = Algo::UpperBoundBy(Stations, X, [](const FVector4& S) { return S.X; });
            const FVector4& A = Stations[I-1];
            const FVector4& B = Stations[I];
            const double T = (X-A.X) / (B.X-A.X);
            const double Slope = (B.Y-A.Y) / (B.X-A.X);
            const double Side = FMath::Abs(P.Y*.01 - FMath::Lerp(A.Y,B.Y,T)) / FMath::Sqrt(1.+Slope*Slope);
            // Two worn tracks on the switchbacks. The other paths are single file.
            const double Distance = bCart ? FMath::Abs(Side-.69) : Side;
            const double Width = FMath::Lerp(A.Z,B.Z,T);
            Depth = FMath::Lerp(A.W,B.W,T) * (1. - FMath::SmoothStep(.14*Width, Width, Distance));
        }
        const float Alpha = 1.f - FMath::RoundToInt(255.*Depth/FullDepth) / 255.f;
        if (Old != Alpha) Changes.Add({Corner, Alpha});
    }
    if (Changes.IsEmpty()) return 0;

    Mesh->Modify();
    Mesh->ModifyMeshDescription(0);
    TArray<FVector> Samples;
    const int32 Interval = FMath::Max(1, Changes.Num()/48);
    for (int32 I = 0; I < Changes.Num(); ++I)
    {
        const FChange Change = Changes[I];
        FVector3f& P = Positions[Source->GetVertexInstanceVertex(Change.Corner)];
        float& Alpha = Colors[Change.Corner].W;
        P.Z += float(FullDepth)*(Change.Alpha-Alpha);
        Alpha = Change.Alpha;
        if (Ground && I % Interval == 0)
        {
            Samples.Add(Ground->GetComponentTransform().TransformPosition(FVector(P)));
        }
    }
    Mesh->GetPackage()->GetMetaData().SetValue(Mesh, Tag, TEXT("cm = 4 * (1 - alpha)"));
    Mesh->CommitMeshDescription(0);
    Mesh->PostEditChange();
    FStaticMeshCompilingManager::Get().FinishCompilation({Mesh});
    Mesh->MarkPackageDirty();

    const FCollisionQueryParams Query(SCENE_QUERY_STAT(PressTrail), true);
    double MaxGap = 0.;
    for (const FVector& P : Samples)
    {
        // Offset the ray by a fraction of a millimetre to avoid a shared edge.
        FHitResult Hit;
        if (!Ground->LineTraceComponent(Hit, P+FVector(.01,.02,30.), P+FVector(.01,.02,-30.), Query)) return -1;
        MaxGap = FMath::Max(MaxGap, FMath::Abs(Hit.ImpactPoint.Z-P.Z));
    }
    UE_LOG(LogTemp, Display, TEXT("Trail: %s, vertices=%d, collision probes=%d, max gap=%.3f cm"),
        *Name.ToString(), Changes.Num(), Samples.Num(), MaxGap);
    return MaxGap <= .15 ? Changes.Num() : -1;
}

int32 UDaleEditing::MoveBeckBank(UInstancedStaticMeshComponent* Group, UStaticMeshComponent* Terrain)
{
    if (!Group || !Group->GetStaticMesh() || !Terrain || !Terrain->GetStaticMesh() ||
        Terrain->GetStaticMesh()->GetFName() != TEXT("SM_Dale")) return -1;
    static const FName Moved(TEXT("BeckMeanders"));
    if (Group->ComponentHasTag(Moved)) return 0;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(MoveBeckBank), true);
    int32 Count = 0;
    for (int32 I = 0; I < Group->GetInstanceCount(); ++I)
    {
        FTransform T;
        if (!Group->GetInstanceTransform(I,T,true)) return -1;
        FVector P = T.GetLocation();
        const double X = .01*P.X;
        if (X <= -298. || X >= 418. || (X >= 2. && X <= 24.)) continue;
        const double Y = 100.*FellBeck::FSection(X).MoveBank(.01*P.Y);
        if (FMath::Abs(Y-P.Y) < .01) continue;
        P.Y = Y;
        // Interpolated positions on the coarser upstream triangles can stand
        // above the surface even if the bank vertices agree exactly.
        FHitResult Hit;
        const FVector Lift(0.,0.,350.);
        if (Terrain->LineTraceComponent(Hit,P+Lift,P-Lift,Query))
        {
            P.Z = FMath::Min(P.Z,Hit.ImpactPoint.Z-2.);
        }
        T.SetLocation(P);
        if (!Count) Group->Modify();
        if (!Group->UpdateInstanceTransform(I,T,true,false,true)) return -1;
        ++Count;
    }
    if (Count)
    {
        Group->ComponentTags.AddUnique(Moved);
        Group->MarkRenderStateDirty();
        Group->MarkPackageDirty();
    }
    return Count;
}

int32 UDaleEditing::SeatRocks(UInstancedStaticMeshComponent* Group, UStaticMeshComponent* Terrain)
{
    if (!Group || !Group->GetStaticMesh() || !Terrain || !Terrain->GetStaticMesh()) return -1;
    const FMeshDescription* Mesh = Group->GetStaticMesh()->GetMeshDescription(0);
    if (!Mesh) return -1;
    const FBox Box = Group->GetStaticMesh()->GetBoundingBox();
    // A scan can have an offset pivot and a sloping underside. Keep a sample
    // of the actual lowest vertices across its footprint, not the box corners.
    TMap<FIntPoint,FVector> Bottom;
    for (FVertexID V : Mesh->Vertices().GetElementIDs())
    {
        const FVector P(Mesh->GetVertexPosition(V));
        const FVector Cell = (P-Box.Min)*5./Box.GetSize();
        const FIntPoint Key(FMath::FloorToInt(Cell.X),FMath::FloorToInt(Cell.Y));
        if (!Bottom.Contains(Key) || P.Z < Bottom[Key].Z) Bottom.Add(Key,P);
    }
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(SeatRocks),true);
    const FBox Land = Terrain->Bounds.GetBox();
    int32 Moved = 0;
    for (int32 I = 0; I < Group->GetInstanceCount(); ++I)
    {
        FTransform T;
        if (!Group->GetInstanceTransform(I,T,true)) return -1;
        const double Sink = Box.GetSize().Z*FMath::Abs(T.GetScale3D().Z)*.21;
        double Gap = DBL_MAX;
        for (const auto& Pair : Bottom)
        {
            const FVector P = T.TransformPosition(Pair.Value);
            FHitResult Hit;
            if (Terrain->LineTraceComponent(Hit,FVector(P.X,P.Y,Land.Max.Z+10.),
                FVector(P.X,P.Y,Land.Min.Z-10.),Query))
            {
                Gap = FMath::Min(Gap,P.Z-Hit.ImpactPoint.Z);
                if (Gap <= -Sink) break;
            }
        }
        if (Gap == DBL_MAX || Gap+Sink < .2) continue;
        T.AddToTranslation(FVector(0.,0.,-Gap-Sink));
        if (!Moved) Group->Modify();
        if (!Group->UpdateInstanceTransform(I,T,true,false,true)) return -1;
        ++Moved;
    }
    if (Moved)
    {
        Group->MarkRenderStateDirty();
        Group->MarkPackageDirty();
    }
    return Moved;
}

bool UDaleEditing::FitGroundCover(UInstancedStaticMeshComponent* Group, UStaticMeshComponent* Terrain, bool bShrubs)
{
    if (!Group || !Group->GetStaticMesh() || !Terrain || !Terrain->GetStaticMesh()) return false;
    const int32 Count = Group->GetInstanceCount();
    if (!Count) return true;
    const FBox Bounds = Terrain->Bounds.GetBox();
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FitGroundCover), true);
    auto Ground = [&](const FVector& P, double& Z)
    {
        FHitResult Hit;
        if (!Terrain->LineTraceComponent(Hit, FVector(P.X,P.Y,Bounds.Max.Z+10.),
                FVector(P.X,P.Y,Bounds.Min.Z-10.), Query)) return false;
        Z = Hit.ImpactPoint.Z;
        return true;
    };

    // Grass cards have an off-centre pivot. Test their root plane, not the
    // pivot alone. Woody shrubs instead meet the ground at a central stem.
    const auto Box = Group->GetStaticMesh()->GetBounds();
    const FVector Centre = bShrubs ? FVector::ZeroVector : FVector(Box.Origin.X,Box.Origin.Y,0.);
    const FVector Radius = bShrubs ? FVector(8.,8.,0.) : FVector(Box.BoxExtent.X*.84,Box.BoxExtent.Y*.84,0.);
    TArray<FVector> Roots;
    for (int32 X = -1; X <= 1; ++X)
        for (int32 Y = -1; Y <= 1; ++Y)
            Roots.Add(Centre + FVector(X*Radius.X,Y*Radius.Y,0.));
    Roots.AddUnique(FVector::ZeroVector);

    auto Clearance = [&](const FTransform& Plant, double& Gap)
    {
        Gap = -DBL_MAX;
        for (const FVector& Root : Roots)
        {
            const FVector P = Plant.TransformPosition(Root);
            double Z;
            if (!Ground(P,Z)) return false;
            Gap = FMath::Max(Gap, P.Z-Z);
        }
        return true;
    };

    int32 Raised = 0;
    double Before = -DBL_MAX, After = -DBL_MAX;
    FVector Worst = FVector::ZeroVector;
    TArray<FTransform> Plants;
    Plants.Reserve(Count);
    for (int32 I = 0; I < Count; ++I)
    {
        FTransform Plant;
        double Gap;
        if (!Group->GetInstanceTransform(I,Plant,true) || !Clearance(Plant,Gap)) return false;
        if (Gap > 5.) ++Raised;
        if (Gap > Before) { Before = Gap; Worst = Plant.GetLocation(); }

        if (!bShrubs)
        {
            // Remove the previous tilt so repeated editing preserves the heading.
            const FQuat Yaw = FQuat::FindBetweenNormals(Plant.GetUnitAxis(EAxis::Z), FVector::UpVector) * Plant.GetRotation();
            const FVector Scale = Plant.GetScale3D();
            const FVector P = Plant.GetLocation() + Yaw.RotateVector(Centre*Scale);
            const double R = FMath::Max(5., .5*(Radius.X*Scale.X+Radius.Y*Scale.Y));
            double West, East, North, South;
            if (!Ground(P-FVector(R,0.,0.),West) || !Ground(P+FVector(R,0.,0.),East) ||
                !Ground(P-FVector(0.,R,0.),South) || !Ground(P+FVector(0.,R,0.),North)) return false;
            const FVector Up = FVector(West-East,South-North,2.*R).GetSafeNormal();
            Plant.SetRotation(FQuat::FindBetweenNormals(FVector::UpVector,Up) * Yaw);
            if (!Clearance(Plant,Gap)) return false;
        }
        const double Burial = (bShrubs ? 15. : 2.6) * FMath::Clamp(Plant.GetScale3D().X,.4,1.8);
        Plant.AddToTranslation(FVector(0.,0.,-Gap-Burial));
        Plants.Add(Plant);
    }

    Group->Modify();
    if (!Group->BatchUpdateInstancesTransforms(0,Plants,true,true,true)) return false;
    Group->MarkPackageDirty();
    for (int32 I = 0; I < Count; ++I)
    {
        FTransform Saved;
        double Gap;
        if (!Group->GetInstanceTransform(I,Saved,true) || !Clearance(Saved,Gap)) return false;
        After = FMath::Max(After,Gap);
    }
    UE_LOG(LogTemp, Display, TEXT("RootFit %s count=%d raised=%d before=%.2f cm at %s after=%.2f cm"),
        *Group->GetStaticMesh()->GetName(),Count,Raised,Before,*Worst.ToString(),After);
    return After <= 0.;
}

UInstancedStaticMeshComponent* UDaleEditing::PlantGroup(AActor* Owner, UStaticMesh* Mesh,
    const TArray<FTransform>& Placements, int32 CullEnd, bool bShadows, bool bSolid)
{
    if (!Owner || !Mesh || Placements.IsEmpty()) return nullptr;
    Owner->Modify();
    auto* Group = NewObject<UInstancedStaticMeshComponent>(Owner, NAME_None, RF_Transactional);
    Owner->AddInstanceComponent(Group);
    Group->SetMobility(EComponentMobility::Static);
    if (USceneComponent* Root = Owner->GetRootComponent())
    {
        Root->SetMobility(EComponentMobility::Static);
        Group->SetupAttachment(Root);
    }
    else
    {
        Owner->SetRootComponent(Group);
    }
    Group->SetStaticMesh(Mesh);
    Group->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
    Group->SetCanEverAffectNavigation(false);
    Group->SetCullDistances(CullEnd * 3 / 4, CullEnd);
    Group->SetCastShadow(bShadows);
    Group->SetVisibleInRayTracing(bShadows);
    Group->RegisterComponent();
    Group->AddInstances(Placements, false, true, false);
    Owner->MarkPackageDirty();
    return Group;
}
