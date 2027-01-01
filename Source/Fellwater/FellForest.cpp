#include "FellForest.h"

#include "FellCubeMotion.h"
#include "FellEpilogue.h"
#include "FellForestFlock.h"
#include "FellForestHollow.h"
#include "FellJourneyAudio.h"
#include "FellLeafContact.h"
#include "FellSedan.h"
#include "FellSoundscape.h"
#include "FellUnderbrush.h"
#include "FellWalkerBody.h"
#include "Fellwater.h"
#include "Camera/CameraTypes.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWave.h"
#include "StaticMeshResources.h"

#define LOCTEXT_NAMESPACE "FellForest"

FFellForest::FFellForest(AFellwaterWalker& Owner, const FFellSedan& Sedan)
	: Knight(Owner), Car(Sedan)
{
	UWorld* World = Knight.GetWorld();
	if (!Knight.EncounterMesh) { Knight.EncounterMesh = PreloadVisitor(); }
	Flock = MakeShared<FFellForestFlock>(Knight);
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		auto* Part = It->GetStaticMeshComponent();
		if (It->ActorHasTag(TEXT("Terrain"))) { Terrain = Part; }
		const auto* Surface = Part->GetMaterial(0);
		if (Surface && Surface->GetMaterial() && Surface->GetMaterial()->GetFName() == TEXT("M_Rainbreak"))
		{
			Clouds = Part->CreateDynamicMaterialInstance(0);
		}
	}
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		Sun = It->FindComponentByClass<UDirectionalLightComponent>();
		if (Sun.IsValid())
		{
			SunPower = Sun->Intensity;
			DaySunColor = Sun->GetLightColor();
			break;
		}
	}
	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		Sky = It->GetLightComponent();
		SkyPower = Sky->Intensity;
		break;
	}
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		Fog = It->GetComponent();
		DayFogDensity = Fog->FogDensity;
		DayFogColor = Fog->FogInscatteringLuminance;
		break;
	}

	Entry = OnTrail(FVector(6100.,-550.,420.));
	Bend = OnTrail(FVector(5850.,-48.,332.));
	// Approach from behind the two pines on the left. Measure the curve
	// once, so advancing a paw by one stride also advances the body by one.
	const FVector A(6124.,-325.,436.), B(6030.,-112.,380.);
	for (int32 I=0; I<=32; ++I)
	{
		const double T = I/32., U = 1.-T;
		const FVector Point = Entry*(U*U*U)+A*(3.*U*U*T)+B*(3.*U*T*T)+Bend*(T*T*T);
		const double Distance = I ? Along.Last()+FVector::Dist2D(Route.Last(),Point) : 0.;
		Route.Add(Point);
		Along.Add(Distance);
	}
	ClearBend();
	DressTurn();
	Flashlight = Car.Find(TEXT("Flashlight"));
	Reach = Car.Find(TEXT("Reach"));
	Walker = Car.Traveler;
	auto* Torch = NewObject<USpotLightComponent>(&Knight);
	Torch->SetIntensityUnits(ELightUnits::Candelas);
	Torch->SetIntensity(0.f);
	Torch->SetAttenuationRadius(1780.f);
	Torch->SetSourceRadius(1.2f);
	Torch->SetInnerConeAngle(10.f);
	Torch->SetOuterConeAngle(27.f);
	Torch->SetSpecularScale(.54f);
	// Fog history follows the camera, not a swinging spotlight. Keep the
	// atmospheric fog but don't accumulate the moving cone in it.
	Torch->SetVolumetricScatteringIntensity(0.f);
	Torch->SetLightColor(FLinearColor(1.f,.90f,.73f));
	Torch->SetCastShadows(true);
	// Close to a trunk or rock, the simplified ray tracing mesh can be
	// outside the visible surface. Rasterise the actual Nanite casters.
	Torch->SetCastRaytracedShadows(ECastRayTracedShadow::Disabled);
	Torch->RegisterComponent();
	Beam = Torch;
	auto Bounce = [&](float Radius, FLinearColor Tint)
	{
		auto* Lamp = NewObject<UPointLightComponent>(&Knight);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(0.f);
		Lamp->SetCastShadows(false);
		Lamp->SetAttenuationRadius(Radius);
		Lamp->SetLightColor(Tint);
		Lamp->SetSourceRadius(3.f);
		Lamp->SetSpecularScale(0.f);
		Lamp->SetVolumetricScatteringIntensity(0.f);
		Lamp->RegisterComponent();
		return Lamp;
	};
	Spill = Bounce(72.f, FLinearColor(.86f,.91f,1.f));
	Spill->SetSourceRadius(5.f);
	Spill->SetSpecularScale(.17f);
	Glow = Bounce(112.f, FLinearColor(.34f,.55f,1.f));
	auto* Mirror = NewObject<UStaticMeshComponent>(&Knight);
	Mirror->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Dale/Storm/SM_Obsidian.SM_Obsidian")));
	auto* Surface = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_ForestObsidian.M_ForestObsidian"));
#if WITH_EDITOR
	// The first masked draw can otherwise use the checkerboard while the
	// editor builds the missing permutations. Do this once behind loading.
	if (Surface) { Surface->EnsureIsComplete(); }
#endif
	Mirror->SetMaterial(0,Surface);
	Mirror->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mirror->SetGenerateOverlapEvents(false);
	Mirror->SetCastShadow(false);
	Mirror->SetVisibleInRayTracing(false);
	Mirror->SetVisibility(false);
	Mirror->RegisterComponent();
	Cube = Mirror;
	Obsidian = Mirror->CreateDynamicMaterialInstance(0);
	if (Obsidian.IsValid()) { Obsidian->SetScalarParameterValue(TEXT("Condense"),0.f); }
	auto* Dust = NewObject<UInstancedStaticMeshComponent>(&Knight);
	Dust->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
	Dust->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_StarDust.M_StarDust")));
	Dust->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dust->SetCanEverAffectNavigation(false);
	Dust->SetCastShadow(false);
	Dust->SetVisibleInRayTracing(false);
	Dust->RegisterComponent();
	Stars = Dust;
	UE_LOG(LogTemp, Display, TEXT("Blackwater: trail prepared, flashlight=%d, sun=%d, sky=%d, trail=%d"),
		Flashlight.IsValid(), Sun.IsValid(), Clouds.IsValid(), Terrain.IsValid());
}

