#include "FellStorm.h"
#include "FellBeck.h"
#include "FellCrater.h"

#include "Camera/CameraTypes.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellSoundscape.h"
#include "FellCubeMotion.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWave.h"

namespace
{
    // The non-colliding SM_Beck strip extends 325 cm on each side of the
    // surveyed spline. Ground collision cuts the actual banks out of it.
    bool InBeckStrip(FVector Point)
    {
        const double X = Point.X*.01;
        return X >= -299 && X <= 420 && FMath::Abs(Point.Y-100.*FellBeck::SurveyY(X)) < 325.;
    }

    // The arc precedes the reflected light. Hold the first peak for a
    // frame at 60 Hz and leave a weaker return stroke in the same channel.
    constexpr float FlashEnd = .36f;
    float StrikeLight(float Age)
    {
        if (Age <= 0.f || Age >= FlashEnd) return 0.f;
        if (Age < .044f) return .70f*FMath::SmoothStep(0.f,.028f,Age);
        if (Age < .115f) return FMath::Lerp(.70f,.15f,FMath::SmoothStep(.044f,.115f,Age));
        if (Age < .170f) return FMath::Lerp(.15f,.43f,FMath::SmoothStep(.115f,.170f,Age));
        if (Age < .240f) return FMath::Lerp(.43f,.03f,FMath::SmoothStep(.170f,.240f,Age));
        return .03f*(1.f-FMath::SmoothStep(.240f,FlashEnd,Age));
    }

    void DrawBatch(UInstancedStaticMeshComponent* Mesh, const TArray<FTransform>& Poses)
    {
        if (Mesh->GetInstanceCount() != Poses.Num())
        {
            Mesh->ClearInstances();
            Mesh->AddInstances(Poses, false, false, false);
        }
        else if (Poses.Num())
        {
            Mesh->BatchUpdateInstancesTransforms(0, Poses, false, true, true);
        }
    }
}

FVector FFellStorm::Target() const
{
    return FVector(100.*FellBeck::ImpactX,100.*FellBeck::ImpactY,-14.525);
}

UStaticMeshComponent* FFellStorm::GetCube() const
{
    return Cube.Get();
}

void FFellStorm::Reset()
{
    FFellCrater::Reset(Walker.Get());
    if (Sun.IsValid()) Sun->SetIntensity(SunPower);
    if (Sky.IsValid()) Sky->SetIntensity(SkyPower);
    if (Clouds.IsValid() && ClearSky.IsValid()) Clouds->SetMaterial(ClearSky.Get());
    for (auto& Part : Parts)
    {
        if (Part.IsValid()) Part->DestroyComponent();
    }
    *this = FFellStorm();
}

