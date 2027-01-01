#include "FellEpilogue.h"
#include "FellJourneyAudio.h"

#include "FellSoundscape.h"
#include "FellSword.h"
#include "Fellwater.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"

#define LOCTEXT_NAMESPACE "FellGate"

namespace Blackspire
{
	// The hinge axis runs through the boards. The inner corners swing
	// into the hollow gatehouse, with the collision following each leaf.
	const FVector Threshold(46982,0,12900);
	const FName LeafTags[] = { TEXT("BlackspireLeft"), TEXT("BlackspireRight") };
	constexpr double Pin = -38., Span = 394.;
	constexpr double Plank = -44., Guard = -70.;
	// A person can push the two inner edges about two metres, not all
	// the way to the jambs. At the stop the collision boxes leave 83 cm.
	constexpr float Unseat = .55f, Settle = 2.80f;
	constexpr double OpenAngle = 31.5;

	double SwingAngle(float Time)
	{
		return OpenAngle * FMath::SmoothStep(Unseat,Settle,Time);
	}

	double BoardTravel(double Y, float Time)
	{
		const double Angle = FMath::DegreesToRadians(SwingAngle(Time));
		return (Span-FMath::Abs(Y))*FMath::Sin(Angle) + (Pin-Plank)*(1.-FMath::Cos(Angle));
	}

	// Read the archived Portcullis slots written by ArtSource/Epilogue/export_gate.py.
	// Values are in cm in +Y leaf space, with one indexed stream per finish.
	bool ReadSection(FMemoryReader& Reader, FProcMeshSection& Section)
	{
		int32 Vertices = 0, Indices = 0;
		Reader << Vertices << Indices;
		if (Vertices < 1 || Vertices > 100000 || Indices < 3 || Indices > 300000 || Indices%3 ||
			Reader.TotalSize()-Reader.Tell() < Vertices*48 + Indices*4) { return false; }
		Section.ProcVertexBuffer.SetNum(Vertices);
		for (auto& Vertex : Section.ProcVertexBuffer)
		{
			float Data[12];
			Reader.Serialize(Data,sizeof(Data));
			Vertex.Position = FVector(Data[0]-Pin,Data[1],Data[2]);
			Vertex.Normal = FVector(Data[3],Data[4],Data[5]);
			Vertex.UV0 = FVector2D(Data[6],Data[7]);
			Vertex.Color = FLinearColor(Data[8],Data[9],Data[10],Data[11]).ToFColor(false);
			Section.SectionLocalBox += Vertex.Position;
		}
		auto& Triangles = Section.ProcIndexBuffer;
		Triangles.SetNumUninitialized(Indices);
		Reader.Serialize(Triangles.GetData(),sizeof(uint32)*Indices);
		for (int32 I=0; I<Indices; I+=3)
		{
			for (int32 K=0; K<3; ++K)
			{
				if (Triangles[I+K] >= uint32(Vertices)) { return false; }
			}
			auto& Buffer = Section.ProcVertexBuffer;
			const auto& A = Buffer[Triangles[I]];
			const auto& B = Buffer[Triangles[I+1]];
			const auto& C = Buffer[Triangles[I+2]];
			const FVector2D AB = B.UV0-A.UV0, AC = C.UV0-A.UV0;
			const FVector Along = (B.Position-A.Position)*AC.Y - (C.Position-A.Position)*AB.Y;
			const double Sign = AB.X*AC.Y < AC.X*AB.Y ? -1. : 1.;
			for (int32 K=0; K<3; ++K)
			{
				auto& Point = Buffer[Triangles[I+K]];
				FVector Tangent = FVector::VectorPlaneProject(Along*Sign,Point.Normal);
				if (!Tangent.Normalize())
				{
					FVector Across;
					Point.Normal.FindBestAxisVectors(Tangent,Across);
				}
				Point.Tangent = FProcMeshTangent(Tangent,Sign < 0.);
			}
			// FBX and Unreal have opposite front-face winding.
			Swap(Triangles[I+1],Triangles[I+2]);
		}
		return !Reader.IsError();
	}

