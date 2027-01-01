#include "FellChapel.h"
#include "FellHandMotion.h"
#include "MoonfallNave.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FellSoundscape.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "Sound/SoundWave.h"

namespace Chapel
{
	// Same threshold origin and survey axes as Chapel.blend.
	const FTransform Threshold(FRotator(0,-20,0), FVector(2060,310,198));
	const FVector Rest(-12,94,120);
	const FVector Wick(856,37,133);
	// Viewed from the porch the hinge is on the right. In leaf space the
	// free edge and the knocker both lie on the negative Y axis.
	constexpr double LeafStart = -102., LeafEnd = 2., HalfDepth = 5.;
	constexpr double LeafHeight = 193., Knocker = -86.;
	constexpr float StopAngle = 86.f;

	FVector NearestOnLeaf(FVector Point)
	{
		return FVector(FMath::Clamp(Point.X,-HalfDepth,HalfDepth),
			FMath::Clamp(Point.Y,LeafStart,LeafEnd),Point.Z);
	}

	template<typename T>
	T* Asset(const TCHAR* Package)
	{
		const FString Path(Package);
		return LoadObject<T>(nullptr, *(Path + TEXT(".") + FPaths::GetCleanFilename(Path)));
	}

	UPointLightComponent* Lamp(AActor* Owner, FVector At, FLinearColor Color, float Power, float Reach)
	{
		auto* Light = NewObject<UPointLightComponent>(Owner);
		Light->SetupAttachment(Owner->GetRootComponent());
		Light->SetRelativeLocation(At);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetLightColor(Color,false);
		Light->SetIntensity(Power);
		Light->SetAttenuationRadius(Reach);
		Light->SetCastShadows(false);
		Light->SetSourceRadius(7.f);
		Light->SetVolumetricScatteringIntensity(0.f);
		Light->SetSpecularScale(.28f);
		Light->RegisterComponent();
		return Light;
	}

	// Keep joinery local to the swinging leaf, and the torch in chapel space.
	UStaticMeshComponent* Part(USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Finish,
		FVector At, FVector Size, FRotator Angles = FRotator::ZeroRotator)
	{
		auto* Piece = NewObject<UStaticMeshComponent>(Parent->GetOwner());
		Piece->SetupAttachment(Parent);
		Piece->SetRelativeTransform(FTransform(Angles,At,Size*.01));
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetStaticMesh(Mesh);
		if (Finish) { Piece->SetMaterial(0,Finish); }
		Piece->RegisterComponent();
		return Piece;
	}
}

FVector FFellChapel::Door() const { return Chapel::Threshold.TransformPosition(FVector(20,0,113)); }
FVector FFellChapel::Sword() const { return Chapel::Threshold.TransformPosition(Chapel::Rest); }
FVector FFellChapel::Torch() const { return Chapel::Threshold.TransformPosition(Chapel::Wick); }
FVector FFellChapel::Monster() const { return Chapel::Threshold.TransformPosition(FVector(649,-35,1)); }

bool FFellChapel::Inside() const
{
	if (!Knight.IsValid()) { return false; }
	const FVector P = Chapel::Threshold.InverseTransformPosition(Knight->GetActorLocation());
	return P.X > 268 && P.X < 775 && P.Y > -298 && P.Y < 144 && P.Z > 0 && P.Z < 260;
}

bool FFellChapel::Outside() const
{
	// Inside() marks the back room. Wait for the whole capsule to clear
	// the porch instead of triggering the return while still in the nave.
	return Knight.IsValid() &&
		Chapel::Threshold.InverseTransformPosition(Knight->GetActorLocation()).X < -64.;
}

FVector FFellChapel::ExitApproach() const
{
	return Chapel::Threshold.TransformPosition(FVector(-124,0,0));
}

void FFellChapel::Clear()
{
	if (Props.IsValid()) { Props->Destroy(); }
	*this = FFellChapel();
}

