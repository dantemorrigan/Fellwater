#include "FellWalkerBody.h"

#include "FellDriverHands.h"
#include "FellSedan.h"
#include "FellSoundscape.h"
#include "Fellwater.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

namespace
{
	// The distributed props have their own hand, sleeve and fasteners in a
	// single mesh. Drop only connected garment pieces, keeping fingers and
	// the lamp intact. The separate 4K take already has hand-only sections.
	void RemoveBakedSleeve(UProceduralMeshComponent* Prop, bool SeparateHands)
	{
		if (!Prop || !Prop->GetProcMeshSection(0)) { return; }
		if (SeparateHands) { Prop->SetMeshSectionVisible(0,false); return; }
		FProcMeshSection Part = *Prop->GetProcMeshSection(0);
		auto& Tri = Part.ProcIndexBuffer;
		const auto& V = Part.ProcVertexBuffer;
		TArray<int32> Parent;
		Parent.Reserve(V.Num());
		for (int32 I=0; I<V.Num(); ++I) { Parent.Add(I); }
		auto Island = [&](int32 I)
		{
			while (Parent[I] != I) { I = Parent[I] = Parent[Parent[I]]; }
			return I;
		};
		for (int32 I=0; I<Tri.Num(); I+=3)
		{
			const int32 Root = Island(Tri[I]);
			Parent[Island(Tri[I+1])] = Root;
			Parent[Island(Tri[I+2])] = Root;
		}
		TArray<FBox> Bounds;
		Bounds.Init(FBox(ForceInit),V.Num());
		for (int32 I=0; I<V.Num(); ++I) { Bounds[Island(I)] += V[I].Position; }
		int32 Keep = 0;
		for (int32 I=0; I<Tri.Num(); I+=3)
		{
			const FBox& Box = Bounds[Island(Tri[I])];
			if (Box.Min.Z < -12.25 || Box.Max.Z < -9.6) { continue; }
			for (int32 J=0; J<3; ++J) { Tri[Keep++] = Tri[I+J]; }
		}
		Tri.SetNum(Keep,EAllowShrinking::No);
		Prop->SetProcMeshSection(0,Part);
	}
}

FFellWalkerBody::FFellWalkerBody(AFellwaterWalker& Owner, const FFellSedan& Car)
	: Knight(Owner), Lamp(Car.Find(TEXT("BeltLight")))
{
	auto* Mesh = NewObject<UProceduralMeshComponent>(&Knight);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(false);
	Mesh->SetVisibleInRayTracing(false);
	Mesh->SetOnlyOwnerSee(true);
	Mesh->SetVisibility(false);
	bFitted = Car.Find(TEXT("SkinFlashlight")) != nullptr;
	if (!Load(*Mesh,bFitted))
	{
		UE_LOG(LogTemp,Error,TEXT("Blackwater: unable to load the traveler rig or material"));
		Mesh->DestroyComponent();
		return;
	}
	Mesh->RegisterComponent();
	Body = Mesh;
	Cuffs[0] = Car.Find(TEXT("L_Coat"));
	Cuffs[1] = Car.Find(TEXT("R_Coat"));
	KeyHand = Car.Find(bFitted ? TEXT("R_Skin") : TEXT("R_Palm"));
	// Keep the authored wrist transforms alive for steering and the key.
	for (const TCHAR* Name : {TEXT("L_Coat"), TEXT("R_Coat"), TEXT("L_Shoulder"), TEXT("R_Shoulder"),
		TEXT("KneeLeft"), TEXT("KneeRight")})
	{
		if (auto* Old = Car.Find(Name)) { Old->SetMeshSectionVisible(0,false); }
	}
	TorchGrip = Car.Find(TEXT("Flashlight"));
	CubeGrip = Car.Find(TEXT("Reach"));
	RemoveBakedSleeve(TorchGrip.Get(),bFitted);
	RemoveBakedSleeve(CubeGrip.Get(),bFitted);
	UE_LOG(LogTemp,Display,TEXT("Blackwater: traveler loaded, idle=%d walk=%d run=%d belt=%d"),
		Idle.Keys.Num(),Walk.Keys.Num(),Run.Keys.Num(),Lamp.IsValid());
}

