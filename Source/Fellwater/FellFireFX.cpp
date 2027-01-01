#include "FellFire.h"

#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "FellSoundscape.h"
#include "Fellwater.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWave.h"

void UFellFire::SetupFX()
{
	auto* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	auto* Fleck = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	const auto Prepare = [](UStaticMeshComponent* Mesh, UStaticMesh* Shape, UMaterialInterface* Surface, int32 Priority)
	{
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		Mesh->SetVisibleInRayTracing(false);
		Mesh->SetReceivesDecals(false);
		Mesh->SetTranslucentSortPriority(Priority);
		Mesh->SetStaticMesh(Shape);
		Mesh->SetMaterial(0, Surface);
	};
	const auto Add = [&](ELayer Layer, UStaticMesh* Shape, const TCHAR* Path, int32 Priority)
	{
		auto* Mesh = NewObject<UInstancedStaticMeshComponent>(Walker);
		Prepare(Mesh, Shape, LoadObject<UMaterialInterface>(nullptr, Path), Priority);
		Mesh->RegisterComponent();
		Layers[int32(Layer)].Mesh = Mesh;
	};
	Add(ELayer::Heart, Sphere, TEXT("/Game/Dale/Fire/M_Heart.M_Heart"), 4);
	Add(ELayer::Flame, Plane, TEXT("/Game/Dale/Fire/M_Flame.M_Flame"), 3);
	Add(ELayer::Smoke, Plane, TEXT("/Game/Dale/Fire/M_Smoke.M_Smoke"), 1);
	Add(ELayer::Ember, Fleck, TEXT("/Game/Dale/Wight/M_HotFleck.M_HotFleck"), 0);
	Add(ELayer::Ash, Fleck, TEXT("/Game/Dale/Fire/M_Cinder.M_Cinder"), 0);
	// The palm starts with a sub-centimetre spark right next to the eye.
	// Keep its bounds and visibility separate from the world particle batches.
	for (int32 I = 0; I < 4; ++I)
	{
		auto* Part = NewObject<UStaticMeshComponent>(Walker);
		const ELayer Layer = I ? ELayer::Flame : ELayer::Heart;
		auto* Mesh = Layers[int32(Layer)].Mesh.Get();
		Prepare(Part, Mesh->GetStaticMesh(), Mesh->GetMaterial(0), I ? 3 : 4);
		Part->SetBoundsScale(2.f);
		Part->SetVisibility(false);
		Part->RegisterComponent();
		if (I)
		{
			if (auto* Flame = Part->CreateDynamicMaterialInstance(0))
			{
				Flame->SetScalarParameterValue(TEXT("Phase"), float(I)*.71f);
			}
		}
		HandFX.Add(Part);
	}
	Scorch = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Fire/M_Ash.M_Ash"));
	HotGouge = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Dale/Fire/M_HotGouge.M_HotGouge"));
	Torch = Light();
	// A finite source avoids blowing out the glove at a ten-centimetre distance.
	Torch->SetUseInverseSquaredFalloff(false);
	Torch->SetIntensityUnits(ELightUnits::Unitless);
	Torch->SetLightFalloffExponent(4.3f);
	Torch->SetAttenuationRadius(575.f);
	Torch->SetLightColor(FLinearColor(1.f,.379f,.09f),false);
}

void UFellFire::FBatch::Flush()
{
	auto* Batch = Mesh.Get();
	if (!Batch) { return; }
	const int32 Old = Batch->GetInstanceCount();
	if (Poses.IsEmpty())
	{
		if (Old) { Batch->ClearInstances(); }
		return;
	}
	// Keep the same slots for a moving flame so its random phase stays stable.
	if (Old < Poses.Num())
	{
		TArray<FTransform> Extras(Poses.GetData()+Old, Poses.Num()-Old);
		Batch->AddInstances(Extras, false, false, false);
	}
	else if (Old > Poses.Num())
	{
		TArray<int32> Unused;
		for (int32 I = Old-1; I >= Poses.Num(); --I) { Unused.Add(I); }
		Batch->RemoveInstances(Unused, true);
	}
	Batch->BatchUpdateInstancesTransforms(0, Poses, false, true, true);
	Poses.Reset();
}

