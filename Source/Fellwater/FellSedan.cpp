#include "FellSedan.h"
#include "FellDriverHands.h"
#include "FellWalkerBody.h"

#include "Fellwater.h"
#include "FellJourneyAudio.h"
#include "FellSoundscape.h"
#include "FellForest.h"
#include "FellRoadAir.h"
#include "FellRoadCanopy.h"
#include "Algo/BinarySearch.h"
#include "Camera/CameraTypes.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"

#define LOCTEXT_NAMESPACE "ForestDrive"

namespace Drive
{
	// cm/s along the surveyed centreline, including the bends.
	constexpr double Cruise = 1070., Careful = 620.;
	constexpr double Trip = 90., Brake = 77., Length = 135200.;
	constexpr double Slow = 4., Lead = 4.5, Hold = 1., Recover = 5.5;
	constexpr double Total = Cruise*.5*(Trip+Brake)-(Cruise-Careful)*(.5*Slow+Lead+Hold+.5*Recover);
	constexpr double Axle = 132., Track = 69.0575, Radius = 32.38;
	constexpr double Park = 482.;
	constexpr float LastFrame = 7.8f;
	constexpr float KeyReleased = 1.70f, Black = 2.24f, Outside = 2.78f;
	const FName Wheels[] = { TEXT("FL"), TEXT("FR"), TEXT("RL"), TEXT("RR") };

	// Integrate each smooth velocity change. The easing starts and ends
	// with zero acceleration, including the return to cruising speed.
	double Integral(double Time,double Begin,double Duration)
	{
		const double T = FMath::Clamp((Time-Begin)/Duration,0.,1.);
		return Duration*T*T*T*(1.-.5*T)+FMath::Max(0.,Time-Begin-Duration);
	}

	double Travel(double Time,double Passing)
	{
		const double Slowdown = Integral(Time,Passing-Lead-Slow,Slow)-Integral(Time,Passing+Hold,Recover);
		return Cruise*(Time-Integral(Time,Brake,Trip-Brake))-(Cruise-Careful)*Slowdown;
	}

	double Pace(double Time,double Passing)
	{
		const double Slowdown = FMath::SmoothStep(Passing-Lead-Slow,Passing-Lead,Time)-
			FMath::SmoothStep(Passing+Hold,Passing+Hold+Recover,Time);
		return Cruise*(1.-FMath::SmoothStep(Brake,Trip,Time))-(Cruise-Careful)*Slowdown;
	}

	bool ReadMesh(FMemoryReader& In,int32 NumVertices,int32 NumIndices,FProcMeshSection& Section)
	{
		Section.ProcVertexBuffer.SetNum(NumVertices);
		for (auto& Point : Section.ProcVertexBuffer)
		{
			float V[8];
			uint8 C[4];
			In.Serialize(V,sizeof V);
			In.Serialize(C,sizeof C);
			Point.Position = FVector(V[0],V[1],V[2]);
			Point.Normal = FVector(V[3],V[4],V[5]);
			Point.UV0 = FVector2D(V[6],V[7]);
			const FVector N = Point.Normal.GetAbs();
			Point.UV1 = FVector2D(N.X > N.Y && N.X > N.Z ? V[1] : V[0],N.Z > N.X && N.Z > N.Y ? V[1] : V[2]) / 34.;
			Point.Color = FColor(C[0],C[1],C[2],C[3]);
			FVector Along,Across;
			Point.Normal.FindBestAxisVectors(Along,Across);
			Point.Tangent = FProcMeshTangent(Along,false);
			Section.SectionLocalBox += Point.Position;
		}
		Section.ProcIndexBuffer.SetNumUninitialized(NumIndices);
		In.Serialize(Section.ProcIndexBuffer.GetData(),NumIndices*sizeof(uint32));
		for (uint32 Index : Section.ProcIndexBuffer)
		{
			if (Index >= uint32(NumVertices)) { return false; }
		}
		return !In.IsError();
	}

	void ReflectionOnly(UPrimitiveComponent& Part, USceneComponent& Parent)
	{
		Part.SetMobility(EComponentMobility::Static);
		Part.SetupAttachment(&Parent);
		Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part.SetGenerateOverlapEvents(false);
		Part.SetCanEverAffectNavigation(false);
		Part.SetCastShadow(false);
		Part.SetVisibleInRayTracing(false);
		Part.SetVisibleInSceneCaptureOnly(true);
	}

	// Keep the original planting, bank tilt, materials and silhouettes.
	// A mirror can draw the cooked fallback without running a second
	// Nanite visibility pass for a strip only 92 pixels high.
	bool MirrorInstances(UStaticMeshComponent& Source, int32 End)
	{
		UStaticMesh* Mesh = Source.GetStaticMesh();
		if (!Mesh->HasNaniteFallbackMesh(GMaxRHIShaderPlatform)) { return false; }
		TArray<FTransform> Roots;
		if (auto* Batch = Cast<UInstancedStaticMeshComponent>(&Source))
		{
			Roots.Reserve(Batch->GetInstanceCount());
			for (int32 I=0; I<Batch->GetInstanceCount(); ++I)
			{
				FTransform Root;
				if (!Batch->GetInstanceTransform(I,Root,false)) { return false; }
				Roots.Add(Root);
			}
		}
		else { Roots.Add(FTransform::Identity); }
		auto* Stand = NewObject<UInstancedStaticMeshComponent>(Source.GetOwner(), NAME_None, RF_Transient);
		ReflectionOnly(*Stand,Source);
		Stand->SetStaticMesh(Mesh);
		Stand->SetForceDisableNanite(true);
		for (int32 Slot=0; Slot<Source.GetNumMaterials(); ++Slot)
		{
			Stand->SetMaterial(Slot,Source.GetMaterial(Slot));
		}
		Stand->SetWorldPositionOffsetDisableDistance(1600);
		Stand->SetForcedLodModel(Mesh->GetNumLODs());
		Stand->SetCullDistances(End*3/4,End);
		Stand->AddInstances(Roots,false,false,false);
		Stand->RegisterComponent();
		return true;
	}

	// Both sections share a boundary. Keep the original pair if either
	// survey or its material is unavailable in an older installation.
	void MirrorTerrain(UStaticMeshComponent* Highway, UStaticMeshComponent* Trail, TArray<UPrimitiveComponent*>& Hidden)
	{
		if (!Highway || !Trail || !Highway->GetMaterial(0) || !Trail->GetMaterial(0)) { return; }
		TArray<uint8> Data;
		const FString File = FPaths::ProjectContentDir()/TEXT("Drive/MirrorGrade.bin");
		if (!FFileHelper::LoadFileToArray(Data,*File) || Data.Num() < 4 || FMemory::Memcmp(Data.GetData(),"FMR1",4)) { return; }
		FMemoryReader In(Data);
		In.Seek(4);
		FProcMeshSection Sections[2];
		int32 Triangles = 0;
		for (auto& Section : Sections)
		{
			int32 Vertices = 0, Indices = 0;
			In << Vertices << Indices;
			if (Vertices < 3 || Vertices > 65536 || Indices < 3 || Indices > Vertices*6 || Indices%3 ||
				In.TotalSize()-In.Tell() < Vertices*36 + Indices*4 || !ReadMesh(In,Vertices,Indices,Section)) { return; }
			Triangles += Indices/3;
		}
		if (In.Tell() != In.TotalSize()) { return; }
		for (auto& Point : Sections[0].ProcVertexBuffer)
		{
			Point.Position.Z += FellRoadLift(100. * Point.UV0.X);
		}
		int32 Index = 0;
		for (auto* Ground : {Highway, Trail})
		{
			auto* Surface = NewObject<UProceduralMeshComponent>(Ground->GetOwner(), NAME_None, RF_Transient);
			ReflectionOnly(*Surface,*Ground);
			Surface->SetProcMeshSection(0,Sections[Index++]);
			Surface->SetMaterial(0,Ground->GetMaterial(0));
			Surface->RegisterComponent();
			Hidden.Add(Ground);
		}
		UE_LOG(LogTemp,Display,TEXT("Highway: mirror terrain %d triangles across road and trail"),Triangles);
	}
}