void FFellStorm::Init(APawn* Pawn)
{
    Reset();
    Walker = Pawn;
    auto* World = Pawn->GetWorld();
    for (TActorIterator<ADirectionalLight> It(World); It; ++It)
    {
        Sun = It->FindComponentByClass<UDirectionalLightComponent>();
        if (Sun.IsValid()) SunPower = Sun->Intensity;
        break;
    }
    for (TActorIterator<ASkyLight> It(World); It; ++It)
    {
        Sky = It->FindComponentByClass<USkyLightComponent>();
        if (Sky.IsValid()) SkyPower = Sky->Intensity;
        break;
    }
    for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
    {
        Clouds = It->FindComponentByClass<UVolumetricCloudComponent>();
        if (!Clouds.IsValid() || !Clouds->GetMaterial()) continue;
        ClearSky = Clouds->GetMaterial();
        Overcast = UMaterialInstanceDynamic::Create(ClearSky.Get(), Pawn);
        Clouds->SetMaterial(Overcast.Get());
        break;
    }

    auto Prepare = [&](UStaticMeshComponent* Part, const TCHAR* Shape, const TCHAR* Surface)
    {
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->SetVisibleInRayTracing(false);
        Part->SetVisibility(false);
        Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Shape));
        if (Surface) Part->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Surface));
        Part->RegisterComponent();
        Parts.Add(Part);
    };
    auto Batch = [&](const TCHAR* Mesh, const TCHAR* Material)
    {
        auto* Part = NewObject<UInstancedStaticMeshComponent>(Pawn);
        Prepare(Part, Mesh, Material);
        return Part;
    };
    const TCHAR* Block = TEXT("/Engine/BasicShapes/Cube.Cube");
    Cube = NewObject<UStaticMeshComponent>(Pawn);
    Prepare(Cube.Get(), Block, TEXT("/Game/Dale/Storm/M_Obsidian.M_Obsidian"));
    Cube->SetReceivesDecals(false);
    Obsidian = Cube->CreateDynamicMaterialInstance(0);
    Motes = Batch(TEXT("/Engine/BasicShapes/Plane.Plane"), TEXT("/Game/Dale/Storm/M_StarDust.M_StarDust"));
    Rain = Batch(Block, TEXT("/Game/Dale/Storm/M_Rain.M_Rain"));
    Spray = Batch(TEXT("/Engine/BasicShapes/Sphere.Sphere"), TEXT("/Game/Dale/Storm/M_Rain.M_Rain"));
    Ripples = Batch(TEXT("/Engine/BasicShapes/Plane.Plane"), TEXT("/Game/Dale/Storm/M_DropWave.M_DropWave"));
    Ripples->SetNumCustomDataFloats(1);
    FRandomStream Seed(12319);
    Drops.SetNum(1350);
    for (FDrop& Drop : Drops)
    {
        Drop.Speed = Seed.FRandRange(692,1070);
        Drop.Direction = FVector(-151./Drop.Speed,52./Drop.Speed,1.);
        Drop.Tilt = FRotationMatrix::MakeFromZ(Drop.Direction).ToQuat();
        Drop.Offset = FVector(Seed.FRand()*1450,Seed.FRand()*1450,Seed.FRand()*1450);
        Drop.Mass = Seed.FRandRange(.54f,1.16f);
        Drop.Length = Drop.Speed*Seed.FRandRange(.009f,.023f);
    }
    Bolt = Batch(Block, TEXT("/Game/Dale/Storm/M_Arc.M_Arc"));
    Smoke = Batch(TEXT("/Engine/BasicShapes/Plane.Plane"), TEXT("/Game/Dale/Fire/M_Smoke.M_Smoke"));
    FFellCrater::Prepare(Pawn);
    BuildImpact();

    Flash = NewObject<UPointLightComponent>(Pawn);
    Flash->SetCastShadows(false);
    Flash->SetLightColor(FLinearColor(.58f,.76f,1.f));
    Flash->SetAttenuationRadius(2550.f);
    Flash->SetSourceRadius(18.f);
    Flash->SetVolumetricScatteringIntensity(0.f);
    Flash->SetWorldLocation(Target()+FVector(0,0,118));
    Flash->SetIntensity(0);
    Flash->RegisterComponent();
    Parts.Add(Flash.Get());

    Grade = NewObject<UPostProcessComponent>(Pawn);
    Grade->bUnbound = true;
    Grade->Priority = 20;
    Grade->BlendWeight = 0;
    auto& Post = Grade->Settings;
    // Adapt to the obscured sky over the duration of the front. Preserve
    // true black and keep the lightning out of the metering loop.
    Post.bOverride_AutoExposureBias = true;
    Post.AutoExposureBias = .46f;
    Post.bOverride_ColorGammaShadows = true;
    Post.ColorGammaShadows = FVector4(1.f,1.f,1.f,1.17f);
    Post.bOverride_SceneColorTint = true;
    Post.bOverride_VignetteIntensity = true;
    Post.bOverride_SceneFringeIntensity = true;
    if (auto* Material = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Dale/Storm/M_Collapse.M_Collapse")))
    {
        Collapse = UMaterialInstanceDynamic::Create(Material,Pawn);
        Post.WeightedBlendables.Array.Emplace(0.f,Collapse.Get());
    }
    Grade->RegisterComponent();
    Parts.Add(Grade.Get());

    RainLoop = NewObject<UAudioComponent>(Pawn);
    RainLoop->bAutoActivate = false;
    RainLoop->SetSound(LoadObject<USoundWave>(nullptr,TEXT("/Game/Dale/Audio/Riffle.Riffle")));
    RainLoop->SetPitchMultiplier(1.42f);
    RainLoop->RegisterComponent();
    Parts.Add(RainLoop.Get());
}