void FFellForest::ClearBend()
{
	// Sample the same line as the winding Blackwater path. Work in world
	// height above the actual tread, which rises nearly five metres.
	const FVector2D Stations[] = {{2200,-20},{2300,-67},{2700,-225},{3000,-256},{3400,-180},
		{3800,-153},{4200,-50},{4600,130},{5000,205},{5400,135},{5900,-60},{6250,-170}};
	TArray<FVector> Trail;
	int32 Segment = 1;
	for (double X=2200.; X<=6250.; X+=50.)
	{
		while (X > Stations[Segment].X) { ++Segment; }
		const FVector2D A = Stations[Segment-1], B = Stations[Segment];
		const double Y = FMath::Lerp(A.Y,B.Y,(X-A.X)/(B.X-A.X));
		Trail.Add(OnTrail(FVector(X,Y,175.)));
	}
	auto Tread = [&](double X) -> const FVector&
	{
		return Trail[FMath::Clamp(FMath::RoundToInt((X-2200.)/50.),0,Trail.Num()-1)];
	};
	int32 Moved = 0;
	for (TActorIterator<AActor> It(Knight.GetWorld()); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(*It);
		for (auto* Group : Groups)
		{
			const UStaticMesh* Mesh = Group->GetStaticMesh();
			if (!Mesh) { continue; }
			const FString Name = Mesh->GetName();
			const bool Tree = Name.StartsWith(TEXT("spruce_")) || Name.StartsWith(TEXT("tree_small"));
			const bool Wood = Name.StartsWith(TEXT("SM_BrokenPine")) || Name == TEXT("SM_MossyLog")
				|| Name == TEXT("SM_FallenFirTree") || Name.StartsWith(TEXT("SM_ForestRoots"));
			const bool Stone = Name == TEXT("SM_HovsBeachRock") || Name.StartsWith(TEXT("SM_MossyStonesPack_"));
			if (!Stone && !Tree && !Wood && !Name.StartsWith(TEXT("SM_Icelandic")) && Name != TEXT("SM_MossyEmbankmentB")) { continue; }
			const auto* Data = Mesh->GetRenderData();
			const auto* Lod = Data ? Data->GetCurrentFirstLOD(0) : nullptr;
			if (!Lod) { continue; }
			const auto& Branches = Lod->VertexBuffers.PositionVertexBuffer;
			const bool Readable = Branches.GetAllowCPUAccess() && Branches.GetVertexData();
			const FBox Local = Mesh->GetBoundingBox();
			bool Changed = false;
			for (int32 I=0; I<Group->GetInstanceCount(); ++I)
			{
				FTransform Pose;
				if (!Group->GetInstanceTransform(I,Pose,true)) { continue; }
				const FVector Root = Pose.GetLocation();
				if (Root.X < 1600. || Root.X > 6970. || FMath::Abs(Root.Y) > 1100.) { continue; }
				if (Stone && (Root.X < 5210. || !Group->IsQueryCollisionEnabled())) { continue; }
				const FVector& Center = Tread(Root.X);
				const FBox Bounds = Local.TransformBy(Pose);
				if (Bounds.Max.X < 2200. || Bounds.Min.X > 6250. || Bounds.Max.Z < Center.Z+6.
					|| Bounds.Min.Z > Center.Z+260. || Bounds.Min.Y > Center.Y+400. || Bounds.Max.Y < Center.Y-400.) { continue; }
				const double Side = Root.Y < Center.Y ? -1. : 1.;
				double Clearance = 0.;
				auto Check = [&](const FVector& P)
				{
					if (P.X < 2200. || P.X > 6360.) { return; }
					const FVector& Path = Tread(P.X);
					if (P.Z < Path.Z+(Tree ? -20. : Stone ? 9. : 4.) || P.Z > Path.Z+236.) { return; }
					const double Width = P.X > 5160. ? 134. : 86.;
					if (P.X <= 5950.) { Clearance = FMath::Max(Clearance,Width-Side*(P.Y-Path.Y)); }
					if (P.X < 5730. || P.Y > 115. || P.Y < -745.) { return; }
					// Keep solid roots and long branches outside the turning
					// shoulders, including the uphill hind foot at entry.
					for (int32 K=0; K<Route.Num(); K+=2)
					{
						const double Span = 118.*118.-FMath::Square(P.X-Route[K].X);
						if (Span > 0.)
						{
							Clearance = FMath::Max(Clearance,FMath::Sqrt(Span)-Side*(P.Y-Route[K].Y));
						}
					}
				};
				if (Readable)
				{
					for (uint32 J=0; J<Branches.GetNumVertices(); ++J)
					{
						Check(Pose.TransformPosition(FVector(Branches.VertexPosition(J))));
					}
				}
				else if (Tree)
				{
					// Cooked meshes can have no CPU vertex buffer. Reserve the
					// bottom skirt, not the projected area of the upper canopy.
					const double Radius = FMath::Min(235.,Bounds.GetExtent().Y*.82);
					Check(FVector(Root.X,Root.Y-Side*Radius,Center.Z+105.));
				}
				else if (Bounds.Min.Z < Center.Z+217.)
				{
					for (double X=Bounds.Min.X; X<=Bounds.Max.X; X+=25.)
					{
						Check(FVector(X,Side>0 ? Bounds.Min.Y : Bounds.Max.Y,Bounds.Max.Z));
					}
				}
				if (Clearance <= 0.) { continue; }
				const FVector Shift(0.,Side*(Clearance+6.),0.);
				Pose.SetLocation(Root+Shift+FVector(0.,0.,OnTrail(Root+Shift).Z-OnTrail(Root).Z));
				if (Group->UpdateInstanceTransform(I,Pose,true,false,true)) { ++Moved; Changed = true; }
			}
			if (Changed) { Group->MarkRenderStateDirty(); }
		}
	}
	UE_LOG(LogTemp,Display,TEXT("Blackwater: adjusted %d crowns and solid props along the trail"),Moved);
}

void FFellForest::DressTurn()
{
	// A short spur of the bank separates the two runs of trail. The
	// trunks and their low crowns stay here even before the flashlight.
	TMap<FName,UInstancedStaticMeshComponent*> Stand;
	for (TActorIterator<AActor> It(Knight.GetWorld()); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Batches(*It);
		for (auto* Batch : Batches)
		{
			if (!Batch->GetStaticMesh() || Batch->GetMobility() != EComponentMobility::Static || !Batch->GetInstanceCount()) { continue; }
			const FName Name = Batch->GetStaticMesh()->GetFName();
			if (!Stand.Contains(Name) || Batch->IsQueryCollisionEnabled()) { Stand.Add(Name,Batch); }
		}
	}
	int32 Placed = 0;
	auto Set = [&](FName Name, double X, double Y, double Height, double Width, double Yaw)
	{
		auto* Batch = Stand.FindRef(Name);
		if (!Batch) { return; }
		const FBox Bounds = Batch->GetStaticMesh()->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		const double Breadth = Width / FMath::Max(Size.X,Size.Y);
		const FVector Scale(Breadth,Breadth,Height/Size.Z);
		const FRotator Facing(0.,Yaw,0.);
		FVector Root = OnTrail(FVector(X,Y,370.));
		if (Name == TEXT("SM_IcelandicBoulder"))
		{
			Root -= Facing.RotateVector(FVector(Bounds.GetCenter().X,Bounds.GetCenter().Y,Bounds.Min.Z)*Scale);
			Root.Z -= Height*.19;
		}
		else { Root.Z -= Height*.041; }
		Batch->AddInstance(FTransform(Facing,Root,Scale),true);
		++Placed;
	};
	// Solid cover across the entry sight line, a broken fringe at its
	// near edge, and a staggered second row beyond the creature.
	Set(TEXT("SM_IcelandicBoulder"),5840,-310,302,245,117);
	Set(TEXT("spruce_half_01"),5830,-202,1535,421,-80);
	Set(TEXT("SM_Bush_A"),5790,-238,274,218,31);
	Set(TEXT("spruce_half_02"),5891,-249,1580,435,174);
	Set(TEXT("spruce_half_01"),5978,-351,1350,360,-46);
	Set(TEXT("spruce_small_02"),5841,-204,288,167,23);
	Set(TEXT("spruce_small_02"),5930,-312,356,195,-28);
	Set(TEXT("SM_Bush_A"),5917,-259,245,185,122);
	Set(TEXT("SM_Bush_C"),5820,-184,167,132,33);
	Set(TEXT("SM_FernB_03"),5813,-127,95,93,168);
	Set(TEXT("SM_Bush_C"),5993,-395,256,169,-118);
	Set(TEXT("spruce_small_02"),6204,59,431,230,-71);
	Set(TEXT("spruce_half_02"),6255,148,1508,461,11);
	Set(TEXT("spruce_small_02"),6300,-74,424,204,138);
	Set(TEXT("SM_Bush_A"),6176,14,207,150,93);
	UE_LOG(LogTemp,Display,TEXT("Blackwater: %d fixed plants and stones around the hidden turn"),Placed);
}