void FFellWalkerBody::FitGlove(FSection& Part, int32 Wrist)
{
	// Match the local close-up hands in bind space. Each sleeve has its
	// own UV islands, but the wrists mirror across the sagittal plane.
	const FVector3f Along = (Bind[Wrist]-Bind[Wrist-1]).GetSafeNormal();
	const float Side = FMath::Sign(Bind[Wrist].Y);
	for (FVertex& V : Part.Rest)
	{
		const FVector3f P = V.Position-Bind[Wrist];
		const float Cuff = P.Dot(Along)-1.7f;
		if (Cuff <= 0.f) { continue; }
		// Follow the knuckles down from the little finger. The thumb
		// branches inwards and has a separate, shorter opening.
		const float Thumb = FMath::SmoothStep(4.25f,6.1f,P.X-.79f*Side*P.Y);
		const float Knuckles = 11.3f + 2.1f*FMath::SmoothStep(-1.f,3.2f,P.X);
		const float Edge = FMath::Lerp(Knuckles,9.2f,Thumb) + P.Z;
		if (Edge <= 0.f) { continue; }
		const float Inset = FMath::Min(Cuff,Edge);
		const float Seam = 1.f-FMath::SmoothStep(.18f,.65f,FMath::Abs(Inset-.65f));
		// M_Traveler multiplies the warm skin albedo by this linear tint.
		V.R = uint8(6.f + 12.f*Seam);
		V.G = uint8(14.f + 24.f*Seam);
		V.B = uint8(21.f + 32.f*Seam);
		V.Position += V.Normal*(.11f + .08f*Seam);
	}
}

