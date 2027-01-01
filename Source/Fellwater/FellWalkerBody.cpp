#include "FellWalkerBody.h"

#include "FellDriverHands.h"
#include "FellJump.h"
#include "FellHarness.h"
#include "FellSedan.h"
#include "FellSoundscape.h"
#include "Fellwater.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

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
	if (!Load(*Mesh))
	{
		UE_LOG(LogTemp,Error,TEXT("Blackwater: unable to load the traveler rig or material"));
		Mesh->DestroyComponent();
		return;
	}
	Mesh->RegisterComponent();
	Body = Mesh;
	Cuffs[0] = Car.Find(TEXT("L_Coat"));
	Cuffs[1] = Car.Find(TEXT("R_Coat"));
	Hands[0] = Car.Find(TEXT("L_Skin"));
	Hands[1] = Car.Find(TEXT("R_Skin"));
	TorchGrip = Car.Find(TEXT("Flashlight"));
	CubeGrip = Car.Find(TEXT("Reach"));
	// Keep the authored transforms for steering, ignition and prop tracking.
	for (const TCHAR* Name : {TEXT("L_Coat"), TEXT("R_Coat"), TEXT("L_Shoulder"), TEXT("R_Shoulder"),
		TEXT("KneeLeft"), TEXT("KneeRight"), TEXT("Flashlight"), TEXT("Reach")})
	{
		if (auto* Old = Car.Find(Name)) { Old->SetMeshSectionVisible(0,false); }
	}
	UE_LOG(LogTemp,Display,TEXT("Blackwater: traveler loaded, idle=%d walk=%d run=%d belt=%d"),
		Idle.Keys.Num(),Walk.Keys.Num(),Run.Keys.Num(),Lamp.IsValid());
}

void FFellWalkerBody::FitSleeve(FSection& Part, TArray<int32>& Triangles, int32 Wrist)
{
	// Cut and gather in bind space. A bent elbow can bring unrelated
	// upper sleeve vertices past the wrist plane in the animated pose.
	const FVector3f Along = (Bind[Wrist]-Bind[Wrist-1]).GetSafeNormal();
	TArray<int32> Remap;
	Remap.Init(INDEX_NONE,Part.Rest.Num());
	TArray<FVertex> Sleeve;
	Sleeve.Reserve(Part.Rest.Num());
	int32 Keep = 0;
	for (int32 T=0; T<Triangles.Num(); T+=3)
	{
		const FVector3f Center = (Part.Rest[Triangles[T]].Position+Part.Rest[Triangles[T+1]].Position+
			Part.Rest[Triangles[T+2]].Position)/3.f;
		if ((Center-Bind[Wrist]).Dot(Along) > 1.5f) { continue; }
		for (int32 J=0; J<3; ++J)
		{
			const int32 Source = Triangles[T+J];
			int32& Target = Remap[Source];
			if (Target == INDEX_NONE)
			{
				Target = Sleeve.Add(Part.Rest[Source]);
				FVertex& V = Sleeve[Target];
				FFellDriverHands::TaperCuff(V.Position,V.Normal,Bind[Wrist],Along);
				V.Normal.Normalize();
				V.Tangent = FVector3f::VectorPlaneProject(V.Tangent,V.Normal).GetSafeNormal();
			}
			Triangles[Keep++] = Target;
		}
	}
	Triangles.SetNum(Keep,EAllowShrinking::No);
	Part.Rest = MoveTemp(Sleeve);
}

