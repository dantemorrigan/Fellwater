#include "FellDriverHands.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

void FFellDriverHands::TaperCuff(FVector3f& Point, FVector3f& Normal, const FVector3f& Wrist, const FVector3f& Forward)
{
	// The jacket has a loose 6 cm opening. Gather the last 7 cm and turn
	// the cut edge under the glove, in the moving forearm's own frame.
	const FVector3f Offset = Point-Wrist;
	const float Along = Offset.Dot(Forward);
	if (Along <= -7.f) { return; }
	const FVector3f Radial = Offset-Forward*Along;
	const float Gather = FMath::SmoothStep(-7.f,-1.6f,Along);
	const float Hem = FMath::SmoothStep(-1.6f,.6f,Along);
	const float Width = 1.f-.26f*Gather-.60f*Hem;
	const float Length = Along-.8f*Gather+.55f*Hem-.9f*FMath::Max(0.f,Along-.4f);
	Point = Wrist+Radial*Width+Forward*Length;

	// Turn the highlight around the lip, preserving the original fold detail.
	const float Slope = .5f*Gather*(1.f-Gather)+7.2f*Hem*(1.f-Hem);
	Normal += Forward*(Slope*Normal.Dot(Radial.GetSafeNormal()));
}

bool FFellDriverHands::Read(const FString& Folder)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes,*(Folder/TEXT("Fingers.bin"))) || Bytes.Num() < 32 ||
		FMemory::Memcmp(Bytes.GetData(),"FNG2",4)) { return false; }
	FMemoryReader Reader(Bytes);
	Reader.Seek(4);
	int32 DriveFrames = 0;
	Reader << DriveFrames << Torch.Frames << Cube.Frames << Left.Count << Right.Count << Torch.Count << Cube.Count;
	if (DriveFrames < 2 || DriveFrames > 900) { return false; }
	// Two wrist-relative poses follow the ignition on each side.
	Left.Frames = Right.Frames = DriveFrames+2;
	int32 Count = 0;
	for (FHand* Hand : { &Left, &Right, &Torch, &Cube })
	{
		if (Hand->Count < 3 || Hand->Count > 20000 || Hand->Frames < 2 || Hand->Frames > 902) { return false; }
		Hand->Offset = Count;
		Count += Hand->Count*Hand->Frames;
	}
	static_assert(sizeof(FSample) == 24);
	if (int64(Count)*int64(sizeof(FSample)) != Bytes.Num()-32) { return false; }
	Samples.SetNumUninitialized(Count);
	Reader.Serialize(Samples.GetData(),Count*sizeof(FSample));

	auto* Base = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_Traveler.M_Traveler"));
	if (!Base) { return false; }
	auto* Housing = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_HandLamp.M_HandLamp"));
	if (!Housing) { return false; }
	Material = UMaterialInstanceDynamic::Create(Base,GetTransientPackage());
	Lamp = UMaterialInstanceDynamic::Create(Housing,GetTransientPackage());
	auto Map = [&](const TCHAR* File,const TCHAR* Pin,TextureCompressionSettings Type)
	{
		const bool IsLamp = FStringView(File).StartsWith(TEXT("Torch/"));
		auto* Tex = FImageUtils::ImportFileAsTexture2D(Folder/File);
		if (!Tex)
		{
			UE_LOG(LogTemp,Error,TEXT("Driver: missing or unreadable map %s"),File);
			return false;
		}
		if (Type != TC_Default)
		{
			Tex->SRGB = false;
			Tex->CompressionSettings = Type;
			Tex->UpdateResource();
		}
		if (!IsLamp) { UE_LOG(LogTemp,Display,TEXT("Highway: driver %s %dx%d"),Pin,Tex->GetSizeX(),Tex->GetSizeY()); }
		(IsLamp ? Lamp : Material)->SetTextureParameterValue(Pin,Tex);
		return true;
	};
	return Map(TEXT("armColor.png"),TEXT("BaseColor"),TC_Default) &&
		Map(TEXT("NormalDX.png"),TEXT("NormalMap"),TC_Normalmap) &&
		Map(TEXT("Surface.png"),TEXT("Surface"),TC_Masks) &&
		Map(TEXT("Torch/BaseColor.png"),TEXT("BaseColor"),TC_Default) &&
		Map(TEXT("Torch/Channels1.png"),TEXT("Metalness"),TC_Masks) &&
		Map(TEXT("Torch/Channels2.png"),TEXT("Roughness"),TC_Masks) &&
		Map(TEXT("Torch/Normal.png"),TEXT("NormalMap"),TC_Normalmap) &&
		Map(TEXT("Torch/Emissive.png"),TEXT("Lens"),TC_Default);
}