void FFellChapel::Init(APawn* Pawn)
{
	using namespace Chapel;
	Clear();
	Knight = Pawn;
	AActor* House = Pawn->GetWorld()->SpawnActor<AActor>();
	if (!House) { return; }
	Props = House;
	auto* Root = NewObject<USceneComponent>(House);
	House->SetRootComponent(Root);
	Root->RegisterComponent();
	House->SetActorTransform(Threshold);
	LightMoonfallNave(*House);

	auto* Board = Asset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube"));
	auto* Round = Asset<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder"));
	auto* Stud = Asset<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere"));
	auto* Plane = Asset<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane"));
	auto* Oak = Asset<UMaterialInterface>(TEXT("/Game/Moonfall/Chapel/M_ChapelOak"));
	auto* Iron = Asset<UMaterialInterface>(TEXT("/Game/Dale/Knight/M_Oxide"));
	auto* Brass = Asset<UMaterialInterface>(TEXT("/Game/Dale/Knight/M_Brass"));
	auto* Coal = Asset<UMaterialInterface>(TEXT("/Game/Moonfall/Chapel/M_ChapelSoot"));

	auto Block = [House](USceneComponent* Parent, FVector Where, FVector HalfSize)
	{
		auto* Solid = NewObject<UBoxComponent>(House);
		Solid->SetupAttachment(Parent);
		Solid->SetRelativeLocation(Where);
		Solid->InitBoxExtent(HalfSize);
		Solid->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Solid->SetGenerateOverlapEvents(false);
		Solid->RegisterComponent();
	};
	// Both barred lights in SM_ChapelNave share a deep reveal. The inner
	// lining laps the masonry so the wight cannot be seen through a seam.
	for (double X : {480.,560.})
	{
		Part(Root, Board, Coal, FVector(X,153,167), FVector(68,4,128));
		for (int32 I=0; I<6; ++I)
		{
			Part(Root, Board, Oak, FVector(X,158,112.+22.*I), FVector(67,6,21.65),
				FRotator(0.,0.,I%2 ? 180. : 0.));
		}
		Block(Root,FVector(X,156,167),FVector(34,6,64));
	}
	// The reveal is 48 cm deep. Leave the arched head fixed above the
	// opening so the far corners clear the vault on both sides of the pivot.
	// The arch springs at 173 cm with a 64 cm radius. Run the plank ends
	// into the stone and back their seams with the same lining as the leaf.
	Part(Root, Board, Coal, FVector(24,0,217), FVector(3.5,134,48));
	for (int32 I=0; I<10; ++I)
	{
		const double Y = -56.7+12.6*I;
		const double Edge = FMath::Max(0.,FMath::Abs(Y)-6.3);
		const double H = 173.+FMath::Sqrt(66.*66.-Edge*Edge)-194.;
		Part(Root, Board, Oak, FVector(24,Y,194.+H*.5), FVector(8,12.36,H),
			FRotator(0.,0.,I%2 ? 180. : 0.));
	}
	Part(Root, Board, Oak, FVector(24,0,198), FVector(11,126,8));
	Block(Root,FVector(24,0,198),FVector(5.5,63,4));
	for (double Sign : {-1.,1.})
	{
		Part(Root, Board, Oak, FVector(24,Sign*61,96), FVector(10,13,196));
		Block(Root,FVector(24,Sign*59.5,97),FVector(5,5,97));
	}
	Hinge = NewObject<USceneComponent>(House);
	Hinge->SetupAttachment(Root);
	Hinge->SetRelativeLocation(FVector(24,50,0));
	Hinge->RegisterComponent();
	constexpr double Center = (LeafStart+LeafEnd)*.5;
	constexpr double Width = LeafEnd-LeafStart;
	Block(Hinge,FVector(0,Center,LeafHeight*.5),FVector(HalfDepth,Width*.5,LeafHeight*.5));
	for (int32 I=0; I<8; ++I)
	{
		Part(Hinge, Board, Oak, FVector(0,LeafStart+(I+.5)*Width/8,LeafHeight*.5),
			FVector(8,Width/8-.24,LeafHeight),FRotator(0.,0.,I%2 ? 180. : 0.));
	}
	// A recessed tongue fills the 2.5 cm side clearances and the head and
	// sill joints. It swings with the leaf, which opens in both directions.
	Part(Hinge, Board, Coal, FVector(0,Center,LeafHeight*.5), FVector(4,Width+5.5,LeafHeight+3));
	for (double Z : {32.,164.})
	{
		Part(Root, Board, Iron, FVector(24,56,Z), FVector(8,13,16));
		Part(Hinge, Round, Iron, FVector(0,0,Z), FVector(8,8,21));
		Part(Hinge, Board, Iron, FVector(-5,-39,Z), FVector(2,78,7));
		Part(Hinge, Board, Iron, FVector(5,-50,Z), FVector(2,100,6));
		Part(Hinge, Board, Iron, FVector(-5,-80,Z), FVector(2,10,10), FRotator(0,0,45));
		for (double Y : {-10.,-27.,-47.,-68.,-80.})
		{
			Part(Hinge, Stud, Brass, FVector(-6,Y,Z), FVector(2,2.8,2.8));
		}
	}
	Part(Hinge, Board, Iron, FVector(-5,Knocker,108), FVector(2,11,23));
	Part(Hinge, Round, Brass, FVector(-8,Knocker,114), FVector(6,6,7), FRotator(90,0,0));
	Ring = NewObject<USceneComponent>(House);
	Ring->SetupAttachment(Hinge);
	Ring->SetRelativeLocation(FVector(-11,Knocker,114));
	Ring->RegisterComponent();
	for (int32 I=0; I<12; ++I)
	{
		const double A = I*30.;
		const FVector Offset = FRotator(0,0,A).RotateVector(FVector(0,0,7));
		Part(Ring,Round,Iron,FVector(0,0,-7)+Offset,FVector(1.9,1.9,4),FRotator(0,0,A+90));
	}

	Blade = Part(Root,Asset<UStaticMesh>(TEXT("/Game/Dale/Knight/SM_Longsword")),nullptr,Rest,FVector(100));
	Inspect(-1.f);
	// Broad stone reflections at the porch jamb and the last window reveal.
	auto* Porch = Lamp(House,FVector(-76,72,184),FLinearColor(.58f,.77f,1.f),9.1f,258.f);
	Porch->SetSourceRadius(41.f);
	Porch->SetSpecularScale(.17f);
	auto* Reveal = Lamp(House,FVector(735,72,193),FLinearColor(.56f,.72f,.93f),2.15f,293.f);
	Reveal->SetSourceRadius(47.f);

	Part(Root,Asset<UStaticMesh>(TEXT("/Game/Moonfall/Chapel/SM_ChapelBrand")),nullptr,Wick,FVector(100));
	Glow = Lamp(House,Wick+FVector(2,0,14),FLinearColor(1.f,.48f,.165f),.09f,293.f);
	Bounce = Lamp(House,Wick+FVector(28,-11,-6),FLinearColor(1.f,.51f,.21f),.08f,113.f);
	Glow->SetCastShadows(true);
	Glow->SetSourceRadius(5.f);
	Smoke = Part(Root,Plane,Asset<UMaterialInterface>(TEXT("/Game/Dale/Fire/M_Smoke")),Wick,FVector(1));
	Smoke->SetCastShadow(false);
	for (int32 I=0; I<3; ++I)
	{
		Flame[I] = Part(Root,Plane,Asset<UMaterialInterface>(TEXT("/Game/Dale/Fire/M_Flame")),Wick,FVector(1));
		Flame[I]->SetVisibility(false);
		Flame[I]->SetCastShadow(false);
		if (auto* Mat = Flame[I]->CreateDynamicMaterialInstance(0))
		{
			Mat->SetScalarParameterValue(TEXT("Phase"),I*.79f);
		}
	}
	FireAudio = NewObject<UAudioComponent>(House);
	FireAudio->SetupAttachment(Root);
	FireAudio->SetRelativeLocation(Wick);
	FireAudio->SetAutoActivate(false);
	FireAudio->SetSound(Asset<USoundWave>(TEXT("/Game/Dale/Fire/Flame")));
	FireAudio->RegisterComponent();
}