bool FFellWalkerBody::Load(UProceduralMeshComponent& Mesh)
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
		TArray<int32> Triangles;
		Triangles.SetNumUninitialized(Indices);
		Data.Serialize(Triangles.GetData(),Indices*sizeof(int32));
		for (int32 Index : Triangles)
		{
			if (!Part.Rest.IsValidIndex(Index)) { return false; }
		}
		if (I == 0)
		{
			// Pick the right hem by bind position, independent of export vertex order.
			const FVector3f Seam(9.391f,18.459f,100.178f);
			float Best = 2.f;
			for (int32 N=0; N<Vertices; ++N)
			{
				const float Gap = FVector3f::DistSquared(Part.Rest[N].Position,Seam);
				if (Gap < Best) { Best = Gap; LampAnchor = N; }
			}
		}
		else
		{
			FitSleeve(Part,Triangles,I == 1 ? 15 : 19);
			Vertices = Part.Rest.Num();
			if (Vertices < 3) { return false; }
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
			// M_Traveler also shades the driver's separate hands. Reserve
			// alpha 255 for those meshes and the clothing below the hem.
			const float Jacket = I == 0 ? FMath::SmoothStep(98.f,103.f,V.Position.Z)*(1.f-Snap) : 1.f;
			Colors.Emplace(uint8(V.R*(1.f-.89f*Snap)),uint8(V.G*(1.f-.91f*Snap)),
				uint8(V.B*(1.f-.94f*Snap)),uint8(255.f*(1.f-Jacket)));
		}
		Mesh.CreateMeshSection(I,Part.Positions,Triangles,Part.Normals,UV,Colors,Part.Tangents,false);
		Mesh.SetMaterial(I,Leather);
	}
	return !Data.IsError() && Data.AtEnd();
}

void FFellWalkerBody::FClip::Sample(float Phase, FPose& Out, int32 First, int32 End) const
{
	const float Frame = FMath::Frac(Phase)*Keys.Num();
	const int32 A = FMath::FloorToInt(Frame), B = (A+1)%Keys.Num();
	for (int32 I=First; I<End; ++I)
	{
		Out.Bone[I].Blend(Keys[A].Bone[I],Keys[B].Bone[I],Frame-A);
	}
}

double FFellWalkerBody::StepLength(double Walk, double Run, double Lateral)
{
	return FFellHarness::StepLength(Walk,Run,Lateral) * FMath::Max(.35,Walk);
}