bool FFellWalkerBody::Load(UProceduralMeshComponent& Mesh, bool bGloves)
{
	auto* Leather = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_Traveler.M_Traveler"));
	TArray<uint8> Bytes;
	const FString Path = FPaths::ProjectContentDir()/TEXT("Forest/Traveler.bin");
	if (!Leather || !FFileHelper::LoadFileToArray(Bytes,*Path) || Bytes.Num() < 8 + int32(sizeof Bind)
		|| FMemory::Memcmp(Bytes.GetData(),"FW01",4)) { return false; }
	FMemoryReader Data(Bytes);
	Data.Seek(4);
	int32 Count = 0;
	Data << Count;
	if (Count != Joints) { return false; }
	Data.Serialize(Bind,sizeof Bind);
	for (FClip* Clip : { &Idle, &Walk, &Run })
	{
		int32 Frames = 0;
		Data << Frames;
		if (Frames < 2 || Frames > 256 || Data.TotalSize()-Data.Tell() < Frames*Joints*28) { return false; }
		Clip->Keys.SetNum(Frames);
		for (FPose& Key : Clip->Keys)
		{
			for (FTransform3f& Joint : Key.Bone)
			{
				float T[7];
				Data.Serialize(T,sizeof T);
				const FQuat4f Q(T[3],T[4],T[5],T[6]);
				if (!Q.IsNormalized()) { return false; }
				Joint = FTransform3f(Q,FVector3f(T[0],T[1],T[2]));
			}
		}
	}
	static_assert(sizeof(FVertex) == 56);
	for (int32 I=0; I<3; ++I)
	{
		int32 Vertices = 0, Indices = 0;
		Data << Vertices << Indices;
		if (Vertices < 3 || Vertices > 100000 || Indices < 3 || Indices > 600000 || Indices%3 ||
			Data.TotalSize()-Data.Tell() < Vertices*56 + Indices*4) { return false; }
		FSection& Part = Sections[I];
		Part.Rest.SetNumUninitialized(Vertices);
		Data.Serialize(Part.Rest.GetData(),Vertices*sizeof(FVertex));
		if (bGloves && I > 0) { FitGlove(Part,I == 1 ? 15 : 19); }
		TArray<int32> Triangles;
		Triangles.SetNumUninitialized(Indices);
		Data.Serialize(Triangles.GetData(),Indices*sizeof(int32));
		for (int32 Index : Triangles)
		{
			if (!Part.Rest.IsValidIndex(Index)) { return false; }
		}
		TArray<FVector2D> UV;
		TArray<FColor> Colors;
		UV.Reserve(Vertices);
		Colors.Reserve(Vertices);
		Part.Positions.Reserve(Vertices);
		Part.Normals.Reserve(Vertices);
		Part.Tangents.Reserve(Vertices);
		for (const FVertex& V : Part.Rest)
		{
			for (uint8 Joint : V.Joint) { if (Joint >= Joints) { return false; } }
			Part.Positions.Emplace(V.Position);
			Part.Normals.Emplace(V.Normal);
			Part.Tangents.Emplace(FVector(V.Tangent),V.Flip != 0);
			UV.Emplace(V.UV);
			// The right lapel snap crosses two UV islands. Give both halves
			// the same aged brass finish in bind space, including the bevel.
			const float Snap = I == 0 ? 1.f-FMath::SmoothStep(.97f,1.36f,
				FVector3f::Distance(V.Position,FVector3f(10.35f,13.46f,148.6f))) : 0.f;
			Colors.Emplace(uint8(V.R*(1.f-.89f*Snap)),uint8(V.G*(1.f-.91f*Snap)),
				uint8(V.B*(1.f-.94f*Snap)),255);
		}
		Mesh.CreateMeshSection(I,Part.Positions,Triangles,Part.Normals,UV,Colors,Part.Tangents,false);
		Mesh.SetMaterial(I,Leather);
		if (I > 0)
		{
			// A second index buffer ends at the jacket cuff. The same vertices
			// and weights keep it welded to the shoulder during a close-up.
			const int32 Wrist = I == 1 ? 15 : 19;
			const FVector3f Along = (Bind[Wrist]-Bind[Wrist-1]).GetSafeNormal();
			int32 Keep = 0;
			for (int32 T=0; T<Triangles.Num(); T+=3)
			{
				const FVector3f Center = (Part.Rest[Triangles[T]].Position+Part.Rest[Triangles[T+1]].Position+
					Part.Rest[Triangles[T+2]].Position)/3.f;
				if ((Center-Bind[Wrist]).Dot(Along) > 1.5f) { continue; }
				for (int32 J=0; J<3; ++J) { Triangles[Keep++] = Triangles[T+J]; }
			}
			Triangles.SetNum(Keep,EAllowShrinking::No);
			Mesh.CreateMeshSection(I+2,Part.Positions,Triangles,Part.Normals,UV,Colors,Part.Tangents,false);
			Mesh.SetMaterial(I+2,Leather);
			Mesh.SetMeshSectionVisible(I+2,false);
		}
	}
	return !Data.IsError() && Data.AtEnd();
}

void FFellWalkerBody::FClip::Sample(float Phase, FPose& Out) const
{
	const float Frame = FMath::Frac(Phase)*Keys.Num();
	const int32 A = FMath::FloorToInt(Frame), B = (A+1)%Keys.Num();
	for (int32 I=0; I<Joints; ++I)
	{
		Out.Bone[I].Blend(Keys[A].Bone[I],Keys[B].Bone[I],Frame-A);
	}
}

void FFellWalkerBody::Animate(double Steps, double Gait)
{
	// Both source clips plant the right boot at three quarters of a cycle.
	// Use the same distance clock as the footstep sounds and camera bob.
	const float Phase = float(.75 + .5*Steps);
	FPose Standing, Walking, Running;
	Idle.Sample(Breathing,Standing);
	Walk.Sample(Phase,Walking);
	Run.Sample(Phase,Running);
	const float Speed = FMath::Clamp(float(Gait),0.f,1.f);
	const float Sprint = FMath::SmoothStep(1.f,1.85f,float(Gait));
	for (int32 I=0; I<Joints; ++I)
	{
		FTransform3f Moving;
		Moving.Blend(Walking.Bone[I],Running.Bone[I],Sprint);
		FTransform3f& Bone = Skinning.Bone[I];
		Bone.Blend(Standing.Bone[I],Moving,Speed);
		Bone.AddToTranslation(-Bone.TransformVectorNoScale(Bind[I]));
	}
}