UPointLightComponent* UFellFire::Light()
{
	auto* Source = NewObject<UPointLightComponent>(Walker);
	Source->SetMobility(EComponentMobility::Movable);
	Source->SetVisibility(false);
	Source->SetCastShadows(false);
	Source->SetIntensityUnits(ELightUnits::Candelas);
	Source->SetAttenuationRadius(495.f);
	Source->SetSourceRadius(13.f);
	Source->SetSoftSourceRadius(24.f);
	Source->SetSpecularScale(.31f);
	Source->SetVolumetricScatteringIntensity(.23f);
	Source->SetLightColor(FLinearColor(1.f,.284f,.057f),false);
	Source->RegisterComponent();
	return Source;
}

void UFellFire::Illuminate(UPointLightComponent* Source, const FVector& Center, double PowerScale) const
{
	if (!Source) { return; }
	const double Flicker = 1.+.047*FMath::Sin(18.*Clock)+.036*FMath::Sin(37.*Clock)+.071*FMath::Sin(9.2*Clock);
	Source->SetWorldLocation(Center);
	Source->SetIntensity(float((Source == Torch ? 17. : 12.5)*Flicker*PowerScale));
	Source->SetVisibility(PowerScale > .001);
}

void UFellFire::Sheet(ELayer Layer, const FVector& Center, FVector Axis, double Width, double Height, int32 HandSlot)
{
	if (Width < .06 || Height < .06) { return; }
	const FVector Sight = (Viewer-Center).GetSafeNormal();
	const FVector Across = FVector::CrossProduct(Sight, Axis).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	// Avoid losing the silhouette entirely when looking down the flight path.
	Axis = (Axis - Sight * (.82 * Axis.Dot(Sight))).GetSafeNormal();
	const FQuat Frame = FRotationMatrix::MakeFromXY(Across, -Axis).ToQuat();
	const FTransform Transform(Frame, Center, FVector(Width*.01,Height*.01,1.));
	if (HandSlot < 0) { Layers[int32(Layer)].Poses.Add(Transform); }
	else { HandFX[HandSlot]->SetWorldTransform(Transform); }
}

void UFellFire::Emit(ELayer Layer, const FVector& Center, const FVector& Velocity, double Size, float Life)
{
	if (Motes.Num() < 512) { Motes.Add(FMote{Layer,Center,Velocity,Size,Life}); }
}

void UFellFire::DrawBall(const FVector& Center, double Strength, const FVector& Up, bool bFlying)
{
	const double Pulse = 1.+.027*FMath::Sin(Clock*12.1)+.022*FMath::Sin(Clock*21.7);
	const double R = (.68*(bFlying ? 1. : 1.-Handoff)+10.52*Strength)*Pulse;
	if (!bFlying && R < .06)
	{
		for (auto& Part : HandFX) { Part->SetVisibility(false); }
		return;
	}
	const FTransform Core(FQuat::Identity, Center, FVector(R, R*.98, R*1.04)/50.);
	if (bFlying) { Layers[int32(ELayer::Heart)].Poses.Add(Core); }
	else
	{
		HandFX[0]->SetWorldTransform(Core);
		for (auto& Part : HandFX) { Part->SetVisibility(true); }
	}
	const FVector Side = (Viewer-Center).Cross(Up).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	const FVector Front = (Viewer-Center).GetSafeNormal();
	const double Wind = .17*FMath::Sin(Clock*5.3)+.09*FMath::Sin(Clock*9.7);
	const FVector Plume = (Up+Side*Wind).GetSafeNormal();
	Sheet(ELayer::Flame, Center+Plume*R*.79, Plume, R*2.3, R*(bFlying ? 4.3 : 2.57), bFlying ? -1 : 1);
	for (int32 I : {-1,1})
	{
		const double Lift = .13+.09*FMath::Sin(Clock*7.5+I);
		const FVector Edge = Center+R*(Side*(I*.66)+Up*Lift+Front*.10);
		const FVector Lean = (Plume+Side*(I*.18+.14*FMath::Cos(Clock*6.+I))).GetSafeNormal();
		Sheet(ELayer::Flame, Edge, Lean, R*1.21, R*(2.02+I*Wind), bFlying ? -1 : (I < 0 ? 2 : 3));
	}
	if (bFlying) { return; }
	// Stray cinders spiral around the hand then separate and rise in world space.
	for (int32 I = 0; I < 8; ++I)
	{
		const double Phase = Clock*(2.2+I*.23)+I*2.4;
		const FVector Orbit = Side*FMath::Cos(Phase)+Front*FMath::Sin(Phase);
		const FVector Drift = Orbit*(1.1+.17*FMath::Cos(I+Clock*4.))+Up*(.38+.81*FMath::Sin(Phase*1.6));
		const FVector Tangent = Up.Cross(Orbit)+.3*Up;
		const double Width = (.04*(1.-Handoff)+.14*Strength)*(.63+.37*FMath::Sin(Clock*16.+I));
		Layers[int32(ELayer::Ember)].Poses.Emplace(Tangent.Rotation(), Center+Drift*R, FVector(Width*2.9,Width,Width)*.01);
	}
	const double Rate = (10.*(1.-Handoff)+30.*Strength)*Step;
	for (int32 I = 0; I < FMath::FloorToInt(Rate+FMath::FRand()); ++I)
	{
		Emit(ELayer::Ember, Center+FMath::VRand()*R*.78, FMath::VRand()*27.+Up*43.,
			FMath::FRandRange(.055f,.18f), FMath::FRandRange(.19f,.54f));
	}
}

