#include "BladeFilm.h"

#include "Algo/Count.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr int32 FilmWidth = 64, FilmHeight = 1024;
	constexpr double SamplesPerCm = 8., BladeLengthCm = 107.;

	double HalfWidth(double Z)
	{
		// Taper of SM_Longsword, measured from its crossguard.
		static const FVector2D Profile[] = {{0,3.46},{12,3.03},{26,2.75},{61,2.28},
			{76,2.05},{90,1.66},{99,1.09},{105,.37},{107,0}};
		for (int32 I = 1; I < UE_ARRAY_COUNT(Profile); ++I)
		{
			const auto A = Profile[I-1], B = Profile[I];
			if (Z <= B.X) { return FMath::Lerp(A.Y, B.Y, (Z-A.X)/(B.X-A.X)); }
		}
		return 0.;
	}
}

void FBladeFilm::Bind(UStaticMeshComponent& Blade)
{
	// A projected mark on the face must never paint a nearby sword.
	Blade.SetReceivesDecals(false);
	for (int32 I = 0; I < Blade.GetNumMaterials(); ++I)
	{
		const FString Name = GetNameSafe(Blade.GetMaterial(I));
		if (Name != TEXT("M_Edge") && Name != TEXT("M_Fuller") && Name != TEXT("M_Steel")) { continue; }
		const FString Finish = TEXT("M_Blade") + Name.RightChop(2);
		const FString Path = TEXT("/Game/Dale/Knight/") + Finish + TEXT(".") + Finish;
		if (auto* Material = LoadObject<UMaterialInterface>(nullptr, *Path))
		{
			Surfaces.Add(Blade.CreateDynamicMaterialInstance(I, Material));
		}
	}
	UE_LOG(LogTemp, Display, TEXT("Blade film: %d finishes, clean"), Surfaces.Num());
}

void FBladeFilm::Dab(FVector2D Centre, double Radius, double Amount)
{
	const FVector2D P = Centre * SamplesPerCm + FVector2D(FilmWidth*.5-.5, -.5);
	const double R = Radius * SamplesPerCm;
	const int32 X0 = FMath::Max(1, FMath::FloorToInt(P.X-R));
	const int32 X1 = FMath::Min(FilmWidth-2, FMath::CeilToInt(P.X+R));
	for (int32 Y = FMath::Max(1, FMath::FloorToInt(P.Y-R)); Y <= FMath::Min(FilmHeight-2, FMath::CeilToInt(P.Y+R)); ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			const double D = (FVector2D(X,Y)-P).SizeSquared() / (R*R);
			if (D >= 1.) { continue; }
			FColor& Cell = Pixels[Y*FilmWidth+X];
			// Cache local retention in blue. Long polishing marks and shorter
			// patches break up the film even after several passes of the rim.
			if (!Cell.B)
			{
				const float Grain = FMath::PerlinNoise2D(FVector2D(.57*X, .037*Y));
				const float Patch = FMath::PerlinNoise2D(FVector2D(.13*X, .096*Y));
				Cell.B = uint8(FMath::Clamp(181.f + 125.f*Grain + 96.f*Patch, 26.f, 255.f));
			}
			const double Ink = Amount * (1. - FMath::SmoothStep(.12, 1., D));
			const double Coverage = FMath::Min(255., 181.+.37*Cell.B);
			Cell.R = uint8(FMath::RoundToInt(Cell.R + (Coverage-Cell.R)*Ink));
			Cell.G = uint8(FMath::Min(72.+.68*Cell.B, Cell.G + 45.*Ink));
		}
	}
}

void FBladeFilm::Upload()
{
	// The three instances on the weapon retain the transient texture.
	if (!Film.IsValid())
	{
		UTexture2D* Map = UTexture2D::CreateTransient(FilmWidth, FilmHeight, PF_B8G8R8A8);
		Map->NeverStream = true;
		Map->SRGB = true;
		Map->Filter = TF_Bilinear;
		Map->AddressX = Map->AddressY = TA_Clamp;
		Map->UpdateResource();
		Film = Map;
		for (const auto& Surface : Surfaces)
		{
			if (Surface.IsValid()) { Surface->SetTextureParameterValue(TEXT("BloodFilm"), Map); }
		}
	}
	static const FUpdateTextureRegion2D Region(0,0,0,0,FilmWidth,FilmHeight);
	constexpr uint32 Bytes = FilmWidth*FilmHeight*sizeof(FColor);
	uint8* Data = static_cast<uint8*>(FMemory::Malloc(Bytes));
	FMemory::Memcpy(Data, Pixels.GetData(), Bytes);
	Film->UpdateTextureRegions(0, 1, &Region, FilmWidth*sizeof(FColor), sizeof(FColor), Data,
		[](uint8* Buffer, const FUpdateTextureRegion2D*) { FMemory::Free(Buffer); });
}