// Match ground speed at both ends of the support stroke. Ease through
// the reversal over four cm of travel, then bring the boot across.
static double SideStroke(double Time, double Contact, double Length)
{
	if (Time <= Contact) { return .5*Contact - Time; }
	const double Turn = 4./Length;
	const double Edge = FMath::Min3(Time-Contact, 2.-Time, Turn);
	const double Reach = .5*Contact + Edge*(1. - .5*Edge/Turn);
	return Reach * (2.*FMath::SmoothStep(Contact+Turn, 2.-Turn, Time) - 1.);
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
	// A forward sprint folds the heel up behind the thigh. Mirroring that
	// height on a backstep would lift the knee through the jacket.
	const float Sprint = FMath::SmoothStep(1.f,1.85f,float(Gait))
		* FMath::SmoothStep(-.45f,.76f,float(StrideAxis.X));

	// Retain the torso clock. Only the ankle and toe tracks need to reach
	// their contact keys sooner on a side step or a fast backpedal.
	const double Pace = FMath::Clamp((Gait-1.)/.85, 0., 1.);
	const double Lateral = SideFraction*SideFraction;
	const double Shuffle = FMath::SmoothStep(.16,.86,SideFraction);
	const double Length = StepLength(Speed, Pace, Lateral);
	// A forward leg can extend well beyond the toe. In a shuffle the
	// trailing boot needs to clear its partner without splitting the hips.
	const double Contact = FMath::Min(FFellHarness::Support(Pace,Lateral),
		(18. + 2.*Pace) / FMath::Max(1.,Length*SideFraction));
	const double HalfWidth = FMath::Max(13., 8. + 2.*Shuffle + .5*Length*Contact*SideFraction);
	for (int32 I=0; I<2; ++I)
	{
		const double Time = FMath::Fmod(Steps+I, 2.);
		const double Swing = FMath::Max(0., (Time-Contact)/(2.-Contact));
		const auto Key = [&](double Land, double Lift)
		{
			const double T = Land + (Lift-Land)*FMath::Min(1.,Time/Contact) + (2.+Land-Lift)*Swing;
			return float((I ? .25 : .75) + .5*T);
		};
		const int32 Ankle = I ? 6 : 10;
		Walk.Sample(Key(.13,1.),Walking,Ankle,Ankle+2);
		Run.Sample(Key(.15,.46),Running,Ankle,Ankle+2);

		const double Stroke = FMath::Lerp(Contact*FFellHarness::FootTravel(Time,Contact,Swing),
			SideStroke(Time,Contact,Length), Shuffle);
		Plants[I].Ball = FVector(11., I ? -HalfWidth : HalfWidth, 0.) + StrideAxis*(Length*Stroke);
		const double Lift = FMath::Lerp(10.+13.*Pace, 5.+5.*Pace, Shuffle);
		Plants[I].Clearance = Lift*Speed*FMath::Square(FMath::Sin(UE_DOUBLE_PI*Swing));
	}
	for (int32 I=0; I<Joints; ++I)
	{
		FTransform3f Moving;
		Moving.Blend(Walking.Bone[I],Running.Bone[I],Sprint);
		FTransform3f& Bone = Skinning.Bone[I];
		// Keep the pelvis and both hip sockets together in a low stance.
		// A full forward heel roll here forces the knee straight at the edge.
		const bool Pelvis = I == 0 || I == 4 || I == 8;
		const bool Boot = I == 6 || I == 7 || I == 10 || I == 11;
		const float Weight = Pelvis || Boot ? Speed * float(1. - .91*Shuffle) : Speed;
		Bone.Blend(Standing.Bone[I],Moving,Weight);
		if (Pelvis) { Bone.AddToTranslation(FVector3f(0.f,0.f,-float((4.6+1.6*Pace)*Speed*Shuffle))); }
		Bone.AddToTranslation(-Bone.TransformVectorNoScale(Bind[I]));
	}
	// Use the harness's counter-swing with the shorter jacket sleeves.
	// Reserve the two object grips for the flashlight and the cube.
	const double Pump = FFellHarness::RunBlend(Gait);
	if (Pump <= 0.) { return; }
	for (int32 I=0; I<2; ++I)
	{
		if (I ? bDrawing : bTaking) { continue; }
		const int32 Shoulder = 13+4*I;
		const double Side = I ? 1. : -1.;
		const double Beat = Steps*UE_DOUBLE_PI;
		const double Drive = -Side * FFellHarness::ArmDrive(StrideAxis,Beat);
		const double Bend = 81. - 10.*Side*FFellHarness::ArmDrive(StrideAxis,Beat-.42);
		const double Swing = -107. + 21.*Drive;
		const FVector Start(Skinning.Bone[Shoulder].TransformPosition(Bind[Shoulder]));
		const FVector Wrist(Skinning.Bone[Shoulder+2].TransformPosition(Bind[Shoulder+2]));
		const double Upper = (Bind[Shoulder+1]-Bind[Shoulder]).Size();
		const double Lower = (Bind[Shoulder+2]-Bind[Shoulder+1]).Size();
		const FVector Hinge = Start + FVector(0.,Side*8.,0.)
			+ FRotator(Swing,0.,0.).Vector()*FMath::Sqrt(Upper*Upper-64.);
		const FVector Target = Hinge + FRotator(Swing+Bend,-Side*6.,0.).Vector()*Lower;
		AimArm(Shoulder,FMath::Lerp(Wrist,Target,Pump));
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

void FFellWalkerBody::AimArm(int32 Shoulder, FVector Wrist, double Flare)
{
	const int32 Elbow = Shoulder+1;
	const FVector Collar(Skinning.Bone[Shoulder-1].TransformPosition(Bind[Shoulder-1]));
	FVector Start(Skinning.Bone[Shoulder].TransformPosition(Bind[Shoulder]));
	const double Upper = (Bind[Elbow]-Bind[Shoulder]).Size();
	const double Lower = (Bind[Elbow+1]-Bind[Elbow]).Size();
	const FVector Reach = Wrist-Start;
	if (bTaking && !bSeated && Shoulder == 13)
	{
		// Protract the collarbone on its own radius. Reserve enough elbow
		// flexion to put the palm down without stretching the sleeve.
		const FVector ToGrip = Wrist-Collar;
		const FVector Direction = ToGrip.GetSafeNormal();
		const double Length = (Start-Collar).Size();
		const double Distance = FMath::Max(1.,ToGrip.Size());
		const double SpanLimit = Upper+Lower-5.;
		const double MinForward = (Distance*Distance+Length*Length-SpanLimit*SpanLimit)/(2.*Distance);
		const double Forward = FMath::Clamp(FMath::Max((Start-Collar).Dot(Direction),MinForward),-Length,Length);
		const FVector Side = FVector::VectorPlaneProject(Start-Collar,Direction).GetSafeNormal();
		Start = Collar + Direction*Forward + Side*FMath::Sqrt(FMath::Max(0.,Length*Length-Forward*Forward));
	}
	else
	{
		Start += Reach.GetSafeNormal()*FMath::Max(0.,Reach.Size()-(Upper+Lower-1.3));
	}
	const FVector Axis = (Wrist-Start).GetSafeNormal();
	const double Span = FMath::Max(1.,FVector::Dist(Start,Wrist));
	const double Along = (Upper*Upper-Lower*Lower+Span*Span)/(2.*Span);
	const double Side = Shoulder == 13 ? -1. : 1.;
	const FVector Pole = FVector::VectorPlaneProject(FVector(-.65,(.62+Flare)*Side,-1.+.32*Flare),Axis).GetSafeNormal();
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
	const FTransform Hand = Hands[1]->GetComponentTransform().GetRelativeTransform(Chassis);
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

void FFellWalkerBody::UpdateSleeves(bool Visible)
{
	Body->SetVisibility(Visible);
	if (Visible && !bSeated) { Body->SetWorldTransform(BodyFrame); }
	for (int32 Side=0; Side<2; ++Side)
	{
		if (Visible) { Skin(*Body.Get(),Side+1); }
		// In the car, the wheel and ignition tracks own both transforms.
		if (bSeated || !Hands[Side].IsValid()) { continue; }
		const bool Free = Visible && !(Side == 0 ? bTaking : bDrawing);
		Hands[Side]->SetVisibility(Free);
		if (!Free) { continue; }

		const int32 Joint = Side == 0 ? 15 : 19;
		const FVector Wrist(Skinning.Bone[Joint].TransformPosition(Bind[Joint]));
		const FVector Elbow(Skinning.Bone[Joint-1].TransformPosition(Bind[Joint-1]));
		const FVector Along = (Wrist-Elbow).GetSafeNormal();
		// Local X points down the fingers and Z towards the thumb. Swing
		// the whole frame with the forearm so the thumb stays continuous
		// when a running arm swings through horizontal.
		const FQuat Swing = FQuat::FindBetweenNormals(-FVector::UpVector,Along);
		const FVector Thumb = Swing.RotateVector(FVector::ForwardVector);
		const FTransform Hand(FRotationMatrix::MakeFromXZ(Along,Thumb).ToQuat(),Wrist);
		Hands[Side]->SetWorldTransform(Hand*BodyFrame);
	}
}

void FFellWalkerBody::Drive(const FTransform& Chassis, float Frame, const FVector& Contact)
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
	if (bSeated && Frame <= 0.f && Contact.Equals(LastPedal,.015) && Wrist[0].Equals(LastWrist[0],.07) && Wrist[1].Equals(LastWrist[1],.07)) { return; }
	LastPedal = Contact;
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
		// Measured toe cap and heel on the traveler's boots. The right toe
		// follows the actual moving tread. Both heels rest on the floor mat.
		const double Pitch = I ? 11.5 + 1.85*(Contact.Z-35.) : 1.;
		const FQuat Boot = FRotator(Pitch,-6.,0.).Quaternion();
		const FVector Toe = FVector(21.37,20.6,2.1) - FVector(Bind[10]);
		const FVector Ankle = I ? Contact - Boot.RotateVector(Toe) : FVector(24.,-47.,42.3);
		const double Upper = (Bind[Leg+1]-Bind[Leg]).Size();
		const double Lower = (Bind[Leg+2]-Bind[Leg+1]).Size();
		const FVector Axis = (Ankle-SeatJoint).GetSafeNormal();
		const double Span = FVector::Distance(Ankle,SeatJoint);
		const double Along = (Upper*Upper-Lower*Lower+Span*Span)/(2.*Span);
		const FVector Pole = FVector::VectorPlaneProject(FVector(0.,Side*.09,1.),Axis).GetSafeNormal();
		const FVector Knee = SeatJoint + Axis*Along + Pole*FMath::Sqrt(FMath::Max(0.,Upper*Upper-Along*Along));
		Link(Leg,SeatJoint,Knee);
		Link(Leg+1,Knee,Ankle);
		Place(Leg+2,Ankle,Boot);
		Skinning.Bone[Leg+3] = Skinning.Bone[Leg+2];
		AimArm(13+4*I,Wrist[I]);
		LastWrist[I] = Wrist[I];
	}
	const double Reach = FMath::SmoothStep(.39f,.80f,Frame)*(1.-FMath::SmoothStep(1.48f,1.82f,Frame));
	if (Reach > 0. && Hands[1].IsValid()) { ReachKey(Chassis,Wrist[1],ToElbow,Reach); }
	Skin(*Body.Get(),0);
	bSeated = true;
	UpdateSleeves(true);
}

void FFellWalkerBody::FitSleeves(float Take)
{
	if (!Body.IsValid() || !bDrawing) { return; }
	// Hand sockets in the authored group frames. A right palm holding the
	// barrel has a different axis from the left palm receiving the cube.
	if (TorchGrip.IsValid())
	{
		const FVector Grip(-.85,2.,-9.4);
		const FVector World = TorchGrip->GetComponentTransform().TransformPosition(Grip);
		AimArm(17,BodyFrame.InverseTransformPosition(World));
	}
	if (bTaking && CubeGrip.IsValid())
	{
		const FVector Grip(-9.2,-.6,-7.);
		const FVector World = CubeGrip->GetComponentTransform().TransformPosition(Grip);
		// Swing the elbow clear of the ribs before pronating the wrist.
		// Fold it back in under the weight of the cube.
		const double Flare = .92*FMath::SmoothStep(.055f,.32f,Take)
			- .52*FMath::SmoothStep(.385f,.555f,Take) - .4*FMath::SmoothStep(.74f,1.12f,Take);
		AimArm(13,BodyFrame.InverseTransformPosition(World),Flare);
	}
	Skin(*Body.Get(),0);
	UpdateSleeves(true);
}

void FFellWalkerBody::Skin(UProceduralMeshComponent& Mesh, int32 Section)
{
	FSection& Part = Sections[Section];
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
		Part.Positions[I] = FVector(Point);
		Part.Normals[I] = FVector(Normal.GetSafeNormal());
		Part.Tangents[I].TangentX = FVector(Tangent.GetSafeNormal());
	}
	Mesh.UpdateMeshSection(Section,Part.Positions,Part.Normals,{},{},Part.Tangents);
}

