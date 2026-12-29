#include "FellDriverHands.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

FString FFellDriverHands::SelectTake(const FString& Folder,TSharedPtr<FFellDriverHands>& Out)
{
#if !UE_BUILD_SHIPPING
	const FString Fit = FPaths::ProjectSavedDir()/TEXT("ArmFit");
	const FString File = Fit/TEXT("Sedan.bin");
	if (!FParse::Param(FCommandLine::Get(),TEXT("StockHands")) && FPaths::FileExists(File))
	{
		auto Take = MakeShared<FFellDriverHands>();
		if (Take->Read(Fit))
		{
			Out = Take;
			UE_LOG(LogTemp,Display,TEXT("Highway: local hand rig, %d frames, %d vertices per frame"),
				Take->Frames,Take->Left.Count+Take->Right.Count);
			return File;
		}
		UE_LOG(LogTemp,Warning,TEXT("Highway: incomplete fitting take, using stock hands"));
	}
#endif
	return Folder/TEXT("Sedan.bin");
}

bool FFellDriverHands::Read(const FString& Folder)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes,*(Folder/TEXT("Fingers.bin"))) || Bytes.Num() < 16 ||
		FMemory::Memcmp(Bytes.GetData(),"FNG1",4)) { return false; }
	FMemoryReader Reader(Bytes);
	Reader.Seek(4);
	Reader << Frames << Left.Count << Right.Count;
	if (Frames < 2 || Frames > 900 || Left.Count < 1 || Right.Count < 1 ||
		Left.Count > 20000 || Right.Count > 20000) { return false; }
	const int32 Count = (Left.Count+Right.Count)*Frames;
	static_assert(sizeof(FSample) == 24);
	if (Count*24 != Bytes.Num()-16) { return false; }
	Right.Offset = Left.Count;
	Samples.SetNumUninitialized(Count);
	Reader.Serialize(Samples.GetData(),Count*24);

	auto* Base = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_Traveler.M_Traveler"));
	if (!Base) { return false; }
	auto* Housing = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_HandLamp.M_HandLamp"));
	if (!Housing) { return false; }
	Material = UMaterialInstanceDynamic::Create(Base,GetTransientPackage());
	Lamp = UMaterialInstanceDynamic::Create(Housing,GetTransientPackage());
	auto Map = [&](const TCHAR* File,const TCHAR* Pin,TextureCompressionSettings Type)
	{
		auto* Tex = FImageUtils::ImportFileAsTexture2D(Folder/File);
		if (!Tex) { return false; }
		if (Type != TC_Default)
		{
			Tex->SRGB = false;
			Tex->CompressionSettings = Type;
			Tex->UpdateResource();
		}
		(FStringView(File).StartsWith(TEXT("Torch/")) ? Lamp : Material)->SetTextureParameterValue(Pin,Tex);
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

void FFellDriverHands::Bind(UProceduralMeshComponent& Mesh,FName Name)
{
	const bool IsLamp = Name == TEXT("TorchHeld") || Name == TEXT("BeltLight");
	Mesh.SetMaterial(0,IsLamp ? Lamp.Get() : Material.Get());
	auto& Points = Mesh.GetProcMeshSection(0)->ProcVertexBuffer;
	FHand Grip;
	FHand& Hand = Name == TEXT("L_Skin") ? Left : Name == TEXT("R_Skin") ? Right : Grip;
	if (&Hand != &Grip && Points.Num() != Hand.Count)
	{
		UE_LOG(LogTemp,Error,TEXT("Highway: inconsistent hand take for %s"),*Name.ToString());
		return;
	}
	Hand.Mesh = &Mesh;
	Hand.Vertices.Reserve(Points.Num());
	Hand.Normals.Reserve(Points.Num());
	Hand.Tangents.SetNum(Points.Num());
	for (const auto& Vertex : Points)
	{
		Hand.Vertices.Add(Vertex.Position);
		Hand.Normals.Add(Vertex.Normal);
	}
	Shade(Hand);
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

void FFellDriverHands::Animate(float Time)
{
	const float Frame = FMath::Clamp(Time*30.f,0.f,float(Frames-1));
	const int32 Index = FMath::Min(Frames-2,FMath::FloorToInt(Frame));
	const int32 Stride = Left.Count+Right.Count;
	for (FHand* Hand : { &Left,&Right })
	{
		if (!Hand->Mesh.IsValid()) { continue; }
		const FSample* A = Samples.GetData()+Index*Stride+Hand->Offset;
		const FSample* B = A+Stride;
		for (int32 I=0; I<Hand->Count; ++I)
		{
			Hand->Vertices[I] = FVector(FMath::Lerp(A[I].Point,B[I].Point,Frame-Index));
			Hand->Normals[I] = FVector(FMath::Lerp(A[I].Normal,B[I].Normal,Frame-Index)).GetSafeNormal();
		}
		Shade(*Hand);
	}
}

void FFellDriverHands::Follow(UProceduralMeshComponent* Hand,UProceduralMeshComponent* Prop)
{
	if (!Hand || !Prop) { return; }
	Hand->SetVisibility(Prop->IsVisible());
	if (Prop->IsVisible()) { Hand->SetWorldTransform(Prop->GetComponentTransform()); }
}
