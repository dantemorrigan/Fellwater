#include "FellWalkerBody.h"

#include "FellSedan.h"
#include "Fellwater.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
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
	if (!Load(*Mesh,Car.Find(TEXT("SkinFlashlight")) != nullptr))
	{
		UE_LOG(LogTemp,Error,TEXT("Blackwater: unable to load the traveler rig or material"));
		Mesh->DestroyComponent();
		return;
	}
	Mesh->RegisterComponent();
	Body = Mesh;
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
			Colors.Emplace(V.R,V.G,V.B,255);
		}
		Mesh.CreateMeshSection(I,Part.Positions,Triangles,Part.Normals,UV,Colors,Part.Tangents,false);
		Mesh.SetMaterial(I,Leather);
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

float FFellWalkerBody::Skin(UProceduralMeshComponent& Mesh, int32 Section)
{
	FSection& Part = Sections[Section];
	float Sole = MAX_flt;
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
		Sole = FMath::Min(Sole,Point.Z);
	}
	Mesh.UpdateMeshSection(Section,Part.Positions,Part.Normals,{},{},Part.Tangents);
	return Sole;
}

void FFellWalkerBody::Tick(float Dt, double Steps, double Gait, bool HasTorch, bool HasCube)
{
	const FRotator View = Knight.GetControlRotation().GetNormalized();
	const FQuat Facing = FRotator(0.,View.Yaw,0.).Quaternion();
	FVector Feet = Knight.GetActorLocation() - Facing.GetAxisX()*13.;
	Feet.Z -= Knight.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const auto* Movement = Knight.GetCharacterMovement();
	if (Movement->IsMovingOnGround()) { Feet.Z -= Movement->CurrentFloor.FloorDist; }
	Breathing = FMath::Frac(Breathing+Dt*.25f);
	FTransform Hip = FTransform::Identity;
	if (auto* Mesh = Body.Get())
	{
		Animate(Steps,Gait);
		Hip = FTransform(Skinning.Bone[0]);
		// No first-person vertices reach the frustum while looking ahead at
		// walking speed. Keep only the hip socket live outside that view.
		const bool Visible = View.Pitch < (Gait > 1. ? 8. : -5.);
		Mesh->SetVisibility(Visible);
		if (Visible)
		{
			// Remove the source rig's small floor offset while retaining
			// the airborne part of the sprint.
			Feet.Z -= FMath::Min(3.f,Skin(*Mesh,0));
			if (Mesh->IsMeshSectionVisible(1) == HasCube) { Mesh->SetMeshSectionVisible(1,!HasCube); }
			if (Mesh->IsMeshSectionVisible(2) == HasTorch) { Mesh->SetMeshSectionVisible(2,!HasTorch); }
			if (!HasCube) { Skin(*Mesh,1); }
			if (!HasTorch) { Skin(*Mesh,2); }
			Mesh->SetWorldLocationAndRotation(Feet,Facing);
		}
	}
	const FTransform Belt(FRotator(-70.,10.,7.),FVector(17.,19.,96.));
	Socket = Belt * Hip * FTransform(Facing,Feet);
	if (auto* Torch = Lamp.Get())
	{
		Torch->SetVisibility(!HasTorch);
		if (!HasTorch) { Torch->SetWorldTransform(Socket); }
	}
}
