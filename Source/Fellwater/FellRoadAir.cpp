#include "FellRoadAir.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace FellRoadWind
{
	constexpr int32 FlyCount = 10;

	// The five horizontal rails of the Saloon glass, in body centimetres.
	// Hits stay inside the rubber trim, clear of the clipped upper corners.
	double PaneX(const FVector& Point, double& HalfWidth)
	{
		struct FRail { double Height, Edge, Width, Bow; };
		static constexpr FRail Rows[] = {
			{93.8,72,78,6}, {100.8,68,77,5.3}, {120.8,53,72.2,3.4},
			{137.8,39,67.5,1.74}, {140.8,36,67,.9}
		};
		const double Z = Point.Z + .8*FMath::Abs(Point.Y)/73.;
		int32 I = 1;
		while (I < 4 && Rows[I].Height < Z) { ++I; }
		const FRail& A = Rows[I-1];
		const FRail& B = Rows[I];
		const double T = FMath::Clamp((Z-A.Height)/(B.Height-A.Height),0.,1.);
		HalfWidth = FMath::Lerp(A.Width,B.Width,T);
		const double Bow = FMath::Lerp(A.Bow,B.Bow,T);
		return FMath::Lerp(A.Edge,B.Edge,T) + Bow*(1.-FMath::Square(Point.Y/HalfWidth));
	}

	bool CrossedPane(FVector From, FVector To, FVector& Hit)
	{
		// Sweep between poses. At cruise a single frame can span half the glass.
		if (To.X > 80. || From.X < 35. || From.X <= To.X) { return false; }
		double Width;
		const double Before = From.X-PaneX(From,Width);
		const double After = To.X-PaneX(To,Width);
		if (Before < 0. || After > 0. || Before <= After) { return false; }
		Hit = FMath::Lerp(From,To,Before/(Before-After));
		Hit.X = PaneX(Hit,Width)+.23;
		return FMath::Abs(Hit.Y) < Width-5. && Hit.Z > 97. && Hit.Z < 136.;
	}

	void Prepare(UMeshComponent& Mesh)
	{
		Mesh.SetMobility(EComponentMobility::Movable);
		Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh.SetGenerateOverlapEvents(false);
		Mesh.SetCanEverAffectNavigation(false);
		Mesh.SetCastShadow(false);
		Mesh.SetVisibleInRayTracing(false);
		Mesh.SetReceivesDecals(false);
		Mesh.SetVisibility(false);
	}
}

FFellRoadAir::FFellRoadAir(AActor& Owner, TOptional<FVector> Stag) : Carcass(Stag)
{
	if (auto* Fly = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Dale/Wildlife/SM_Mayfly.SM_Mayfly")))
	{
		auto* Wings = NewObject<UStaticMeshComponent>(&Owner);
		FellRoadWind::Prepare(*Wings);
		Wings->SetStaticMesh(Fly);
		Wings->RegisterComponent();
		Insect = Wings;
	}
	auto* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_RoadAir.M_RoadAir"));
	if (!Material) { return; }

	// A fixed index buffer for drifting dust, one wing glint and seven glass details.
	const int32 Vertices = (UE_ARRAY_COUNT(Flecks)+8)*4;
	Corners.Init(FVector::ZeroVector,Vertices);
	Colors.Init(FColor::Transparent,Vertices);
	TArray<FVector2D> UV;
	TArray<int32> Indices;
	for (int32 I=0; I<Vertices; I+=4)
	{
		UV.Append({FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)});
		Indices.Append({I,I+1,I+2,I,I+2,I+3});
	}
	auto* Mesh = NewObject<UProceduralMeshComponent>(&Owner);
	FellRoadWind::Prepare(*Mesh);
	Mesh->SetTranslucentSortPriority(-1);
	Mesh->SetMaterial(0,Material);
	Mesh->CreateMeshSection(0,Corners,Indices,{},UV,Colors,{},false);
	Mesh->RegisterComponent();
	Scatter = Mesh;
}

