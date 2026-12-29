#include "FellForest.h"

#include "FellCubeMotion.h"
#include "FellEpilogue.h"
#include "FellForestFlock.h"
#include "FellForestHollow.h"
#include "FellJourneyAudio.h"
#include "FellSedan.h"
#include "FellSoundscape.h"
#include "FellUnderbrush.h"
#include "FellWalkerBody.h"
#include "Fellwater.h"
#include "Camera/CameraTypes.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/Light.h"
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
	for (TActorIterator<ALight> It(World); It; ++It)
	{
		if (auto* Light = It->GetLightComponent(); Light && Light->GetMobility() == EComponentMobility::Movable)
		{
			Pools.Emplace(Light, Light->Intensity);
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
		break;
	}

	ClearBend();
	Entry = OnTrail(FVector(6110.,-129.,385.));
	Flashlight = Car.Find(TEXT("Flashlight"));
	Reach = Car.Find(TEXT("Reach"));
	Walker = MakeShared<FFellWalkerBody>(Knight,Car);
	auto* Torch = NewObject<USpotLightComponent>(&Knight);
	Torch->SetIntensityUnits(ELightUnits::Candelas);
	Torch->SetIntensity(0.f);
	Torch->SetAttenuationRadius(1780.f);
	Torch->SetSourceRadius(2.f);
	Torch->SetInnerConeAngle(10.f);
	Torch->SetOuterConeAngle(27.f);
	Torch->SetSpecularScale(.54f);
	Torch->SetVolumetricScatteringIntensity(.52f);
	Torch->SetLightColor(FLinearColor(1.f,.90f,.73f));
	Torch->SetCastShadows(true);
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
		Lamp->SetSpecularScale(.18f);
		Lamp->RegisterComponent();
		return Lamp;
	};
	Spill = Bounce(72.f, FLinearColor(.86f,.91f,1.f));
	Spill->SetSourceRadius(5.f);
	Spill->SetSpecularScale(.31f);
	Glow = Bounce(69.f, FLinearColor(.25f,.47f,1.f));
	// Cool light from the gap over the bank keeps the head visible
	// during the moment when the beam swings away.
	Rim = Bounce(462.f,FLinearColor(.48f,.71f,.93f));
	Rim->SetWorldLocation(Entry+FVector(87.,83.,193.));
	Rim->SetSourceRadius(81.f);
	Rim->SetVolumetricScatteringIntensity(.16f);

	auto* Mirror = NewObject<UStaticMeshComponent>(&Knight);
	Mirror->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Dale/Storm/SM_Obsidian.SM_Obsidian")));
	Mirror->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_Obsidian.M_Obsidian")));
	Mirror->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mirror->SetGenerateOverlapEvents(false);
	Mirror->SetCastShadow(false);
	Mirror->SetVisibleInRayTracing(false);
	Mirror->SetVisibility(false);
	Mirror->RegisterComponent();
	Cube = Mirror;
	Obsidian = Mirror->CreateDynamicMaterialInstance(0);
	auto* Dust = NewObject<UInstancedStaticMeshComponent>(&Knight);
	Dust->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
	Dust->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_StarDust.M_StarDust")));
	Dust->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dust->SetCanEverAffectNavigation(false);
	Dust->SetCastShadow(false);
	Dust->SetVisibleInRayTracing(false);
	Dust->RegisterComponent();
	Stars = Dust;
	if (auto* Warp = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_Collapse.M_Collapse")))
	{
		Knight.ForestCollapse = UMaterialInstanceDynamic::Create(Warp,&Knight);
	}
	UE_LOG(LogTemp, Display, TEXT("Blackwater: trail prepared, flashlight=%d, pools=%d, sky=%d, trail=%d"),
		Flashlight.IsValid(), Pools.Num(), Clouds.IsValid(), Terrain.IsValid());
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
			if (!Tree && !Wood && !Name.StartsWith(TEXT("SM_Icelandic")) && Name != TEXT("SM_MossyEmbankmentB")) { continue; }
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
				const FVector& Center = Tread(Root.X);
				const FBox Bounds = Local.TransformBy(Pose);
				if (Bounds.Max.X < 2200. || Bounds.Min.X > 6250. || Bounds.Max.Z < Center.Z+6.
					|| Bounds.Min.Z > Center.Z+260. || Bounds.Min.Y > Center.Y+400. || Bounds.Max.Y < Center.Y-400.) { continue; }
				const double Side = Root.Y < Center.Y ? -1. : 1.;
				double Clearance = 0.;
				auto Check = [&](const FVector& P)
				{
					if (P.X < 2200. || P.X > 6250.) { return; }
					const FVector& Path = Tread(P.X);
					if (P.Z < Path.Z+(Tree ? -20. : 4.) || P.Z > Path.Z+236.) { return; }
					const double Width = P.X > 5160. ? 134. : 86.;
					Clearance = FMath::Max(Clearance,Width-Side*(P.Y-Path.Y));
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

void FFellForest::GatherClouds(float Amount)
{
	// Fade the moving rain front first, then the light under the canopy.
	if (RainFront.IsValid()) { RainFront->SetScalarParameterValue(TEXT("Thickness"),.038f*Amount); }
	if (Clouds.IsValid()) { Clouds->SetScalarParameterValue(TEXT("Skylight"), .83f - .792f*Amount); }
	if (Sky.IsValid()) { Sky->SetIntensity(SkyPower*(1.f - .87f*Amount)); }
	for (auto& Pool : Pools)
	{
		if (Pool.Key.IsValid()) { Pool.Key->SetIntensity(Pool.Value*(1.f - .916f*Amount)); }
	}
	if (Fog.IsValid())
	{
		Fog->SetFogDensity(.117f + .048f*Amount);
		Fog->SetFogInscatteringColor(FMath::Lerp(FLinearColor(.073f,.145f,.164f),FLinearColor(.006f,.013f,.025f),Amount));
	}
}

bool FFellForest::Tick(APlayerController& Pad, float Dt, bool Use)
{
	Hint = FText::GetEmpty();
	const FVector Here = Knight.GetActorLocation();
	if (Crows < 0.f)
	{
		if (Here.X < 1165.)
		{
			Knight.Soundscape->StoryAmbience = 1.f - .26f*FMath::SmoothStep(805.f,1165.f,float(Here.X));
			Walker->Tick(Dt,Knight.Head.Steps,Knight.Head.Gait,false,false);
			return false;
		}
		Crows = 0.f;
		RainFront = FellCloudBank(Knight.GetWorld(), FVector(5950.,-850.,10900.));
		Knight.Pulse(.24f,.37f,.19f);
		FellJourneyAudio::Play(Knight, TEXT("Crows"));
		UE_LOG(LogTemp, Display, TEXT("Blackwater: crows at %s"), *Here.ToCompactString());
	}
	Crows += Dt;
	if (Flock && !Flock->Fly(Crows)) { Flock.Reset(); }
	const float Cover = FMath::SmoothStep(.52f,4.7f,Crows);
	if (Crows - Dt < 4.7f) { GatherClouds(Cover); }
	if (WantsLight())
	{
		Hint = Knight.bPadInput ? LOCTEXT("DrawPad", "[Y] Draw flashlight") : LOCTEXT("Draw", "[E] Draw flashlight");
		if (Use)
		{
			Draw = 0.f;
			Hint = FText::GetEmpty();
			UE_LOG(LogTemp, Display, TEXT("Blackwater: drawing flashlight"));
		}
	}
	if (Draw >= 0.f)
	{
		Draw += Dt;
		if (Draw - Dt < 1.05f && Draw >= 1.05f)
		{
			FellJourneyAudio::Play(Knight, TEXT("Switch"));
			Knight.Pulse(.04f,.18f,.07f);
		}
	}
	// Stop only at the narrow crest beyond the windfall. Drawing the light
	// anywhere else on the path must never put a figure in its beam.
	if (CanMove() && Here.X >= 5380. && !Knight.GetCharacterMovement()->IsFalling())
	{
		if (Here.X <= 5540. && FMath::Abs(Here.Y - (135.-.36*(Here.X-5400.))) <= 94.)
		{
			bAtBend = true;
			Knight.GetCharacterMovement()->StopMovementImmediately();
		}
		else if (Draw >= 1.4f) { Hint = LOCTEXT("Trail", "Return to the bend in the trail"); }
	}
	// Keep mouse and stick look available throughout the off-screen steps.
	if (bAtBend && Encounter < 0.f)
	{
		Knight.StopJumping();
		Knight.ConsumeMovementInputVector();
	}
	if (bAtBend && Draw >= 1.4f && Encounter < 0.f)
	{
		if (Rustle < 0.f)
		{
			Rustle = 0.f;
			FellJourneyAudio::At(Knight,TEXT("Twig"),Entry+FVector(196.,-155.,52.),.79f);
			UE_LOG(LogTemp,Display,TEXT("Blackwater: first sound at %s after %.2fs with torch, visitor=%d"),
				*Here.ToCompactString(),Draw,int32(Visitor.IsValid()));
		}
		const float Previous = Rustle;
		Rustle += Dt;
		if (Previous < .91f && Rustle >= .91f) { FellJourneyAudio::Steps(Knight,Entry+FVector(123.,-82.,8.),.26f,3); }
		if (Previous < 2.24f && Rustle >= 2.24f) { FellJourneyAudio::Steps(Knight,Entry+FVector(52.,-26.,8.),.37f,1); }
		if (Rustle >= 3.65f)
		{
			PrepareVisitor();
			if (Visitor) { BeginApproach(); }
		}
	}
	const float Quiet = FMath::SmoothStep(4800.f,5380.f,float(Here.X))*FMath::SmoothStep(.1f,1.4f,Draw);
	Knight.Soundscape->StoryAmbience = .74f - .26f*Cover - .12f*Quiet;
	if (Encounter >= 0.f)
	{
		Approach(Pad, Dt);
		if (OffersCube())
		{
			Hint = Knight.bPadInput ? LOCTEXT("TakePad", "[Y] Take the cube") : LOCTEXT("Take", "[E] Take the cube");
			if (Use)
			{
				Transfer = Visitor->OnPalm();
				Take = 0.f;
				Hint = FText::GetEmpty();
				Knight.Pulse(.21f,.13f,.35f);
				const float Volume = UFellSoundscape::EffectsVolumeFor(Knight.GetWorld());
				auto* Sound = LoadObject<USoundWave>(nullptr,TEXT("/Game/Dale/Storm/CubeFlash.CubeFlash"));
				if (Sound) { UGameplayStatics::PlaySound2D(&Knight, Sound, .72f*Volume, .87f, 0.f, nullptr, &Knight, false); }
				UE_LOG(LogTemp, Display, TEXT("Blackwater: cube accepted at %.2f s"), Encounter);
			}
		}
	}
	if (Take >= 0.f)
	{
		const float PreviousTake = Take;
		Take += Dt;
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
	Walker->Tick(Dt,Knight.Head.Steps,Knight.Head.Gait,Draw >= 0.f,Take >= 0.f);
	if (Draw >= 0.f)
	{
		FMinimalViewInfo View;
		Knight.CalcCamera(0,View);
		const FTransform Eye(View.Rotation,View.Location);
		UpdateGrip(Dt);
		UpdateTorch(Eye);
		if (Visitor && Encounter >= Manifest) { CarryCube(Eye); }
	}
	if (Take < 2.55f) { return false; }
	Brush.Reset();
	return true;
}

float FFellForest::LightPower() const
{
	return FMath::SmoothStep(1.05f,1.12f,Draw)*(1.f - FMath::SmoothStep(0.f,.74f,Take));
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
	const double Gain = FMath::SmoothStep(.8f,1.4f,Draw)*(1.-FMath::SmoothStep(0.f,.49f,Take));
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

void FFellForest::UpdateTorch(const FTransform& Eye)
{
	const float Flinch = FMath::Clamp(Encounter - Fright,0.f,.8f);
	const float Frame = FMath::Min(Draw,1.4f) + Flinch;
	FTransform Hand = Car.Pose(TEXT("Flashlight"),Frame);
	const double Lower = FMath::SmoothStep(.01f,.96f,Take);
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
	if (CanMove() && Draw >= 1.4f && Flashlight.IsValid())
	{
		GripRange += GripOffset;
		const FVector Tip = Flashlight->GetComponentTransform().TransformPosition(FVector(14.,0.,0.));
		LensError = FMath::Max(LensError,FVector::Distance(Beam->GetComponentLocation(),Tip));
	}
#endif
	// Keep the first glimpse in silhouette. The beam picks out the
	// face only after the Hollow crosses the bank into the clearing.
	const float Reveal = FMath::SmoothStep(WalkStart-.45f,WalkStart+3.6f,Encounter);
	const float Hike = 1.f-FMath::SmoothStep(4680.f,5340.f,float(Knight.GetActorLocation().X));
	Beam->SetAttenuationRadius(FMath::Lerp(438.f+672.f*Hike,1780.f,Reveal));
	Beam->SetIntensity(Power*FMath::Lerp(3.3f,208.f,FMath::SmoothStep(88.f,610.f,Range)));
	if (Visitor)
	{
		Rim->SetWorldLocation(Visitor->Transform().GetLocation()+FVector(87.,106.,185.));
		Rim->SetIntensity((7.f+8.f*Reveal)*Power*FMath::SmoothStep(.35f,2.63f,Encounter));
	}
	// Let the bounce rake the leather at the wrist. The exposed fingertips
	// remain farther from the source than the dark cuff.
	Spill->SetWorldLocation(WorldHand.TransformPosition(FVector(-21.,-8.,1.)));
	Spill->SetIntensity(.24f*Power);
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
	if (!Visitor->Create(Knight,Entry,Terrain.Get()))
	{
		UE_LOG(LogTemp, Error, TEXT("Blackwater: cannot bind the Hollow to its idle and stalk clips"));
		Visitor.Reset();
		bAtBend = false;
		return;
	}
}

void FFellForest::BeginApproach()
{
	const FVector Here = Knight.GetActorLocation();
	Bend = OnTrail(FVector(5840.,-40.,330.));
	const FVector Path = (Bend-Here).GetSafeNormal2D();
	// The Hollow's long arms put the offered cube 129 cm ahead of its root.
	Mark = OnTrail(Here + Path*184.);
	// Quadratic arc length from the chord and control polygon. The
	// measured stride is adjusted for where the player stopped.
	const double Chord = FVector::Dist2D(Entry,Mark);
	const double Polygon = FVector::Dist2D(Entry,Bend)+FVector::Dist2D(Bend,Mark);
	Visitor->SetWalkLength((2.*Chord+Polygon)/3.);
#if !UE_BUILD_SHIPPING
	if (GripRange.IsValid)
	{
		UE_LOG(LogTemp,Display,TEXT("Blackwater: moving grip travel %s cm, peak lens error %.3f cm"),
			*GripRange.GetSize().ToCompactString(),LensError);
	}
	FCollisionQueryParams Test(SCENE_QUERY_STAT(HollowRoute),false,&Knight);
	if (Terrain.IsValid()) { Test.AddIgnoredComponent(Terrain.Get()); }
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
	UE_LOG(LogTemp,Display,TEXT("Blackwater: approach %.1f cm, blocked sweeps %d/24"),Chord,Blocks);
#endif
	Brush = MakeShared<FFellUnderbrush>(Knight);
	Look = Knight.GetControlRotation().Quaternion();
	Encounter = 0.f;
	FellJourneyAudio::Play(Knight,TEXT("Dread"),.52f);
	UE_LOG(LogTemp, Display, TEXT("Blackwater: visitor stepping from %s towards %s"), *Entry.ToCompactString(), *Mark.ToCompactString());
}

FVector FFellForest::WalkPoint(double Alpha) const
{
	return OnTrail(FMath::Lerp(FMath::Lerp(Entry,Bend,Alpha),FMath::Lerp(Bend,Mark,Alpha),Alpha));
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
	const FVector Face = FMath::Lerp(Resting,Visitor->Face(),.34);
	const double Follow = .985*FMath::SmoothStep(Raise+.98f,Offered,Encounter) + .015*FMath::SmoothStep(0.f,.72f,Take);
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
	const double Alpha = Step*Step*(3.-2.*Step);
	const FVector Feet = WalkPoint(Alpha);
	const float Walking = FMath::SmoothStep(WalkStart,WalkStart+.65f,Encounter)*(1.f-FMath::SmoothStep(Arrive-.65f,Arrive,Encounter));
	const float Offer = FMath::SmoothStep(Raise,Offered,Encounter)*(1.f-FMath::SmoothStep(1.3f,2.2f,Take));
	Visitor->Pose(Feet,Knight.GetPawnViewLocation(),Draw,Walking,Offer,Take < 0.f ? -1.f : Take+Dt);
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
	if (Take < 1.07f || !Stars.IsValid()) { return; }
	const FQuat Frame = Eye.GetRotation();
	const FQuat Face = FRotationMatrix::MakeFromZX(-Frame.GetAxisX(),Frame.GetAxisY()).ToQuat();
	const double Depth = (Center-Eye.GetLocation()).Dot(Frame.GetAxisX());
	FRandomStream Random(6418);
	Orbits.Reset(86);
	for (int32 I=0; I<86; ++I)
	{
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

void FFellForest::CarryCube(const FTransform& Eye)
{
	const float Lift = FMath::SmoothStep(.09f,.53f,Take);
	const float Flash = FMath::SmoothStep(1.12f,1.97f,Take);
	// Frame 21 is the grip point. Correct the reach for this part of the
	// slope, then transfer ownership without moving the cube through air.
	const FVector Palm = OnPalm();
	const FTransform Contact = Car.Pose(TEXT("Reach"),.7f)*Eye;
	FTransform Grip = Car.Pose(TEXT("Reach"),FMath::Max(0.f,Take))*Eye;
	const double Withdraw = FMath::SmoothStep(.70f,1.24f,Take);
	const double Align = FMath::SmoothStep(1.04f,1.81f,Take);
	const FVector Anchor = Take < .7f ? Grip.GetLocation() : Contact.GetLocation();
	Grip.AddToTranslation((Palm-Anchor)*Lift*(1.-Withdraw));
	// Keep the fingertips below the lower edge as the two hands slide
	// past one another. The player closes the remaining gap at frame 21.
	const FVector Aside = FFellForestHollow::ExchangeSlide(.7f)-FFellForestHollow::ExchangeSlide(Take);
	Grip.AddToTranslation(Visitor->Transform().TransformVector(Aside)*FMath::SmoothStep(.08f,.38f,Take));
	const bool Fitted = Car.Find(TEXT("SkinReach")) != nullptr;
	const double Seat = FMath::SmoothStep(.645f,.685f,Take);
	Grip.AddToTranslation(FVector(0.,0.,-(Fitted ? 2.72 : 3.62)*Lift*(1.-Seat)));
	const FQuat Level = FRotator(0.,Eye.Rotator().Yaw,0.).Quaternion();
	Grip.SetRotation(FQuat::Slerp(Grip.GetRotation(),Level,Lift*(1.-Withdraw)));
	Grip.AddToTranslation(Eye.GetRotation().RotateVector(FVector(-20.*Pull(),6.*Align,
		5.83*Align+4.7*FMath::Sin(UE_DOUBLE_PI*Withdraw))));
	if (Take >= 0.f && Reach.IsValid())
	{
		Reach->SetHiddenInGame(false);
		Reach->SetVisibility(true);
		FTransform Receiver = Grip;
		if (!Fitted) { Receiver.AddToTranslation(Grip.GetRotation().RotateVector(FVector(0.,0.,-.77*Seat))); }
		Reach->SetWorldTransform(Receiver);
	}
	const float Reveal = FMath::SmoothStep(Manifest,Manifest+.43f,Encounter);
	const FVector Center = Take < .7f ? Palm - FVector(0.,0.,.5*FellCubeMotion::SideCm*(1.-Reveal)) : Grip.GetLocation();
	const FQuat Presented = Visitor->Transform().GetRotation() * FRotator(0.,-156.,0.).Quaternion();
	const FQuat Turn = FQuat::Slerp(Presented,Grip.GetRotation(),Lift);
	// The closed fist was supporting the gait. The ember resolves into
	// a cube only once the palm is clear of the ground.
	const FTransform Pose(Turn,Center,FVector(.01*FellCubeMotion::SideCm*FMath::Max(.001f,Reveal)));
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
		Obsidian->SetScalarParameterValue(TEXT("Lift"),.68f + Lift*.32f);
	}
	Glow->SetWorldLocation(Center + FVector(0.,0.,5.));
	Glow->SetIntensity(Reveal*(.15f+.29f*FMath::SmoothStep(Raise,Offered,Encounter)+Flash*.85f)*(1.f-FMath::SmoothStep(1.94f,2.34f,Take)));
}

void FFellForest::Camera(FMinimalViewInfo& View) const
{
	const double Down = FMath::SmoothStep(6.,54.,-View.Rotation.GetNormalized().Pitch);
	const double Clearance = 14.5 + 3.*Knight.Head.Gait + .6*FMath::Max(0.,Knight.Head.GroundLag);
	View.Location += FRotator(0.,View.Rotation.Yaw,0.).Vector()*(Down*Clearance);
	if (Crows < 0.f) { return; }
	const double Startle = FMath::SmoothStep(.05f,.25f,Crows)*(1.f-FMath::SmoothStep(.32f,1.15f,Crows));
	const double FrightTime = Encounter-Fright;
	const double Flinch = FMath::SmoothStep(0.,.23,FrightTime)*(1.-FMath::SmoothStep(.33,1.51,FrightTime));
	const double Breath = FMath::SmoothStep(.1,.83,FrightTime)*FMath::Sin(FrightTime*2.76)
		*(.38+.3*FMath::Cos(FrightTime*1.2))*(1.-FMath::SmoothStep(7.,10.3,FrightTime));
	View.Location += View.Rotation.RotateVector(FVector(-3.*Startle-11.*Flinch,-1.7*Flinch, Breath-2.*Flinch));
	View.Rotation += FRotator(7.*Startle+4.3*Flinch+.63*Breath,-1.9*Flinch,1.5*Startle-2.5*Flinch);
	auto& Lens = View.PostProcessSettings;
	View.PostProcessBlendWeight = 1.f;
	Lens.bOverride_VignetteIntensity = true;
	Lens.VignetteIntensity = .39f + .16f*FMath::SmoothStep(.85f,4.1f,Crows) + .12f*Flinch;
	const float Dark = FMath::SmoothStep(.72f,4.56f,Crows);
	Lens.bOverride_SceneColorTint = true;
	Lens.SceneColorTint = FMath::Lerp(FLinearColor::White,FLinearColor(.72f,.81f,.94f),Dark);
	if (Take < 1.08f) { return; }
	const float DrawIn = Pull();
	const float Warp = FMath::SmoothStep(1.2f,2.32f,Take);
	View.Location += View.Rotation.Vector()*(20.*DrawIn);
	View.Rotation.Roll += 11.*DrawIn;
	View.FOV += 13.f*Warp-28.f*DrawIn;
	View.PerspectiveNearClipPlane = 1.f;
	Lens.VignetteIntensity += .29f*Warp;
	Lens.bOverride_SceneFringeIntensity = true;
	Lens.SceneFringeIntensity = 4.2f*Warp;
	Lens.SceneColorTint *= (1.f+.6f*Warp)*(1.f-FMath::SmoothStep(2.22f,2.48f,Take));
	if (IsValid(Knight.ForestCollapse) && Warp > 0.f)
	{
		Knight.ForestCollapse->SetScalarParameterValue(TEXT("Power"),.58f*Warp);
		Lens.WeightedBlendables.Array.Emplace(1.f,Knight.ForestCollapse.Get());
	}
}

#undef LOCTEXT_NAMESPACE