UMaterialInterface* FellDriveMaterial()
{
	return LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_Enamel.M_Enamel"));
}

// Saloon's three hanging pedals share the Rubber section. Separate only
// the moving assemblies, retaining the export's tread, bevels and finish.
void FFellSedan::SplitPedal(FProcMeshSection& Trim, int32 Index, UMaterialInterface* Finish)
{
	const double Y = Index ? -31. : -19.;
	FProcMeshSection Pedal;
	TMap<uint32,uint32> Remap;
	for (int32 I=0; I<Trim.ProcVertexBuffer.Num(); ++I)
	{
		const auto& Vertex = Trim.ProcVertexBuffer[I];
		const FVector P = Vertex.Position;
		if (FMath::Abs(P.Y-Y) < 3.5 && P.X > 50.6 && P.X < 60. && P.Z > 28. && P.Z < 60.)
		{
			Remap.Add(I,Pedal.ProcVertexBuffer.Add(Vertex));
			Pedal.SectionLocalBox += P;
		}
	}
	auto& Faces = Trim.ProcIndexBuffer;
	int32 Keep = 0;
	for (int32 I=0; I<Faces.Num(); I+=3)
	{
		if (Remap.Contains(Faces[I]) && Remap.Contains(Faces[I+1]) && Remap.Contains(Faces[I+2]))
		{
			for (int32 J=0; J<3; ++J) { Pedal.ProcIndexBuffer.Add(Remap.FindChecked(Faces[I+J])); }
		}
		else
		{
			for (int32 J=0; J<3; ++J) { Faces[Keep++] = Faces[I+J]; }
		}
	}
	if (Pedal.ProcIndexBuffer.IsEmpty()) { return; }
	Faces.SetNum(Keep,EAllowShrinking::No);
	auto* Mesh = NewObject<UProceduralMeshComponent>(&Driver);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetProcMeshSection(0,Pedal);
	Mesh->SetMaterial(0,Finish);
	Mesh->RegisterComponent();
	Pedals[Index] = Mesh;
}

FVector FFellSedan::UpdatePedals()
{
	using namespace Drive;
	const double Transfer = FMath::SmoothStep(0.,1.,BrakeReach);
	const double Coast = FMath::SmoothStep(Passing-Lead-Slow,Passing-Lead-Slow+.4,Clock)
		- FMath::SmoothStep(Passing+Hold-.4,Passing+Hold,Clock);
	const double Gas = (.53 + .23*FMath::SmoothStep(Careful,Cruise,Speed)) * (1.-Coast)
		* (1.-FMath::SmoothStep(0.,.23,BrakeReach));
	const double Press = FMath::Max(double(BrakePressure), .5*FMath::SmoothStep(Brake,Brake+2.,Clock))
		* FMath::SmoothStep(.78,1.,BrakeReach) * (1.-FMath::SmoothStep(1.45f,1.94f,ExitTime));
	FVector Contact[2];
	for (int32 I=0; I<2; ++I)
	{
		const FVector Pin(59., I ? -31. : -19., 59.);
		const FQuat Turn = FRotator(8.*(I ? Press : Gas),0.,0.).Quaternion();
		const FTransform Local(Turn, Pin-Turn.RotateVector(Pin));
		if (auto* Pedal = Pedals[I].Get()) { Pedal->SetWorldTransform(Local*Body); }
		Contact[I] = Local.TransformPosition(FVector(50.7,Pin.Y,35.));
	}
	// Roll off the accelerator and clear the brake edge before pressing.
	return FMath::Lerp(Contact[0],Contact[1],Transfer) + FVector(-5.,0.,3.)*FMath::Sin(UE_DOUBLE_PI*Transfer);
}