void FFellWalkerBody::Place(int32 Joint, const FVector& Target, const FQuat& Rotation, const FVector& Scale)
{
	FTransform3f& Bone = Skinning.Bone[Joint];
	Bone = FTransform3f(FQuat4f(Rotation),FVector3f(Target),FVector3f(Scale));
	Bone.AddToTranslation(-Bone.TransformVector(Bind[Joint]));
}

void FFellWalkerBody::Link(int32 Joint, const FVector& From, const FVector& To)
{
	const FVector Rest(Bind[Joint+1]-Bind[Joint]);
	const FQuat Bend = FQuat::FindBetweenVectors(Rest,To-From);
	Place(Joint,From,Bend);
}

void FFellWalkerBody::AimArm(int32 Shoulder, FVector Wrist)
{
	const int32 Elbow = Shoulder+1;
	const FVector Collar(Skinning.Bone[Shoulder-1].TransformPosition(Bind[Shoulder-1]));
	FVector Start(Skinning.Bone[Shoulder].TransformPosition(Bind[Shoulder]));
	const double Upper = (Bind[Elbow]-Bind[Shoulder]).Size();
	const double Lower = (Bind[Elbow+1]-Bind[Elbow]).Size();
	const FVector Reach = Wrist-Start;
	const FVector Axis = Reach.GetSafeNormal();
	// The shoulder follows a long reach towards the key or cube. Turning
	// the clavicle first keeps the top of the jacket closed at the seam.
	Start += Axis*FMath::Max(0.,Reach.Size()-(Upper+Lower-1.3));
	const double Span = FMath::Max(1.,FVector::Dist(Start,Wrist));
	const double Along = (Upper*Upper-Lower*Lower+Span*Span)/(2.*Span);
	const double Side = Shoulder == 13 ? -1. : 1.;
	const FVector Pole = FVector::VectorPlaneProject(FVector(-.65,.62*Side,-1.),Axis).GetSafeNormal();
	const FVector Hinge = Start+Axis*Along+Pole*FMath::Sqrt(FMath::Max(0.,Upper*Upper-Along*Along));
	Link(Shoulder-1,Collar,Start);
	Link(Shoulder,Start,Hinge);
	Link(Elbow,Hinge,Wrist);
	Place(Elbow+1,Wrist,FQuat(Skinning.Bone[Elbow].GetRotation()));
}

void FFellWalkerBody::ReachKey(const FTransform& Chassis, const FVector& Wrist, const FVector& ToElbow, double Weight)
{
	// At the ignition the fingers are constrained to the key. Solve back
	// from that grip, letting the shoulder drop instead of kinking the wrist.
	const FTransform Hand = KeyHand->GetComponentTransform().GetRelativeTransform(Chassis);
	const FVector Collar(Skinning.Bone[16].TransformPosition(Bind[16]));
	const FVector Shoulder(Skinning.Bone[17].TransformPosition(Bind[17]));
	const FVector Elbow(Skinning.Bone[18].TransformPosition(Bind[18]));
	const double Upper = (Bind[18]-Bind[17]).Size();
	const double Lower = (Bind[19]-Bind[18]).Size();
	const FVector Palm = (Wrist-Hand.GetLocation()).GetSafeNormal();
	const FVector Guide = FMath::Lerp(ToElbow,Palm,.26).GetSafeNormal();
	const FVector Back = FMath::Lerp((Elbow-Wrist).GetSafeNormal(),Guide,Weight).GetSafeNormal();
	const FVector Hinge = Wrist+Back*Lower;
	const FVector SocketPoint = Hinge+(Shoulder-Hinge).GetSafeNormal()*Upper;
	Link(16,Collar,SocketPoint);
	Link(17,SocketPoint,Hinge);

	// Rotate the leather with the palm about the forearm, never about
	// the elbow pole. Only the distal end follows the full key turn.
	const FVector Across = Hand.GetRotation().GetAxisY();
	const double Roll = FMath::Atan2(Across.Z,Across.Y)*Weight;
	const FQuat Bend = FQuat::FindBetweenVectors(FVector(Bind[19]-Bind[18]),-Back);
	Place(18,Hinge,FQuat(-Back,Roll*.48)*Bend);
	Place(19,Wrist,FQuat(-Back,Roll)*Bend);
}

