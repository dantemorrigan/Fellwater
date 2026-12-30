#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING
struct FHearthReview
{
	FHearthReview(bool bShadow, bool bRun, bool bLeaves, bool bGrass)
		: bGrassReview(bGrass), Stage((bLeaves || bGrass) ? EStage::Lane :
			bRun ? EStage::RunReady : bShadow ? EStage::StepBack : EStage::Village) {}
	bool Tick(class AFellwaterWalker& Walker, struct FSwordInput& Input);
	static bool PlaceAtCliff(class AFellwaterWalker& Walker, FVector& OutOrigin);

private:
	enum class EStage { Village, TemporalA, TemporalB, WalkVillage, Ascent, WalkAscent, Gate, Masonry, Valley, Return,
		Survey, Footfall, Sprint, StepBack, Standing, Drawn, Hangers, Stowed, Belt,
		RunReady, RunLeft, RunRight, RunProfile, RunDraw, RunCarry, RunLow,
		RunTracks, RunAway, RunFirst, RunChain, RunCliff,
		Lane, MoonlitOak, Woodland, LowBough, CutLeaves, FallenLeaves, GrassSlope, Corpse, Done };
	bool bGrassReview;
	TSharedPtr<class FWightReview> BodyReview;
	double TakeoffZ = 0., LowestZ = 0.;
	int32 StableFrames = 0;
	double MinFlex[2] = {180.,180.};
	double MaxFlex[2] = {};
	double LastSteps = 0., SampleSteps = 0.;
	TArray<FVector> Footfalls;
	bool bPreviousPad = false;
	int32 ViewIndex = 0;
	EStage Stage;
	TWeakObjectPtr<class ACameraActor> SideView;
	double Start = 0.;
	int32 Frames = 0;
	FVector Origin = FVector::ZeroVector;
};
#endif