bool FFellSedan::LoadCar()
{
	const FString Folder = FPaths::ProjectContentDir()/TEXT("Drive");
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes,*(Folder/TEXT("Highway.bin"))) || Bytes.Num() != 5473*sizeof(FVector3f)) { return false; }
	Road.SetNumUninitialized(5473);
	FMemory::Memcpy(Road.GetData(),Bytes.GetData(),Bytes.Num());
	Hands = MakeShared<FFellDriverHands>();
	if (!Hands->Read(Folder/TEXT("Hands")))
	{
		UE_LOG(LogTemp,Error,TEXT("Driver: incomplete Drive/Hands animation or materials. Restore the fitted assets with Git LFS."));
		return false;
	}
	const FString Shot = Folder/TEXT("Sedan.bin");
	if (!FFileHelper::LoadFileToArray(Bytes,*Shot) || Bytes.Num() < 12 ||
		FMemory::Memcmp(Bytes.GetData(),"CAR1",4)) { return false; }
	FMemoryReader In(Bytes);
	In.Seek(4);
	int32 Groups=0, Frames=0;
	In << Groups << Frames;
	if (Groups < 1 || Groups > 500 || Frames < 2 || Frames > 900) { return false; }
	UMaterialInterface* Enamel = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_Saloon.M_Saloon"));
	UMaterialInterface* Glass = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_Windscreen.M_Windscreen"));
	if (!Enamel || !Glass) { return false; }
	for (int32 I=0; I<Groups; ++I)
	{
		ANSICHAR Label[33]{};
		In.Serialize(Label,32);
		const FString Text(ANSI_TO_TCHAR(Label));
		const FName Name(*Text);
		int32 Count=0, Indices=0;
		In << Count << Indices;
		if (Count < 0 || Count > 1000000 || Indices < 0 || Indices > 3000000 || Indices%3 ||
			In.TotalSize()-In.Tell() < 36*Count+4*Indices+28*Frames || Parts.Contains(Name)) { return false; }
		FPart& Part = Parts.Add(Name);
		Part.bSleeve = Text.StartsWith(TEXT("L_")) || Text.StartsWith(TEXT("R_"));
		Part.bSteered = Name == TEXT("Steer") || Part.bSleeve;
		const bool Lamp = Name == TEXT("TorchHeld") || Name == TEXT("BeltLight");
		const bool OnFootOnly = Name == TEXT("Flashlight") || Name == TEXT("Reach") || Lamp
			|| Name == TEXT("SkinFlashlight") || Name == TEXT("SkinReach");
		if (Count)
		{
			FProcMeshSection Section;
			if (!Drive::ReadMesh(In,Count,Indices,Section)) { return false; }
			if (Name == TEXT("Leather"))
			{
				for (auto& Point : Section.ProcVertexBuffer)
				{
					// CAR1 reserves alpha 254 for the seat insert's emboss UV.
					// Negative V keeps it separate from the positive body panels.
					if (Point.Color.A != 254) { continue; }
					Point.UV3 = FVector2D(Point.UV0.X, -1. - Point.UV0.Y);
					Point.UV0 = FVector2D(.46, .04);
					Point.Color.A = 255;
				}
			}
			// UV2 carries baked exposure to road spray. Moving parts keep
			// their own marks while opening, steering or rotating.
			const bool Tyre = Name == TEXT("FL") || Name == TEXT("FR") || Name == TEXT("RL") || Name == TEXT("RR");
			const bool Panel = Name == TEXT("Body") || Name == TEXT("Door") || Text.StartsWith(TEXT("Chrome")) ||
				Name == TEXT("Rubber") || Name == TEXT("Steer") || Tyre;
			if (Panel)
			{
				// The first sample follows the indices. Project the closed door and
				// its trim in the same centimetre coordinates as the fixed panels.
				FVector3f Origin;
				FMemory::Memcpy(&Origin,Bytes.GetData()+In.Tell(),sizeof(Origin));
				const bool Hinged = Name == TEXT("Door") || Name == TEXT("ChromeDoor");
				const bool Trim = Text.StartsWith(TEXT("Chrome"));
				const bool Steering = Name == TEXT("Steer");
				for (auto& Point : Section.ProcVertexBuffer)
				{
					const FVector P = Point.Position+FVector(Origin);
					if (Hinged)
					{
						const FVector N = Point.Normal.GetAbs();
						Point.UV1 = FVector2D(N.X > N.Y && N.X > N.Z ? P.Y : P.X,N.Z > N.X && N.Z > N.Y ? P.Y : P.Z)/34.;
					}
					const double Behind = (P.X < 0. ? -Drive::Axle : Drive::Axle)-P.X;
					const double Arch = 1.-FMath::SmoothStep(31.,66.,FMath::Abs(Behind));
					const double Sill = 1.-FMath::SmoothStep(19.,68.+22.*Arch,P.Z);
					Point.UV2 = FVector2D(Tyre ? .78 : (Steering ? 0. : Sill),Steering ? .5 : 1.);

					// Match the enamel swatches, leaving lenses, dials and plates intact.
					const bool Nickel = (Tyre || (Trim && (FMath::Abs(P.X)>178. || FMath::Abs(P.Y)>76. || P.Z>131.))) && Point.UV0.Y>.70;
					const bool EnamelPanel = Name == TEXT("Body") || Name == TEXT("Door");
					if (Point.Color == FColor(216,94,25)) { Point.Color = EnamelPanel ? FColor(151,79,43) : FColor(203,94,36); }
					else if (Point.Color == FColor(249,113,38)) { Point.Color = EnamelPanel ? FColor(166,87,46) : FColor(231,111,49); }
					else if (Point.Color == FColor(250,233,201)) { Point.Color = EnamelPanel ? FColor(175,159,132) : FColor(235,220,194); }
					else if (!Nickel) { continue; }

					// M_Saloon adds the fine scratches from T_SaloonWear. Vary their
					// strength across each panel and carry wheel spray aft of the arch.
					const double Patch = .5+.5*FMath::PerlinNoise3D(P/43.);
					const double Wake = FMath::SmoothStep(9.,38.,Behind)*(1.-FMath::SmoothStep(38.,102.,Behind));
					const double Dust = Tyre ? .78 : .035+Sill*(.70+.18*Patch+.17*Wake);
					Point.UV2 = FVector2D(FMath::Min(1.,Dust),.58+.38*Patch+.22*Dust);
					Point.UV0.X += (Nickel ? .008 : .017)+.033*Patch+.034*Dust;
					if (EnamelPanel && !Nickel)
					{
						// Panel coordinates in the closed car. The shader can locate a
						// narrow chip even inside a single door-sized triangle.
						Point.UV3 = FVector2D(P.X/256.,1.+P.Z/256.);
						Point.UV2.Y = FMath::SmoothStep(70.,84.,FMath::Abs(P.Y));
					}
				}
			}
			if (Name == TEXT("Rubber"))
			{
				SplitPedal(Section,0,Enamel);
				SplitPedal(Section,1,Enamel);
			}
			if (Text.StartsWith(TEXT("Mirror")))
			{
				for (auto& Point : Section.ProcVertexBuffer) { Point.UV0.X = 1. - Point.UV0.X; }
			}
			auto* Mesh = NewObject<UProceduralMeshComponent>(&Driver);
			Part.Mesh = Mesh;
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetGenerateOverlapEvents(false);
			Mesh->SetCanEverAffectNavigation(false);
			const bool Pane = Text.StartsWith(TEXT("Glass"));
			Mesh->SetCastShadow(!Pane);
			Mesh->SetVisibleInRayTracing(!Pane);
			Mesh->SetProcMeshSection(0,Section);
			Mesh->SetMaterial(0,Pane ? Glass : Enamel);
			if (Text.StartsWith(TEXT("Lit")) || Text.StartsWith(TEXT("Gauge")))
			{
				auto* Paint = Mesh->CreateDynamicMaterialInstance(0);
				Paint->SetScalarParameterValue(TEXT("Backlight"),.52f);
			}
			Mesh->SetVisibility(!OnFootOnly);
			if (Lamp || Text.StartsWith(TEXT("Skin")) || Text.EndsWith(TEXT("_Skin")))
			{
				if (!Hands->Bind(*Mesh,Name)) { return false; }
			}
			Mesh->RegisterComponent();
		}
		Part.Samples.Reserve(Frames);
		for (int32 Frame=0; Frame<Frames; ++Frame)
		{
			float T[7];
			In.Serialize(T,sizeof T);
			FQuat Q(T[3],T[4],T[5],T[6]);
			Q.Normalize();
			Part.Samples.Emplace(Q,FVector(T[0],T[1],T[2]));
		}
	}
	for (const TCHAR* Required : {TEXT("L_Skin"),TEXT("R_Skin"),TEXT("L_Coat"),TEXT("R_Coat"),
		TEXT("SkinFlashlight"),TEXT("SkinReach"),TEXT("Flashlight"),TEXT("Reach"),TEXT("TorchHeld"),TEXT("BeltLight")})
	{
		if (!Find(Required))
		{
			UE_LOG(LogTemp,Error,TEXT("Driver: missing %s in Drive/Sedan.bin. Re-export Driver.blend."),Required);
			return false;
		}
	}
	UE_LOG(LogTemp,Display,TEXT("Highway: loaded %d animated groups, %d frames, %d road stations, Drive/Hands FNG2"),Groups,Frames,Road.Num());
	return !In.IsError() && In.AtEnd() && Parts.Contains(TEXT("Eye"));
}

UProceduralMeshComponent* FFellSedan::Find(FName Name) const
{
	const FPart* Part = Parts.Find(Name);
	return Part ? Part->Mesh.Get() : nullptr;
}

FTransform FFellSedan::Pose(FName Name,float Time) const
{
	const FPart* Part = Parts.Find(Name);
	if (!Part) { return FTransform::Identity; }
	const auto& Keys = Part->Samples;
	const float Frame = FMath::Clamp(Time*30.f,0.f,float(Keys.Num()-1));
	const int32 I = FMath::Min(Keys.Num()-2,FMath::FloorToInt(Frame));
	FTransform Value;
	Value.Blend(Keys[I],Keys[I+1],Frame-I);
	return Value;
}