	bool LoadLeaves(FProcMeshSection (&Parts)[3])
	{
		TArray<uint8> Bytes;
		const FString Source = FPaths::ProjectContentDir()/TEXT("Epilogue/Portcullis.bin");
		if (!FFileHelper::LoadFileToArray(Bytes,*Source) || Bytes.Num() < 4 ||
			FMemory::Memcmp(Bytes.GetData(),"FWG1",4) != 0) { return false; }
		FMemoryReader Reader(Bytes);
		Reader.Seek(4);
		for (auto& Part : Parts)
		{
			if (!ReadSection(Reader,Part)) { return false; }
		}
		return Reader.AtEnd();
	}
}

#if !UE_BUILD_SHIPPING
FVector FFellEpilogue::GateApproach()
{
	return Blackspire::Threshold + FVector(-430,0,0);
}

namespace Blackspire
{
	// The same cubic centreline used to lay out the road in
	// Tools/hearth_survey.py. Both station and lateral offset are in metres.
	double Lane(double X)
	{
		static const FVector2D Points[] = {
			{-20,-10},{0,0},{12,4},{33,-5},{49,-6},{68,4},{85,1},{121,-19},
			{165,15},{218,-24},{268,23},{317,-27},{363,18},{402,-15},{438,10},{462,0},{480,0}
		};
		int32 I = 1;
		while (I < int32(UE_ARRAY_COUNT(Points))-2 && X > Points[I+1].X) { ++I; }
		const auto& A = Points[I-1];
		const auto& B = Points[I];
		const auto& C = Points[I+1];
		const auto& D = Points[FMath::Min(I+2,int32(UE_ARRAY_COUNT(Points))-1)];
		const double Interval = C.X-B.X;
		const double In = Interval*(C.Y-A.Y)/(C.X-A.X);
		const double Out = Interval*(D.Y-B.Y)/(D.X-B.X);
		return FMath::CubicInterp(B.Y,In,C.Y,Out,FMath::Clamp((X-B.X)/Interval,0.,1.));
	}
}

bool FFellEpilogue::WalkToGate(APlayerController& Pad, float Dt)
{
	const FVector Here = Knight.GetActorLocation();
	const double X = Here.X*.01;
	RouteTime += Dt;
	Stalled += Dt;
	if (X > LastStation+.12) { LastStation = X; Stalled = 0.f; }
	auto* Movement = Knight.GetCharacterMovement();
	if (X >= 465.1 && FMath::Abs(Here.Y) < 12. && !Movement->IsFalling())
	{
		Movement->StopMovementImmediately();
		UE_LOG(LogTemp,Display,TEXT("Story: gate approach at %s after %.2f s"),*Here.ToCompactString(),RouteTime);
		return true;
	}
	if (Stalled > 4.f || RouteTime > 135.f)
	{
		UE_LOG(LogTemp,Warning,TEXT("Story: ascent review fallback at %s, %.2f s elapsed, %.2f s without progress"),
			*Here.ToCompactString(),RouteTime,Stalled);
		const FVector Target = GateApproach()+FVector(0,0,92);
		Knight.ConsumeMovementInputVector();
		Movement->StopMovementImmediately();
		Knight.SetActorLocation(Target,false,nullptr,ETeleportType::TeleportPhysics);
		Movement->SetMovementMode(MOVE_Walking);
		Movement->bForceNextFloorCheck = true;
		Knight.Head.LastPosition = Target;
		Knight.ResetFooting();
		Pad.SetControlRotation(FRotator(-2,0,0));
		RouteTime = Stalled = 0.f;
		return false;
	}

	const double Ahead = Blackspire::Lane(X+1.75);
	const double Center = 1.-FMath::SmoothStep(453.,461.,X);
	const FVector Direction(110.+65.*Center,100.*Ahead*Center-Here.Y,0.);
	const double ViewPitch = -6.+18.*FMath::SmoothStep(75.,200.,X)+10.*FMath::SmoothStep(429.,443.,X);
	const FRotator Look(FMath::Lerp(-2.,ViewPitch,Center),Direction.Rotation().Yaw*Center,0.);
	const FRotator Aim = FMath::RInterpTo(Pad.GetControlRotation(),Look,Dt,6.f);
	Pad.SetControlRotation(Aim);
	const FVector Local = FRotator(0,Aim.Yaw,0).UnrotateVector(Direction.GetSafeNormal());
	ReviewStride = FVector2D(Local.X,Local.Y);
	return false;
}
#endif