void FFellWalkerBody::Dress(bool Left, bool Right)
{
	for (int32 I=1; I<=2; ++I)
	{
		const bool Sleeve = I == 1 ? Left : Right;
		if (Body->IsMeshSectionVisible(I) == Sleeve)
		{
			Body->SetMeshSectionVisible(I,!Sleeve);
			Body->SetMeshSectionVisible(I+2,Sleeve);
		}
		Skin(*Body.Get(),I,Sleeve);
	}
}

void FFellWalkerBody::Drive(const FTransform& Chassis, float Frame)
{
	if (!Body.IsValid() || !Cuffs[0].IsValid() || !Cuffs[1].IsValid()) { return; }
	if (Frame > 2.24f)
	{
		Body->SetVisibility(false);
		return;
	}
	Body->SetWorldTransform(Chassis);
	FVector Wrist[2];
	FVector ToElbow;
	for (int32 I=0; I<2; ++I)
	{
		const FTransform Grip = Cuffs[I]->GetComponentTransform().GetRelativeTransform(Chassis);
		Wrist[I] = Grip.TransformPosition(FVector(1.1,0.,0.));
		if (I == 1) { ToElbow = Grip.GetRotation().GetAxisX(); }
	}
	if (bSeated && Frame <= 0.f && Wrist[0].Equals(LastWrist[0],.07) && Wrist[1].Equals(LastWrist[1],.07)) { return; }
	// Local coordinates of the front cushion, steering column and pedals
	// in Saloon.blend. Keep the upper back below the authored camera.
	const double Lean = FMath::SmoothStep(.24f,.86f,Frame)*(1.-FMath::SmoothStep(1.43f,1.82f,Frame));
	const FVector Hip(-29.,-36.,64.);
	const FQuat Torso = FRotator(-11.*Lean,-12.*Lean,8.*Lean).Quaternion();
	const FVector Scale(1.,1.,.84);
	const FTransform Seat(Torso,Hip,Scale);
	for (int32 I=0; I<Joints; ++I)
	{
		Place(I,Seat.TransformPosition(FVector(Bind[I]-Bind[0])),Torso,Scale);
	}
	for (int32 I=0; I<2; ++I)
	{
		const double Side = I == 0 ? -1. : 1.;
		const int32 Leg = 4+4*I;
		const FVector SeatJoint(-29.,-36.+Side*10.,57.);
		const FVector Knee(4.5,-36.+Side*12.,60.);
		const FVector Ankle(I ? 34.5 : 32.,-36.+Side*13.,I ? 42.6 : 41.4);
		const FQuat Boot = FRotator(I ? 10. : 3.,Side*3.,0.).Quaternion();
		Link(Leg,SeatJoint,Knee);
		Link(Leg+1,Knee,Ankle);
		Place(Leg+2,Ankle,Boot);
		Skinning.Bone[Leg+3] = Skinning.Bone[Leg+2];
		AimArm(13+4*I,Wrist[I]);
		LastWrist[I] = Wrist[I];
	}
	const double Reach = FMath::SmoothStep(.39f,.80f,Frame)*(1.-FMath::SmoothStep(1.48f,1.82f,Frame));
	if (Reach > 0. && KeyHand.IsValid()) { ReachKey(Chassis,Wrist[1],ToElbow,Reach); }
	Skin(*Body.Get(),0);
	bSeated = true;
	Dress(true,true);
	Body->SetVisibility(true);
}

void FFellWalkerBody::FitSleeves()
{
	if (!Body.IsValid() || !bDrawing) { return; }
	// Hand sockets in the authored group frames. A right palm holding the
	// barrel has a different axis from the left palm receiving the cube.
	if (TorchGrip.IsValid())
	{
		const FVector Grip = bFitted ? FVector(-.85,2.,-9.4) : FVector(.6,2.8,-9.6);
		const FVector World = TorchGrip->GetComponentTransform().TransformPosition(Grip);
		AimArm(17,BodyFrame.InverseTransformPosition(World));
	}
	if (bTaking && CubeGrip.IsValid())
	{
		const FVector Grip = bFitted ? FVector(-9.2,-.6,-7.) : FVector(-11.,-1.2,-7.3);
		const FVector World = CubeGrip->GetComponentTransform().TransformPosition(Grip);
		AimArm(13,BodyFrame.InverseTransformPosition(World));
	}
	Skin(*Body.Get(),0);
	Dress(bTaking,true);
	Body->SetWorldTransform(BodyFrame);
	Body->SetVisibility(true);
}

