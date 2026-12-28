#include "DaleEditing.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescriptionBuilder.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"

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