FFellSedan::FFellSedan(AFellwaterWalker& Owner) : Driver(Owner)
{
	Driver.EncounterMesh = FFellForest::PreloadVisitor();
	bLoaded = LoadCar();
	if (!bLoaded)
	{
		UE_LOG(LogTemp,Error,TEXT("Highway: missing or invalid Drive assets"));
		return;
	}
	Traveler = MakeShared<FFellWalkerBody>(Owner,*this);
	Driver.Soundscape->StoryAmbience = .09f;
	Driver.GetCharacterMovement()->DisableMovement();
	Driver.GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (TActorIterator<AStaticMeshActor> It(Owner.GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("HighwayStag")))
		{
			Stag = It->GetActorLocation()+FVector(0,0,34);
		}
		auto* Ground = It->GetStaticMeshComponent();
		if (Ground->GetStaticMesh() && Ground->GetStaticMesh()->GetFName() == TEXT("SM_GreenHighway"))
		{
			RoadSurface = Ground;
			TyreTracks.Prepare(*Ground);
		}
	}
	for (TActorIterator<AExponentialHeightFog> It(Owner.GetWorld()); It; ++It)
	{
		Mist = It->GetComponent();
		break;
	}
	FellRoadCanopy(*Owner.GetWorld(),Road,RoadSurface.Get());
	// The route file has an 8 m apron at either end. Place the stop at
	// the existing parking bay and measure backwards along the curve.
	Arc.SetNumZeroed(Road.Num());
	for (int32 I=1; I<Road.Num(); ++I)
	{
		Arc[I] = Arc[I-1]+FVector3f::Distance(Road[I],Road[I-1]);
	}
	const int32 Stop = Road.Num()-33;
	const double DeerY = Stag ? Stag.GetValue().Y : 67500.;
	const int32 Deer = FMath::Clamp(FMath::RoundToInt((Road[0].Y-DeerY)/25.),0,Stop);
	const double Runout = Arc[Stop]-Arc[Deer]+(Drive::Cruise-Drive::Careful)*(Drive::Hold+.5*Drive::Recover);
	Passing = .5*(Drive::Trip+Drive::Brake)-Runout/Drive::Cruise;
	StartArc = Arc[Stop]-Drive::Total;
	Lane.Position = 182.;
	Speed = Drive::Cruise;
	Distance = StationAt(StartArc);
	Heave.Position = RoadPoint(Distance,Lane.Position).Z;
	UE_LOG(LogTemp,Display,TEXT("Highway: %.1f m, %.1f km/h cruise, stag at %.2f s, %.1f km/h alongside"),
		Drive::Total*.01,Speed*.036,Passing,Drive::Careful*.036);
	for (int32 I=0; I<2; ++I)
	{
		auto* Light = NewObject<USpotLightComponent>(&Driver);
		Light->SetCastShadows(false);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(4100.f);
		Light->SetLightColor(FLinearColor(1.f,.815f,.56f));
		Light->SetAttenuationRadius(3900);
		Light->SetInnerConeAngle(9.f);
		Light->SetOuterConeAngle(21.f);
		Light->SetVolumetricScatteringIntensity(.24f);
		Light->RegisterComponent();
		Lamps[I] = Light;
	}
	auto* Warm = NewObject<UPointLightComponent>(&Driver);
	Warm->SetCastShadows(false);
	Warm->SetLightColor(FLinearColor(1.f,.72f,.49f));
	Warm->SetAttenuationRadius(160.f);
	Warm->SetSourceRadius(23.f);
	Warm->SetIntensityUnits(ELightUnits::Candelas);
	Warm->SetIntensity(2.5f);
	Warm->SetVolumetricScatteringIntensity(0.f);
	Warm->SetSpecularScale(.21f);
	Warm->RegisterComponent();
	Dash = Warm;
	Advance(0.,0.);
	Present();
	if (APlayerController* Pad = Cast<APlayerController>(Driver.GetController())) { FollowSeat(*Pad); }
	Air = MakeShared<FFellRoadAir>(Driver,Stag);
	FitMirrors();
}

void FFellSedan::FitMirrors()
{
#if !UE_BUILD_SHIPPING
	bReferenceMirrors = FParse::Param(FCommandLine::Get(),TEXT("BayReview")) &&
		!Driver.GetWorld()->URL.HasOption(TEXT("ReturnPass")) && !FParse::Param(FCommandLine::Get(),TEXT("BayControl"));
#endif
	auto* Silver = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/M_Silvered.M_Silvered"));
	if (!Silver) { return; }
	// The 92-pixel-high glass resolves the tree line and the road, but
	// not individual grass blades, moss and loose gravel. Exclude those
	// batches before the secondary views build their draw lists.
	TArray<UPrimitiveComponent*> Hidden;
	bool NeedsNanite = false;
	if (!bReferenceMirrors)
	{
		UStaticMeshComponent* Trail = nullptr;
		int32 Fallbacks = 0;
		for (TActorIterator<AActor> It(Driver.GetWorld()); It; ++It)
		{
			auto* Ground = Cast<UStaticMeshComponent>(It->GetRootComponent());
			if (Ground && Ground->GetStaticMesh() && Ground->GetStaticMesh()->GetFName() == TEXT("SM_GreenThreshold"))
			{
				Trail = Ground;
			}
			for (auto* Source : TInlineComponentArray<UStaticMeshComponent*>(*It))
			{
				const UStaticMesh* Mesh = Source->GetStaticMesh();
				if (!Mesh || !Source->IsVisible() || Source->GetMobility() != EComponentMobility::Static) { continue; }
				auto* Batch = Cast<UInstancedStaticMeshComponent>(Source);
				const FBoxSphereBounds Bounds = Mesh->GetBounds();
				if (Batch)
				{
					if (!Batch->GetInstanceCount()) { continue; }
					int32 Start, End;
					Batch->GetCullDistances(Start,End);
					const bool Detail = Bounds.BoxExtent.Z < 85. && Bounds.SphereRadius < 235.;
					const bool Fringe = End > 0 && End <= 6300 && Bounds.BoxExtent.Z < 190.;
					const bool FarSlope = Batch->HasAnyFlags(RF_Transient) && (End == 19600 || End == 26900);
					if (Detail || Fringe || FarSlope) { Hidden.Add(Batch); continue; }
				}
				if (!Mesh->HasValidNaniteData()) { continue; }
				const int32 Range = Bounds.BoxExtent.Z > 200. ? 5800 : 3400;
				if (Drive::MirrorInstances(*Source,Range))
				{
					Hidden.Add(Source);
					Fallbacks += Batch ? Batch->GetInstanceCount() : 1;
				}
				else { NeedsNanite = true; }
			}
		}
		Drive::MirrorTerrain(RoadSurface.Get(),Trail,Hidden);
		UE_LOG(LogTemp,Display,TEXT("Highway: %d hidden mirror batches, %d fallback instances, mirror Nanite %d"),
			Hidden.Num(),Fallbacks,NeedsNanite);
	}
	for (FName Name : { FName(TEXT("MirrorCabin")), FName(TEXT("MirrorL")), FName(TEXT("MirrorR")) })
	{
		auto* Surface = Find(Name);
		if (!Surface) { continue; }
		const bool Cabin = Name == TEXT("MirrorCabin");
		auto* Rear = NewObject<USceneCaptureComponent2D>(&Driver);
		auto* Target = NewObject<UTextureRenderTarget2D>(Rear);
		Target->RenderTargetFormat = RTF_RGBA16f;
		Target->ClearColor = FLinearColor(.05f,.08f,.09f);
		Target->InitAutoFormat(Cabin ? 352 : 128,Cabin ? 92 : 128);
		Rear->TextureTarget = Target;
		Rear->CaptureSource = SCS_SceneColorHDRNoAlpha;
		Rear->FOVAngle = Cabin ? 50.f : 32.f;
		Rear->bCaptureEveryFrame = false;
		Rear->bCaptureOnMovement = false;
		Rear->bUseRayTracingIfEnabled = false;
		Rear->LODDistanceFactor = 3.4f;
		if (!bReferenceMirrors)
		{
			// At mirror resolution the far slope is already lost in the mist.
			// Restrict these secondary views only, never the player's view.
			Rear->MaxViewDistanceOverride = 6800.f;
			Rear->ShowFlags.SetNaniteMeshes(NeedsNanite);
			for (auto* Detail : Hidden) { Rear->HideComponent(Detail); }
			Rear->ShowFlags.SetTranslucency(false);
			Rear->ShowFlags.SetSeparateTranslucency(false);
			Rear->ShowFlags.SetAmbientOcclusion(false);
			Rear->ShowFlags.SetContactShadows(false);
			Rear->ShowFlags.SetLightShafts(false);
			Rear->ShowFlags.SetParticles(false);
		}
		Rear->ShowFlags.SetMotionBlur(false);
		Rear->ShowFlags.SetDynamicShadows(false);
		Rear->ShowFlags.SetVolumetricFog(false);
		Rear->ShowFlags.SetScreenSpaceReflections(false);
		Rear->HideActorComponents(&Driver);
		Rear->RegisterComponent();
		auto* Material = Surface->CreateDynamicMaterialInstance(0,Silver);
		Material->SetTextureParameterValue(TEXT("Behind"),Target);
		// Set each mirror for the neutral driving position. Its normal then
		// follows the door hinge and reflects the moving driver's sightline.
		const FVector Origin = Surface->Bounds.Origin;
		const FVector ToEye = (Eye.GetLocation()-Origin).GetSafeNormal();
		const double Out = Cabin ? 0. : (Name == TEXT("MirrorL") ? -.18 : .18);
		const FVector Back = Body.TransformVector(FVector(-1.,Out,-.035).GetSafeNormal());
		FMirror& Mirror = Mirrors.AddDefaulted_GetRef();
		Mirror.Surface = Surface;
		Mirror.Rear = Rear;
		Mirror.Normal = Surface->GetComponentQuat().UnrotateVector((Back+ToEye).GetSafeNormal());
	}
}