float FFellWalkerBody::Skin(UProceduralMeshComponent& Mesh, int32 Section, bool Sleeve)
{
	FSection& Part = Sections[Section];
	float Sole = MAX_flt;
	const bool FitCuff = bSeated && bFitted && Sleeve;
	FVector3f Wrist, Forward;
	if (FitCuff)
	{
		const int32 Joint = Section == 1 ? 15 : 19;
		Wrist = Skinning.Bone[Joint].TransformPosition(Bind[Joint]);
		Forward = (Wrist-Skinning.Bone[Joint-1].TransformPosition(Bind[Joint-1])).GetSafeNormal();
	}
	for (int32 I=0; I<Part.Rest.Num(); ++I)
	{
		const FVertex& V = Part.Rest[I];
		FVector3f Point(0), Normal(0), Tangent(0);
		for (int32 J=0; J<4 && V.Weight[J]; ++J)
		{
			const FTransform3f& Bone = Skinning.Bone[V.Joint[J]];
			const float W = float(V.Weight[J])/255.f;
			Point += Bone.TransformPosition(V.Position)*W;
			Normal += Bone.TransformVectorNoScale(V.Normal)*W;
			Tangent += Bone.TransformVectorNoScale(V.Tangent)*W;
		}
		if (FitCuff) { FFellDriverHands::TaperCuff(Point,Normal,Wrist,Forward); }
		Part.Positions[I] = FVector(Point);
		Part.Normals[I] = FVector(Normal.GetSafeNormal());
		Part.Tangents[I].TangentX = FVector(Tangent.GetSafeNormal());
		Sole = FMath::Min(Sole,Point.Z);
	}
	Mesh.UpdateMeshSection(Section+(Sleeve ? 2 : 0),Part.Positions,Part.Normals,{},{},Part.Tangents);
	return Sole;
}

void FFellWalkerBody::StepInPlace(const FTransform& Frame, int32 Landed)
{
	// Solve around the capsule under the eyes. The chest sits 13 cm
	// behind that pivot, so rotating just the boot itself would skid.
	const FVector Pivot(13.,0.,0.);
	const double Sway = (Turn.Boots[1].Lift-Turn.Boots[0].Lift)*.37;
	Skinning.Bone[0].AddToTranslation(FVector3f(0.f,float(Sway),float(-.38*FMath::Abs(Sway))));
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(TravelerTurn),false,&Knight);
	for (int32 I=0; I<2; ++I)
	{
		const auto& Step = Turn.Boots[I];
		const int32 Leg = I ? 4 : 8;
		const FVector Rest(Bind[Leg+2]);
		const double Relative = FMath::FindDeltaAngleDegrees(Frame.Rotator().Yaw,Step.Bearing);
		const FQuat Yaw = FRotator(0.,Relative,0.).Quaternion();
		const FVector Flat = Pivot + Yaw.RotateVector(FVector(Rest.X+4.,Rest.Y,0.)-Pivot);
		const FVector Point = Frame.TransformPosition(Flat);
		FVector Surface = Flat, Up = FVector::UpVector;
		FHitResult Hit;
		if (Knight.GetWorld()->LineTraceSingleByChannel(Hit,Point+FVector(0.,0.,29.),
			Point-FVector(0.,0.,43.),ECC_Pawn,Query) && Knight.GetCharacterMovement()->IsWalkable(Hit))
		{
			Surface.Z = Hit.ImpactPoint.Z - Frame.GetLocation().Z;
			Up = Frame.InverseTransformVectorNoScale(Hit.ImpactNormal);
		}
		const FQuat Boot = FQuat::FindBetweenNormals(FVector::UpVector,Up)*FRotator(Step.Pitch,Relative,0.).Quaternion();
		const FVector Ankle = Surface+Up*Rest.Z+FVector(0.,0.,Step.Lift);
		Place(Leg+2,Ankle,Boot);
		Skinning.Bone[Leg+3] = Skinning.Bone[Leg+2];
		FVector Hip(Skinning.Bone[Leg].TransformPosition(Bind[Leg]));
		Hip.Y += Sway;
		const double Thigh = (Bind[Leg+1]-Bind[Leg]).Size();
		const double Shin = (Bind[Leg+2]-Bind[Leg+1]).Size();
		const double Height = FMath::Sqrt(FMath::Max(0.,FMath::Square(Thigh+Shin-.4)-FVector::DistSquared2D(Hip,Ankle)));
		Hip.Z = FMath::Min(Hip.Z,Ankle.Z+Height);
		const FVector Axis = (Ankle-Hip).GetSafeNormal();
		const double Span = FMath::Max(1.,FVector::Distance(Ankle,Hip));
		const double Along = (Thigh*Thigh-Shin*Shin+Span*Span)/(2.*Span);
		const FVector Bend = FRotator(0.,Relative*.57,0.).RotateVector(FVector(1.,I ? -.15 : .15,0.));
		const FVector Knee = Hip + Axis*Along + FVector::VectorPlaneProject(Bend,Axis).GetSafeNormal()
			*FMath::Sqrt(FMath::Max(0.,Thigh*Thigh-Along*Along));
		Link(Leg,Hip,Knee);
		Link(Leg+1,Knee,Ankle);
		if (I == Landed)
		{
			if (auto* Audio = Knight.FindComponentByClass<UFellSoundscape>())
			{
				Audio->Footfall(.16f,Frame.TransformPosition(Surface));
			}
		}
	}
}