void FFellStorm::BuildImpact()
{
    FRandomStream Seed(410);
    const auto Segment = [&](FVector A, FVector B, double Width)
    {
        const FVector D = B-A;
        Bolt->AddInstance(FTransform(D.Rotation(),(A+B)*.5,FVector(D.Size()+Width,Width,Width)*.01));
    };
    FVector Base = Target();
    for (int32 I=0; I<56; ++I)
    {
        const FVector Next = Base+FVector(Seed.FRandRange(-63,78),Seed.FRandRange(-74,73),Seed.FRandRange(65,152));
        Segment(Base, Next, Seed.FRandRange(3.6f,6.4f));
        if (I%6 == 3)
        {
            FVector Branch = Base;
            const double Side = (I%12 == 3) ? -1. : 1.;
            for (int32 J=0; J<9; ++J)
            {
                const FVector Tip = Branch+FVector(Seed.FRandRange(-30,42),Side*Seed.FRandRange(-9,62),Seed.FRandRange(-56,6));
                Segment(Branch,Tip,1.9-.18*J);
                Branch = Tip;
            }
        }
        Base = Next;
    }
}

void FFellStorm::FindContact(FDrop& Drop, FVector Origin) const
{
    const FVector& Direction = Drop.Direction;
    Drop.TraceStart = Origin;
    Drop.bTracked = true;
    Drop.bWater = false;
    Drop.bLanded = false;
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FellRain),false,Walker.Get());
    if (!Walker->GetWorld()->LineTraceSingleByChannel(Hit,Origin,Origin-520.*Direction,ECC_Visibility,Query))
    {
        Drop.Contact = Origin-520.*Direction;
        Drop.bLanded = true;
        return;
    }
    Drop.Contact = Hit.ImpactPoint;
    auto Height = [this](FVector Point)
    {
        const double X = Point.X*.01;
        if (bStruck && FellBeck::InImpactPool(X,Point.Y*.01)) return 100.*FellBeck::PoolLevel;
        return 100.*FellBeck::WaterLevel(X);
    };
    if (Drop.Contact.Z >= Height(Drop.Contact)) return;
    FVector Water = Drop.Contact;
    Water += Direction*(Height(Water)-Water.Z);
    Water += Direction*(Height(Water)-Water.Z);
    if (InBeckStrip(Water))
    {
        Drop.bWater = true;
        Drop.Contact = Water;
    }
}

void FFellStorm::RefreshCraterContacts()
{
    // The shelf rises and the pool sinks under drops already in flight.
    // Reuse their original rays, including those below the tracking band.
    const auto Changed = [Centre = Target()](const FVector& Point)
    {
        // Covers the new bed and the boulder displaced beyond the lip.
        return FVector::DistSquared2D(Point,Centre) < 300.*300.;
    };
    Splashes.RemoveAllSwap([&Changed](const FSplash& Hit) { return Changed(Hit.Point); },EAllowShrinking::No);
    for (FDrop& Drop : Drops)
    {
        if (Drop.bTracked && !Drop.bLanded && Changed(Drop.Contact))
        {
            FindContact(Drop,Drop.TraceStart);
        }
    }
}

