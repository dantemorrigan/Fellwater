#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
// A paired measurement of the same approach, changing only the mirror path.
struct FFellBayReview
{
	explicit FFellBayReview(bool ReturnPass);
	void Sample(FName Section, FIntVector Captures);
	void Finish();

private:
	FName Current;
	const TCHAR* Mode;
	double Last = 0.;
	TArray<double> Frame;
	double Game = 0., Render = 0., RHI = 0., GPU = 0.;
	FIntVector Initial = FIntVector::ZeroValue, Latest = FIntVector::ZeroValue;
	int32 Requests = 0, Multiple = 0;
	uint32 FirstPSO = 0;
};
#endif
