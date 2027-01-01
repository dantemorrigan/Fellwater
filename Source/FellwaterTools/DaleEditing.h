#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "DaleEditing.generated.h"

UCLASS()
class UDaleEditing : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // Update one existing source mip and keep all material references and import settings.
    UFUNCTION(BlueprintCallable, Category="Dale")
    static bool UpscaleSurface(UTexture2D* Texture, int32 OriginalSize, int32 TargetSize,
        const FString& HighResolutionScan, const FString& DetailFile);

    // A regular grid, indexed along the stream first, with bank weights in vertex colours.
    UFUNCTION(BlueprintCallable, Category="Dale")
    static UStaticMesh* ImportGrid(FName Name, UMaterialInterface* Surface, bool bWater);

    UFUNCTION(BlueprintCallable, Category="Dale")
    static int32 ExcavateBlackspire(UStaticMesh* Terrain);

    // Use the runtime walking limit when dressing the outer ridges.
    UFUNCTION(BlueprintCallable, Category="Dale")
    static TArray<FVector2D> WalkingContour(FName Level);

    UFUNCTION(BlueprintCallable, Category="Dale")
    static int32 ResurfaceHighway(UStaticMesh* Mesh);

    UFUNCTION(BlueprintCallable, Category="Dale")
    static bool ShapeBeck(UStaticMesh* Mesh);

    // Stations hold X, Y, half-width (metres) and maximum depression (cm).
    // Supply the live component for a collision check, except on the spare crater mesh.
    UFUNCTION(BlueprintCallable, Category="Dale")
    static int32 PressTrail(UStaticMesh* Mesh, const TArray<FVector4>& Stations, UStaticMeshComponent* Ground);

    UFUNCTION(BlueprintCallable, Category="Dale")
    static int32 MoveBeckBank(UInstancedStaticMeshComponent* Group, UStaticMeshComponent* Terrain);

    UFUNCTION(BlueprintCallable, Category="Dale")
    static int32 SeatRocks(UInstancedStaticMeshComponent* Group, UStaticMeshComponent* Terrain);

    UFUNCTION(BlueprintCallable, Category="Dale")
    static UInstancedStaticMeshComponent* PlantGroup(AActor* Owner, UStaticMesh* Mesh,
        const TArray<FTransform>& Placements, int32 CullEnd, bool bShadows, bool bSolid);

    UFUNCTION(BlueprintCallable, Category="Dale")
    static bool FitGroundCover(UInstancedStaticMeshComponent* Group, UStaticMeshComponent* Terrain, bool bShrubs);

    UFUNCTION(BlueprintCallable, Category="Dale")
    static bool AddCottageWindowLOD(UStaticMesh* Cottage);
};
