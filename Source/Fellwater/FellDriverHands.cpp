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
	const FString Detail = Folder/TEXT("4K");
	const bool High = FPaths::FileExists(Detail/TEXT("armColor.png")) &&
		FPaths::FileExists(Detail/TEXT("NormalDX.png")) && FPaths::FileExists(Detail/TEXT("Surface.png"));
	auto Map = [&](const TCHAR* File,const TCHAR* Pin,TextureCompressionSettings Type)
	{
		const bool IsLamp = FStringView(File).StartsWith(TEXT("Torch/"));
		auto* Tex = FImageUtils::ImportFileAsTexture2D((High && !IsLamp ? Detail : Folder)/File);
		if (!Tex) { return false; }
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
	if (&Hand == &Grip) { Hand.Count = Points.Num(); }
	for (const auto& Vertex : Points)
	{
		Hand.Vertices.Add(Vertex.Position);
		Hand.Normals.Add(Vertex.Normal);
	}
	if (!IsLamp) { Refine(Hand); }
	Hand.Tangents.SetNum(Hand.Vertices.Num());
	Shade(Hand);
}

// One shared midpoint per UV edge. Keep the baked finger tracks intact
// and evaluate the curved edge from their deformed normals after skinning.
void FFellDriverHands::Refine(FHand& Hand)
{
	FProcMeshSection Section = *Hand.Mesh->GetProcMeshSection(0);
	auto& Vertices = Section.ProcVertexBuffer;
	const auto Original = MoveTemp(Section.ProcIndexBuffer);
	auto& Triangles = Section.ProcIndexBuffer;
	Triangles.Reserve(Original.Num()*4);
	TMap<FIntPoint,uint32> Midpoints;
	auto Middle = [&](uint32 From, uint32 To)
	{
		const FIntPoint Edge(FMath::Min(From,To),FMath::Max(From,To));
		if (const uint32* Found = Midpoints.Find(Edge)) { return *Found; }
		FProcMeshVertex V = Vertices[From];
		V.UV0 = (V.UV0+Vertices[To].UV0)*.5;
		V.Position = (V.Position+Vertices[To].Position)*.5;
		V.Normal = (V.Normal+Vertices[To].Normal).GetSafeNormal();
		const uint32 Index = Vertices.Add(V);
		Midpoints.Add(Edge,Index);
		Hand.Edges.Add(Edge);
		return Index;
	};
	for (int32 I=0; I<Original.Num(); I+=3)
	{
		const uint32 A = Original[I], B = Original[I+1], C = Original[I+2];
		const uint32 AB = Middle(A,B), BC = Middle(B,C), CA = Middle(C,A);
		Triangles.Append({A,AB,CA, AB,B,BC, CA,BC,C, AB,BC,CA});
	}
	Hand.Vertices.SetNum(Vertices.Num());
	Hand.Normals.SetNum(Vertices.Num());
	Hand.Mesh->SetProcMeshSection(0,Section);
	UE_LOG(LogTemp,Display,TEXT("Highway: fitted hand %d to %d vertices, %d triangles"),
		Hand.Count,Vertices.Num(),Triangles.Num()/3);
}

void FFellDriverHands::SetLamp(float Power)
{
	if (Lamp.IsValid()) { Lamp->SetScalarParameterValue(TEXT("Power"),Power); }
}

void FFellDriverHands::Shade(FHand& Hand)
{
	for (int32 I=0; I<Hand.Edges.Num(); ++I)
	{
		const FIntPoint E = Hand.Edges[I];
		const FVector A = Hand.Vertices[E.X], B = Hand.Vertices[E.Y];
		const FVector N = Hand.Normals[E.X], M = Hand.Normals[E.Y];
		const FVector Curve = ((B-A).Dot(M)*M-(B-A).Dot(N)*N)*.125;
		// Limit the correction to 0.65 mm to preserve the grip on the rim and key.
		Hand.Vertices[Hand.Count+I] = (A+B)*.5+Curve.GetClampedToMaxSize(.065);
		Hand.Normals[Hand.Count+I] = (N+M).GetSafeNormal();
	}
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