void UFellFire::DrawBlade()
{
	const FVector Edge = Blade.Tip - Blade.Base;
	const FVector Along = Edge.GetSafeNormal();
	const FVector Up = FVector::UpVector;
	const double Heat = Blade.Heat;
	const double Speed = FMath::SmoothStep(140., 1780., Blade.TipSpeed.Size());
	// The palm and blade share a light. Its source travels with the front
	// of the fire, clear of the guard where the gauntlets meet.
	Illuminate(Torch, Blade.Base + Edge * (.16 + .41 * Heat), .42 * Heat);
	const float Volume = float(Heat * (.15 + .09 * Speed)) * UFellSoundscape::EffectsVolumeFor(GetWorld());
	if (Volume > .001f && !Blade.Crackle.IsValid())
	{
		Blade.Crackle = UGameplayStatics::SpawnSound2D(this, Cues.FindRef(TEXT("Flame")), Volume, .92f);
	}
	if (Blade.Crackle.IsValid())
	{
		Blade.Crackle->SetVolumeMultiplier(Volume);
		Blade.Crackle->SetPitchMultiplier(float(.92 + .22 * Speed));
	}

	// Keep steel visible between wisps. The flame leans away from the
	// local motion of the blade, strongest near the point during a cut.
	constexpr int32 Wisps = 10;
	const FVector Side = BladeMesh ? BladeMesh->GetRightVector() : FVector::RightVector;
	for (int32 I = 0; I < Wisps; ++I)
	{
		const double T = (I + .78 + .09 * FMath::Sin(Clock * 4. + I)) / Wisps;
		const double Lit = FMath::SmoothStep(T - .10, T, Heat);
		if (Lit <= 0.) { break; }
		const double Phase = I * 2.4 + Clock * 8.1;
		const double Flicker = .72 + .28 * FMath::Sin(Phase);
		const double NearEye = 1.-FMath::SmoothStep(48.,124.,FVector::Dist(Viewer,Blade.Base+T*Edge));
		const double Width = (1. - .33 * T) * Lit * (1. - .24*NearEye - .12*Speed);
		const double Sign = (I % 2) ? -1. : 1.;
		const double Bevel = 3.2 - 1.38*T - 1.8*FMath::Pow(T, 10.);
		const FVector Root = Blade.Base + T * Edge + Side * (Sign * Bevel);
		const FVector Velocity = FMath::Lerp(Blade.BaseSpeed, Blade.TipSpeed, T);
		const FVector Air = Up * 76. + Along * 24. - Velocity * .17 + Side * (Sign * 41. + 14. * FMath::Sin(Phase));
		const FVector Plume = Air.GetSafeNormal(UE_SMALL_NUMBER, Up);
		const double Height = Lit * (1.-.18*NearEye) * (2.1 + 6.2*Flicker + 2.4*Speed*T);
		Sheet(ELayer::Flame, Root + Plume*(Height*.28), Plume, Width * (2.6 + 2.8*Flicker), Height);
	}

	// Leave cinders in world space between rendered poses, even on a fast return cut.
	const double Rate = (11. + Speed * 47.) * Heat * Step;
	const int32 Count = FMath::FloorToInt(Rate + FMath::FRand());
	for (int32 I = 0; I < Count; ++I)
	{
		const double T = Heat * FMath::FRandRange(.15f, 1.f);
		const FVector Velocity = FMath::Lerp(Blade.BaseSpeed, Blade.TipSpeed, T);
		const FVector Root = Blade.Base + Edge * T - Velocity * (FMath::FRand() * Step);
		const FVector Drift = Up * 64. + FMath::VRand() * 47. + Velocity * .06;
		Emit(ELayer::Ember, Root, Drift, FMath::FRandRange(.05f, .13f), FMath::FRandRange(.13f, .38f));
		if (Speed > .48 && !(I % 2)) { Emit(ELayer::Flame, Root, Drift, 5. * Speed, .067f); }
	}
}