void FFellRoadAir::Spot(FVector Center, FVector Across, FVector Along, FColor Tint, float Opacity)
{
	if (Corners.IsEmpty()) { return; }
	Tint.A = uint8(FMath::RoundToInt(255.f*FMath::Clamp(Opacity*Flow,0.f,1.f)));
	Corners[Used]   = Center-Across-Along;
	Corners[Used+1] = Center+Across-Along;
	Corners[Used+2] = Center+Across+Along;
	Corners[Used+3] = Center-Across+Along;
	for (int32 I=0; I<4; ++I) { Colors[Used++] = Tint; }
}

void FFellRoadAir::Dust(const FTransform& Body, float Speed, float Dt, float Verge)
{
	// Keep the flecks in the air as the car yaws and rolls underneath them.
	const double Breeze = 12.+9.*FMath::Sin(Time*.72f);
	const float Density = .72f+.19f*FMath::Sin(.82f*Time)+.09f*FMath::Sin(2.3f*Time);
	// Lend three cards per fly to the verge for the second it is in view.
	constexpr int32 Keep = UE_ARRAY_COUNT(Flecks)-3*FellRoadWind::FlyCount;
	for (int32 I=0; I<UE_ARRAY_COUNT(Flecks); ++I)
	{
		FFleck& Fleck = Flecks[I];
		Fleck.Position += FVector(Breeze,4.,3.*FMath::Cos(Fleck.Phase+Time*2.f))*Dt;
		FVector P = Body.InverseTransformPosition(Fleck.Position);
		if (Fleck.Radius == 0.f || P.X < 140. || P.X > 1900.)
		{
			const double X = Fleck.Radius == 0.f ? Wind.FRandRange(160,1710) : Wind.FRandRange(1470,1710);
			P = FVector(X,Wind.FRandRange(-440,440),Wind.FRandRange(36,258));
			Fleck.Position = Body.TransformPosition(P);
			Fleck.Phase = Wind.FRandRange(0.f,UE_TWO_PI);
			Fleck.Radius = Wind.FRandRange(.32f,.96f);
		}
		if (I >= Keep && Verge >= 1.f) { continue; }
		const float Fade = FMath::SmoothStep(140.,315.,P.X)*(1.-FMath::SmoothStep(1250.,1470.,P.X))
			*(I < Keep ? 1.f : 1.f-Verge);
		const double Reach = FMath::Max(0.,P.X-231.);
		const double Side = FMath::Abs(P.Y)-61.-.035*Reach;
		const double Lift = P.Z-64.+.07*Reach;
		const float Beam = 1.-FMath::SmoothStep(.08,.6,(Side*Side+Lift*Lift)/(Reach*Reach+1.));
		const float Glint = .72f+.28f*FMath::Sin(Fleck.Phase+Time*9.f);
		const float Opacity = Fade*Density*Glint*(.23f+.27f*Beam);
		// Stretch only the projected motion during a short shutter interval.
		const FVector Radial(0,P.Y+36.,P.Z-114.);
		const double Radius = FMath::Max(double(Fleck.Radius),.00135*P.X);
		const FVector Axis = Radial.GetSafeNormal();
		const FVector Across(0,-Axis.Z,Axis.Y);
		const FVector Blur = Radial*(.003*Speed/(P.X+19.));
		Spot(P,Across*Radius,Axis*Radius+Blur,Beam > .35f ? FColor(244,194,119) : FColor(161,188,193),Opacity);
	}
}