void FFellStorm::DrawImpacts(float Age, float Amount)
{
    auto Lifetime = [](const FSplash& Hit) { return Hit.bWater ? .19f+.32f*Hit.Size : .14f; };
    Splashes.RemoveAllSwap([Age,Lifetime](const FSplash& Hit)
    {
        return Age-Hit.Start > Lifetime(Hit);
    },EAllowShrinking::No);
    // Keep both instance buffers stable, even as short-lived spray comes and goes.
    constexpr int32 WaveCount = 144;
    constexpr int32 BeadCount = 196;
    Poses.Init(FTransform(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector),WaveCount);
    if (Ripples->GetInstanceCount()==0) DrawBatch(Ripples.Get(),Poses);
    int32 Index = 0;
    for (const FSplash& Hit : Splashes)
    {
        if (!Hit.bWater) continue;
        const float Elapsed = Age-Hit.Start;
        const float T = Elapsed/Lifetime(Hit);
        const double Span = (.012+.28*T*(1.23-.45*T))*Hit.Size;
        const bool bPool = bStruck && FellBeck::InImpactPool(Hit.Point.X*.01,Hit.Point.Y*.01);
        const double Flow = bPool ? 0. : 22.+5.*FMath::Sin(Hit.Point.Y*.084);
        const double Drift = Flow*Elapsed;
        FVector Point = Hit.Point+FVector(Drift,bPool ? 0. : 1.2*T*FMath::Sin(Hit.Point.X*.05),.17);
        const double Slope = bPool ? 0. : -.009-.0068*FMath::Cos(.004*Point.X);
        Point.Z += Slope*Drift;
        const double Stretch = bPool ? 1. : 1.+T*(Flow-18.)*.018;
        Poses[Index] = FTransform(FRotator(FMath::RadiansToDegrees(Slope),0,0),Point,FVector(Span*Stretch,Span,1));
        const float Strength = .52f*Amount*Hit.Size*(1.f-FMath::SmoothStep(.04f,1.f,T));
        Ripples->SetCustomDataValue(Index,0,Strength,false);
        if (++Index == WaveCount) break;
    }
    DrawBatch(Ripples.Get(),Poses);
    Ripples->SetVisibility(Index>0);

    Poses.Init(FTransform(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector),BeadCount);
    Index = 0;
    for (const FSplash& Hit : Splashes)
    {
        const double T = Age-Hit.Start;
        if (T > .23 || Index>=BeadCount) continue;
        FRandomStream SpraySeed(GetTypeHash(Hit.Point));
        const int32 Count = Hit.bWater ? SpraySeed.RandRange(1,Hit.Size>1.f ? 5 : 3) : SpraySeed.RandRange(0,2);
        const double Force = Hit.bWater ? 1. : .59;
        for (int32 J=0; J<Count && Index<BeadCount; ++J)
        {
            const double Angle = SpraySeed.FRandRange(0.f,2.f*PI);
            const double Outward = SpraySeed.FRandRange(14.f,57.f);
            const double Rise = SpraySeed.FRandRange(51.f,101.f)*Force*Hit.Size;
            const double Diameter = SpraySeed.FRandRange(.19f,.46f)*Hit.Size;
            const FVector Speed(Outward*FMath::Cos(Angle)+13.,Outward*FMath::Sin(Angle)-4.,Rise);
            const FVector Travel = Speed*T-FVector(0,0,490.*T*T);
            if (Travel.Z < 0.) continue;
            const FVector V = Speed-FVector(0,0,980.*T);
            const double Size = .01*Diameter*Amount*(1.-T*2.4);
            Poses[Index++] = FTransform(V.Rotation(),Hit.Point+Travel,FVector(Size*(1.+V.Size()*.009),Size,Size));
        }
    }
    DrawBatch(Spray.Get(),Poses);
    Spray->SetVisibility(Index>0);
}

void FFellStorm::Precipitation(FVector Eye, float Amount, float Age, float Pull)
{
    Rain->SetVisibility(Amount > .01f);
    if (Amount <= .01f)
    {
        Spray->SetVisibility(false);
        Ripples->SetVisibility(false);
        return;
    }
    Poses.Reset();
    // A lattice wrapped around the listener keeps falling streaks in world space.
    auto Wrap = [](double X) { return X - 1450.*FMath::Floor((X+725.)/1450.); };
    for (FDrop& Drop : Drops)
    {
        const FVector P = Drop.Offset-Age*Drop.Speed*Drop.Direction-Eye;
        const FVector World = Eye+FVector(Wrap(P.X),Wrap(P.Y),Wrap(P.Z));
        const double Width = .174*Drop.Mass*Amount;
        const double Length = Drop.Length*Amount;
        // One trace per nearby falling streak when it passes eye height.
        // The first point of the streak is the leading tip of the drop.
        const double Height = World.Z-Eye.Z;
        if (Height > 60.)
        {
            Drop.bTracked = false;
            Drop.bLanded = false;
        }
        else if (!Drop.bTracked && Height > -80. && FVector::DistSquared2D(World,Eye)<480.*480.)
        {
            FindContact(Drop,World);
        }
        if (Drop.bTracked && !Drop.bLanded && World.Z<=Drop.Contact.Z)
        {
            Drop.bLanded = true;
            if (Amount > .16f && Pull == 0 && FVector::DistSquared2D(Drop.Contact,World)<40.*40.)
            {
                Splashes.Add(FSplash{Drop.Contact,Age-float((Drop.Contact.Z-World.Z)/Drop.Speed),Drop.Mass,Drop.bWater});
            }
        }
        const FVector Draw = FMath::Lerp(World+Drop.Direction*(Length*.5),CubeCenter,double(Pull)*.97);
        const bool bClipped = FVector::DistSquared(Draw,Eye)<2500 || Drop.bLanded || Height < -540.;
        const FQuat Rotation = Pull>0 ? FQuat::Slerp(Drop.Tilt,FRotationMatrix::MakeFromZ(World-CubeCenter).ToQuat(),Pull) : Drop.Tilt;
        Poses.Emplace(Rotation,Draw,bClipped ? FVector::ZeroVector : FVector(Width,Width,Length)*.01);
    }
    DrawBatch(Rain.Get(),Poses);
    DrawImpacts(Age,Amount*(1.f-Pull));
}