void FFellSedan::Reflect(FVector Viewer,FRotator Rotation,float Field,float Dt)
{
	const FQuat View = Rotation.Quaternion();
	const double TanHalf = FMath::Tan(FMath::DegreesToRadians(.5*Field));
	const auto* Viewport = Driver.GetWorld()->GetGameViewport();
	const FIntPoint Size = Viewport && Viewport->Viewport ? Viewport->Viewport->GetSizeXY() : FIntPoint(16,9);
	const double Aspect = Size.Y > 0 ? double(Size.X)/Size.Y : 16./9.;
	auto Capture = [this](FMirror& Mirror, FVector Aim, float Period)
	{
		Mirror.LastAim = Aim;
		Mirror.Rear->SetWorldLocationAndRotation(Mirror.Surface->Bounds.Origin,Aim.Rotation());
		Mirror.Rear->CaptureSceneDeferred();
		Mirror.Age = bReferenceMirrors ? FMath::Fmod(Mirror.Age,Period) :
			FMath::Min(Mirror.Age-Period,Period*.95f);
		Mirror.LongestGap = FMath::Max(Mirror.LongestGap,Mirror.Gap);
		Mirror.Gap = 0.f;
		++Mirror.Captures;
		++MirrorUpdates;
	};
	FMirror* Due = nullptr;
	FVector NextAim = FVector::ZeroVector;
	float NextPeriod = 0.f;
	for (int32 Index=0; Index<Mirrors.Num(); ++Index)
	{
		auto& Mirror = Mirrors[Index];
		if (!Mirror.Surface.IsValid() || !Mirror.Rear.IsValid()) { continue; }
		const FVector Origin = Mirror.Surface->Bounds.Origin;
		const FVector Sight = (Origin-Viewer).GetSafeNormal();
		const FVector Normal = Mirror.Surface->GetComponentQuat().RotateVector(Mirror.Normal);
		const FVector Local = View.UnrotateVector(Origin-Viewer);
		const double Margin = Mirror.Surface->Bounds.SphereRadius*(Mirror.bInView ? 1.65 : 1.45);
		const bool InView = bReferenceMirrors ? View.GetAxisX().Dot(Sight) > (Mirror.bInView ? .55 : .58) :
			Normal.Dot(Sight) < -.035 && Local.X > -Margin &&
			FMath::Abs(Local.Y) <= Local.X*TanHalf+Margin && FMath::Abs(Local.Z) <= Local.X*TanHalf/Aspect+Margin;
		if (!InView) { Mirror.bInView = false; continue; }
		const FVector Aim = Sight.MirrorByVector(Normal);
		// A stationary observer still sees wind in the trees. Restore live
		// updates as soon as the eye or the reflected direction moves.
		const bool Still = Speed < 2. && Mirror.bInView && Aim.Dot(Mirror.LastAim) > .999999;
		const float Period = bReferenceMirrors ? 1.f/36.f : Still ? 1.f/8.f : 1.f/32.f;
		Mirror.VisibleTime += Dt;
		Mirror.Gap = Mirror.bInView ? Mirror.Gap+Dt : 0.f;
		// Keep the two forward-facing views half a period apart so
		// expensive captures do not all land on the same parked frame.
		const float Phase = bReferenceMirrors ? float(Index)/Mirrors.Num() : (Index == 1 ? .5f : Index*.125f);
		Mirror.Age = Mirror.bInView ? Mirror.Age+Dt : Period*(1.f+Phase);
		Mirror.bInView = true;
		if (Mirror.Age < Period) { continue; }
		if (bReferenceMirrors) { Capture(Mirror,Aim,Period); continue; }
		// Serve the longest overdue view first. A slow frame must not
		// schedule two more captures and make the next frame slow too.
		if (!Due || Mirror.Age-Period > Due->Age-NextPeriod)
		{
			Due = &Mirror;
			NextAim = Aim;
			NextPeriod = Period;
		}
	}
	if (Due) { Capture(*Due,NextAim,NextPeriod); }
}

float FFellSedan::ExitFade() const
{
	return FMath::SmoothStep(Drive::KeyReleased,Drive::Black,ExitTime)*
		(1.f-FMath::SmoothStep(.04f,.64f,OutsideTime));
}

void FFellSedan::AnimateGrips(float Draw,float Take) const
{
	Hands->Follow(Find(TEXT("SkinFlashlight")),Find(TEXT("Flashlight")));
	Hands->Follow(Find(TEXT("SkinReach")),Find(TEXT("Reach")));
	Hands->Follow(Find(TEXT("TorchHeld")),Find(TEXT("Flashlight")));
	Hands->OnFoot(Draw,Take,Driver.Head.Steps,Driver.Head.Gait);
}

void FFellSedan::OnFoot(float Dt,float LightPower)
{
	OutsideTime += Dt;
	Hands->SetLamp(LightPower);
	const FVector Viewer = Driver.GetPawnViewLocation();
	if (FVector::DistSquared(Viewer,Body.GetLocation()) < 600.*600.)
	{
		Reflect(Viewer,Driver.GetControlRotation(),78.f,Dt);
	}
}

void FFellSedan::FSpring::Follow(double Target, double Frequency, double Damping, double Dt, double MaxRate)
{
	const double Omega = 2.*UE_DOUBLE_PI*Frequency;
	Velocity += (Omega*Omega*(Target-Position)-2.*Omega*Damping*Velocity)*Dt;
	Velocity = FMath::Clamp(Velocity,-MaxRate,MaxRate);
	Position += Velocity*Dt;
}

FVector FFellSedan::RoadPoint(double Station,double Offset) const
{
	// Quarter-metre samples from the mesh survey, with 8 m of runout.
	const double T = (Station+800.)/25.;
	const int32 I = FMath::Clamp(FMath::FloorToInt(T),0,Road.Num()-2);
	FVector P = FMath::Lerp(FVector(Road[I]),FVector(Road[I+1]),T-I);
	P.X += Offset;
	P.Z -= .014*FMath::Min(375.,FMath::Abs(Offset));
	P.Z += .4*(FMath::Cos(.0077*P.Y+.014*Offset)-FMath::Cos(.0077*P.Y));
	P.Z += FellRoadLift(Offset);
	return P;
}

double FFellSedan::StationAt(double Along) const
{
	const int32 I = FMath::Clamp(Algo::LowerBound(Arc,Along),1,Arc.Num()-1);
	const double Blend = (Along-Arc[I-1])/(Arc[I]-Arc[I-1]);
	return 25.*(I-1+Blend)-800.;
}

#if !UE_BUILD_SHIPPING
void FFellSedan::ReviewStation(double Time)
{
	// Sample widely separated cuts of the road without fast-forwarding
	// the suspension, traffic sounds or the whole 90-second drive.
	Clock = Time;
	Travelled = Drive::Travel(Clock,Passing);
	Distance = StationAt(StartArc+Travelled);
	Speed = Drive::Pace(Clock,Passing);
	Lane = {Time >= Drive::Trip ? Drive::Park : 182.,0.};
	Correction = {};
	Heave = {RoadPoint(Distance,Lane.Position).Z,0.};
	UE_LOG(LogTemp,Display,TEXT("Highway: review station %.2fs, %.1fm"),Clock,Travelled*.01);
}
#endif