void FFellWalkerBody::Tick(float Dt, double Steps, double Gait, bool HasTorch, bool HasCube)
{
	bSeated = false;
	const FRotator View = Knight.GetControlRotation().GetNormalized();
	const auto* Movement = Knight.GetCharacterMovement();
	const bool Standing = Movement->IsMovingOnGround() && Gait < .04 && Knight.GetVelocity().SizeSquared2D() < 1.;
	const int32 Landed = Turn.Update(Dt,View.Yaw,Standing);
	const double Hips = FRotator::NormalizeAxis(Turn.Boots[0].Yaw +
		.5*FMath::FindDeltaAngleDegrees(Turn.Boots[0].Yaw,Turn.Boots[1].Yaw));
	const FQuat Facing = FRotator(0.,View.Yaw+Hips*.6,0.).Quaternion();
	FVector Feet = Knight.GetActorLocation() - Facing.GetAxisX()*13.;
	Feet.Z -= Knight.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	if (Movement->IsMovingOnGround()) { Feet.Z -= Movement->CurrentFloor.FloorDist; }
	BodyFrame = FTransform(Facing,Feet);
	bDrawing = HasTorch;
	bTaking = HasCube;
	Breathing = FMath::Frac(Breathing+Dt*.25f);
	if (auto* Mesh = Body.Get())
	{
		Animate(Steps,Gait);
		if (Standing) { StepInPlace(BodyFrame,Landed); }
		// The flashlight and reaching hand receive their final transforms
		// later this frame. Skin once, after those two wrists have moved.
		if (!HasTorch)
		{
			const bool Visible = View.Pitch < (Gait > 1. ? 8. : -5.) || FMath::Abs(Hips) > 50.;
			Mesh->SetVisibility(Visible);
			if (Visible)
			{
				const float Sole = Skin(*Mesh,0);
				if (!Standing) { BodyFrame.AddToTranslation(FVector(0.,0.,-FMath::Min(3.f,Sole))); }
				Dress(false,false);
				Mesh->SetWorldTransform(BodyFrame);
			}
		}
	}
	const FTransform Belt(FRotator(-70.,10.,7.),FVector(17.,19.,96.));
	const FTransform Hip = Body.IsValid() ? FTransform(Skinning.Bone[0]) : FTransform::Identity;
	Socket = Belt * Hip * BodyFrame;
	if (auto* Torch = Lamp.Get())
	{
		Torch->SetVisibility(!HasTorch);
		if (!HasTorch) { Torch->SetWorldTransform(Socket); }
	}
}