void FFellRoadAir::Flies(const FTransform& Body, float Dt, float Fade)
{
	// World-space perches measured from the stag's gaze target (34 cm
	// above its root). The last three sit between the muzzle and antlers.
	struct FHover { FVector Perch; float Radius, Rate; FVector Escape; };
	static const FHover Swarm[] = {
		{{-32, 24, 25},  4, 7.2f, {  0,  0,  0}},
		{{-17, 23, 36},  6, 5.1f, { 11, -7, 47}},
		{{ -8, 10, 44}, 11, 4.8f, {  0,  0,  0}},
		{{-40, 14, 28}, 10, 6.4f, {-13,-13, 35}},
		{{-23, 38, 33},  7, 7.6f, {  0,  0,  0}},
		{{-44,  2, 40}, 13, 4.2f, { 17,-34, 58}},
		{{ -2, 30, 42},  8, 5.6f, { 22, 12, 31}},
		{{  5, 78, 17},  5, 6.9f, {  0,  0,  0}},
		{{ -7, 63, 22},  8, 5.4f, {-20, -9, 41}},
		{{ 18, 66, 26},  7, 6.1f, {  0,  0,  0}}
	};
	static_assert(UE_ARRAY_COUNT(Swarm) == FellRoadWind::FlyCount);
	const FVector Center = Body.InverseTransformPosition(Carcass.GetValue());
	if (Alarm < 0.f && Center.X < 995.)
	{
		Alarm = 0.f;
		UE_LOG(LogTemp,Display,TEXT("Highway: flies rising from the stag at %.2f s"),Time);
	}
	if (Alarm >= 0.f) { Alarm += Dt; }
	const FVector Sight = (Center-FVector(-19,-36,114)).GetSafeNormal();
	const FVector Right = FVector::CrossProduct(FVector::UpVector,Sight).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(Sight,Right);
	for (int32 I=0; I<FellRoadWind::FlyCount; ++I)
	{
		const FHover& Fly = Swarm[I];
		const float T = Time*Fly.Rate+2.4f*I;
		const float Turn = T+.55f*FMath::Sin(1.59f*T);
		const FVector Drift(.79*FMath::Cos(Turn),FMath::Sin(.81f*Turn+I),.64*FMath::Sin(1.21f*T));
		const float Startle = Alarm-.029f*((I*3)%7);
		const float Rise = FMath::SmoothStep(0.f,.32f,Startle)*(1.f-FMath::SmoothStep(.7f,1.41f,Startle));
		const FVector Offset = Fly.Perch+Drift*Fly.Radius+Fly.Escape*Rise;
		const FVector P = Center+Body.InverseTransformVectorNoScale(Offset);

		// A soft pair of wings catches the light on banking turns. Average
		// the fast wingbeat across the shutter rather than flashing at frame rate.
		const float Bank = .93f*FMath::Sin(Turn+.44f*I);
		const FVector Axis = Right*FMath::Cos(Bank)+Up*FMath::Sin(Bank);
		const FVector Cross = Up*FMath::Cos(Bank)-Right*FMath::Sin(Bank);
		const float Sheen = Fade*(.13f+.23f*FMath::Square(FMath::Cos(.72f*T)));
		for (double Side : {-1.,1.})
		{
			const FVector Wing = Cross*(Side*.56)-Axis*.43;
			Spot(P+Wing*.82,Axis*.34,Wing,FColor(157,166,144),Sheen);
		}
		Spot(P,Axis*1.01,Cross*.63,FColor(1,2,1),.99f*Fade);
	}
}

void FFellRoadAir::Mayfly(const FTransform& Body, float Speed, float Dt)
{
	if (!Insect.IsValid()) { return; }
	DistanceToFly -= Speed*Dt;
	DistanceToCluster -= Speed*Dt;
	if (Flying < 0.f)
	{
		if (Speed < 810.f || (DistanceToFly > 0.f && DistanceToCluster > 0.f)) { return; }
		const bool Close = DistanceToCluster <= 0.f;
		if (Close) { DistanceToCluster = Flight.FRandRange(18400,30900); }
		DistanceToFly = Flight.FRandRange(1800,6120);
		const float Sign = Flight.FRand() < .5f ? -1.f : 1.f;
		const float Side = Close ? -31.f+Sign*Flight.FRandRange(16,29) : Sign*Flight.FRandRange(128,276);
		const float Z = Close ? Flight.FRandRange(106,125) : Flight.FRandRange(80,179);
		const float Range = Flight.FRandRange(685,960);
		const FVector Drift(0,Sign*Flight.FRandRange(55,114),Flight.FRandRange(-18,18));
		LastLocal = FVector(Range,Side,Z)-Drift*((Range-56.)/Speed);
		Start = Body.TransformPosition(LastLocal);
		Velocity = Body.TransformVectorNoScale(Drift);
		Flying = 0.f;
	}
	Flying += Dt;
	const FVector Position = Start + Velocity*Flying + FVector(0,0,2.8*FMath::Sin(Flying*25.f));
	const FVector Local = Body.InverseTransformPosition(Position);
	FVector Hit;
	const bool Struck = FellRoadWind::CrossedPane(LastLocal,Local,Hit);
	if (Struck || Local.X < 33. || Flying > 1.5f)
	{
		if (Struck)
		{
			Contact = Hit;
			SinceHit = 0.f;
			Skew = Flight.FRandRange(-.32f,.32f)+float(Hit.Y)*.004f;
			UE_LOG(LogTemp,Display,TEXT("Highway: mayfly on glass at %s after %.2f s"),*Hit.ToCompactString(),Time);
		}
		Flying = -1.f;
		Insect->SetVisibility(false);
		return;
	}
	LastLocal = Local;
	const float Weight = FMath::SmoothStep(0.f,.095f,Flying);
	FRotator Turn = Velocity.Rotation();
	Turn.Roll = 24.*FMath::Sin(Flying*42.f);
	Insect->SetWorldTransform(FTransform(Turn,Position,FVector(.02+.98*Weight)));
	if (!Insect->IsVisible()) { Insect->SetVisibility(true); }
	const float Flash = .5f+.5f*FMath::Cos(Flying*73.f);
	Spot(Local,FVector(0,1.28,.26),FVector(0,-.1,.51),FColor(237,215,168),.32f*Flash*Weight);
}