void FFellStorm::Steam(FVector Eye, float Age)
{
    const FQuat Face = FRotationMatrix::MakeFromZ(Eye-Target()).ToQuat();
    Poses.Reset();
    for (int32 I=0; I<22; ++I)
    {
        const double Phase = FMath::Frac(.222*Age+I*.415);
        const double Angle = 2.4*I;
        const double Height = FMath::Min(Phase,Age*.69)*197.;
        const FVector Offset(42.*FMath::Cos(Angle)+Height*.31,42.*FMath::Sin(Angle),Height);
        const double Size = (.73+.52*Phase)*FMath::Sin(PI*Phase)*FMath::Clamp(1.4-.16*Age,.44,1.);
        Poses.Emplace(Face,Target()+Offset,FVector(Size,1.53*Size,1.));
    }
    DrawBatch(Smoke.Get(),Poses);
}

void FFellStorm::StarDust(const FRotator& View, float Lift)
{
    if (Lift <= 0 || Lift >= 1)
    {
        if (Motes->IsVisible()) { Motes->SetVisibility(false); }
        return;
    }

    const FQuat Frame = View.Quaternion();
    const FQuat Face = FRotationMatrix::MakeFromZX(-Frame.GetAxisX(),Frame.GetAxisY()).ToQuat();
    // The same grains start at the glove, curl past the bevel and fade into the sky.
    FRandomStream Seed(763);
    Poses.Reset();
    for (int32 I=0; I<46; ++I)
    {
        const double Start = Seed.FRandRange(.04f,.52f);
        const double Life = Seed.FRandRange(.32f,.58f);
        const double T = FMath::Clamp((Lift-Start)/Life,0.,1.);
        const double Angle = I*2.39996 + T*1.3;
        const double Radius = Seed.FRandRange(6.f,10.f) + 3.9*FMath::Sin(UE_PI*T);
        const double Drift = Seed.FRandRange(9.f,22.f)*T*T;
        const bool FromPalm = I%3 == 0;
        const double Height = FromPalm ? -10.2 - 5.*FMath::SmoothStep(.22f,.53f,Lift) + Drift : -9.2 + Drift;
        const double Orbit = FromPalm ? Radius*.51 : Radius;
        const FVector Offset(Orbit*FMath::Cos(Angle),Orbit*FMath::Sin(Angle),Height);
        const double Fade = FMath::Sin(UE_PI*T)*(1.-FMath::SmoothStep(.78f,1.f,Lift));
        const double Size = Seed.FRandRange(.011f,.034f)*Fade;
        Poses.Emplace(Face,CubeCenter+Frame.RotateVector(Offset),FVector(Size,Size,1.));
    }
    DrawBatch(Motes.Get(),Poses);
    Motes->SetVisibility(true);
}