void FFellWalkerBody::AdjustFooting(float Dt, double Steps, double Gait, bool Standing, int32 Landed)
{
	const double Blend = 1. - FMath::Exp(-22. * Dt);
	const bool Falling = Knight.GetCharacterMovement()->IsFalling();
	InAir = FMath::Lerp(InAir, Falling ? 1. : 0., Blend);
	const FVector Travel = BodyFrame.InverseTransformVectorNoScale(Knight.GetVelocity());
	if (Falling) { TakeoffStep = Steps; }
#if !UE_BUILD_SHIPPING
	static const bool Review = FParse::Param(FCommandLine::Get(),TEXT("NightTrailReview"));
	const bool Sample = Review && !Falling && FMath::Abs(Travel.Y) > 70. && FMath::Abs(Travel.X) < 35.;
#endif

	// Preserve the authored heel roll and toe bend. Adapt each boot to its
	// own patch of ground before skinning, including when carrying the torch.
	const FVector Pivot(13.,0.,0.);
	const double Sway = (Turn.Boots[1].Lift-Turn.Boots[0].Lift)*.37;
	Skinning.Bone[0].AddToTranslation(FVector3f(0.f,float(Sway),float(-.38*FMath::Abs(Sway))));
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(TravelerSole),false,&Knight);
	for (int32 I=0; I<2; ++I)
	{
		const auto& Step = Turn.Boots[I];
		const int32 Leg = I ? 4 : 8;
		const FVector Rest(Bind[Leg+2]);
		const FTransform3f& Shoe = Skinning.Bone[Leg+2];
		const FTransform3f Toe = Skinning.Bone[Leg+3].GetRelativeTransform(Shoe);
		const FVector Source(Shoe.TransformPosition(Bind[Leg+2]));
		const double Relative = Standing ? FMath::FindDeltaAngleDegrees(BodyFrame.Rotator().Yaw,Step.Bearing) : 0.;
		const FQuat Yaw = FRotator(0.,Relative,0.).Quaternion();
		const FVector Stance = Pivot + Yaw.RotateVector(FVector(Rest.X+4.,Rest.Y,0.)-Pivot);
		const FVector BallPoint(Shoe.TransformPosition(FVector3f(11.f,float(Rest.Y),0.f)));
		FVector Stride = Plants[I].Ball-(BallPoint-Source);
		const double Side = I ? -1. : 1.;
		Stride.Y = Side*FMath::Max(7.5,Side*Stride.Y);
		Stride.Z = 0.;
		const double Move = Standing ? 0. : FMath::SmoothStep(0.,.35,Gait);
		const FVector Flat = FMath::Lerp(Stance,Stride,Move);
		const FVector Point = BodyFrame.TransformPosition(Flat);
		FHitResult Hit;
		double FloorZ = 0.;
		FVector Up = FVector::UpVector;
		if (!Falling && Knight.GetWorld()->LineTraceSingleByChannel(Hit,Point+FVector(0.,0.,29.),
			Point-FVector(0.,0.,43.),ECC_Pawn,Query) && Knight.GetCharacterMovement()->IsWalkable(Hit))
		{
			FloorZ = FMath::Clamp(Hit.ImpactPoint.Z-Point.Z,-20.,24.);
			Up = BodyFrame.InverseTransformVectorNoScale(Hit.ImpactNormal);
		}
		GroundHeight[I] = FMath::Lerp(GroundHeight[I], FloorZ, Blend);
		GroundUp[I] = FMath::Lerp(GroundUp[I], Up, Blend).GetSafeNormal();
		const FVector Surface = Flat + FVector(0.,0.,GroundHeight[I]);
		// The inner edge of the toe rolls below the ball at push-off.
		// Sample the sole with the same ankle/toe weights as the boot mesh.
		const FVector3f Pad(16.55f,float(Rest.Y-3.5*Side),.48f);
		const float Tip = FMath::Lerp(Shoe.TransformPosition(Pad).Z,
			Skinning.Bone[Leg+3].TransformPosition(Pad).Z,.64f);
		const float Heel = Shoe.TransformPosition(FVector3f(-8.f,float(Rest.Y),0.f)).Z;
		const double Sole = FMath::Min3(double(Heel),BallPoint.Z,double(Tip));
		const double Contact = 1.-FMath::SmoothStep(4.,14.,Sole);
		const FQuat Slope = FQuat::FindBetweenNormals(FVector::UpVector,GroundUp[I]);
		const FQuat Roll = FQuat::Slerp(FQuat::Identity,Slope,Contact);
		FQuat Boot = Roll*FRotator(Step.Pitch,Relative,0.).Quaternion()*FQuat(Shoe.GetRotation());
		const double HeightAbove = Source.Z - Sole + .45 + Move*Plants[I].Clearance;
		FVector Ankle = Surface + Roll.RotateVector(FVector(0.,0.,HeightAbove)) + FVector(0.,0.,Step.Lift);
		if (InAir > .001)
		{
			const FFellJump Jump = FFellJump::Boot(I, TakeoffStep, Travel, Falling);
			Ankle = FMath::Lerp(Ankle, Rest + FVector(4.,0.,0.) + Jump.Offset, InAir);
			Boot = FQuat::Slerp(Boot, FRotator(Jump.Pitch,0.,0.).Quaternion(), InAir);
		}
		Place(Leg+2,Ankle,Boot);
		Skinning.Bone[Leg+3] = Toe*Skinning.Bone[Leg+2];
		FVector Hip(Skinning.Bone[Leg].TransformPosition(Bind[Leg]));
		Hip.Y += Sway;
		const double Thigh = (Bind[Leg+1]-Bind[Leg]).Size();
		const double Shin = (Bind[Leg+2]-Bind[Leg+1]).Size();
		const double Height = FMath::Sqrt(FMath::Max(0.,FMath::Square(Thigh+Shin-.4)-FVector::DistSquared2D(Hip,Ankle)));
#if !UE_BUILD_SHIPPING
		if (Sample)
		{
			SideSamples.Width = FMath::Max(SideSamples.Width,FMath::Abs(Ankle.Y));
			SideSamples.HipDrop = FMath::Max(SideSamples.HipDrop,Hip.Z-Ankle.Z-Height);
		}
#endif
		Hip.Z = FMath::Min(Hip.Z,Ankle.Z+Height);
		const FVector Axis = (Ankle-Hip).GetSafeNormal();
		const double Span = FMath::Max(1.,FVector::Distance(Ankle,Hip));
		const double Along = (Thigh*Thigh-Shin*Shin+Span*Span)/(2.*Span);
		const FVector Bend = FRotator(0.,Relative*.57,0.).RotateVector(FVector(1.,I ? -.15 : .15,0.));
		const FVector Knee = Hip + Axis*Along + FVector::VectorPlaneProject(Bend,Axis).GetSafeNormal()
			*FMath::Sqrt(FMath::Max(0.,Thigh*Thigh-Along*Along));
#if !UE_BUILD_SHIPPING
		if (Sample)
		{
			const double Delta = SideSamples.bContinuous ? FVector::Distance(Knee,SideSamples.LastKnee[I]) : 0.;
			if (Delta > SideSamples.KneeStep) { SideSamples.KneeStep = Delta; SideSamples.Interval = Dt; }
			SideSamples.LastKnee[I] = Knee;
		}
#endif
		Link(Leg,Hip,Knee);
		Link(Leg+1,Knee,Ankle);
		if (I == Landed)
		{
			if (auto* Audio = Knight.FindComponentByClass<UFellSoundscape>())
			{
				Audio->Footfall(.16f,BodyFrame.TransformPosition(Surface));
			}
		}
	}