void FFellChapel::Sound(const TCHAR* Clip, FVector At, float Volume, float Pitch) const
{
	const float Level = Volume * UFellSoundscape::EffectsVolumeFor(Knight->GetWorld());
	if (auto* Cue = Chapel::Asset<USoundWave>(Clip))
	{
		UGameplayStatics::PlaySoundAtLocation(Knight.Get(),Cue,At,Level,Pitch);
	}
}

double FFellChapel::InspectionYaw() const
{
	// Turn down the porch so the reverse draw clears the masonry.
	return Chapel::Threshold.Rotator().Yaw - 99.;
}

void FFellChapel::ClearFacade(FTransform& Pose) const
{
	// Constrain the rigid weapon before either wrist is solved. The porch
	// plane covers the recessed doorway as well as the projecting stones.
	const FVector In = Chapel::Threshold.GetUnitAxis(EAxis::X);
	constexpr double Tip = 14.1 + 107.;
	const double Gap = (Chapel::Threshold.GetLocation() - Pose.GetLocation()).Dot(In);
	const double Retreat = FMath::Max(0., 12. - Gap);
	Pose.AddToTranslation(-In * Retreat);
	const FVector Axis = Pose.GetUnitAxis(EAxis::Z);
	const double Limit = (Gap + Retreat - 8.) / Tip;
	if (Axis.Dot(In) > Limit)
	{
		const FVector Along = FVector::VectorPlaneProject(Axis,In).GetSafeNormal(UE_SMALL_NUMBER,FVector::UpVector);
		const FVector Safe = In * Limit + Along * FMath::Sqrt(1. - Limit*Limit);
		Pose.SetRotation((FQuat::FindBetweenNormals(Axis, Safe) * Pose.GetRotation()).GetNormalized());
	}
}

