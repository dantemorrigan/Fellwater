#include "FellLevel.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

bool FellLevel::IsDuel(const UWorld* World)
{
	return UGameplayStatics::GetCurrentLevelName(World, true) == TEXT("Duel");
}

bool FellLevel::IsMoonfall(const UWorld* World)
{
	// Strip the editor instance prefix so Play In Editor uses the same entry as standalone.
	return UGameplayStatics::GetCurrentLevelName(World, true) == TEXT("Moonfall");
}

bool FellLevel::IsHearth(const UWorld* World)
{
	return UGameplayStatics::GetCurrentLevelName(World, true) == TEXT("Hearth");
}

bool FellLevel::IsGreatHall(const UWorld* World)
{
	return UGameplayStatics::GetCurrentLevelName(World, true) == TEXT("GreatHall");
}

bool FellLevel::IsTitanCliff(const UWorld* World)
{
	return UGameplayStatics::GetCurrentLevelName(World, true) == TEXT("TitanCliff");
}

bool FellLevel::IsBlackwater(const UWorld* World)
{
	const FString Name = UGameplayStatics::GetCurrentLevelName(World, true);
	return Name == TEXT("Blackwater") || Name == TEXT("GreenForest");
}

bool FellLevel::IsTerrain(const UStaticMeshComponent* Mesh)
{
	if (!Mesh || !Mesh->GetStaticMesh()) { return false; }
	const FName Name = Mesh->GetStaticMesh()->GetFName();
	return Name == TEXT("SM_Dale") || Name == TEXT("SM_DaleCrater") || Name == TEXT("SM_Moonfall")
		|| Name == TEXT("SM_HearthVale") || Name == TEXT("SM_Blackwater")
		|| Name == TEXT("SM_GreenThreshold") || Name == TEXT("SM_GreenHighway")
		|| (Name == TEXT("Glacier") && Mesh->ComponentHasTag(TEXT("TitanTrail")));
}