void FFellEpilogue::InstallGate(UWorld& World)
{
	using namespace Blackspire;
	FProcMeshSection Parts[3];
	if (!LoadLeaves(Parts))
	{
		UE_LOG(LogTemp,Error,TEXT("Story: missing or invalid Portcullis.bin"));
		return;
	}
	UMaterialInterface* Materials[] = {
		LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Moonfall/Chapel/M_ChapelOak.M_ChapelOak")),
		LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Knight/M_Oxide.M_Oxide")),
		LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Knight/M_Brass.M_Brass"))
	};
	for (int32 I=0; I<2; ++I)
	{
		auto* Gate = World.SpawnActor<AActor>();
		if (!Gate) { return; }
		Gate->Tags.Add(LeafTags[I]);
		auto* Leaf = NewObject<UProceduralMeshComponent>(Gate);
		Gate->SetRootComponent(Leaf);
		const double Side = I ? 1. : -1.;
		const FVector Pivot = Threshold + FVector(Pin,Side*Span,0);
		Leaf->SetWorldTransform(FTransform(FQuat::Identity,Pivot,FVector(1,Side,1)));
		Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Leaf->SetGenerateOverlapEvents(false);
		Leaf->SetCanEverAffectNavigation(false);
		for (int32 Slot=0; Slot<3; ++Slot)
		{
			Leaf->SetProcMeshSection(Slot,Parts[Slot]);
			Leaf->SetMaterial(Slot,Materials[Slot]);
		}
		Leaf->RegisterComponent();
		auto* Block = NewObject<UBoxComponent>(Gate);
		Block->SetupAttachment(Leaf);
		Block->SetRelativeLocation(FVector(Guard-Pin+24,-Span*.5,450));
		Block->InitBoxExtent(FVector(24,Span*.5,450));
		Block->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Block->SetGenerateOverlapEvents(false);
		Block->RegisterComponent();

		if (World.URL.HasOption(TEXT("InsideKeep")))
		{
			Leaf->SetWorldRotation(FRotator(0,Side*OpenAngle,0));
		}
	}
	const int32 Triangles = Parts[0].ProcIndexBuffer.Num()+Parts[1].ProcIndexBuffer.Num()+Parts[2].ProcIndexBuffer.Num();
	UE_LOG(LogTemp,Display,TEXT("Story: two Blackspire leaves, %d triangles each"),Triangles/3);
}

void FFellEpilogue::PrepareGate()
{
	using namespace Blackspire;
	bGateOpen = Knight.GetWorld()->URL.HasOption(TEXT("InsideKeep"));
	for (TActorIterator<AActor> It(Knight.GetWorld()); It; ++It)
	{
		for (int32 I = 0; I < 2; ++I)
		{
			if (It->ActorHasTag(LeafTags[I])) { Leaves[I] = Cast<UProceduralMeshComponent>(It->GetRootComponent()); }
		}
		const auto* Building = Cast<UStaticMeshComponent>(It->GetRootComponent());
		if (!Building || !Building->GetStaticMesh()) { continue; }
		const FName Name = Building->GetStaticMesh()->GetFName();
		if (Name == TEXT("Cottage") || Name == TEXT("TallCroft"))
		{
			// Cottage.blend faces -Y. Each front door has its own scaled porch.
			const auto& Frame = Building->GetComponentTransform();
			const FQuat Inward = Frame.GetRotation()*FRotator(0.,90.,0.).Quaternion();
			CottageDoors.Emplace(Inward,Frame.TransformPosition(FVector(0,-370,15)),Frame.GetScale3D());
		}
	}
	UE_LOG(LogTemp,Display,TEXT("Hearth: %d cottage doors"),CottageDoors.Num());
}