void FFellForest::GatherClouds(float Amount)
{
	// The daytime playtest grade raised the captured sky to 2.09 and the
	// sun to 5.71 lux. Fade in stops so the middle of the change is visible.
	// Leave the exposure fixed for the flashlight and the Hollow's cube.
	const float Direct = FMath::Exp2(-4.6f * Amount);
	const float Diffuse = FMath::Exp2(-2.63f * Amount * (.76f + .24f * Amount));
	if (RainFront.IsValid()) { RainFront->SetScalarParameterValue(TEXT("Thickness"),.038f*Amount); }
	if (Clouds.IsValid()) { Clouds->SetScalarParameterValue(TEXT("Skylight"),.83f*Direct); }
	if (Sun.IsValid())
	{
		Sun->SetIntensity(SunPower * Direct);
		Sun->SetLightColor(FMath::Lerp(DaySunColor, FLinearColor(.51f,.69f,1.f), Amount));
	}
	if (Sky.IsValid()) { Sky->SetIntensity(SkyPower * Diffuse); }
	if (Fog.IsValid())
	{
		Fog->SetFogDensity(FMath::Lerp(DayFogDensity,.139f,Amount));
		Fog->SetFogInscatteringColor(FMath::Lerp(DayFogColor,FLinearColor(.009f,.019f,.039f),Amount));
	}
}

bool FFellForest::Tick(APlayerController& Pad, float Dt, bool Use)
{
	Hint = FText::GetEmpty();
	const FVector Here = Knight.GetActorLocation();
	if (Crows < 0.f && Here.X >= 1165.)
	{
		Crows = 0.f;
		RainFront = FellCloudBank(Knight.GetWorld(), FVector(5950.,-850.,10900.));
		Knight.Pulse(.24f,.37f,.19f);
		FellJourneyAudio::Play(Knight, TEXT("Crows"));
		UE_LOG(LogTemp, Display, TEXT("Blackwater: crows at %s"), *Here.ToCompactString());
	}
	float Cover = 0.f;
	if (Crows >= 0.f)
	{
		Crows += Dt;
		if (Flock && !Flock->Fly(Crows)) { Flock.Reset(); }
		Cover = FMath::SmoothStep(.52f,4.7f,Crows);
		if (Crows - Dt < 4.7f)
		{
			GatherClouds(Cover);
			if (Crows >= 4.7f && Sun.IsValid() && Sky.IsValid())
			{
				UE_LOG(LogTemp,Display,TEXT("Blackwater: night sun %.3f lux, sky %.3f"),Sun->Intensity,Sky->Intensity);
			}
		}
	}
	ReadLightInput(Pad,Dt,Use);
	UpdateFlashlight(Dt);
	// Stop only at the narrow crest beyond the windfall. Drawing the light
	// anywhere else on the path must never put a figure in its beam.
	if (CanMove() && Here.X >= 5380. && !Knight.GetCharacterMovement()->IsFalling())
	{
		if (Here.X <= 5540. && FMath::Abs(Here.Y - (135.-.36*(Here.X-5400.))) <= 94.)
		{
			bAtBend = true;
			Knight.GetCharacterMovement()->StopMovementImmediately();
		}
		else if (Draw >= DrawReady && bLightOn) { Hint = LOCTEXT("Trail", "Return to the bend in the trail"); }
	}
	// Keep mouse and stick look available throughout the off-screen steps.
	if (bAtBend && Encounter < 0.f)
	{
		Knight.StopJumping();
		Knight.ConsumeMovementInputVector();
	}
	// Let a pending tap or hold finish before the first twig commits us to the encounter.
	if (bAtBend && Draw >= DrawReady && bLightOn && LightBlend >= 1.f && LightHold < 0.f && Encounter < 0.f)
	{
		if (Rustle < 0.f)
		{
			Rustle = 0.f;
			FellJourneyAudio::At(Knight,TEXT("Twig"),Entry+FVector(-68.,-175.,52.),.79f);
			UE_LOG(LogTemp,Display,TEXT("Blackwater: first sound at %s after %.2fs with torch, visitor=%d"),
				*Here.ToCompactString(),Draw,int32(Visitor.IsValid()));
		}
		const float Previous = Rustle;
		Rustle += Dt;
		if (Previous < .91f && Rustle >= .91f) { FellJourneyAudio::Steps(Knight,Entry+FVector(-25.,-116.,8.),.26f,3); }
		if (Previous < 2.24f && Rustle >= 2.24f) { FellJourneyAudio::Steps(Knight,Entry+FVector(8.,-48.,8.),.37f,1); }
		if (Rustle >= 3.65f)
		{
			PrepareVisitor();
			if (Visitor) { BeginApproach(); }
		}
	}
	const float Quiet = FMath::SmoothStep(4800.f,5380.f,float(Here.X))*FMath::SmoothStep(.1f,DrawReady,Draw);
	const float Ambience = Crows < 0.f ? 1.f - .26f*FMath::SmoothStep(805.f,1165.f,float(Here.X)) : .74f - .26f*Cover;
	Knight.Soundscape->StoryAmbience = Ambience - .12f*Quiet;
	if (Encounter >= 0.f)
	{
		Approach(Pad, Dt);
		if (OffersCube())
		{
			Hint = Knight.bPadInput ? LOCTEXT("TakePad", "[Y] Take the cube") : LOCTEXT("Take", "[E] Take the cube");
			if (Use)
			{
				Transfer = Visitor->OnPalm();
				ReachSeconds = Take = 0.f;
				Hint = FText::GetEmpty();
				UE_LOG(LogTemp,Display,TEXT("Blackwater: reaching at %.2f s"),Encounter);
			}
		}
	}
	if (Take >= 0.f)
	{
		const float PreviousTake = Take;
		ReachSeconds += Dt;
		Take = TakeTime();
		if (PreviousTake < FFellForestHollow::ContactTime && Take >= FFellForestHollow::ContactTime)
		{
			Knight.Pulse(.21f,.13f,.35f);
			const float Volume = UFellSoundscape::EffectsVolumeFor(Knight.GetWorld());
			auto* Sound = LoadObject<USoundWave>(nullptr,TEXT("/Game/Dale/Storm/CubeFlash.CubeFlash"));
			if (Sound) { UGameplayStatics::PlaySound2D(&Knight,Sound,.72f*Volume,.87f,0.f,nullptr,&Knight,false); }
			UE_LOG(LogTemp,Display,TEXT("Blackwater: cube accepted after %.3f s, palm drift %.3f cm"),
				ReachSeconds,FVector::Distance(Visitor->OnPalm(),Transfer));
		}
		if (PreviousTake < 1.18f && Take >= 1.18f) { FellJourneyAudio::Play(Knight,TEXT("DrawnIn"),.45f); }
		if (PreviousTake < 1.2f && Take >= 1.2f)
		{
			const float Volume = UFellSoundscape::EffectsVolumeFor(Knight.GetWorld());
			auto* Sound = LoadObject<USoundWave>(nullptr,TEXT("/Game/Dale/Storm/CubePull.CubePull"));
			if (Sound) { UGameplayStatics::PlaySound2D(&Knight,Sound,.58f*Volume,1.03f,0.f,nullptr,&Knight,false); }
			Knight.Pulse(.19f,.46f,.58f);
		}
		Knight.Soundscape->StoryAmbience = .36f*(1.f - FMath::SmoothStep(.6f,1.55f,Take));
	}
	GuideTrail(Dt);
	Walker->Tick(Dt,Knight.Head.Steps,Knight.Head.Gait,HasFlashlight(),Take >= 0.f,ReachWeight());
	if (Knight.Head.TravelerFootfall > 0.f)
	{
		const bool Left = Knight.Head.Steps >= 1.;
		const FVector Ball = Walker->BootContact(Left);
		Knight.Soundscape->Footfall(Knight.Head.TravelerFootfall, Ball);
		// The traveler reports the ball of the foot. Centre the tread behind
		// it and keep soft-ground prints off the paved carriageway.
		const FVector Toe = FRotator(0., Knight.GetControlRotation().Yaw, 0.).Vector();
		const FVector Center = Ball - Toe * 5.;
		if (Knight.LeafContact.IsValid() && Knight.GetCharacterMovement()->IsMovingOnGround() &&
			(FMath::Abs(Center.Y) > 7600. || FMath::Abs(Center.X + 960.) > 386.))
		{
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(TravelerPrint), true, &Knight);
			FHitResult Floor;
			if (Knight.GetWorld()->LineTraceSingleByChannel(Floor, Center + FVector(0.,0.,18.),
				Center - FVector(0.,0.,32.), ECC_Pawn, Query) && Knight.GetCharacterMovement()->IsWalkable(Floor))
			{
				Knight.LeafContact->PlantBoot(Floor, Toe, Left, Knight.Head.TravelerFootfall, true);
			}
		}
	}
	if (HasFlashlight())
	{
		FMinimalViewInfo View;
		Knight.CalcCamera(0,View);
		const FTransform Eye(View.Rotation,View.Location);
		UpdateGrip(Dt);
		UpdateTorch(Eye,Dt);
		if (Visitor && Encounter >= Manifest) { CarryCube(Eye); }
		Walker->FitSleeves(Take);
	}
	Car.AnimateGrips(Draw,Take);
	if (Take < 2.55f) { return false; }
	Brush.Reset();
	return true;
}