void FFellStorm::Update(float Delta, float StormSeconds, float InspectSeconds, const FTransform& Held, float BurnSeconds, float StarGlow)
{
    if (!Walker.IsValid() || StormSeconds<0) return;
    const float Age = StormSeconds-10.f;
    const float Cover = FMath::SmoothStep(0.f,8.6f,StormSeconds);
    const float Downpour = FMath::SmoothStep(4.3f,9.f,StormSeconds);
    const float Pull = FMath::SmoothStep(3.4f,4.95f,BurnSeconds);
    const float Flare = StrikeLight(Age);
    const float Volume = UFellSoundscape::EffectsVolumeFor(Walker->GetWorld());

    if (Overcast.IsValid())
    {
        Overcast->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"),.095f+.69f*Cover);
        Overcast->SetScalarParameterValue(TEXT("Cloud_GlobalDensity"),.038f+.325f*Cover);
    }
    if (Sun.IsValid()) Sun->SetIntensity(SunPower*(1.f-.69f*Cover+Flare*4.f));
    if (Sky.IsValid()) Sky->SetIntensity(SkyPower*(1.f+.19f*Cover*Cover));
    Grade->BlendWeight = Cover;
    auto& Post = Grade->Settings;
    Post.SceneColorTint = FLinearColor(.76f,.87f,.97f)*(1.f+Flare*5.f);
    Post.VignetteIntensity = .31f+.68f*Pull;
    Post.SceneFringeIntensity = 6.f*Pull;
    if (Pull>0 && Collapse.IsValid())
    {
        Collapse->SetScalarParameterValue(TEXT("Power"),Pull);
        Post.WeightedBlendables.Array[0].Weight = 1.f;
    }
    if (Downpour>0)
    {
        RainLoop->SetVolumeMultiplier(.73f*Downpour*Volume*(1.f-.8f*FMath::SmoothStep(.45f,1.7f,InspectSeconds))
            *(1.f-FMath::SmoothStep(.84f,1.47f,BurnSeconds)));
        if (!RainLoop->IsPlaying() && BurnSeconds < 0) RainLoop->Play();
    }

    FMinimalViewInfo View;
    Walker->CalcCamera(0,View);
    if (Age >= 0 && !bStruck)
    {
        bStruck = true;
        Cube->SetVisibility(true);
        FFellCrater::Strike(Walker.Get(),Target());
        RefreshCraterContacts();
        Smoke->SetVisibility(true);
        auto* Crack = LoadObject<USoundWave>(nullptr,TEXT("/Game/Dale/Fire/Impact.Impact"));
        UGameplayStatics::PlaySound2D(Walker.Get(),Crack,Volume*1.6f,.71f,0,nullptr,Walker.Get(),false);
        UGameplayStatics::PlaySound2D(Walker.Get(),Crack,Volume*2.f,.31f,0,nullptr,Walker.Get(),false);
    }
    Bolt->SetVisibility(Age >= 0.f && Age < .22f);
    if (Age < FlashEnd) { Flash->SetIntensity(470000.f*Flare); }
    if (bStruck)
    {
        Steam(View.Location,Age);
        CubeCenter = Held.GetLocation();
        if (Pull > 0) CubeCenter = FMath::Lerp(CubeCenter,View.Location,.58*Pull);
        const FQuat Turn = Held.GetRotation();
        const float Lift = FMath::Clamp((InspectSeconds-FellCubeMotion::LiftOff+.28f)/1.32f,0.f,1.f);
        StarDust(View.Rotation,Lift);
        if (Age >= FlashEnd)
        {
            // After the lightning fades, the reflection stays on the wet bank
            // until the hand covers the star. Both sources share one component.
            const float Reveal = .46f*FMath::SmoothStep(FlashEnd,1.27f,Age)
                + .54f*FMath::SmoothStep(.08f,.65f,InspectSeconds);
            FellCubeMotion::ReflectStarlight(*Flash.Get(),CubeCenter,View.Rotation,InspectSeconds,BurnSeconds,StarGlow,Reveal);
        }
        Cube->SetWorldTransform(FTransform(Turn,CubeCenter,FVector(.01*FellCubeMotion::SideCm*(1.-.83*Pull))));
        if (Obsidian.IsValid())
        {
            Obsidian->SetVectorParameterValue(TEXT("AxisNegX"),FLinearColor(-Turn.GetAxisX()));
            Obsidian->SetVectorParameterValue(TEXT("AxisY"),FLinearColor(Turn.GetAxisY()));
            const FVector Local = Cube->GetComponentTransform().InverseTransformPosition(View.Location)/50.;
            Obsidian->SetVectorParameterValue(TEXT("LocalEye"),FLinearColor(-Local.X,Local.Y,Local.Z,1));
            // M_Obsidian ramps the star from 0 to full glow over Burn = 0.48 .. 0.53.
            const float Phase = BurnSeconds < 0.f ? .48f + .05f*StarGlow : BurnSeconds-.36f;
            Obsidian->SetScalarParameterValue(TEXT("Burn"),Phase);
            Obsidian->SetScalarParameterValue(TEXT("Lift"),Lift);
        }
    }
    const float Freeze = FMath::SmoothStep(1.05f,1.97f,BurnSeconds);
    RainTime += Delta*(1.f-Freeze);
    Precipitation(View.Location,Downpour*(1.f-.93f*Freeze+Pull),RainTime,Pull);
}


