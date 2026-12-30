#include "FellForestFlock.h"
#include "FellSedan.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"

namespace
{
	// Departure from the bracken, first crossing, bank and canopy exit.
	struct FCrowFlight
	{
		FVector Start, Cross, Bank, Exit;
		double Delay, Duration, Beat, MaxBank;
	};
	const FCrowFlight Flights[] = {
		{{1480, -48, 42}, {1410, 338,281}, {1790,535,398}, {2490, 510,1040}, .00, 2.16, 3.12,  19},
		{{1650, 368, 83}, {1490, -80,175}, {1980,-94,612}, {2630,-220,1130}, .07, 2.46, 2.90,  23},
		{{1680, 313, 55}, {1780,  25,344}, {2050,-95,515}, {2830,-406,1050}, .24, 2.29, 3.26,  14},
		{{1560, -35, 26}, {1600, 351,215}, {2190,415,505}, {2670, 410,1220}, .16, 2.33, 2.75,  17},
		{{1790, -88, 76}, {2060, 217,302}, {2430,490,520}, {3070, 901,1060}, .31, 2.67, 2.63,  21},
		{{1840, 370, 62}, {1730,  80,229}, {1440,-45,446}, { 780,-305, 985}, .42, 2.12, 3.07,  28},
		{{1950, 300,114}, {2030, -64,262}, {2430,-64,450}, {2920,-321,1190}, .54, 2.70, 2.81,  13},
	};
	constexpr int32 BeatFrames = 12;
}

FFellForestFlock::FFellForestFlock(AActor& Owner)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Forest/HoodedCrow.bin"))))
	{
		UE_LOG(LogTemp, Error, TEXT("Blackwater: HoodedCrow.bin is missing"));
		return;
	}
	FMemoryReader Data(Bytes);
	int32 Count = 0, IndexCount = 0, Frames = 0;
	Data << Count << IndexCount << Frames;
	static_assert(sizeof(FSample) == 24);
	if (Count <= 0 || Count > 65535 || IndexCount <= 0 || IndexCount % 3 != 0 || Frames != BeatFrames ||
		Data.TotalSize() != 12 + 2LL * IndexCount + Count * (4 + BeatFrames * int64(sizeof(FSample))))
	{
		UE_LOG(LogTemp, Error, TEXT("Blackwater: invalid flight animation"));
		return;
	}
	TArray<int32> Indices;
	Indices.Reserve(IndexCount);
	for (int32 I = 0; I < IndexCount; ++I)
	{
		uint16 Index;
		Data << Index;
		if (Index >= Count) { return; }
		Indices.Add(Index);
	}
	TArray<FColor> Colors;
	Colors.Reserve(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		uint8 R, G, B, A;
		Data << R << G << B << A;
		Colors.Emplace(R,G,B,A);
	}
	Cycle.SetNumUninitialized(Count * Frames);
	Data.Serialize(Cycle.GetData(), Cycle.Num() * sizeof(FSample));
	Points.SetNumUninitialized(Count);
	Normals.SetNumUninitialized(Count);
	Sample(0.);
	for (const auto& Flight : Flights)
	{
		auto* Bird = NewObject<UProceduralMeshComponent>(&Owner);
		Bird->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bird->SetCanEverAffectNavigation(false);
		Bird->SetVisibleInRayTracing(false);
		Bird->SetWorldLocation(Flight.Start);
		Bird->SetMaterial(0, FellDriveMaterial());
		Bird->CreateMeshSection(0, Points, Indices, Normals, {}, Colors, {}, false);
		Bird->SetVisibility(false);
		Bird->RegisterComponent();
		Birds.Add(Bird);
	}
}

void FFellForestFlock::Sample(double Phase)
{
	const double Frame = FMath::Frac(Phase) * BeatFrames;
	const int32 First = FMath::FloorToInt(Frame);
	const float Weight = float(Frame - First);
	// Neighbouring poses share a tangent even where the wingbeat loops.
	const FSample* Prev = Cycle.GetData() + ((First + BeatFrames - 1) % BeatFrames) * Points.Num();
	const FSample* A = Cycle.GetData() + First * Points.Num();
	const FSample* B = Cycle.GetData() + ((First + 1) % BeatFrames) * Points.Num();
	const FSample* Next = Cycle.GetData() + ((First + 2) % BeatFrames) * Points.Num();
	for (int32 I = 0; I < Points.Num(); ++I)
	{
		const FVector3f Leave = (B[I].Position - Prev[I].Position) * .5f;
		const FVector3f Arrive = (Next[I].Position - A[I].Position) * .5f;
		Points[I] = FVector(FMath::CubicInterp(A[I].Position, Leave, B[I].Position, Arrive, Weight));
		Normals[I] = FVector(FMath::Lerp(A[I].Normal, B[I].Normal, Weight).GetSafeNormal());
	}
}

bool FFellForestFlock::Fly(float Seconds)
{
	bool bInFlight = false;
	for (int32 I = 0; I < Birds.Num(); ++I)
	{
		auto* Bird = Birds[I].Get();
		if (!Bird) { continue; }
		const auto& Flight = Flights[I];
		const double Age = Seconds - Flight.Delay;
		if (Age >= Flight.Duration)
		{
			Bird->DestroyComponent();
			Birds[I].Reset();
			continue;
		}
		bInFlight = true;
		if (Age < 0.) { continue; }
		const double T = Age / Flight.Duration;
		const double U = 1. - T;
		const FVector P = Flight.Start*(U*U*U) + Flight.Cross*(3.*U*U*T) + Flight.Bank*(3.*U*T*T) + Flight.Exit*(T*T*T);
		const FVector Velocity = (Flight.Cross-Flight.Start)*(U*U) + (Flight.Bank-Flight.Cross)*(2.*T*U) + (Flight.Exit-Flight.Bank)*(T*T);
		FRotator Aim = Velocity.Rotation();
		Aim.Pitch *= .56;
		// Bank into the turn. The second derivative of the flight path
		// gives lateral acceleration in cm/s^2, including counter-turns.
		const FVector Curve = (Flight.Bank - 2.*Flight.Cross + Flight.Start)*U + (Flight.Exit - 2.*Flight.Bank + Flight.Cross)*T;
		const double Lateral = 6.*FVector::CrossProduct(Velocity.GetSafeNormal2D(),Curve).Z/FMath::Square(Flight.Duration);
		const double Bank = FMath::RadiansToDegrees(FMath::Atan2(Lateral,981.));
		Aim.Roll = FMath::Clamp(Bank,-Flight.MaxBank,Flight.MaxBank)*FMath::SmoothStep(0.,.14,T);
		const double Phase = Age * Flight.Beat + .16 * (1.-FMath::Exp(-4.*Age));
		Sample(Phase);
		const FVector Lift = Aim.RotateVector(FVector(0,0,-3.*FMath::Cos(2.*UE_DOUBLE_PI*Phase)));
		Bird->SetWorldLocationAndRotation(P + Lift, Aim);
		Bird->UpdateMeshSection(0, Points, Normals, {}, {}, {});
		Bird->SetVisibility(true);
	}
	return bInFlight;
}