void UFellFire::DrawHotCut(FBurn& Patch)
{
	const double T = Patch.Age;
	const double Flash = FMath::Exp(-14.*T);
	const double Fade = 1. - FMath::SmoothStep(.62, 2.40, T);
	const double Heat = Patch.Strength * Fade * (1. - .38*FMath::SmoothStep(.06, .83, T));
	const FVector Up = FVector::UpVector;
	FVector Tangent = Up.Cross(Patch.Normal).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	if (const auto* Mark = Patch.Gouge.Get())
	{
		// Follow the wounded plate as it pivots, then let debris and smoke
		// leave in world space. The glow itself stays on the steel.
		Patch.Normal = -Mark->GetForwardVector();
		Tangent = Mark->GetUpVector();
	}
	if (Patch.Coals.IsValid()) { Patch.Coals->SetScalarParameterValue(TEXT("Heat"), float(Heat)); }
	Illuminate(Patch.Light.Get(), Patch.Center + Patch.Normal*6., Heat*(.28 + .22*Flash));
	const FVector Source = Patch.Center + Tangent*FMath::FRandRange(-5.f,5.f) + Patch.Normal*1.6;
	const FVector Drift = Patch.Normal*14. + Up*43.;
	const double Sparks = (15.*Heat + 39.*Flash)*Step;
	for (int32 I = 0; I < FMath::FloorToInt(Sparks + FMath::FRand()); ++I)
	{
		Emit(ELayer::Ember, Source + FMath::VRand()*1.8, Drift + Up*23. + FMath::VRand()*31.,
			FMath::FRandRange(.09f,.21f), FMath::FRandRange(.33f,.72f));
	}
	if (FMath::FRand() < Step * 8.*Fade)
	{
		Emit(ELayer::Smoke, Source, Drift + FMath::VRand()*11., 14. + 12.*Heat, FMath::FRandRange(.64f,1.08f));
	}
	if (FMath::FRand() < Step * 9.*Heat)
	{
		Emit(ELayer::Ash, Source, Drift + FMath::VRand()*20., FMath::FRandRange(.14f,.34f), .93f);
	}
}