void FFellEpilogue::Approach(APlayerController& Pad, float Dt, FSwordInput& Input, FText& Hint)
{
#if !UE_BUILD_SHIPPING
	// Apply after ReadControls has set this frame's walk/run speed.
	if (!ReviewStride.IsNearlyZero())
	{
		Knight.ConsumeMovementInputVector();
		Knight.Move(ReviewStride,true,false);
		ReviewStride = FVector2D::ZeroVector;
	}
#endif
	using namespace Blackspire;
	const FVector Here = Knight.GetActorLocation();
	auto* Movement = Knight.GetCharacterMovement();
	if (Cottage == INDEX_NONE && bGateOpen && Reach > 0.f)
	{
		// Both leaves are stationary before the hands peel away.
		Knight.bPushingGate = false;
		Reach = FMath::FInterpConstantTo(Reach,0.f,Dt,3.8f);
		if (Reach > 0.f) { Input = {}; }
		else { bBracing = false; Opening = -1.f; }
		return;
	}
	// Hold on to this particular door until both gloves have peeled away.
	if (Reach <= 0.f && Opening < 0.f)
	{
		Cottage = CottageDoors.IndexOfByPredicate([&](const FTransform& Door)
		{
			if (FVector::DistSquared(Here,Door.GetLocation()) > 300.*300.) { return false; }
			const FVector At = Door.InverseTransformPosition(Here);
			return At.X < 0. && FMath::Abs(At.Y) <= 52. && FMath::Abs(At.Z-90.) < 52.;
		});
	}
	const bool AtHouse = Cottage != INDEX_NONE;
	const FTransform Frame = AtHouse ? CottageDoors[Cottage] : FTransform(Threshold);
	const FVector Local = Frame.InverseTransformPositionNoScale(Here);
	const FVector Normal = Frame.GetUnitAxis(EAxis::X);
	const double Width = AtHouse ? 53.*Frame.GetScale3D().Y : Span-17.;
	// Replant on the nearest board if the player left a moving leaf
	// and came back from another direction.
	if (!AtHouse && Opening >= Unseat && Reach <= 0.f)
	{
		const double Angle = FMath::DegreesToRadians(SwingAngle(Opening));
		const double Radius = (Span-FMath::Abs(Local.Y)+(Plank-Pin)*FMath::Sin(Angle))/FMath::Cos(Angle);
		PalmOffset = FMath::Sign(Local.Y)*FMath::Clamp(Span-Radius,0.,Span-28.);
	}
	const double Travel = AtHouse ? 0. : BoardTravel(PalmOffset,Opening);
	double Stop = AtHouse ? -22.*Frame.GetScale3D().X : Guard + Travel;
	if (!AtHouse && Opening > Unseat)
	{
		// At the hinge the angled collision face can meet the capsule
		// before it reaches the reference plane of the two palms.
		const double A = FMath::DegreesToRadians(SwingAngle(Opening));
		const double R = Knight.GetCapsuleComponent()->GetScaledCapsuleRadius();
		const double Limit = Pin+R+(Guard-Pin-R+(Span-FMath::Abs(Local.Y))*FMath::Sin(A))/FMath::Cos(A);
		Stop = FMath::Min(Stop,Limit);
	}
	const bool Facing = (AtHouse || !bGateOpen) && Local.X >= -520. && Local.X < Travel && FMath::Abs(Local.Y) <= Width &&
		FMath::Abs(Local.Z-92.) < 55. && (Knight.bPushingGate || Pad.GetControlRotation().Vector().Dot(Normal) > .55) &&
		Movement->IsMovingOnGround() && !Knight.Sword->IsLodged();
	Knight.bPushingGate = false;
	if (Facing && !AtHouse && Opening < 0.f && Reach < .65f)
	{
		Hint = Knight.bPadInput ? LOCTEXT("PushPad","[LS]  Push Gates") : LOCTEXT("Push","[W]  Push Gates");
	}
	if (!Facing && Reach <= 0.f && Opening < 0.f) { bBracing = false; return; }

	// Use the same normal input as the chapel. Never move the capsule on
	// behalf of the player, even after the leaves start travelling inward.
	const double Gap = Stop-Local.X-Knight.GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float Effort = Facing ? FMath::Clamp(float(Knight.GetPendingMovementInputVector().Dot(Normal)),0.f,1.f) : 0.f;
	const double Range = AtHouse ? 106. : 155.;
	const bool Pushing = Effort > .12f && Gap < Range;
	Knight.bPushingGate = Pushing;
	if (Pushing)
	{
		Knight.PushYaw = Normal.Rotation().Yaw;
		if (Reach > .55f)
		{
			// A diagonal push loads the leaf without dragging the planted palms.
			Knight.ConsumeMovementInputVector();
			Knight.AddMovementInput(Normal,Effort);
		}
	}
	if (Pushing || Reach > 0.f)
	{
		Input = {};
		if (!bBracing)
		{
			bBracing = true;
			if (!Knight.Sword->IsSheathed() || Knight.Sword->CastingBlend() > 0.)
			{
				Knight.Sword->ResetView();
				Input.Draw = !Knight.Sword->IsSheathed();
			}
		}
	}
	else { bBracing = false; }

	const bool FreeHands = Knight.Sword->IsSheathed() && Knight.Sword->CastingBlend() <= 0.;
	const bool MovingGate = !AtHouse && Opening >= Unseat;
	const double ContactGap = MovingGate ? 9. : 4.;
	if (MovingGate && Pushing)
	{
		// Resist a run into the doorway. Only limit existing input, never
		// translate the player or supply steps when forward is released.
		const double Speed = (BoardTravel(PalmOffset,Opening+.02f)-Travel)/.02;
		const double Follow = FMath::Clamp(Speed + 12.*Gap, 8., 164.);
		Movement->MaxWalkSpeed = FMath::Min(Movement->MaxWalkSpeed,float(Follow));
	}
	const float Aim = Pushing && FreeHands ? 1.f-float(FMath::SmoothStep(ContactGap,Range,Gap)) : 0.f;
	Reach = FMath::FInterpConstantTo(Reach,Aim,Dt,Pushing ? 2.2f : 3.1f);
	if (Pushing && (Reach < .999f || Opening < 0.f) && !MovingGate)
	{
		const double Limit = AtHouse ? Width-18. : Span-28.;
		PalmOffset = FMath::Clamp(Local.Y,-Limit,Limit);
	}
	const bool Touch = Gap < ContactGap && Reach >= .999f && Pushing;
	if (AtHouse)
	{
		const FVector Spot(0.,PalmOffset+14.,141.);
		Contacts[1] = FTransform(Frame.GetRotation(),Frame.TransformPositionNoScale(Spot));
		if (Touch && Opening < 0.f)
		{
			const FVector Bolt = Frame.TransformPosition(FVector(0.,-43.,94.));
			FellJourneyAudio::At(Knight,TEXT("Bolt"),Bolt,.85f);
			Knight.Pulse(.26f,.17f,.13f);
			UE_LOG(LogTemp,Display,TEXT("Hearth: bolted door at %s, gap %.2f cm"),*Here.ToCompactString(),Gap);
			Opening = 0.f;
		}
		if (Touch) { Opening = FMath::Min(Opening+Dt,.92f); }
		else if (Reach < .75f) { Opening = -1.f; }
		return;
	}
	if (Touch && Opening < 0.f)
	{
		Opening = 0.f;
		UE_LOG(LogTemp,Display,TEXT("Story: Blackspire palms planted at %s, gap %.2f cm"),*Local.ToCompactString(),Gap);
		Sound(TEXT("/Game/Dale/Knight/HitWood.HitWood"),.43f,.55f);
		Knight.Pulse(.21f,.11f,.12f);
	}
	Open(FMath::Min(.1f,Dt),Touch ? Effort : 0.f);
}