#if !UE_BUILD_SHIPPING
	if (Review)
	{
		SideSamples.bContinuous = Sample;
		if (Sample) { ++(Travel.Y < 0. ? SideSamples.Left : SideSamples.Right); }
		else if (SideSamples.Left && SideSamples.Right)
		{
			UE_LOG(LogTemp,Display,TEXT("NightTrail sidestep frames L=%d R=%d max ankle offset=%.2f cm hip correction=%.2f cm peak knee step=%.2f cm over %.1f ms"),
				SideSamples.Left,SideSamples.Right,SideSamples.Width,SideSamples.HipDrop,
				SideSamples.KneeStep,SideSamples.Interval*1000.);
			SideSamples = {};
		}
	}
#endif
}

FVector FFellWalkerBody::BootContact(bool Left) const
{
	if (!Body.IsValid()) { return Knight.GetNavAgentLocation(); }
	const int32 Ankle = Left ? 6 : 10;
	const FVector3f Ball(11.f,Bind[Ankle].Y,0.f);
	return BodyFrame.TransformPosition(FVector(Skinning.Bone[Ankle].TransformPosition(Ball)));
}

void FFellWalkerBody::LeanForCube(float Weight)
{
	// Transfer weight over the left foot. AdjustFooting solves both knees
	// against their planted boots after the hips and shoulders have moved.
	const FVector Hips(Skinning.Bone[0].TransformPosition(Bind[0]));
	const FVector Shift = Weight*FVector(11.,-3.,-2.5);
	for (int32 Joint = 0; Joint < Joints; ++Joint)
	{
		if (Joint >= 4 && Joint < 12 && Joint != 4 && Joint != 8) { continue; }
		auto& Bone = Skinning.Bone[Joint];
		const double Twist = Joint == 1 ? .3 : Joint == 2 ? .7 : 1.;
		const bool Spine = (Joint >= 1 && Joint <= 3) || Joint >= 12;
		const FQuat Bend = Spine ? FRotator(-29.*Weight,0.,0.).Quaternion()
			* FRotator(0.,22.*Weight*Twist,0.).Quaternion() : FQuat::Identity;
		const FVector Point(Bone.TransformPosition(Bind[Joint]));
		Place(Joint,Hips+Shift+Bend.RotateVector(Point-Hips),Bend*FQuat(Bone.GetRotation()));
	}
}