void FFellSedan::Advance(double Dt,double Steer)
{
	using namespace Drive;
	// The brake pedal slows the approach along the remaining distance.
	// The assisted stop still lands on the same section of the shoulder.
	const double Rate = 1.-.16*BrakePressure;
	Clock = FMath::Min(Trip,Clock+Dt*Rate);
	const bool Braking = BrakePressure > .01f || Clock >= Brake-.33;
	BrakeReach = FMath::FInterpConstantTo(BrakeReach,Braking ? 1. : 0.,Dt,3.6);
	const double OldSpeed = Speed;
	const double Previous = Travelled;
	Travelled = Travel(Clock,Passing);
	Distance = StationAt(StartArc+Travelled);
	Speed = Pace(Clock,Passing)*Rate;
	const double PullOver = FMath::SmoothStep(Length-6800.,Length-330.,Distance);
	// A key press and a stick deflection feed the same rate-limited input.
	// Apply it before computing lateral acceleration and body roll.
	Correction.Follow(Steer,1.08,1.,Dt,FMath::Abs(Steer) > .01 ? 1.85 : 1.55);
	const double Target = FMath::Lerp(182.+46.*Correction.Position,Park,PullOver);
	const double LastLateral = Lane.Velocity;
	Lane.Follow(Target,.57,1.,Dt);
	const FVector Center = RoadPoint(Distance,Lane.Position);
	const FVector Ahead = RoadPoint(Distance+300.,Lane.Position);
	const FVector Behind = RoadPoint(Distance-300.,Lane.Position);
	const FVector Forward = (Ahead-Behind).GetSafeNormal2D();
	const double Drift = FMath::Atan2(Lane.Velocity,FMath::Max(Speed,210.));
	const FVector Right(-Forward.Y,Forward.X,0.);
	const double Bend = (Ahead+Behind-2.*Center).Dot(Right)/90000.;
	const double LaneAccel = Dt > 0. ? (Lane.Velocity-LastLateral)/Dt : 0.;
	const double Lateral = Speed*Speed*Bend+LaneAccel;
	const double BrakeForce = Dt > 0. ? (Speed-OldSpeed)/Dt : 0.;
	const double Yaw = Forward.Rotation().Yaw+FMath::RadiansToDegrees(Drift);
	const FRotator Heading(0.,Yaw,0.);
	// Read the sweep of the bend over a longer arc than the chassis.
	// Keep the driver's lane corrections immediate and the tyre contacts local.
	constexpr double Span = 800.;
	const FVector Sweep = RoadPoint(Distance+Span,Lane.Position)+RoadPoint(Distance-Span,Lane.Position)-2.*Center;
	const double SteeringAccel = Speed*Speed*Sweep.Dot(Right)/(Span*Span)+LaneAccel;
	const double K = FMath::Max(230.,Speed);
	const double Lock = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(2.*Axle*SteeringAccel/(K*K))),-3.7,3.7);
	Helm.Follow(Lock,1.14,1.,Dt,3.2);
	WheelAngle += FMath::RadiansToDegrees((Travelled-Previous)/Radius);
	// Four tyre contact heights drive the sprung body independently of wheel spin.
	for (int32 I=0; I<4; ++I)
	{
		FVector& Hub = Feet[I];
		Hub = Center+Heading.RotateVector(FVector(I<2 ? Axle : -Axle,I%2 ? Track : -Track,0.));
		const double S = Distance - (Hub.Y - Center.Y);
		const double SignedOffset = Hub.X - RoadPoint(S,0.).X;
		Hub.Z = RoadPoint(S,SignedOffset).Z+Radius;
		if (PullOver == 0.)
		{
			InnerTrack = FMath::Min(InnerTrack,SignedOffset);
			OuterTrack = FMath::Max(OuterTrack,SignedOffset);
		}
		FHitResult Hit;
		const FVector Up(0.,0.,95.);
		if (RoadSurface.IsValid() && RoadSurface->LineTraceComponent(Hit,Hub+Up,Hub-Up,FCollisionQueryParams(SCENE_QUERY_STAT(Tyre),true)))
		{
			++RoadContacts;
			MaxRelief = FMath::Max(MaxRelief,FMath::Abs(Hit.ImpactPoint.Z+Radius-Hub.Z));
			Hub.Z = Hit.ImpactPoint.Z+Radius;
		}
	}
	const double Front = (Feet[0].Z+Feet[1].Z)*.5;
	const double Back = (Feet[2].Z+Feet[3].Z)*.5;
	const double Side = (Feet[0].Z-Feet[1].Z+Feet[2].Z-Feet[3].Z)*.5;
	Heave.Follow((Front+Back)*.5-Radius,1.64,.46,Dt);
	Pitch.Follow(FMath::RadiansToDegrees(FMath::Atan2(Front-Back,2.*Axle))+.008*BrakeForce,1.34,.56,Dt);
	Roll.Follow(FMath::RadiansToDegrees(FMath::Atan2(Side,2.*Track))-.006*Lateral,1.49,.63,Dt);
	HeadPitch.Follow(Pitch.Position,1.7,.87,Dt);
	HeadRoll.Follow(Roll.Position,1.65,.89,Dt);
	MotorPhase = FMath::Fmod(MotorPhase+Dt*(10.5+8.5*Speed/1650.)*2.*UE_DOUBLE_PI,2.*UE_DOUBLE_PI);
	// Transmit engine vibration through the same chassis pose to the seat, column and hands.
	const double MotorLift = .02*FMath::Sin(MotorPhase)*(1.-FMath::SmoothStep(1.16f,1.54f,ExitTime));
	Body = FTransform(FRotator(Pitch.Position,Yaw,Roll.Position),FVector(Center.X,Center.Y,Heave.Position+MotorLift));
}

void FFellSedan::Present()
{
	using namespace Drive;
	const FVector Center(24.,-36.,86.);
	// An 11:1 ratio near centre eases to rest at the authored grip limits.
	const double Limit = 14.;
	// Settle the wheel before the right hand moves onto the fixed ignition.
	const double Lock = FMath::Clamp(-11.*Helm.Position/Limit,-UE_DOUBLE_HALF_PI,UE_DOUBLE_HALF_PI);
	const double RimAngle = Limit*FMath::Sin(Lock)*(1.-FMath::SmoothStep(.12f,.44f,ExitTime));
	const FQuat Turn(FVector(.91,0.,-.41).GetSafeNormal(),FMath::DegreesToRadians(RimAngle));
	const FTransform Steering(Turn,Center-Turn.RotateVector(Center));
	const float Frame = ExitTime < Drive::LastFrame ? FMath::Min(ExitTime,1.82f) : Drive::LastFrame;
	Eye = Pose(TEXT("Eye"),Frame)*Body;
	for (const auto& Pair : Parts)
	{
		const FName Name = Pair.Key;
		if (!Pair.Value.Mesh.IsValid() || !Pair.Value.Mesh->IsVisible()) { continue; }
		auto* Mesh = Pair.Value.Mesh.Get();
		FTransform Local = Pose(Name,Frame);
		if (Pair.Value.bSteered)
		{
			Local *= Steering;
		}
		if (Name == TEXT("GaugeNeedle"))
		{
			Local.ConcatenateRotation(FRotator(0.,0.,Speed*.036*1.5).Quaternion());
		}
		FTransform World = Local*Body;
		for (int32 I=0; I<4; ++I)
		{
			if (Name != Wheels[I]) { continue; }
			const FRotator Spin(-WheelAngle,Body.Rotator().Yaw+(I<2 ? Helm.Position : 0.),0.);
			World = FTransform(Spin.Quaternion()*Local.GetRotation(),Feet[I]);
		}
		Mesh->SetWorldTransform(World);
	}
	if (Hands && ExitTime > 0.f) { Hands->Animate(Frame); }
	const FVector Contact = UpdatePedals();
	if (Traveler) { Traveler->Drive(Body,Frame,Contact); }
	for (int32 I=0; I<2; ++I)
	{
		const FVector Light = Body.TransformPosition(FVector(231.,I ? 61. : -61.,64.));
		Lamps[I]->SetWorldLocationAndRotation(Light,Body.Rotator()+FRotator(-4.,I ? 2. : -2.,0.));
	}
	// A little diffuse light from the instruments on the key and thumb.
	const float Key = FMath::SmoothStep(.25f,.88f,ExitTime)-FMath::SmoothStep(1.38f,1.9f,ExitTime);
	const FVector Fill = FMath::Lerp(FVector(37.,-8.,109.),FVector(14.,-10.,90.),double(Key));
	Dash->SetWorldLocation(Body.TransformPosition(Fill));
	Dash->SetIntensity(2.5f+Key*1.3f);
}