void UFellFire::DrawBurn(FBurn& Patch)
{
	if (Patch.bFromBlade) { DrawHotCut(Patch); return; }
	const bool Victim = Patch.Victim.IsValid();
	const FVector Up = FVector::UpVector;
	const FVector Normal = Victim ? Up : Patch.Normal;
	FVector U,V;
	Normal.FindBestAxisVectors(U,V);
	const double T = Patch.Age;
	const double Heat = .38+.62*Patch.Strength;
	const double Fade = 1.-FMath::SmoothStep(3.15,4.92,T);
	const double Flash = FMath::Exp(-11.*T);
	const double Reach = (Victim ? 16. : 39.)*Heat*(.43+.57*FMath::SmoothStep(.0,.38,T));
	const FVector Focus = Patch.Center+Normal*(Victim ? 0. : 4.);
	Illuminate(Patch.Light.Get(), Focus+Up*18.+Patch.Normal*9., Heat*(1.16*Fade+6.7*Flash));
	if (Patch.Coals.IsValid()) { Patch.Coals->SetScalarParameterValue(TEXT("Heat"), float(Fade*Heat)); }
	if (Patch.Crackle.IsValid())
	{
		Patch.Crackle->SetWorldLocation(Patch.Center);
		Patch.Crackle->SetVolumeMultiplier(float(.24*Fade*Heat)*UFellSoundscape::EffectsVolumeFor(GetWorld()));
	}
	const int32 Count = Victim ? 5 : 9;
	for (int32 I = 0; I < Count; ++I)
	{
		const double A = 2.4*I;
		const FVector Radial = (FMath::Cos(A)*U+FMath::Sin(A)*V);
		const FVector P = Focus+Radial*Reach*FMath::Sqrt(double(I)/Count);
		const double Height = (Victim ? 49. : 74.)*Heat*(Fade+Flash)*(.97+.21*FMath::Sin(Clock*9.+I)-.4*I/Count);
		const FVector Lean = (Up+Normal*.52+Radial*.21+U*(.14*FMath::Cos(I+Clock*5.))).GetSafeNormal();
		Sheet(ELayer::Flame,P+Lean*(Height*.34),Lean,Height*.84,Height);
	}
	if (FMath::FRand() < Step*10.)
	{
		Emit(ELayer::Smoke, Focus+U*Reach*FMath::FRandRange(-.8f,.8f)+Up*(22.*Fade),
			FVector(14,0,63)+FMath::VRand()*19., 56.+39.*Heat, FMath::FRandRange(1.1f,2.1f));
	}
	if (FMath::FRand() < Step*36.*Fade)
	{
		Emit(ELayer::Ember, Focus+FMath::VRand()*Reach*.7, Up*94.+FMath::VRand()*63.,
			FMath::FRandRange(.1f,.28f), FMath::FRandRange(.4f,1.1f));
	}
	if (FMath::FRand() < Step*11.)
	{
		Emit(ELayer::Ash, Focus+Up*25., Up*65.+FMath::VRand()*42., FMath::FRandRange(.25f,.65f), 1.6f);
	}
}

void UFellFire::DrawMotes(float Dt)
{
	for (int32 I = Motes.Num()-1; I >= 0; --I)
	{
		FMote& M = Motes[I];
		M.Age += Dt;
		if (M.Age >= M.Life) { Motes.RemoveAtSwap(I); continue; }
		const double T = M.Age, Age = T/M.Life;
		const FVector Drift = M.Velocity*T;
		const double Size = M.Size*(1.-FMath::SmoothStep(.45,1.,Age));
		const FVector P = M.Origin+Drift;
		if (M.Layer == ELayer::Smoke)
		{
			const double Span = Size*(.24+Age*1.42);
			Sheet(M.Layer,P,FVector::UpVector,Span,Span*1.22);
		}
		else if (M.Layer == ELayer::Flame)
		{
			Sheet(M.Layer,P,M.Velocity.GetSafeNormal(),Size*.85,Size*1.4);
		}
		else if (M.Layer == ELayer::Ash)
		{
			const FVector Fall(FMath::Sin(T*11.)*4.,FMath::Cos(T*7.)*3.,-48.*T*T);
			Layers[int32(M.Layer)].Poses.Emplace(FRotator(T*311.,T*178.,T*522.), P+Fall, FVector(Size,Size*.56,Size*.16)*.01);
		}
		else
		{
			const double Gravity = M.Velocity.SizeSquared() > 170.*170. ? 890. : 47.;
			const FVector Direction = M.Velocity-FVector(0,0,Gravity*T);
			const FVector Where = P-FVector(0,0,.5*Gravity*T*T);
			const double Stretch = 1.+FMath::Min(13.,Direction.Size()*.039)*(1.-Age);
			Layers[int32(M.Layer)].Poses.Emplace(Direction.Rotation(),Where,FVector(Stretch,1.,1.)*(Size*.01));
		}
	}
}