// Drive the rig, sound, palm release and camera from the same clip time.
// Respond on the first frame, brake into contact, then take the weight.
float FFellForest::TakeTime(float Ahead) const
{
	if (ReachSeconds < 0.f) { return -1.f; }
	const float T = ReachSeconds + Ahead;
	constexpr float Grip = FFellForestHollow::ContactTime;
	constexpr float Seat = 1.08f;
	if (T < Seat)
	{
		const float U = T / Seat;
		return Grip * U * (1.f + U * (1.f - U));
	}
	const float Lift = FMath::Max(0.f,T - Seat - .105f);
	const float Ramp = FMath::Min(Lift,.18f);
	return Grip + .5f * Ramp * Ramp / .18f + Lift - Ramp;
}

void FFellForest::GuideTrail(float Dt)
{
	// Begin at the car door, not when the walking rig is preloaded on the highway.
	if (OnFootSeconds == 0.f) { FirstLook = Knight.GetControlRotation().Vector(); }
	OnFootSeconds += Dt;
	if (!Knight.GetPendingMovementInputVector().IsNearlyZero()) { MoveSeconds += Dt; }
	bLooked |= FirstLook.Dot(Knight.GetControlRotation().Vector()) < .996;

	HintAlpha = 1.f;
	if (!Hint.IsEmpty() || !CanControlLight()) { return; }
	const bool Pad = Knight.bPadInput;
	if (bAtBend && WantsLight())
	{
		// The lit beam is required at the crest, even for a player who stowed it earlier.
		if (HasFlashlight()) { Hint = Pad ? LOCTEXT("BeamPad","[Y] Turn on flashlight") : LOCTEXT("Beam","[E] Turn on flashlight"); }
		else { Hint = Pad ? LOCTEXT("DrawPad","[Y] Draw flashlight") : LOCTEXT("Draw","[E] Draw flashlight"); }
		return;
	}
	if (HasFlashlight())
	{
		// Spend this budget only with the hand free to respond, across all draws.
		const bool ShowOn = !bLightOn && !bRelit;
		if ((bStowed && bSwitchedOff && !ShowOn) || LampHintSeconds >= 7.f) { return; }
		LampHintSeconds += Dt;
		HintAlpha = FMath::SmoothStep(0.f,.22f,LampHintSeconds)*(1.f-FMath::SmoothStep(6.55f,7.f,LampHintSeconds));
		if (ShowOn && !bStowed)
		{
			Hint = Pad ? LOCTEXT("RelightPad","Tap [Y] to turn on    Hold [Y] to stow") :
				LOCTEXT("Relight","Tap [E] to turn on    Hold [E] to stow");
		}
		else if (ShowOn) { Hint = Pad ? LOCTEXT("BeamPad","[Y] Turn on flashlight") : LOCTEXT("Beam","[E] Turn on flashlight"); }
		else if (bStowed) { Hint = Pad ? LOCTEXT("OffPad","Tap [Y] to turn off") : LOCTEXT("Off","Tap [E] to turn off"); }
		else if (bSwitchedOff)
		{
			Hint = Pad ? LOCTEXT("StowPad","Hold [Y] to stow flashlight") : LOCTEXT("Stow","Hold [E] to stow flashlight");
		}
		else
		{
			Hint = Pad ? LOCTEXT("LampPad","Tap [Y] to turn off    Hold [Y] to stow") :
				LOCTEXT("Lamp","Tap [E] to turn off    Hold [E] to stow");
		}
		return;
	}
	if (OnFootSeconds < .75f) { return; }
	const bool Moved = MoveSeconds >= .18f;
	if (!WantsLight() && OnFootSeconds < 6.f && (!Moved || !bLooked))
	{
		HintAlpha = FMath::SmoothStep(.75f,1.02f,OnFootSeconds)*(1.f-FMath::SmoothStep(5.56f,6.f,OnFootSeconds));
		if (Moved) { Hint = Pad ? LOCTEXT("LookPad","[RS] Look around") : LOCTEXT("Look","[Mouse] Look around"); }
		else if (bLooked) { Hint = Pad ? LOCTEXT("MovePad","[LS] Move") : LOCTEXT("Move","[WASD] Move"); }
		else { Hint = Pad ? LOCTEXT("WalkPad","[LS] Move    [RS] Look around") : LOCTEXT("Walk","[WASD] Move    [Mouse] Look around"); }
		return;
	}
	if (!bStowed && (WantsLight() || (OnFootSeconds >= 3.f && OnFootSeconds < 11.f)))
	{
		Hint = Pad ? LOCTEXT("DrawPad","[Y] Draw flashlight") : LOCTEXT("Draw","[E] Draw flashlight");
		if (!WantsLight()) { HintAlpha = FMath::SmoothStep(3.f,3.3f,OnFootSeconds)*(1.f-FMath::SmoothStep(10.58f,11.f,OnFootSeconds)); }
	}
}

void FFellForest::ReadLightInput(APlayerController& Pad, float Dt, bool Use)
{
	if (!Use && LightHold < 0.f) { return; }
	if (!CanControlLight() || !FApp::HasFocus())
	{
		CancelLightInput();
		return;
	}
	if (!HasFlashlight())
	{
		Draw = 0.f;
		LastAim = Knight.GetControlRotation();
		UE_LOG(LogTemp, Display, TEXT("Blackwater: drawing flashlight"));
		return;
	}
	// Track the initiating button even if a look or movement axis changes the HUD device.
	if (LightHold < 0.f)
	{
		bHoldPad = !Pad.WasInputKeyJustPressed(EKeys::E);
		LightHold = 0.f;
	}
	const FKey& Button = bHoldPad ? EKeys::Gamepad_FaceButton_Top : EKeys::E;
	if (Pad.WasInputKeyJustReleased(Button))
	{
		if (bLightOn) { bSwitchedOff = true; }
		else { bRelit = true; }
		SwitchLight(!bLightOn);
		CancelLightInput();
	}
	else if (!Pad.IsInputKeyDown(Button)) { CancelLightInput(); }
	else
	{
		LightHold += Dt;
		if (LightHold >= .45f)
		{
			CancelLightInput();
			SwitchLight(false);
			bHolstering = true;
			Draw = DrawReady;
		}
	}
}