FTransform FFellWalkerBody::BeltLampPose() const
{
	if (!Body.IsValid() || LampAnchor == INDEX_NONE)
	{
		return FTransform(FRotator(-70.,10.,7.),FVector(17.,19.,96.)) * BodyFrame;
	}
	// Skin just the clasp even when the player is looking away from the jacket.
	const FVertex& Hem = Sections[0].Rest[LampAnchor];
	FVector3f Point(0);
	for (int32 J=0; J<4 && Hem.Weight[J]; ++J)
	{
		Point += Skinning.Bone[Hem.Joint[J]].TransformPosition(Hem.Position)*(Hem.Weight[J]/255.f);
	}
	const FQuat Hip(Skinning.Bone[0].GetRotation());
	const FQuat Thigh(Skinning.Bone[8].GetRotation());
	const FQuat Belt = FQuat::Slerp(Hip, Thigh, .78);
	const FVector Center = FVector(Point) + Belt.RotateVector(FVector(2.70,1.43,-7.96));
	return FTransform(Belt*FRotator(-76.,6.,-40.).Quaternion(),Center) * BodyFrame;
}

void FFellWalkerBody::Tick(float Dt, double Steps, double Gait, bool HasTorch, bool HasCube, float Lean)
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
		const FVector Travel = Facing.UnrotateVector(Knight.GetVelocity());
		if (Travel.SizeSquared2D() > 25.)
		{
			const FVector Direction = Travel.GetSafeNormal2D();
			const double Blend = Gait < .08 ? 1. : 1.-FMath::Exp(-16.*Dt);
			StrideAxis = FMath::Lerp(StrideAxis,Direction,Blend);
			// Reversing from left to right is still a sidestep, even on
			// the frame where the signed direction crosses through zero.
			SideFraction = FMath::Lerp(SideFraction,FMath::Abs(Direction.Y),Blend);
		}
		Animate(Steps,Gait);
		if (HasCube && Lean > 0.f) { LeanForCube(Lean); }
		if (Movement->IsMovingOnGround() || Movement->IsFalling()) { AdjustFooting(Dt,Steps,Gait,Standing,Landed); }
		// The flashlight and reaching hand receive their final transforms
		// later this frame. Skin once, after those two wrists have moved.
		if (!HasTorch)
		{
			// A gait or pitch threshold here made an entire sleeve flash on
			// and off as the runner crossed the edge of the camera frustum.
			Skin(*Mesh,0);
			UpdateSleeves(true);
		}
	}
	Socket = BeltLampPose();
	if (auto* Torch = Lamp.Get())
	{
		Torch->SetVisibility(!HasTorch);
		if (!HasTorch) { Torch->SetWorldTransform(Socket); }
	}
}