void FFellChapel::Inspect(float Seconds)
{
	if (Seconds >= 3.65f)
	{
		Blade->SetVisibility(false);
		return;
	}
	// Aim the guard across the line of the forearm. Rolling the edge around
	// that axis preserves the right wrist throughout the point-down pickup.
	const auto Hold = [](FVector Center, FVector Point, double Roll)
	{
		const FQuat Wrist = FRotationMatrix::MakeFromZX(Point.GetSafeNormal(),FVector(1,-.13,.06)).ToQuat();
		return FTransform(Wrist * FQuat(FVector::UpVector,FMath::DegreesToRadians(103.+Roll)),Center);
	};
	Grip = Hold(Chapel::Rest,FVector(-.19,0,-1),0)*Chapel::Threshold;
	if (Seconds > .82f)
	{
		// The right hand carries the weight alone until the point clears
		// the ground. The left hand joins only once the pommel is below it.
		struct FHold { double T; FVector Center, Point; double Roll; };
		static const FHold Keys[] = {
			{.82, {37,10,-40}, {-.19,0,-1},0},
			{1.19,{33,13,-31}, {-.12,-.29,-1},-4},
			{1.49,{29,15,-21}, {.09,-.91,-.49},-8},
			{1.86,{31,11,-18}, {.23,-.92,.28},-3},
			{2.16,{36,4,-16}, {.29,-.28,.92},6},
			{2.58,{38,1,-14}, {.24,.38,.94},17},
			{2.92,{37,2,-16}, {.31,.46,.93},9},
			{3.31,{36,9,-20}, {.46,.28,.82},1},
			{3.65,{40,16,-25}, {.73,.04,.62},0}};
		constexpr int32 Last = UE_ARRAY_COUNT(Keys)-1;
		int32 I = 0;
		while (I < Last-1 && Seconds > Keys[I+1].T) { ++I; }
		const auto& A = Keys[I];
		const auto& B = Keys[I+1];
		const double U = (Seconds-A.T)/(B.T-A.T);
		const auto Interpolate = [&](auto Field)
		{
			const auto& Prev = Keys[FMath::Max(0,I-1)];
			const auto& Next = Keys[FMath::Min(Last,I+2)];
			return FMath::CubicInterp(A.*Field,(B.*Field-Prev.*Field)*.5,B.*Field,(Next.*Field-A.*Field)*.5,U);
		};
		FTransform Local = Hold(Interpolate(&FHold::Center),Interpolate(&FHold::Point),Interpolate(&FHold::Roll));
		const FTransform Breath = FellHandMotion::Sway(Seconds,.69*FMath::SmoothStep(.82,1.49,double(Seconds)));
		Local.AddToTranslation(Breath.GetLocation());
		Local.SetRotation(Breath.GetRotation()*Local.GetRotation());
		const FRotator Look = Knight->GetViewRotation();
		const FTransform Facing(FRotator(0,Look.Yaw,0),Knight->GetPawnViewLocation());
		const FQuat Guard = FRotator(-51,4,0).Quaternion()*FQuat(FVector::UpVector,FMath::DegreesToRadians(83.));
		const FTransform Ready = FTransform(Guard,FVector(43,17,-24))*FTransform(FRotator(Look.Pitch,0,0));
		Local.BlendWith(Ready,FMath::SmoothStep(3.12,3.65,double(Seconds)));
		Grip.BlendWith(Local*Facing,FMath::SmoothStep(.82,1.35,double(Seconds)));
	}
	ClearFacade(Grip);
	Blade->SetWorldTransform(FTransform(FVector(0,0,14.1))*Grip);
}