void FBladeFilm::Advance(const FTransform& Blade, double Dt, double Depth)
{
	if (Surfaces.IsEmpty() || Dt <= 0.) { return; }
	const FVector Point = Blade.TransformPosition(FVector(0,0,BladeLengthCm*.71));
	const FVector Speed = ((Point - PreviousPoint)/Dt).GetClampedToMaxSize(1600.);
	const FVector Force = Blade.InverseTransformVectorNoScale(FVector(0,0,-980.) -
		((Speed - Velocity)/Dt).GetClampedToMaxSize(5500.));
	PreviousPoint = Point;
	Velocity = Speed;
	if (!Active && Depth <= 0.) { return; }
	if (!Active)
	{
		Active = true;
		Pixels.Init(FColor::Black, FilmWidth*FilmHeight);
		UE_LOG(LogTemp, Display, TEXT("Blade film: first transfer at %.2f cm penetration"), Depth);
	}
	Age = Depth > 0. ? 0. : Age + Dt;
	const double Strength = 1. - FMath::SmoothStep(18., 31., Age);
	if (Depth > 0. || Age >= 18.)
	{
		for (const auto& Surface : Surfaces)
		{
			if (Surface.IsValid()) { Surface->SetScalarParameterValue(TEXT("FilmStrength"), float(Strength)); }
		}
	}
	if (Strength <= 0.) { Active = false; return; }

	// Sweep the moving wound rim across the metal, including between frames.
	// Pressure feeds fresh runs while the point stays buried.
	const double Travel = Depth - PreviousDepth;
	if (Depth > 0. || PreviousDepth > 0.)
	{
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Abs(Travel)*3.));
		for (int32 I = 1; I <= Steps; ++I)
		{
			const double Z = BladeLengthCm - FMath::Lerp(PreviousDepth, Depth, double(I)/Steps);
			const double Span = HalfWidth(Z);
			Dab({.22*Span*FMath::Sin(Z*1.32), Z}, .28+Span*1.12, .68);
			Feed += (FMath::Abs(Travel)*.68 + Dt*16.)/Steps;
			while (Feed >= 1.)
			{
				Feed -= 1.;
				const double Outflow = FMath::Clamp(Travel/Dt, 0., 350.)*.46;
				Beads.Add({{FMath::FRandRange(-Span,Span),Z},
					{FMath::FRandRange(-6.,6.), -Outflow-FMath::FRandRange(10.,62.)},
					FMath::FRandRange(.08,.31)});
			}
		}
		if (Depth <= 0.)
		{
			UE_LOG(LogTemp, Display, TEXT("Blade film: point clear, %d wet texels"),
				int32(Algo::CountIf(Pixels, [](FColor C) { return C.R > 165; })));
		}
	}
	PreviousDepth = Depth;
	if (Beads.IsEmpty() && Age > Dt) { return; }
	// Viscous drag arrests thin streaks. Larger drops slide with gravity
	// and lag behind a sudden pull until they reach a cutting edge.
	const int32 Count = FMath::Max(1, FMath::CeilToInt(Dt*120.));
	const double Step = Dt/Count;
	for (int32 I = 0; I < Count; ++I)
	{
		for (FBead& Drop : Beads)
		{
			const FVector2D Before = Drop.Point;
			Drop.Speed += FVector2D(Force.Y, Force.Z) * (Step*.33*Drop.Radius);
			Drop.Speed *= FMath::Exp(-Step*(4.+1.65/Drop.Radius));
			Drop.Point += Drop.Speed*Step;
			const int32 Samples = FMath::Max(1, FMath::CeilToInt((Drop.Point-Before).Size()*SamplesPerCm));
			for (int32 J = 1; J <= Samples; ++J)
			{
				Dab(FMath::Lerp(Before, Drop.Point, double(J)/Samples), Drop.Radius, .77);
			}
			Drop.Radius -= Step*.21;
		}
		Beads.RemoveAllSwap([](const FBead& Drop)
		{
			return Drop.Radius < .065 || Drop.Point.Y <= 0. ||
				FMath::Abs(Drop.Point.X) > HalfWidth(Drop.Point.Y) || Drop.Point.Y >= BladeLengthCm;
		});
	}
	Upload();
}
