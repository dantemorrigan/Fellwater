#include "FellStorm.h"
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
        static const FVector2D Knots[] = {
            {-550,27}, {-165,33}, {-73,19}, {-39,8}, {-26,7}, {-9,11}, {2,7.6}, {7,7.3},
            {12,9.15}, {16,9.6}, {23,7.6}, {30,8.8}, {43,15}, {59,14}, {77,20}, {91,34},
            {127,29}, {165,56}, {260,60}, {530,93}
        };
        const double X = Point.X*.01;
        if (X < -299 || X > 420) return false;
        int32 I = 0;
        while (X > Knots[I+1].X) ++I;
        const auto& A = Knots[FMath::Max(0,I-1)];
        const auto& B = Knots[I];
        const auto& C = Knots[I+1];
        const auto& D = Knots[FMath::Min(I+2,int32(UE_ARRAY_COUNT(Knots))-1)];
        const double Span = C.X-B.X;
        const double M = Span*(C.Y-A.Y)/(C.X-A.X);
        const double N = Span*(D.Y-B.Y)/(D.X-B.X);
        const double Centre = FMath::CubicInterp(B.Y,M,C.Y,N,(X-B.X)/Span);
        return FMath::Abs(Point.Y-100.*Centre) < 325.;
    }

    // Tools/crater.py joins two water levels underneath the buried rim.
    // The sheltered inner pool is flat and has no downstream current.
    constexpr double PoolLevel = -31.2;
    bool InImpactPool(FVector Point, FVector Centre)
    {
        const FVector D = Point - Centre;
        return FMath::Square(.93*D.X + .039*D.Y) + FMath::Square(1.06*D.Y) < 90.*90.;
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
    Drops.SetNum(1350);
    Bolt = Batch(Block, TEXT("/Game/Dale/Storm/M_Arc.M_Arc"));
    Smoke = Batch(TEXT("/Engine/BasicShapes/Plane.Plane"), TEXT("/Game/Dale/Fire/M_Smoke.M_Smoke"));
    FFellCrater::Prepare(Pawn);
    BuildImpact();

    Flash = NewObject<UPointLightComponent>(Pawn);
    Flash->SetCastShadows(false);
    Flash->SetLightColor(FLinearColor(.58f,.76f,1.f));
    Flash->SetAttenuationRadius(2550.f);
    Flash->SetSourceRadius(18.f);
    Flash->SetWorldLocation(Target()+FVector(0,0,118));
    Flash->SetIntensity(0);
    Flash->RegisterComponent();
    Parts.Add(Flash.Get());

    Grade = NewObject<UPostProcessComponent>(Pawn);
    Grade->bUnbound = true;
    Grade->Priority = 20;
    Grade->BlendWeight = 0;
    auto& Post = Grade->Settings;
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

void FFellStorm::FindContact(FDrop& Drop, FVector Origin, FVector Direction) const
{
    Drop.bTracked = true;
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
        if (bStruck && InImpactPool(Point,Target())) return PoolLevel;
        return -.009*Point.X-1.7*FMath::Sin(.004*Point.X);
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

void FFellStorm::DrawImpacts(float Age, float Amount)
{
    auto Lifetime = [](const FSplash& Hit) { return Hit.bWater ? .19f+.32f*Hit.Size : .14f; };
    Splashes.RemoveAllSwap([this,Age,Lifetime](const FSplash& Hit)
    {
        // Discard in-flight contacts sampled before the lightning strike.
        return Age-Hit.Start > Lifetime(Hit) || (bStruck && Hit.bWater &&
            InImpactPool(Hit.Point,Target()) && Hit.Point.Z > PoolLevel + .5);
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
        const bool bPool = bStruck && InImpactPool(Hit.Point,Target());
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
    FRandomStream Seed(12319);
    // A lattice wrapped around the listener keeps falling streaks in world space.
    auto Wrap = [](double X) { return X - 1450.*FMath::Floor((X+725.)/1450.); };
    for (FDrop& Drop : Drops)
    {
        const double Speed = Seed.FRandRange(692,1070);
        const FVector Direction(-151./Speed,52./Speed,1.);
        const FQuat Tilt = FRotationMatrix::MakeFromZ(Direction).ToQuat();
        const FVector P = FVector(Seed.FRand()*1450,Seed.FRand()*1450,Seed.FRand()*1450)-Age*Speed*Direction-Eye;
        const FVector World = Eye+FVector(Wrap(P.X),Wrap(P.Y),Wrap(P.Z));
        const float Mass = Seed.FRandRange(.54f,1.16f);
        const double Width = .174*Mass*Amount;
        const double Length = Speed*Seed.FRandRange(.009f,.023f)*Amount;
        // One trace per nearby falling streak when it passes eye height.
        // The first point of the streak is the leading tip of the drop.
        const double Height = World.Z-Eye.Z;
        if (Height > 60.) Drop = {};
        else if (!Drop.bTracked && Height > -80. && FVector::DistSquared2D(World,Eye)<480.*480.)
        {
            FindContact(Drop,World,Direction);
        }
        if (Drop.bTracked && !Drop.bLanded && World.Z<=Drop.Contact.Z)
        {
            Drop.bLanded = true;
            if (Amount > .16f && Pull == 0 && FVector::DistSquared2D(Drop.Contact,World)<40.*40.)
            {
                Splashes.Add(FSplash{Drop.Contact,Age-float((Drop.Contact.Z-World.Z)/Speed),Mass,Drop.bWater});
            }
        }
        const FVector Draw = FMath::Lerp(World+Direction*(Length*.5),CubeCenter,double(Pull)*.97);
        const bool bClipped = FVector::DistSquared(Draw,Eye)<2500 || Drop.bLanded || Height < -540.;
        const FQuat Rotation = Pull>0 ? FQuat::Slerp(Tilt,FRotationMatrix::MakeFromZ(World-CubeCenter).ToQuat(),Pull) : Tilt;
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
    const float Flare = Age<0 ? 0.f : FMath::Exp(-16.f*Age)+.46f*FMath::Exp(-38.f*FMath::Abs(Age-.17f));
    const float Volume = UFellSoundscape::EffectsVolumeFor(Walker->GetWorld());

    if (Overcast.IsValid())
    {
        Overcast->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"),.095f+.69f*Cover);
        Overcast->SetScalarParameterValue(TEXT("Cloud_GlobalDensity"),.038f+.39f*Cover);
    }
    if (Sun.IsValid()) Sun->SetIntensity(SunPower*(1.f-.76f*Cover+Flare*4.f));
    if (Sky.IsValid()) Sky->SetIntensity(SkyPower*(1.f-.34f*Cover));
    Grade->BlendWeight = Cover;
    auto& Post = Grade->Settings;
    Post.SceneColorTint = FLinearColor(.66f,.8f,.96f)*(1.f+Flare*5.f);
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
        Smoke->SetVisibility(true);
        auto* Crack = LoadObject<USoundWave>(nullptr,TEXT("/Game/Dale/Fire/Impact.Impact"));
        UGameplayStatics::PlaySound2D(Walker.Get(),Crack,Volume*1.6f,.71f,0,nullptr,Walker.Get(),false);
        UGameplayStatics::PlaySound2D(Walker.Get(),Crack,Volume*2.f,.31f,0,nullptr,Walker.Get(),false);
    }
    Bolt->SetVisibility(Flare>.12f);
    if (InspectSeconds < FellCubeMotion::LiftOff-.28f) { Flash->SetIntensity(470000.f*Flare); }
    if (bStruck)
    {
        Steam(View.Location,Age);
        CubeCenter = Held.GetLocation();
        if (Pull > 0) CubeCenter = FMath::Lerp(CubeCenter,View.Location,.58*Pull);
        const FQuat Turn = Held.GetRotation();
        const float Lift = FMath::Clamp((InspectSeconds-FellCubeMotion::LiftOff+.28f)/1.32f,0.f,1.f);
        StarDust(View.Rotation,Lift);
        if (InspectSeconds >= 0 && Lift <= 0)
        {
            // A soft reflection keeps the dark fingertips readable against the crater.
            const float Light = FMath::SmoothStep(.08f,.65f,InspectSeconds) *
                (1.f-FMath::SmoothStep(3.12f,FellCubeMotion::LiftOff-.28f,InspectSeconds));
            Flash->SetWorldLocation(CubeCenter+View.Rotation.RotateVector(FVector(-15.,6.,9.)));
            Flash->SetAttenuationRadius(37.f);
            Flash->SetSourceRadius(4.f);
            Flash->SetSpecularScale(.25f);
            Flash->SetIntensity(18.f*Light);
        }
        else if (Lift > 0 && BurnSeconds < 0)
        {
            // Bounce light from the underside while the hand opens.
            const float Bloom = FMath::SmoothStep(0.f,.36f,Lift)*(1.f-FMath::SmoothStep(.36f,1.f,Lift));
            const double Height = -3.8 - 5.4*FMath::SmoothStep(.20f,.66f,Lift);
            Flash->SetWorldLocation(CubeCenter+View.Rotation.RotateVector(FVector(-5.,-2.2,Height)));
            Flash->SetAttenuationRadius(34.f);
            Flash->SetSourceRadius(1.8f);
            Flash->SetSpecularScale(0.f);
            Flash->SetLightColor(FLinearColor(.36f,.55f,1.f));
            Flash->SetIntensity(44.f*Bloom + 16.f*Lift + 30.f*StarGlow*StarGlow);
        }
        else if (BurnSeconds >= 0)
        {
            // Fade the reflected starlight into the transition.
            const float Fade = FMath::SmoothStep(FellCubeMotion::Ignition,1.28f,BurnSeconds);
            Flash->SetWorldLocation(CubeCenter+View.Rotation.RotateVector(FVector(-5.,-2.2,-9.2)));
            Flash->SetIntensity(46.f*(1.f-Fade));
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