void FFellSedan::Camera(FMinimalViewInfo& View) const
{
	if (!bLoaded) { return; }
	const double Settle = FMath::SmoothStep(5.4f,Drive::LastFrame,ExitTime);
	View.FOV = FMath::Lerp(91.f,78.f,float(Settle));
	View.Location = Eye.GetLocation();
	View.Rotation = (Eye.GetRotation()*FRotator(LookPitch,LookYaw,0.).Quaternion()).Rotator();
	View.Rotation.Pitch += (1.-Settle)*.53*(HeadPitch.Position-Pitch.Position);
	if (Stag && Glance>0.)
	{
		// A slight lean brings the verge above the bonnet. The forward
		// distance has a soft floor so the head never whips backwards.
		const double Lean = FMath::SmoothStep(-3.85,-1.62,Clock-Passing);
		// Look right from the driver's side of the mirror. A sideways
		// lean under its rim would hide the stag as the car draws level.
		View.Location += Body.TransformVector(FVector(10.+10.*Lean,2.-2.*Lean,11.+2.*Lean))*Glance;
		FVector Target = Body.InverseTransformVector(Stag.GetValue()-View.Location);
		Target.X = 344.+.5*((Target.X-344.)+FMath::Sqrt(FMath::Square(Target.X-344.)+48000.));
		const FRotator Aim = Target.Rotation();
		View.Rotation.Yaw += Glance*FMath::Clamp(Aim.Yaw,0.,FMath::Min(34.,68.-LookYaw));
		View.Rotation.Pitch += Glance*FMath::Clamp(Aim.Pitch+1.85,-12.5,0.);
		View.FOV -= 27.f*float(Glance);
	}
	View.PostProcessSettings.bOverride_VignetteIntensity = true;
	View.PostProcessSettings.VignetteIntensity = .39f+.08f*float(Glance);
	View.Rotation.Roll += .62*(HeadRoll.Position-Roll.Position);
	View.Rotation.Roll *= 1.-Settle;
}

void FFellSedan::FollowSeat(APlayerController& Pad)
{
	// Use the authored eye for both the seated pose and the landing
	// by the driver's door. The walk capsule stays off until outside.
	const FVector Position = Eye.GetLocation()-FVector(0.,0.,Driver.BaseEyeHeight);
	const FRotator Facing = Eye.Rotator();
	Driver.SetActorLocationAndRotation(Position,FRotator(0.,Facing.Yaw,0.),false);
	Pad.SetControlRotation(FRotator(Facing.Pitch,Facing.Yaw,0.));
}

void FFellSedan::Disembark(APlayerController& Pad)
{
	for (const auto& Part : Parts)
	{
		if ((Part.Value.bSleeve || Part.Key == TEXT("KneeLeft") || Part.Key == TEXT("KneeRight")) && Part.Value.Mesh.IsValid())
		{
			Part.Value.Mesh->SetVisibility(false);
		}
	}
	// Parked collision must not belong to the pawn, which ignores its own components.
	AActor* Parked = Driver.GetWorld()->SpawnActor<AActor>();
	auto* Bounds = NewObject<UBoxComponent>(Parked);
	Parked->SetRootComponent(Bounds);
	Bounds->InitBoxExtent(FVector(222.,90.,69.));
	Bounds->SetCollisionProfileName(TEXT("BlockAll"));
	Bounds->SetWorldLocationAndRotation(Body.TransformPosition(FVector(0,0,76)),Body.GetRotation());
	Bounds->RegisterComponent();
	const FVector Position = Driver.GetActorLocation();
	const FRotator Facing = Pad.GetControlRotation();
	Driver.GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Driver.Head = {};
	Driver.Head.LastPosition = Position;
	Driver.ResetFooting();
	Driver.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	UE_LOG(LogTemp,Display,TEXT("Highway: left sedan at %s, facing %.1f"),*Position.ToCompactString(),Facing.Yaw);
}

bool FFellSedan::Tick(APlayerController& Pad,float Dt,FText& Hint)
{
	if (!bLoaded)
	{
		Hint = LOCTEXT("Missing","Vehicle assets missing. Check the game files.");
		HintAlpha = 1.f;
		return false;
	}
	if (!bStarted)
	{
		bStarted = true;
		StartTime = FPlatformTime::Seconds();
		Engine = FellJourneyAudio::StartEngine(Driver);
	}
	float X,Y;
	Pad.GetInputMouseDelta(X,Y);
	auto Axis = [&](FKey Key)
	{
		const float Value = Pad.GetInputAnalogKeyState(Key);
		return FMath::Sign(Value)*FMath::Clamp((FMath::Abs(Value)-.20f)*1.25f,0.f,1.f);
	};
	const float Stick = Axis(EKeys::Gamepad_LeftX);
	const float Pan = Axis(EKeys::Gamepad_RightX), Tilt = Axis(EKeys::Gamepad_RightY);
	const float Trigger = FMath::Max(0.f,Axis(EKeys::Gamepad_LeftTriggerAxis));
	const int32 Keys = Pad.IsInputKeyDown(EKeys::D)-Pad.IsInputKeyDown(EKeys::A);
	const bool BrakeKey = Pad.IsInputKeyDown(EKeys::S);
	const bool UseKey = Pad.WasInputKeyJustPressed(EKeys::E);
	const bool UsePad = Pad.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top);
	const bool PreviousPad = Driver.bPadInput;
	if (UseKey || Keys || BrakeKey || FMath::Abs(X)+FMath::Abs(Y) > .25f) { Driver.bPadInput = false; }
	else if (UsePad || FMath::Abs(Stick)+FMath::Abs(Pan)+FMath::Abs(Tilt)+Trigger > .055f) { Driver.bPadInput = true; }
	if (PreviousPad != Driver.bPadInput) { DeviceTime = 0.f; }
	DeviceTime += Dt;
	const bool Xbox = Driver.bPadInput;
	if (Parked() && (UseKey || UsePad)) { bLeaving = true; }
	if (!bLeaving)
	{
		LookYaw = FMath::Clamp(LookYaw+.38*X+Pan*87.*Dt,-60.,68.);
		const double Down = FMath::Lerp(-64.,-43.,FMath::SmoothStep(45.,68.,FMath::Abs(LookYaw)));
		LookPitch = FMath::Clamp(LookPitch+.38*Y-Tilt*61.*Dt,Down,23.);
	}
	else
	{
		// Return from a free look at rest, then settle into the authored
		// ignition take. Use the ratio of two critically damped samples.
		const double Decay = FMath::Exp(-14.*Dt)*(1.+14.*(ExitTime+Dt))/(1.+14.*ExitTime);
		LookYaw *= Decay;
		LookPitch *= Decay;
	}
	const bool CanBrake = Clock >= 70. && Clock < 89.;
	const float Pressure = CanBrake ? (BrakeKey ? 1.f : Trigger) : 0.f;
	const double Steering = FMath::Clamp(double(Keys+Stick),-1.,1.);
#if !UE_BUILD_SHIPPING
	if (Clock < 8.f && FParse::Param(FCommandLine::Get(),TEXT("ExchangeReview")))
	{
		if (FMath::FloorToInt(Clock*5.) != FMath::FloorToInt((Clock+Dt)*5.))
		{
			UE_LOG(LogTemp,Display,TEXT("Steering: %.2fs raw %.2f filtered %.2f lock %.2f lane %.1f roll %.2f"),
				Clock,Steering,Correction.Position,Helm.Position,Lane.Position,Roll.Position);
		}
	}