void FFellForest::SwitchLight(bool On)
{
	if (bLightOn == On) { return; }
	bLightOn = On;
	FellJourneyAudio::Play(Knight, TEXT("Switch"));
	Knight.Pulse(.04f,.18f,.07f);
	UE_LOG(LogTemp, Display, TEXT("Blackwater: flashlight %s"), On ? TEXT("on") : TEXT("off"));
}

void FFellForest::UpdateFlashlight(float Dt)
{
	if (!HasFlashlight()) { return; }
	float FadeTime = Dt;
	if (bHolstering)
	{
		// Replay the grip and wrist keys backwards into the moving belt socket.
		Draw -= 1.25f*Dt;
		if (Draw <= 0.f)
		{
			Draw = -1.f;
			bHolstering = false;
			bStowed = true;
			if (Flashlight.IsValid()) { Flashlight->SetVisibility(false); }
			Beam->SetIntensity(0.f);
			Spill->SetIntensity(0.f);
			UE_LOG(LogTemp, Display, TEXT("Blackwater: flashlight stowed"));
		}
	}
	else
	{
		constexpr float Click = 1.05f;
		const float Previous = Draw;
		Draw += Dt;
		if (Previous < Click && Draw >= Click)
		{
			SwitchLight(true);
			FadeTime = Draw - Click;
		}
	}
	LightBlend = FMath::FInterpConstantTo(LightBlend,bLightOn ? 1.f : 0.f,FadeTime,1.f/.07f);
}

float FFellForest::LightPower() const
{
	return FMath::SmoothStep(0.f,1.f,LightBlend)*(1.f - FMath::SmoothStep(.58f,1.18f,Take));
}

void FFellForest::UpdateGrip(float Dt)
{
	// The head already rides the footfalls. Let the loaded wrist lag behind
	// the same pair of strides, including turns and the last step to rest.
	const auto& Head = Knight.Head;
	const FRotator Aim = Knight.GetControlRotation();
	const FRotator Rate = (Aim-LastAim).GetNormalized()*(1./FMath::Max(.008f,Dt));
	LastAim = Aim;
	const double Phase = Head.Steps*UE_DOUBLE_PI;
	const double Walk = FMath::Min(1.32,Head.Gait);
	const double Side = Walk*FMath::Sin(Phase-.4);
	const double Land = Walk*FMath::Cos(2.*Phase-.24);
	const double Breath = FMath::Sin(2.01*Draw)*(.34-.16*Walk);
	const double Turn = FMath::Clamp(Rate.Yaw/132.,-1.,1.);
	const double Nod = FMath::Clamp(Rate.Pitch/106.,-1.,1.);
	const double Gain = FMath::SmoothStep(.8f,DrawReady,Draw)*(1.-FMath::SmoothStep(0.f,.49f,Take));
	const FVector Offset(.76*Land-.44*Side,1.84*Side-1.34*Turn,Breath-1.62*Land-.88*Nod);
	const FVector Angles(Breath-2.15*Land-1.56*Nod,1.13*Side-2.08*Turn,-1.84*Side-.62*Turn);
	auto Settle = [Dt,Gain](FVector& Value,FVector& Velocity,FVector Goal,double Frequency)
	{
		Goal *= Gain;
		const FVector Gap = Value-Goal;
		const FVector Spring = Velocity+Frequency*Gap;
		const double Decay = FMath::Exp(-Frequency*Dt);
		Value = Goal+(Gap+Spring*Dt)*Decay;
		Velocity = (Velocity-Spring*(Frequency*Dt))*Decay;
	};
	Settle(GripOffset,GripSpeed,Offset,21.);
	Settle(Swing,SwingSpeed,Angles,18.);
}

float FFellForest::ReflectedLight(const FVector& Lens, const FVector& Axis, float BeamReach, float Dt)
{
	// A distant canopy returns very little light to the sleeve. Smooth the
	// near-field sample so crossing a twig cannot make the hand flicker.
	if (ProbeDelay <= UE_KINDA_SMALL_NUMBER)
	{
		// Preserve the fraction of a frame left over from each 20 Hz probe.
		ProbeDelay = FMath::Max(0.f,ProbeDelay+.05f);
		BounceTarget = 0.f;
		const float Limit = FMath::Min(BeamReach,575.f);
		FHitResult Hit;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(FlashlightBounce),false,&Knight);
		if (Knight.GetWorld()->LineTraceSingleByChannel(Hit,Lens,Lens+Axis*Limit,ECC_Visibility,Query)
			&& !Hit.bStartPenetrating)
		{
			const float Facing = FMath::Clamp(float(-Axis.Dot(Hit.ImpactNormal)),0.f,1.f);
			BounceTarget = FMath::Sqrt(Facing)*(1.f-FMath::SmoothStep(80.f,Limit,Hit.Distance));
		}
	}
	ProbeDelay -= Dt;
	BounceLevel = FMath::Lerp(BounceLevel,BounceTarget,1.f-FMath::Exp(-14.f*Dt));
	return BounceLevel;
}

void FFellForest::UpdateTorch(const FTransform& Eye, float Dt)
{
	const float Flinch = FMath::Clamp(Encounter - Fright,0.f,.8f);
	const float Frame = FMath::Min(Draw,DrawReady) + Flinch;
	FTransform Hand = Car.Pose(TEXT("Flashlight"),Frame);
	const double Lower = FMath::SmoothStep(.51f,1.18f,Take);
	Hand.AddToTranslation(GripOffset+FVector(0.,0.,-Lower*12.));
	const double AimWeight = FMath::SmoothStep(.56f,1.23f,Draw);
	Hand.SetRotation(FRotator(Swing.X - Lower*28. + 2.8*AimWeight,Swing.Y - 3.6*AimWeight,Swing.Z).Quaternion()*Hand.GetRotation());
	// Lift away from the belt in body space before taking over with the
	// eye-relative pose. Looking down should not move the holster.
	const float Lift = FMath::SmoothStep(0.f,.63f,Draw);
	FTransform Carry = Eye;
	FRotator Facing = Eye.Rotator();
	Facing.Pitch *= Lift;
	Carry.SetRotation(Facing.Quaternion());
	FTransform WorldHand;
	WorldHand.Blend(Walker->Holster(),Hand*Carry,Lift);
	if (Flashlight.IsValid())
	{
		Flashlight->SetHiddenInGame(false);
		Flashlight->SetVisibility(true);
		Flashlight->SetWorldTransform(WorldHand);
	}
	const FVector Lens = WorldHand.TransformPosition(FVector(14.,0.,0.));
	const float Power = LightPower();
	const float Range = Visitor ? float(FVector::Dist2D(Lens,Visitor->Transform().GetLocation())) : 1000.f;
	Beam->SetWorldLocationAndRotation(Lens,WorldHand.GetRotation());
#if !UE_BUILD_SHIPPING
	if (CanMove() && Draw >= DrawReady && Flashlight.IsValid())
	{
		GripRange += GripOffset;
		const FVector Tip = Flashlight->GetComponentTransform().TransformPosition(FVector(14.,0.,0.));
		LensError = FMath::Max(LensError,FVector::Distance(Beam->GetComponentLocation(),Tip));
	}
#endif
	// Keep the first glimpse in silhouette. The beam picks out the
	// face only after the Hollow crosses the bank into the clearing.
	const float Reveal = FMath::SmoothStep(285.,550.,Covered);
	const float Hike = 1.f-FMath::SmoothStep(4680.f,5340.f,float(Knight.GetActorLocation().X));
	const float BeamReach = FMath::Lerp(438.f+672.f*Hike,1780.f,Reveal);
	Beam->SetAttenuationRadius(BeamReach);
	// The palm is much nearer than the body. Meter for the fingertips as
	// the beam leaves the chest so it does not wash out the claw silhouettes.
	const float Near = FMath::SmoothStep(Raise+.28f*Gesture,Manifest,Encounter);
	const float BeamPower = FMath::Lerp(5.3f,132.f,FMath::SmoothStep(88.f,610.f,Range));
	const float Candela = FMath::Lerp(BeamPower,2.74f,Near);
	Beam->SetIntensity(Power*Candela);
	if (Power <= 0.f)
	{
		ProbeDelay = BounceTarget = BounceLevel = 0.f;
		Spill->SetIntensity(0.f);
		return;
	}
	const float Reflection = ReflectedLight(Lens,WorldHand.GetUnitAxis(EAxis::X),BeamReach,Dt);
	Spill->SetWorldLocation(WorldHand.TransformPosition(FVector(-21.,-8.,1.)));
	Spill->SetIntensity(Power*(.009f+.071f*Reflection*FMath::Sqrt(Candela/132.f)));
}