void FFellChapel::TendFire(float Seconds)
{
	// Let the wick catch under the fingers. The fire rises as the hand clears it.
	const float Heat = .28f*FMath::SmoothStep(1.72f,2.05f,Seconds)
		+ .72f*FMath::SmoothStep(2.48f,2.98f,Seconds);
	const float Pulse = .96f + .05f*FMath::Sin(Time*17.f) + .085f*FMath::Cos(Time*6.7f);
	const float Gust = .09f*FMath::Sin(Time*3.2f) + .06f*FMath::Sin(Time*8.4f);
	const FVector Eye = Knight->GetPawnViewLocation();
	const FVector Center = Torch();
	const FVector Side = FVector::CrossProduct((Eye-Center),FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER,FVector::RightVector);
	// Keep the flame downwind of the wick even as the camera circles it.
	const FVector Drift = Chapel::Threshold.TransformVectorNoScale(FVector(-.09,Gust,0.));
	const FVector Lift = (FVector::UpVector+Drift).GetSafeNormal();
	const auto Sheet = [&](UStaticMeshComponent* Mesh,FVector Base,FVector Axis,double Width,double Height)
	{
		const FQuat Frame = FRotationMatrix::MakeFromXY(Side,-Axis).ToQuat();
		Mesh->SetWorldTransform(FTransform(Frame,Base+Axis*(Height*.41),FVector(Width*.01,Height*.01,1)));
	};
	Sheet(Smoke,Center+Lift*(22.*Heat),Lift,16.+Heat*22.,42.+Heat*29.);
	for (int32 I=0; I<3; ++I)
	{
		Flame[I]->SetVisibility(Heat > .001f);
		if (Heat <= .001f) { continue; }
		const double Edge = I-1.;
		const double Flutter = FMath::Sin(Time*(11.+I*1.7)+2.2*I);
		const FVector Direction = (Lift+Side*(Edge*.18+.055*Flutter)).GetSafeNormal();
		Sheet(Flame[I],Center+Side*(Edge*3.7)-FVector(0,0,4.6*Heat),Direction,(I==1 ? 28. : 15.)*Heat,
			(I==1 ? 57. : 36.)*Heat*(Pulse+.10*Flutter));
	}
	Glow->SetRelativeLocation(Chapel::Wick+FVector(2+1.4*FMath::Sin(Time*5.7),1.5*FMath::Cos(Time*8.3),5+9*Heat*Pulse));
	Glow->SetIntensity(8.1f*Heat*Pulse);
	Bounce->SetIntensity(1.05f*Heat*Pulse);
	if (Seconds >= FellKindle::Ignite)
	{
		const double Falloff = 1.-FMath::SmoothStep(70.,495.,FVector::Distance(Eye,Center));
		FireAudio->SetVolumeMultiplier(float(.32*Falloff*Heat)*UFellSoundscape::EffectsVolumeFor(Knight->GetWorld()));
		if (LastTorch < FellKindle::Ignite)
		{
			FireAudio->Play();
			Sound(TEXT("/Game/Dale/Fire/Impact"),Center,.45f,.82f);
		}
	}
}