void FFellEpilogue::Open(float Dt, float Effort)
{
	using namespace Blackspire;
	const float Before = Opening;
	// The latch can fall back. Once unlatched, removing pressure stops
	// the leaves immediately and the next push resumes from that angle.
	if (Opening >= Unseat)
	{
		Opening = FMath::Min(Settle,Opening+Dt*FMath::Sqrt(Effort));
	}
	else if (Opening >= 0.f)
	{
		Opening += Dt*(Effort > 0.f ? FMath::Sqrt(Effort) : -1.55f);
		if (Opening < 0.f) { Opening = -1.f; }
	}
	auto Crossed = [&](float T) { return Before < T && Opening >= T; };
	if (Crossed(.12f))
	{
		Sound(TEXT("/Game/Dale/Knight/PullWood.PullWood"),.56f,.44f);
		Knight.Pulse(.18f,.09f,.17f);
	}
	if (Crossed(.38f))
	{
		Sound(TEXT("/Game/Dale/Knight/BladeStow.BladeStow"),.51f,.41f);
		Knight.Pulse(.38f,.18f,.26f);
	}
	if (Crossed(Unseat))
	{
		FellJourneyAudio::Play(Knight,TEXT("Weight"),.53f);
		Sound(TEXT("/Game/Dale/Knight/HitStone.HitStone"),.66f,.32f);
		Sound(TEXT("/Game/Dale/Knight/PullWood.PullWood"),.94f,.25f);
		Knight.Pulse(.62f,.23f,.52f);
		UE_LOG(LogTemp,Display,TEXT("Story: Blackspire crossbar lifted after %.2f s"),Opening);
	}
	if (Crossed(Unseat+.58f) || Crossed(Unseat+1.47f))
	{
		Sound(TEXT("/Game/Dale/Knight/PullWood.PullWood"),.39f,.39f);
		Knight.Pulse(.41f,.09f,.30f);
	}
	FRotator Turns[2];
	for (int32 I=0; I<2; ++I)
	{
		const double Angle = SwingAngle(Opening);
		Turns[I] = FRotator(0,I ? Angle : -Angle,0);
		if (Angle > 0. && Leaves[I].IsValid()) { Leaves[I]->SetWorldRotation(Turns[I]); }
	}
	for (int32 I=0; I<2; ++I)
	{
		// Both hands can land on one leaf. Seat the fingers below its iron ring.
		double Y = PalmOffset+(I ? 12. : -12.);
		if (FMath::Abs(Y) < 8.) { Y = I ? 8. : -8.; }
		const double Side = Y > 0. ? 1. : -1.;
		const FRotator& Turn = Turns[Side > 0. ? 1 : 0];
		const double Ring = FMath::SmoothStep(14.,27.,FMath::Abs(Y)) * (1.-FMath::SmoothStep(79.,94.,FMath::Abs(Y)));
		const FVector Pivot = Threshold+FVector(Pin,Side*Span,0);
		const FVector Board(Plank-Pin,Y-Side*Span,(I ? 150. : 153.)-29.*Ring);
		Contacts[I] = FTransform(Turn,Pivot+Turn.RotateVector(Board));
	}
	if (Crossed(Settle))
	{
		Sound(TEXT("/Game/Dale/Knight/HitWood.HitWood"),.54f,.44f);
		Knight.Pulse(.26f,.12f,.19f);
		bGateOpen = true;
		UE_LOG(LogTemp,Display,TEXT("Story: Blackspire open at %.3f s, leaf angles %.2f / %.2f"),Opening,
			Leaves[0].IsValid() ? Leaves[0]->GetComponentRotation().Yaw : 0.,
			Leaves[1].IsValid() ? Leaves[1]->GetComponentRotation().Yaw : 0.);
	}
}

#undef LOCTEXT_NAMESPACE