FVector FFellForest::OnTrail(FVector Position) const
{
	// Trace only the surveyed path, avoiding branches and the overhead log.
	FHitResult Ground;
	const FVector Up(0,0,540);
	if (Terrain.IsValid() && Terrain->LineTraceComponent(Ground, Position+Up, Position-Up, FCollisionQueryParams::DefaultQueryParam))
	{
		return Ground.ImpactPoint;
	}
	return Position;
}

void FFellForest::PrepareVisitor()
{
	Visitor = MakeShared<FFellForestHollow>();
	if (!Visitor->Create(Knight,Entry,Route[1]-Entry,Terrain.Get()))
	{
		UE_LOG(LogTemp, Error, TEXT("Blackwater: cannot bind the Hollow to its idle and stalk clips"));
		Visitor.Reset();
		Rustle = -1.f;
		bAtBend = false;
		return;
	}
}

void FFellForest::BeginApproach()
{
	const FVector Here = Knight.GetActorLocation();
	const FVector Path = (Bend-Here).GetSafeNormal2D();
	// The open palm reaches 123 cm beyond the root. Leave space to lean
	// forward and lift the cube without standing inside the forearm.
	Mark = OnTrail(Here + Path*204.);
	Along.Add(Along.Last()+FVector::Dist2D(Bend,Mark));
	Route.Add(Mark);
	Visitor->SetWalkLength(Along.Last());
#if !UE_BUILD_SHIPPING
	if (GripRange.IsValid)
	{
		UE_LOG(LogTemp,Display,TEXT("Blackwater: moving grip travel %s cm, peak lens error %.3f cm"),
			*GripRange.GetSize().ToCompactString(),LensError);
	}
	FCollisionQueryParams Test(SCENE_QUERY_STAT(HollowRoute),false,&Knight);
	if (Terrain.IsValid()) { Test.AddIgnoredComponent(Terrain.Get()); }
	int32 BehindCover = 0;
	const FVector Eye = Knight.GetPawnViewLocation();
	for (const double Height : {41.,89.,136.})
	{
		FHitResult Hit;
		if (Knight.GetWorld()->LineTraceSingleByChannel(Hit,Eye,Entry+FVector(0.,0.,Height),ECC_Pawn,Test))
		{
			++BehindCover;
		}
	}
	UE_LOG(LogTemp,Display,TEXT("Blackwater: solid cover on %d/3 entry rays before the first stride"),BehindCover);
	FVector Last = Entry+FVector(0.,0.,102.);
	int32 Blocks = 0;
	for (int32 I=1; I<=24; ++I)
	{
		const FVector Current = WalkPoint(I/24.)+FVector(0.,0.,102.);
		FHitResult Hit;
		if (Knight.GetWorld()->SweepSingleByChannel(Hit,Last,Current,FQuat::Identity,ECC_Pawn,
			FCollisionShape::MakeCapsule(56.f,89.f),Test) && Blocks++ == 0)
		{
			UE_LOG(LogTemp,Warning,TEXT("Blackwater: obstruction %s at %s"),
				*GetNameSafe(Hit.GetComponent()),*Hit.ImpactPoint.ToCompactString());
		}
		Last = Current;
	}
	UE_LOG(LogTemp,Display,TEXT("Blackwater: approach %.1f cm, blocked sweeps %d/24"),Along.Last(),Blocks);
#endif
	Brush = MakeShared<FFellUnderbrush>(Knight);
	Look = Knight.GetControlRotation().Quaternion();
	Encounter = 0.f;
	FellJourneyAudio::Play(Knight,TEXT("Dread"),.52f);
	UE_LOG(LogTemp, Display, TEXT("Blackwater: visitor stepping from %s towards %s"), *Entry.ToCompactString(), *Mark.ToCompactString());
}

FVector FFellForest::WalkPoint(double Alpha) const
{
	const double S = Alpha*Along.Last();
	int32 I = 1;
	while (I+1 < Along.Num() && Along[I] < S) { ++I; }
	const double Fraction = (S-Along[I-1])/(Along[I]-Along[I-1]);
	return OnTrail(FMath::Lerp(Route[I-1],Route[I],Fraction));
}

FVector FFellForest::OnPalm() const
{
	if (Take >= 0.f) { return Transfer; }
	return Visitor ? Visitor->OnPalm() : Mark;
}

FVector FFellForest::FocusPoint() const
{
	if (!Visitor.IsValid()) { return Entry; }
	// Track the slow rise from all fours without copying every footfall
	// and lateral swing of the creature's head into the player's camera.
	const double Stand = FMath::SmoothStep(Arrive-.65f,Arrive,Encounter);
	const FVector Resting = Visitor->Transform().TransformPosition(FVector(61.,0.,155.+21.*Stand));
	// Look towards the gap, not through the trunk at the hidden head.
	const FVector Gap = Route[19]+FVector(0.,0.,134.);
	const FVector Face = FMath::Lerp(Gap,FMath::Lerp(Resting,Visitor->Face(),.34),
		FMath::SmoothStep(160.,383.,Covered));
	const double Follow = .985*FMath::SmoothStep(Raise+.27f*Gesture,Raise+.85f*Gesture,Encounter)
		+ .015*FMath::SmoothStep(0.f,FFellForestHollow::ContactTime,Take);
	return FMath::Lerp(Face,OnPalm(),Follow);
}