void FFellRoadAir::Glass(float Dt)
{
	if (SinceHit < 0.f) { return; }
	const float Flash = 1.f-FMath::SmoothStep(0.f,.14f,SinceHit);
	const float Fade = 1.f-FMath::SmoothStep(.65f,5.8f,SinceHit);
	const double Drift = FMath::SmoothStep(0.f,.42f,SinceHit);
	const FVector Up = FVector(-.89,Skew,1.).GetSafeNormal();
	const FVector Side = FVector(0,1.,-Skew).GetSafeNormal();
	const FVector P = Contact+Up*(Drift*.21);
	const FColor Glint(219,227,187), Shadow(13,11,5);
	Spot(P,Side*.69,Up*(.72+.61*Drift),Shadow,.24f*Fade);
	Spot(P+Up*.48,Side*.22,Up*.94,Glint,.11f*Fade);
	Spot(P-Up*.18,Side*.4,Up*.33,Shadow,.29f*Fade);
	Spot(P+Side*.22,Side*.145,Up*.35,Glint,.28f*Fade);
	Spot(P+Up*.87+Side*.53,Side*.22,Up*.25,Shadow,.21f*Fade);
	Spot(P+Up*.35-Side*.63,Side*.16,Up*.19,Glint,.2f*Fade);
	Spot(P,Side*1.28,Up*1.1,Glint,.29f*Flash);
	SinceHit += Dt;
	if (SinceHit >= 5.8f) { SinceHit = -1.f; }
}

void FFellRoadAir::Tick(const FTransform& Body, float Speed, float Dt)
{
	if (Speed < 2.f)
	{
		if (Scatter.IsValid() && Scatter->IsVisible()) { Scatter->SetVisibility(false); }
		if (Insect.IsValid() && Insect->IsVisible()) { Insect->SetVisibility(false); }
		return;
	}
	Time += Dt;
	Flow = FMath::SmoothStep(2.f,220.f,Speed);
	Used = 0;
	if (Scatter.IsValid())
	{
		float Verge = 0.f, Fade = 0.f;
		if (Carcass && FVector::DistSquared(Body.GetLocation(),Carcass.GetValue()) < 2400.*2400.)
		{
			const double Ahead = Body.InverseTransformPosition(Carcass.GetValue()).X;
			Verge = FMath::SmoothStep(-660.,-420.,Ahead)*(1.-FMath::SmoothStep(1630.,2130.,Ahead));
			Fade = FMath::SmoothStep(-390.,-60.,Ahead)*(1.-FMath::SmoothStep(950.,1590.,Ahead));
		}
		Dust(Body,Speed,Dt,Verge);
		if (Verge >= 1.f && Fade > 0.f) { Flies(Body,Dt,Fade); }
	}
	Mayfly(Body,Speed,Dt);
	Glass(Dt);
	if (!Scatter.IsValid()) { return; }
	for (int32 I=Used; I<Corners.Num(); ++I) { Corners[I] = FVector::ZeroVector; }
	Scatter->SetWorldTransform(Body);
	Scatter->UpdateMeshSection(0,Corners,{},{},Colors,{});
	if (!Scatter->IsVisible()) { Scatter->SetVisibility(true); }
}
