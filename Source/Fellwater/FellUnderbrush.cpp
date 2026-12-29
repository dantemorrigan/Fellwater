#include "FellUnderbrush.h"

#include "FellJourneyAudio.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"

namespace HollowBrush
{
	enum ESample { Chest, Hips, Wake, Motion, Fore, Hind };
	const FName Parameters[] = {
		TEXT("BrushBoots"), TEXT("BrushStride"), TEXT("BrushTrail"),
		TEXT("BrushMotion"), TEXT("BrushLeftSole"), TEXT("BrushRightSole")
	};

	FLinearColor Weighted(FVector Point, float Weight)
	{
		return FLinearColor(Point.X,Point.Y,Point.Z,Weight);
	}

	// One planted knuckle and one planted toe share the two sole channels.
	// The opposite limb takes over only after the previous pad has unloaded.
	FLinearColor Sole(FVector Left, FVector Right, float Phase, double Floor)
	{
		const float Beat = 2.f*Phase;
		const float T = FMath::Frac(Beat);
		const FVector Pad = (FMath::FloorToInt(Beat)&1) ? Right : Left;
		const float Down = FMath::SmoothStep(0.f,.14f,T)*(1.f-FMath::SmoothStep(.61f,.99f,T));
		const float Lift = FMath::SmoothStep(24.,57.,Pad.Z-Floor);
		return Weighted(Pad,Down*(1.f-Lift));
	}
}

FFellUnderbrush::FFellUnderbrush(AActor& Owner) : Walker(&Owner)
{
	auto* Collection = LoadObject<UMaterialParameterCollection>(nullptr,
		TEXT("/Game/Frostscape/WorldSettings/MPC_GlobalWind.MPC_GlobalWind"));
	if (Collection) { Wind = Owner.GetWorld()->GetParameterCollectionInstance(Collection); }
}

void FFellUnderbrush::BeginContact()
{
	if (!Wind.IsValid()) { return; }
	for (int32 I=0; I<UE_ARRAY_COUNT(HollowBrush::Parameters); ++I)
	{
		if (!Wind->GetVectorParameterValue(HollowBrush::Parameters[I],Previous[I]))
		{
			UE_LOG(LogTemp,Warning,TEXT("Blackwater: missing foliage contact %s"),*HollowBrush::Parameters[I].ToString());
			return;
		}
	}
	// LeafContact writes the walker's field in TG_PostUpdateWork. Submit
	// the encounter pose after that tick, only in this walker's world.
	PostActors = FWorldDelegates::OnWorldPostActorTick.AddLambda([this](UWorld* World, ELevelTick, float)
	{
		if (!Walker.IsValid() || Walker->GetWorld() != World || !Wind.IsValid()) { return; }
		for (int32 I=0; I<UE_ARRAY_COUNT(HollowBrush::Parameters); ++I)
		{
			Wind->SetVectorParameterValue(HollowBrush::Parameters[I],Contact[I]);
		}
	});
}

FFellUnderbrush::~FFellUnderbrush()
{
	if (!PostActors.IsValid()) { return; }
	FWorldDelegates::OnWorldPostActorTick.Remove(PostActors);
	if (!Wind.IsValid() || !Walker.IsValid()) { return; }
	for (int32 I=0; I<UE_ARRAY_COUNT(HollowBrush::Parameters); ++I)
	{
		Wind->SetVectorParameterValue(HollowBrush::Parameters[I],Previous[I]);
	}
}

void FFellUnderbrush::Footfalls(const FVector (&Points)[4], float Cycle)
{
	// Drive all contacts from the unwrapped Stalk animation phase, so
	// slowing on the slope cannot drift out of sync with a time-based loop.
	static constexpr int32 Order[] = {0,3,1,2};
	const int32 First = FMath::FloorToInt(LastCycle*4.f)+1;
	const int32 Last = FMath::FloorToInt(Cycle*4.f);
	for (int32 Beat=First; Beat<=Last; ++Beat)
	{
		const int32 Foot = Order[Beat%4];
		const FVector At = Points[Foot];
		const double Range = FVector::Dist2D(At,Walker->GetActorLocation());
		const float Near = 1.-FMath::SmoothStep(115.,740.,Range);
		const float Load = (.24f+.76f*Near)*(Foot < 2 ? 1.f : .86f);
		FellJourneyAudio::Steps(*Walker.Get(),At,Load,Foot);
		Side = (Foot&1) ? 1.f : -1.f;
		SinceStep = 0.f;
		++Steps;
		if (Steps == 1 || Steps%4 == 0)
		{
			UE_LOG(LogTemp,Display,TEXT("Blackwater: Hollow step %d, foot %d at %s, load %.2f, brush %d"),
				Steps,Foot,*At.ToCompactString(),Load,int32(PostActors.IsValid()));
		}
	}
}

void FFellUnderbrush::Tick(FVector Feet, FVector KnuckleL, FVector KnuckleR, FVector ToeL, FVector ToeR,
	float Dt, float Cycle)
{
	if (!Walker.IsValid() || Dt <= 0.f) { return; }
	if (LastCycle < 0.f)
	{
		LastCycle = Cycle;
		Wake = Feet;
		BeginContact();
	}
	SinceStep += Dt;
	const FVector Points[] = {KnuckleL,KnuckleR,ToeL,ToeR};
	Footfalls(Points,Cycle);
	const float Speed = FMath::Clamp((Cycle-LastCycle)*113.8f/Dt,0.f,155.f);
	Pace = FMath::FInterpTo(Pace,Speed/155.f,Dt,8.f);
	LastCycle = Cycle;
	if (!PostActors.IsValid()) { return; }

	const FVector Forward = (Walker->GetActorLocation()-Feet).GetSafeNormal2D();
	const FVector Across(-Forward.Y,Forward.X,0);
	const FVector Fore = (KnuckleL+KnuckleR)*.5;
	const FVector Hind = (ToeL+ToeR)*.5;
	// Raised hands during the offer must not bend the canopy above the cube.
	const float Crouch = 1.-FMath::SmoothStep(29.,88.,Fore.Z-Feet.Z);
	const float Sway = Side*FMath::Exp(-6.f*SinceStep)*FMath::Sin(19.f*SinceStep);
	const FVector Chest = Feet + Forward*19. + (Fore-Feet).GetClampedToMaxSize(65.)*(.63*Crouch)
		+ Across*(5.*Sway);
	const FVector Hips = Feet + (Hind-Feet).GetClampedToMaxSize(55.)*.65;
	Wake = FMath::Lerp(Wake,Hips,1.-FMath::Exp(-3.7*Dt));
	const FVector Push = Forward*(.83*Pace)+Across*(.35*Sway);
	Contact[HollowBrush::Chest] = HollowBrush::Weighted(Chest,1.f+.21f*Pace);
	Contact[HollowBrush::Hips] = HollowBrush::Weighted(Hips,1.f);
	Contact[HollowBrush::Wake] = HollowBrush::Weighted(Wake,.72f);
	Contact[HollowBrush::Motion] = FLinearColor(Push.X,Push.Y,Forward.X,Forward.Y);
	Contact[HollowBrush::Fore] = HollowBrush::Sole(KnuckleL,KnuckleR,Cycle,Feet.Z);
	Contact[HollowBrush::Hind] = HollowBrush::Sole(ToeR,ToeL,Cycle+.75f,Feet.Z);
}