void FFellForest::Approach(APlayerController& Pad, float Dt)
{
	if (!Visitor) { return; }
	const float PreviousEncounter = Encounter;
	Encounter += Dt;
	if (PreviousEncounter < Fright && Encounter >= Fright)
	{
		FellJourneyAudio::Play(Knight,TEXT("Panic"),.62f);
		Knight.Pulse(.31f,.24f,.21f);
	}
	// Ease into the measured walk, then come to rest as the hand rises.
	const double Step = FMath::Clamp((double(Encounter)-WalkStart)/(Arrive-WalkStart),0.,1.);
	// Round off the linear part of the walk at both ends. The first
	// and last strides start at rest without retiming the clearing.
	const double EdgeTime = FMath::Min(Step,1.-Step)*(Arrive-WalkStart);
	const double Ease = FMath::Cube(FMath::Max(0.,1.-EdgeTime/.95));
	const double Cruise = FMath::Lerp(Step,Step < .5 ? 0. : 1.,Ease);
	const double Alpha = .32*Cruise+.68*FMath::SmoothStep(0.,1.,Step);
	Covered = Alpha*Along.Last();
	const FVector Feet = WalkPoint(Alpha);
	const float Walking = float(FMath::SmoothStep(0.,.65,EdgeTime));
	const float Frame = TakeTime(Dt);
	const float Offer = FMath::Clamp((Encounter-Raise)/Gesture,0.f,1.f)*(1.f-FMath::SmoothStep(1.49f,2.4f,Frame));
	Visitor->Pose(Feet,Knight.GetPawnViewLocation(),Covered,Draw,Walking,Offer,Frame);
	if (Frame >= 0.f && Frame < FFellForestHollow::ContactTime) { Transfer = Visitor->OnPalm(); }
	if (PreviousEncounter < 2.6f && Encounter >= 2.6f)
	{
		FellJourneyAudio::At(Knight,TEXT("Growl"),Visitor->Transform().GetLocation()+FVector(0.,0.,98.),.53f);
	}
	if (Brush)
	{
		Brush->Tick(Feet,Visitor->Foot(TEXT("KnuckleL")),Visitor->Foot(TEXT("KnuckleR")),
			Visitor->Foot(TEXT("ToeL")),Visitor->Foot(TEXT("ToeR")),Dt,Visitor->Cycle());
	}
	const FRotator Facing = (FocusPoint()-Knight.GetPawnViewLocation()).Rotation();
	const FRotator From = Look.Rotator();
	Pad.SetControlRotation(From+(Facing-From).GetNormalized()*FMath::SmoothStep(0.f,2.14f,Encounter));
	if (PreviousEncounter < Manifest && Encounter >= Manifest)
	{
		const float Volume = UFellSoundscape::EffectsVolumeFor(Knight.GetWorld());
		auto* Chime = LoadObject<USoundWave>(nullptr,TEXT("/Game/Dale/Storm/CubeGlint.CubeGlint"));
		if (Chime) { UGameplayStatics::PlaySound2D(&Knight,Chime,.18f*Volume,.86f,0.f,nullptr,&Knight,false); }
		UE_LOG(LogTemp,Display,TEXT("Blackwater: condensing at %.2f s, chime=%d"),Encounter,Chime != nullptr);
	}
	if (PreviousEncounter < Offered && Encounter >= Offered)
	{
		UE_LOG(LogTemp,Display,TEXT("Blackwater: cube offered %.1f cm from the player's eye"),
			FVector::Distance(OnPalm(),Knight.GetPawnViewLocation()));
	}
}

float FFellForest::Pull() const
{
	const float T = FMath::SmoothStep(1.22f,2.39f,Take);
	return T*T;
}

void FFellForest::DrawStars(const FTransform& Eye, FVector Center)
{
	if (!Stars.IsValid()) { return; }
	const bool Forming = Encounter < Solid+.12f;
	if (!Forming && Take < 1.07f)
	{
		if (Stars->GetInstanceCount()) { Stars->ClearInstances(); }
		return;
	}
	const FQuat Frame = Eye.GetRotation();
	const FQuat Face = FRotationMatrix::MakeFromZX(-Frame.GetAxisX(),Frame.GetAxisY()).ToQuat();
	const double Depth = (Center-Eye.GetLocation()).Dot(Frame.GetAxisX());
	FRandomStream Random(6418);
	// The same stardust gathers over the palm and later pulls the viewer in.
	const int32 Count = Forming ? 36 : 86;
	const double Condense = 1.-FMath::SmoothStep(Solid-.13f,Solid+.12f,Encounter);
	Orbits.Reset(Count);
	for (int32 I=0; I<Count; ++I)
	{
		if (Forming)
		{
			const double Start = Random.FRandRange(0.f,.92f);
			const double T = FMath::Clamp((Encounter-Manifest-Start)/1.18,0.,1.);
			const double Angle = I*2.39996 + 2.4*T;
			const double Radius = 2.5+Random.FRandRange(9.f,19.f)*(1.-T*T);
			const double Size = Condense*Random.FRandRange(.014f,.034f)*FMath::Sin(UE_DOUBLE_PI*T);
			const FVector Spiral(Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle),
				(1.-T)*Random.FRandRange(-3.f,14.f)+2.*T);
			Orbits.Emplace(Face,Center+Spiral,FVector(Size,Size,1.));
			continue;
		}
		const double Start = Random.FRandRange(1.07f,1.86f);
		const double Life = Random.FRandRange(.42f,.75f);
		const double T = FMath::Clamp((Take-Start)/Life,0.,1.);
		const double Angle = I*2.39996 + 1.63*T*T + .36*Pull();
		const double Radius = 1.7 + Random.FRandRange(7.f,23.f)*(1.-T*T);
		const double Size = Random.FRandRange(.004f,.015f)*FMath::Sin(UE_DOUBLE_PI*T);
		const double Forward = FMath::Max(1.6,Depth-6.2) * (.65+.35*T);
		const FVector Mote(Forward-Depth,Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle));
		Orbits.Emplace(Face,Center+Frame.RotateVector(Mote),FVector(Size,Size,1.));
	}
	if (!Stars->GetInstanceCount()) { Stars->AddInstances(Orbits,false,true,false); }
	else { Stars->BatchUpdateInstancesTransforms(0,Orbits,true,true,true); }
}

float FFellForest::ReachWeight() const
{
	const float Shift = .48f*FMath::SmoothStep(.05f,.32f,Take)
		+ .52f*FMath::SmoothStep(.37f,.56f,Take);
	return Shift*(1.f-FMath::SmoothStep(.84f,1.31f,Take));
}