bool FFellDriverHands::Bind(UProceduralMeshComponent& Mesh,FName Name)
{
	const bool IsLamp = Name == TEXT("TorchHeld") || Name == TEXT("BeltLight");
	Mesh.SetMaterial(0,IsLamp ? Lamp.Get() : Material.Get());
	const auto& Points = Mesh.GetProcMeshSection(0)->ProcVertexBuffer;
	FHand Housing;
	FHand& Hand = IsLamp ? Housing : Name == TEXT("L_Skin") ? Left : Name == TEXT("R_Skin") ? Right :
		Name == TEXT("SkinFlashlight") ? Torch : Cube;
	if (IsLamp) { Hand.Count = Points.Num(); }
	if (Points.Num() != Hand.Count)
	{
		UE_LOG(LogTemp,Error,TEXT("Driver: %s has %d vertices, animation expects %d"),*Name.ToString(),Points.Num(),Hand.Count);
		return false;
	}
	Hand.Mesh = &Mesh;
	Hand.Vertices.Reserve(Hand.Count);
	Hand.Normals.Reserve(Hand.Count);
	for (const auto& Vertex : Points)
	{
		Hand.Vertices.Add(Vertex.Position);
		Hand.Normals.Add(Vertex.Normal);
	}
	Hand.Tangents.SetNum(Hand.Count);
	Shade(Hand);
	return true;
}

void FFellDriverHands::SetLamp(float Power)
{
	if (Lamp.IsValid()) { Lamp->SetScalarParameterValue(TEXT("Power"),Power); }
}

void FFellDriverHands::Shade(FHand& Hand)
{
	auto& Section = *Hand.Mesh->GetProcMeshSection(0);
	const auto& UV = Section.ProcVertexBuffer;
	const auto& Indices = Section.ProcIndexBuffer;
	for (auto& Tangent : Hand.Tangents) { Tangent.TangentX = FVector::ZeroVector; }
	for (int32 I=0; I<Indices.Num(); I+=3)
	{
		const int32 A = Indices[I], B = Indices[I+1], C = Indices[I+2];
		const FVector2D U = UV[B].UV0-UV[A].UV0, V = UV[C].UV0-UV[A].UV0;
		const double Det = U.X*V.Y-U.Y*V.X;
		if (FMath::Abs(Det) < 1.e-10) { continue; }
		const FVector AB = Hand.Vertices[B]-Hand.Vertices[A], AC = Hand.Vertices[C]-Hand.Vertices[A];
		const FVector Rightward = ((AB*V.Y-AC*U.Y)/Det).GetSafeNormal();
		const bool Flip = FVector::DotProduct(AB.Cross(AC),Hand.Normals[A])*Det < 0.;
		for (int32 J : { A,B,C })
		{
			Hand.Tangents[J].TangentX += Rightward;
			Hand.Tangents[J].bFlipTangentY = Flip;
		}
	}
	for (int32 I=0; I<Hand.Vertices.Num(); ++I)
	{
		FVector& X = Hand.Tangents[I].TangentX;
		X = FVector::VectorPlaneProject(X,Hand.Normals[I]).GetSafeNormal();
	}
	Hand.Mesh->UpdateMeshSection(0,Hand.Vertices,Hand.Normals,{},{},Hand.Tangents);
}

void FFellDriverHands::Pose(FHand& Hand,float Frame)
{
	if (!Hand.Mesh.IsValid() || !Hand.Mesh->IsVisible()) { return; }
	Frame = FMath::Clamp(Frame,0.f,float(Hand.Frames-1));
	if (FMath::IsNearlyEqual(Frame,Hand.LastFrame)) { return; }
	Hand.LastFrame = Frame;
	const int32 Index = FMath::Min(Hand.Frames-2,FMath::FloorToInt(Frame));
	const FSample* A = Samples.GetData()+Hand.Offset+Index*Hand.Count;
	const FSample* B = A+Hand.Count;
	for (int32 I=0; I<Hand.Count; ++I)
	{
		Hand.Vertices[I] = FVector(FMath::Lerp(A[I].Point,B[I].Point,Frame-Index));
		Hand.Normals[I] = FVector(FMath::Lerp(A[I].Normal,B[I].Normal,Frame-Index)).GetSafeNormal();
	}
	Shade(Hand);
}

void FFellDriverHands::Animate(float Time)
{
	const float Frame = FMath::Min(Time*30.f,float(Left.Frames-3));
	Pose(Left,Frame);
	Pose(Right,Frame);
}

void FFellDriverHands::OnFoot(float Draw,float Take,double Steps,double Gait)
{
	// The trailing hand closes a little more. Quantise the subtle change
	// to avoid updating two full tangent buffers for sub-pixel motion.
	const float Weight = FMath::Clamp(float(Gait),0.f,1.f);
	const float Swing = .5f*FMath::Sin(float(Steps)*UE_PI);
	const float Rest = float(Left.Frames-2);
	if (Take < 0.f) { Pose(Left,Rest+FMath::RoundToFloat(12.f*Weight*(.5f+Swing))/12.f); }
	else { Pose(Cube,Take*30.f); }
	if (Draw < 0.f) { Pose(Right,Rest+FMath::RoundToFloat(12.f*Weight*(.5f-Swing))/12.f); }
	else { Pose(Torch,Draw*30.f); }
}

void FFellDriverHands::Follow(UProceduralMeshComponent* Hand,UProceduralMeshComponent* Prop)
{
	if (!Hand || !Prop) { return; }
	Hand->SetVisibility(Prop->IsVisible());
	if (Prop->IsVisible()) { Hand->SetWorldTransform(Prop->GetComponentTransform()); }
}