void FFellChapel::Update(float Delta, float SwordSeconds, float TorchSeconds)
{
	if (!Props.IsValid() || !Knight.IsValid()) { return; }
	Time += Delta;
	if (LastSword < 3.65f && SwordSeconds >= 0.f) { Inspect(SwordSeconds); }
	if (LastSword < .82f && SwordSeconds >= .82f)
	{
		Sound(TEXT("/Game/Dale/Knight/BladeDraw"),Sword(),.43f,1.14f);
	}
	TendFire(TorchSeconds);
	if (LastTorch < FellKindle::Latch && TorchSeconds >= FellKindle::Latch)
	{
		Sound(TEXT("/Game/Dale/Knight/BladeStow"),Door(),.89f,.63f);
	}
	if (LastTorch < FellKindle::Unlock && TorchSeconds >= FellKindle::Unlock)
	{
		Sound(TEXT("/Game/Dale/Knight/HitWood"),Door(),.7f,.71f);
	}
	LastSword = SwordSeconds;
	LastTorch = TorchSeconds;
}

FTransform FFellChapel::HandContact(double Side) const
{
	// Planks are 8 cm thick. Keep the contact on the same plank as it
	// swings away from the shoulder, not on the padded collision box.
	const FVector At(-4.*PushSide,AnchorY+PushSide*Side*13.,147.-Side*2.);
	return FTransform(FRotator(0,PushSide > 0 ? 0. : 180.,0),At)*Hinge->GetComponentTransform();
}

FVector FFellChapel::LeafCenter() const
{
	return Hinge->GetComponentTransform().TransformPosition(FVector(0,-50,122));
}