void FFellForest::CarryCube(const FTransform& Eye)
{
	const float Lift = FMath::SmoothStep(.09f,.53f,Take);
	const float Flash = FMath::SmoothStep(1.12f,1.97f,Take);
	// Come down over the edge as in the meadow. Both hands share the
	// same world-space seating point until the fingers close.
	constexpr float Grasp = FFellForestHollow::ContactTime;
	const FVector Palm = OnPalm();
	const FQuat Presented = Visitor->Transform().GetRotation() * FRotator(0.,-156.,0.).Quaternion();
	const double Side = 90.*FMath::RoundToDouble((Eye.Rotator().Yaw-Presented.Rotator().Yaw)/90.);
	const FQuat Edge = FRotator(0.,Side,0.).Quaternion();
	const FQuat Contact = Presented*Edge;
	const FTransform Track = Car.Pose(TEXT("Reach"),FMath::Max(0.f,Take))*Eye;
	const FQuat Forward = FRotator(0.,Eye.Rotator().Yaw,0.).Quaternion();
	// Block the left hand in the giver's frame. Lead with the elbow, flinch
	// back from the cold edge, open over it and settle the pads vertically.
	const double RaiseHand = FMath::SmoothStep(.065f,.295f,Take);
	const double Flinch = FMath::SmoothStep(.29f,.365f,Take)*(1.-FMath::SmoothStep(.365f,.455f,Take));
	const double ReachOut = FMath::SmoothStep(.335f,.54f,Take);
	const double SetDown = FMath::SmoothStep(.49f,.625f,Take);
	const FVector Offset(-22.*(1.-ReachOut)-4.6*Flinch,
		-12.*(1.-ReachOut)-2.8*Flinch, 8.5*(1.-SetDown)+2.6*Flinch);
	const FVector Target = Palm+Forward.RotateVector(Offset);
	const FVector Approach = FMath::Lerp(Track.GetLocation(),Target,RaiseHand);
	const double LiftOff = FMath::SmoothStep(Grasp,Grasp+.19f,Take);
	const double DrawBack = FMath::SmoothStep(Grasp+.14f,1.31f,Take);
	const double Inspect = FMath::SmoothStep(1.04f,1.81f,Take);
	const FVector Lifted = Approach+Forward.RotateVector(FVector(-1.,-2.3,8.)*LiftOff);
	const FVector Chest = Track.GetLocation()+Eye.GetRotation().RotateVector(FVector(-20.*Pull(),6.*Inspect,5.83*Inspect));
	const FVector Held = FMath::Lerp(Lifted,Chest,DrawBack);
	const FQuat Over = FRotator(0.,0.,180.).Quaternion();
	const FQuat Settle = Eye.GetRotation()*FRotator(5.,13.,-164.).Quaternion();
	const FQuat Roll = FQuat::Slerp(Contact,Settle,FMath::SmoothStep(Grasp+.18f,1.55f,Take));
	if (Take >= 0.f && Reach.IsValid())
	{
		Reach->SetHiddenInGame(false);
		Reach->SetVisibility(true);
		const double Open = RaiseHand*(1.-SetDown);
		const FQuat Guard = FRotator(11.*Open+7.*Flinch,13.*Open-9.*Flinch,-18.*Open-12.*Flinch).Quaternion();
		const FQuat Wrist = FQuat::Slerp(Track.GetRotation()*FRotator(0.,0.,115.).Quaternion(),Roll*Over,RaiseHand)*Guard;
		Reach->SetWorldTransform(FTransform(Wrist,Held));
	}
	const float Reveal = FMath::SmoothStep(Manifest+.13f,Solid,Encounter);
	const FVector Center = Take < Grasp ? Palm : Held;
	const FQuat Turn = Take < Grasp ? Presented : Roll*Edge.Inverse();
	// Condense the faces on a full-size shell fixed to the palm.
	const FTransform Pose(Turn,Center,FVector(.01*FellCubeMotion::SideCm));
	Cube->SetWorldTransform(Pose);
	Cube->SetVisibility(true);
	DrawStars(Eye,Center);
	if (Obsidian.IsValid())
	{
		Obsidian->SetVectorParameterValue(TEXT("AxisNegX"),FLinearColor(-Turn.GetAxisX()));
		Obsidian->SetVectorParameterValue(TEXT("AxisY"),FLinearColor(Turn.GetAxisY()));
		const FVector Local = Pose.InverseTransformPosition(Eye.GetLocation()) / 50.;
		Obsidian->SetVectorParameterValue(TEXT("LocalEye"),FLinearColor(-Local.X,Local.Y,Local.Z,1));
		Obsidian->SetScalarParameterValue(TEXT("Burn"),.486f+.033f*FMath::SmoothStep(Raise,Offered,Encounter)+Flash*.19f);
		Obsidian->SetScalarParameterValue(TEXT("Condense"),Reveal);
		Obsidian->SetScalarParameterValue(TEXT("Lift"),.68f*Reveal + Lift*.32f);
	}
	// Bounce the light off the near edge and over the glove as the beam drops.
	const float Grip = FMath::SmoothStep(.24f,.6f,Take)*(1.f-FMath::SmoothStep(1.08f,1.59f,Take));
	Glow->SetWorldLocation(Center+FVector(0.,0.,7.5)+Eye.TransformVector(FVector(-11.,3.,11.))*Grip);
	const float Charge = FMath::SmoothStep(Manifest,Manifest+.59f,Encounter)*(1.f-Reveal);
	Glow->SetIntensity((1.12f*Charge+Reveal*(.44f+1.45f*Grip+Flash*.85f))
		*(1.f-FMath::SmoothStep(1.94f,2.34f,Take)));
}

void FFellForest::Camera(FMinimalViewInfo& View) const
{
	const double Down = FMath::SmoothStep(6.,54.,-View.Rotation.GetNormalized().Pitch);
	const double Clearance = 14.5 + 3.*Knight.Head.Gait + .6*FMath::Max(0.,Knight.Head.GroundLag);
	const double Lean = 3.5*FMath::SmoothStep(46.,83.,-View.Rotation.GetNormalized().Pitch);
	View.Location += FRotator(0.,View.Rotation.Yaw,0.).Vector()*(Down*Clearance+Lean);
	if (Crows < 0.f) { return; }
	const double Startle = FMath::SmoothStep(.05f,.25f,Crows)*(1.f-FMath::SmoothStep(.32f,1.15f,Crows));
	const double FrightTime = Encounter-Fright;
	const double Flinch = FMath::SmoothStep(0.,.23,FrightTime)*(1.-FMath::SmoothStep(.33,1.51,FrightTime));
	const double Breath = FMath::SmoothStep(.1,.83,FrightTime)*FMath::Sin(FrightTime*2.76)
		*(.38+.3*FMath::Cos(FrightTime*1.2))*(1.-FMath::SmoothStep(7.,10.3,FrightTime));
	const double LeanIn = ReachWeight();
	const double Inhale = FMath::SmoothStep(.17f,.39f,Take)*(1.-FMath::SmoothStep(.41f,.61f,Take));
	View.Location += View.Rotation.RotateVector(FVector(-3.*Startle-11.*Flinch-1.3*Inhale,
		-1.7*Flinch, Breath-2.*Flinch+.44*Inhale));
	View.Location += FRotator(0.,View.Rotation.Yaw,0.).RotateVector(FVector(28.,-3.,-10.))*LeanIn;
	View.Rotation += FRotator(7.*Startle+4.3*Flinch+.63*Breath,-1.9*Flinch,1.5*Startle-2.5*Flinch);
	auto& Lens = View.PostProcessSettings;
	View.PostProcessBlendWeight = 1.f;
	Lens.bOverride_VignetteIntensity = true;
	Lens.VignetteIntensity = .39f + .16f*FMath::SmoothStep(.85f,4.1f,Crows) + .12f*Flinch;
	const float Dark = FMath::SmoothStep(.72f,4.56f,Crows);
	Lens.bOverride_SceneColorTint = true;
	Lens.SceneColorTint = FMath::Lerp(FLinearColor::White,FLinearColor(.80f,.89f,.99f),Dark);
	if (Take < 1.08f) { return; }
	const float DrawIn = Pull();
	const float Warp = FMath::SmoothStep(1.2f,2.32f,Take);
	View.Location += View.Rotation.Vector()*(20.*DrawIn);
	View.Rotation.Roll += 11.*DrawIn;
	View.FOV -= 15.f*DrawIn;
	View.PerspectiveNearClipPlane = .5f;
	Lens.VignetteIntensity += .29f*Warp;
	Lens.bOverride_SceneFringeIntensity = true;
	Lens.SceneFringeIntensity = 4.2f*Warp;
	Lens.SceneColorTint *= (1.f+.6f*Warp)*(1.f-FMath::SmoothStep(2.22f,2.48f,Take));
	if (IsValid(Knight.CubeCollapse) && Warp > 0.f)
	{
		Knight.CubeCollapse->SetScalarParameterValue(TEXT("Power"),.58f*Warp);
		Lens.WeightedBlendables.Array.Emplace(1.f,Knight.CubeCollapse.Get());
	}
}

#undef LOCTEXT_NAMESPACE