#endif
	const double Before = Clock;
	const double LastDistance = Distance;
	const double RightTrack = Lane.Position+Drive::Track;
	++DriveFrames;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Dt*120),1,60);
	for (int32 I=0; I<Steps; ++I)
	{
		const float Step = Dt/Steps;
		BrakePressure = FMath::FInterpConstantTo(BrakePressure,Pressure,Step,1.25f);
		Advance(Step,Steering);
	}
	// Match the two front contacts to the grid's signed distance from the crown.
	const double Left = Feet[0].X - RoadPoint(Distance - (Feet[0].Y - Body.GetLocation().Y), 0.).X;
	const double Right = Feet[1].X - RoadPoint(Distance - (Feet[1].Y - Body.GetLocation().Y), 0.).X;
	TyreTracks.Record(-.5 * (Feet[0].Y + Feet[1].Y), Left, Right);
	// The suspension creaks at the deeper repaired holes. Gravel starts
	// under the first right tyre, before the second crosses the stripe.
	for (double Patch : {56000.,74300.,93200.,126600.})
	{
		if (LastDistance < Patch && Distance >= Patch)
		{
			FellJourneyAudio::At(Driver,TEXT("Springs"),Feet[1],.32f);
		}
	}
	if (RightTrack < 394. && Lane.Position+Drive::Track >= 394.)
	{
		FellJourneyAudio::Play(Driver,TEXT("Gravel"),.61f);
	}
	if (Before < Drive::Trip && Clock >= Drive::Trip)
	{
		Driver.Pulse(.075f,.02f,.14f);
		UE_LOG(LogTemp,Display,TEXT("Highway: stopped at %s, distance %.1f, speed %.1f"),
			*Body.GetLocation().ToCompactString(),Travelled,Speed);
		UE_LOG(LogTemp,Display,TEXT("Highway: rolling tyre centers %.1f to %.1f cm right of divider before pull-off"),InnerTrack,OuterTrack);
		for (const auto& Mirror : Mirrors)
		{
			if (Mirror.VisibleTime <= 0.f) { continue; }
			UE_LOG(LogTemp,Display,TEXT("Highway: %s %.1f Hz over %.1f s visible, longest interval %.1f ms"),
				*GetNameSafe(Mirror.Surface.Get()),Mirror.Captures/Mirror.VisibleTime,Mirror.VisibleTime,1000.f*Mirror.LongestGap);
		}
		UE_LOG(LogTemp,Display,TEXT("Highway: %d mirrors, %d captures, %d tyre contacts, peak relief %.2f cm, %.1f FPS over %.1f s"),
			Mirrors.Num(),MirrorUpdates,RoadContacts,MaxRelief,DriveFrames/(FPlatformTime::Seconds()-StartTime),FPlatformTime::Seconds()-StartTime);
	}
	if (Stag)
	{
		const double Remaining = Passing-Clock;
		const double Weight = (1.-FMath::SmoothStep(4.,5.4,Remaining))*FMath::SmoothStep(-.65,1.25,Remaining);
		// Yield the automatic glance and its zoom to a deliberate look
		// around the cabin, including a glance down at the instruments.
		const double Away = FMath::Max(FMath::SmoothStep(15.,49.,FMath::Abs(LookYaw)),
			FMath::SmoothStep(9.,31.,FMath::Abs(LookPitch)));
		Attention = FMath::Lerp(Attention,1.-Away,1.-FMath::Exp(-14.*Dt));
		Glance = Weight*Attention;
		Forewarning = Weight;
#if !UE_BUILD_SHIPPING
		for (double At : {Passing-9.,Passing-4.,Passing-1.5,Passing+6.5})
		{
			if (Before < At && Clock >= At)
			{
				UE_LOG(LogTemp,Display,TEXT("Highway: t=%.2f, stag in %.2fs, speed %.2f km/h, focus %.2f"),
					Clock,Remaining,Speed*.036,Glance);
			}
		}
#endif
		if (Before < Passing-3.38 && Remaining <= 3.38)
		{
			FellJourneyAudio::Play(Driver,TEXT("Forewarning"),1.05f);
			UE_LOG(LogTemp,Display,TEXT("Highway: stag at %.3f s, speed %.1f cm/s"),Clock,Speed);
		}
	}
	const float Last = ExitTime;
	if (bLeaving) { ExitTime += Dt; }
	auto Event = [&](float At) { return Last < At && ExitTime >= At; };
	if (Engine.IsValid() && ExitTime <= 1.20f)
	{
		const float RPM = float(Speed/1650.);
		Engine->SetPitchMultiplier(.72f+.28f*RPM);
		Engine->SetVolumeMultiplier((.21f+.26f*RPM)*(1.f-.41f*float(Forewarning))*UFellSoundscape::EffectsVolumeFor(Driver.GetWorld()));
	}
	if (Event(1.2f))
	{
		if (Engine.IsValid()) { Engine->FadeOut(.33f,0.f); }
		FellJourneyAudio::Play(Driver,TEXT("Key"));
		Driver.Pulse(.08f,.14f,.13f);
		for (auto& Lamp : Lamps) { Lamp->SetVisibility(false); }
	}
	// Finish releasing the key before fading. Both poses are on the same
	// road in GreenForest. Skip the hinge take under the opaque frame.
	if (Event(Drive::Black)) { FellJourneyAudio::Play(Driver,TEXT("Open"),.36f); }
	Driver.Soundscape->StoryAmbience = .09f+.91f*FMath::SmoothStep(2.08f,Drive::Outside,ExitTime);
	if (Event(Drive::Outside))
	{
		FellJourneyAudio::Play(Driver,TEXT("Shut"),.55f);
		Driver.Pulse(.17f,.08f,.11f);
		ExitTime = Drive::LastFrame;
	}
	Present();
	FollowSeat(Pad);
	Air->Tick(Body,float(Speed),Dt);
	if (Mist.IsValid())
	{
		const float Clear = FMath::SmoothStep(Drive::Black,Drive::Outside,ExitTime);
		const float Bank = .037f * (1.f+FMath::Sin(float(Distance*.000146)));
		Mist->SetFogDensity(FMath::Lerp(.237f+Bank,.117f,Clear));
		Mist->SetVolumetricFogExtinctionScale(FMath::Lerp(3.42f,2.12f,Clear));
		Mist->SetFogInscatteringColor(FMath::Lerp(FLinearColor(.12f,.193f,.215f),FLinearColor(.073f,.145f,.164f),Clear));
	}
	FMinimalViewInfo View;
	Camera(View);
	Reflect(View.Location,View.Rotation,View.FOV,Dt);
	HintAlpha = 0.f;
	if (Parked() || (bLeaving && ExitTime < .22f))
	{
		ParkTime += Dt;
		Hint = Xbox ? LOCTEXT("LeavePad","[Y] Switch off engine and get out") : LOCTEXT("Leave","[E] Switch off engine and get out");
		HintAlpha = FMath::SmoothStep(.05f,.43f,ParkTime)*(1.f-FMath::SmoothStep(0.f,.22f,ExitTime));
	}
	else if (CanBrake)
	{
		Hint = Xbox ? LOCTEXT("BrakePad","[LT] Brake") : LOCTEXT("Brake","[S] Brake");
		HintAlpha = FMath::SmoothStep(70.,71.,Clock)*(1.-FMath::SmoothStep(84.,87.,Clock));
	}
	else if (Clock < 68. && (Clock < 7. || DeviceTime < 3.5f))
	{
		Hint = Xbox ? LOCTEXT("WheelPad","[LS] Steer   [RS] Look around") :
			LOCTEXT("Wheel","[A / D] Steer   [Mouse] Look around");
		HintAlpha = FMath::SmoothStep(1.95,2.6,Clock)*(1.-FMath::SmoothStep(66.,68.,Clock))*
			(1.-FMath::SmoothStep(5.5,7.,Clock)*FMath::SmoothStep(2.5f,3.5f,DeviceTime));
	}
	if (ExitTime < Drive::LastFrame) { return false; }
	Dash->SetVisibility(false);
	Disembark(Pad);
	return true;
}

#undef LOCTEXT_NAMESPACE