void FFellChapel::PushDoor(float Delta,bool Unlatched)
{
	const FTransform Leaf = Hinge->GetComponentTransform();
	const FVector P = Leaf.InverseTransformPosition(Knight->GetActorLocation());
	const FVector Drive = Leaf.InverseTransformVectorNoScale(Knight->GetPendingMovementInputVector());
	const auto* Capsule = Knight->FindComponentByClass<UCapsuleComponent>();
	const double Radius = Capsule ? Capsule->GetScaledCapsuleRadius() : 32.;
	const double Height = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 90.;
	const bool OverlapZ = P.Z+Height > 0 && P.Z-Height < Chapel::LeafHeight;
	const FVector Point = Chapel::NearestOnLeaf(P);
	const FVector Normal = (P-Point).GetSafeNormal2D();
	const double Gap = FVector::Distance(P,Point)-Radius;
	const double Effort = OverlapZ ? FMath::Clamp(-Drive.Dot(Normal),0.,1.) : 0.;
	const bool WasPushing = bPushing;
	bPushing = Effort > .025 && Gap < 3.5 && Point.Y < 0.;

	// Predict arrival at the face from the current stick/movement direction.
	// Walking past the jamb or looking at the door alone must not raise a hand.
	const float Side = P.X < 0. ? 1.f : -1.f;
	const double Towards = Side * Drive.X;
	const double Distance = FMath::Max(0.,FMath::Abs(P.X)-Chapel::HalfDepth-Radius);
	const double Along = Distance/FMath::Max(.025,Towards);
	const double ArrivalY = P.Y + Along*Drive.Y;
	const bool Approaching = OverlapZ && Towards > .025 && ArrivalY > Chapel::LeafStart && ArrivalY < 0.;
	const auto* Movement = Knight->GetMovementComponent();
	const double Pace = Movement ? FMath::Max(1.,double(Movement->GetMaxSpeed())) : 205.;
	const float Aim = Approaching ? float(FMath::Max(0.,1.-Along/(.85*Pace))) : 0.f;
	if ((Aim > 0 || bPushing) && PalmSpread <= 0.f)
	{
		PushSide = Side;
		AnchorY = float(FMath::Clamp(bPushing ? Point.Y : ArrivalY,Chapel::LeafStart+23.,-23.));
	}
	ArmReach = FMath::FInterpConstantTo(ArmReach,bPushing ? 1.f : Aim,Delta,bPushing ? 6.f : 4.f);
	const bool Touch = bPushing && ArmReach >= .999f;
	PalmSpread = FMath::FInterpConstantTo(PalmSpread,Touch ? 1.f : 0.f,Delta,Touch ? 1.f/.40f : 6.f);
	Pressure = FMath::SmoothStep(0.f,1.f,PalmSpread);
	if (!Unlatched)
	{
		if (bPushing && !WasPushing && Time >= NextKnock)
		{
			Sound(TEXT("/Game/Dale/Knight/HitWood"),Door(),.44f,.69f);
			Sound(TEXT("/Game/Dale/Knight/BladeStow"),Door(),.28f,.76f);
			NextKnock = Time+.6f;
		}
		return;
	}

	// Only the normal force applied at the actual contact point produces
	// torque. A released leaf coasts to rest at its current side of the arch.
	const double Lever = (Point.Y*Normal.X - Point.X*Normal.Y)/64.;
	const bool Loaded = PalmSpread >= .999f || FMath::Abs(Speed) > 1.f;
	const float Push = bPushing && Loaded ? float(Effort*FMath::Clamp(Lever,-1.,1.)) : 0.f;
	const bool Running = Knight->GetVelocity().Size2D() > 270.;
	const float OldAngle = Angle;
	const float OldSpeed = Speed;
	const double Clearance = FMath::Square(FMath::Min(Radius,FVector::Distance(P,Point)));
	float Remaining = FMath::Min(Delta,.1f);
	while (Remaining > 0 && (Speed != 0 || Push != 0))
	{
		const float Dt = FMath::Min(Remaining,.008f);
		Remaining -= Dt;
		Speed += Dt*(Push*(Running ? 570.f : 355.f)-2.25f*Speed);
		Speed = FMath::FInterpConstantTo(Speed,0.f,Dt,16.f);
		const float Proposed = FMath::Clamp(Angle+Speed*Dt,-Chapel::StopAngle,Chapel::StopAngle);
		// Check the entire board thickness and both corners on every substep.
		const FVector Test = FRotator(0,OldAngle-Proposed,0).RotateVector(P);
		if (OverlapZ && FVector::DistSquared(Test,Chapel::NearestOnLeaf(Test)) + .001 < Clearance)
		{
			Speed = 0;
			break;
		}
		Angle = Proposed;
		if (FMath::Abs(Angle) >= Chapel::StopAngle)
		{
			if (FMath::Abs(Speed) > 8.f && Time >= NextKnock)
			{
				Sound(TEXT("/Game/Dale/Knight/HitWood"),LeafCenter(),.46f,.67f);
				NextKnock = Time+.45f;
			}
			Speed = 0;
			break;
		}
	}
	if (FMath::Abs(OldSpeed) < 7.f && FMath::Abs(Speed) >= 7.f && Time >= NextCreak)
	{
		Sound(TEXT("/Game/Dale/Knight/PullWood"),Door(),.61f,Running ? .61f : .43f);
		UE_LOG(LogTemp,Display,TEXT("Story: door moving, pressure %.2f, angle %.1f"),Push,Angle);
		NextCreak = Time+.9f;
	}
	Hinge->SetRelativeRotation(FRotator(0,Angle,0));
	Ring->SetRelativeRotation(FRotator(FMath::Clamp(-Speed*.16f,-17.f,17.f),0,0));
}
