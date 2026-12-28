#pragma once

#include "CoreMinimal.h"

class AFellwaterWalker;
class AFellWight;

// Returns a ground contact, not the centre of the wight's capsule.
TOptional<FVector> FindWightSpawn(const AFellwaterWalker& Player, const AFellWight* Existing);
