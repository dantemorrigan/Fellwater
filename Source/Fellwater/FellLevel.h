#pragma once

#include "CoreMinimal.h"

class UStaticMeshComponent;
class UWorld;

namespace FellLevel
{
	inline constexpr const TCHAR* Valley = TEXT("/Game/Dale/Fellwater");
	inline constexpr const TCHAR* Duel = TEXT("/Game/Duel/Duel");
	inline constexpr const TCHAR* Chapel = TEXT("/Game/Moonfall/Moonfall");
	inline constexpr const TCHAR* Hearth = TEXT("/Game/Hearth/Hearth");
	inline constexpr const TCHAR* GreatHall = TEXT("/Game/Blackspire/GreatHall");
	inline constexpr const TCHAR* Stillreach = TEXT("/Game/Stillreach/Stillreach");
	inline constexpr const TCHAR* Blackwater = TEXT("/Game/Blackwater/Blackwater");
	inline constexpr const TCHAR* Approach = TEXT("/Game/Blackwater/GreenForest");

	// Only instanced crowns placed outside the walkable perimeter carry this tag.
	inline const FName DistantWood(TEXT("DistantWood"));

	bool IsHearth(const UWorld* World);
	bool IsGreatHall(const UWorld* World);
	bool IsStillreach(const UWorld* World);
	bool IsDuel(const UWorld* World);
	bool IsBlackwater(const UWorld* World);
	bool IsMoonfall(const UWorld* World);
	bool IsTerrain(const UStaticMeshComponent* Mesh);
}
