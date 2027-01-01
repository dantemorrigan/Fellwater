#include "HearthWatch.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace HearthWatch
{
	// HearthWatch.blend has a closed octagonal lantern. The extra walk
	// follows the fifth and sixth faces, outside the sill and its braces.
	constexpr double Faces[] = {225., 270.};
	constexpr double Corner = .41421356237; // tan(22.5 degrees)
	constexpr double Deck = 702.;

	bool FindTower(UWorld* World, FTransform& Tower)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("HearthWatch"))) { continue; }
			TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
			for (const auto* Part : Parts)
			{
				if (!Part->GetStaticMesh() || Part->GetStaticMesh()->GetFName() != TEXT("Watchtower")) { continue; }
				if (const auto* Instances = Cast<UInstancedStaticMeshComponent>(Part))
				{
					if (Instances->GetInstanceTransform(0, Tower, true)) { return true; }
					continue;
				}
				Tower = Part->GetComponentTransform();
				return true;
			}
		}
		return false;
	}

	void Prepare(UPrimitiveComponent& Part)
	{
		Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part.SetGenerateOverlapEvents(false);
		Part.SetCanEverAffectNavigation(false);
		Part.SetReceivesDecals(false);
		Part.SetVisibleInRayTracing(false);
	}

	// Recut the lapped oak rail from ArtSource/Hearth/Fence.fbx to meet
	// the octagon. Keep its uneven arrises, scan scale and weather colours.
	struct FGallery
	{
		TArray<FVector> Points, Normals;
		TArray<FVector2D> UV;
		TArray<FProcMeshTangent> Tangents;
		TArray<FColor> Tints;
		TArray<int32> Triangles;

		void Rail(FVector A, FVector B, double Width, double Depth, double Mitre = 0.)
		{
			static const FVector2D Cut[] = {{-1,-.8}, {-.84,-1}, {.82,-1}, {1,-.79},
				{1,.84}, {.8,1}, {-.83,1}, {-1,.78}};
			const FVector Along = (B-A).GetSafeNormal();
			const FVector Across = (FMath::Abs(Along.Z) < .95 ? FVector::UpVector : FVector::ForwardVector).Cross(Along).GetSafeNormal();
			const FVector Up = Along.Cross(Across);
			const uint8 Shade = 154 + (Points.Num() * 13) % 75;
			const double Start = FMath::Abs(A.Z + B.Y) / 113.;
			FVector End[2][8];
			for (int32 I = 0; I < 8; ++I)
			{
				const double X = .5 * Width * Cut[I].X;
				const FVector Offset = Across * X + Up * (.5 * Depth * Cut[I].Y);
				End[0][I] = A + Offset + Along * (X * Mitre);
				End[1][I] = B + Offset - Along * (X * Mitre);
			}
			auto Vertex = [&](const FVector& P, const FVector& Normal, const FVector& Tangent)
			{
				Points.Add(P);
				Normals.Add(Normal);
				Tangents.Emplace(Tangent, false);
				UV.Emplace(Start + (P-A).Dot(Tangent) / 320., (P-A).Dot(Normal.Cross(Tangent)) / 158.);
				Tints.Emplace(Shade, Shade, Shade, 255);
			};
			for (int32 I = 0; I < 8; ++I)
			{
				const int32 J = (I+1) % 8, N = Points.Num();
				const FVector Normal = (End[0][J]-End[0][I]).Cross(Along).GetSafeNormal();
				Vertex(End[0][I], Normal, Along);
				Vertex(End[1][I], Normal, Along);
				Vertex(End[1][J], Normal, Along);
				Vertex(End[0][J], Normal, Along);
				Triangles.Append({N,N+1,N+2, N,N+2,N+3});
			}
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const int32 N = Points.Num();
				const FVector Normal = Side ? Along : -Along;
				for (int32 I = 0; I < 8; ++I) { Vertex(End[Side][Side ? 7-I : I], Normal, Across); }
				for (int32 I = 1; I < 7; ++I) { Triangles.Append({N,N+I,N+I+1}); }
			}
		}

		void Bay(double Yaw, bool First)
		{
			const FRotator Rotation(0,Yaw,0);
			auto At = [&](double Radius, double Side, double Z)
			{
				return Rotation.RotateVector(FVector(Radius, Side, Z));
			};
			auto Span = [&](double Radius, double Z, double Width, double Depth)
			{
				Rail(At(Radius,-Radius*Corner,Z), At(Radius,Radius*Corner,Z), Width, Depth, Corner);
			};
			// Ten boards from the sill to the lip. Each end is mitred into
			// the next bay so the joint stays closed across the entire tread.
			for (int32 I = 0; I < 10; ++I) { Span(246.5 + 15*I, Deck-4, 14.8, 8); }
			Span(378, 684, 16, 22);
			for (double Side : {-76., 76.})
			{
				Rail(At(182, Side, 682), At(387, Side, 682), 16, 24);
				Rail(At(181, Side*.82, 543), At(361, Side, 676), 17, 18);
			}
			Span(375, 747, 7, 10);
			Span(375, 794, 11, 12);
			for (double Side : {-1., 1.})
			{
				if (!First && Side < 0.) { continue; }
				const double S = Side * Corner;
				Rail(At(375,375*S,675), At(375,375*S,811), 14, 14);
				Rail(At(208,208*S,681), At(390,390*S,681), 18, 23);
				if (First && Side > 0.) { continue; }
				for (double Z : {747., 794.}) { Rail(At(225,225*S,Z), At(375,375*S,Z), 10, 11); }
			}
		}
	};

	void Platform(AActor& Owner, const FTransform& Tower)
	{
		FGallery Walk;
		Walk.Bay(Faces[0], true);
		Walk.Bay(Faces[1], false);
		auto* Gallery = NewObject<UProceduralMeshComponent>(&Owner);
		Prepare(*Gallery);
		Gallery->SetWorldTransform(Tower);
		Gallery->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Moonfall/Chapel/M_ChapelOak.M_ChapelOak")));
		Gallery->CreateMeshSection(0, Walk.Points, Walk.Triangles, Walk.Normals, Walk.UV, Walk.Tints, Walk.Tangents, false);
		Gallery->RegisterComponent();

		auto* Lamp = NewObject<UStaticMeshComponent>(&Owner);
		Prepare(*Lamp);
		Lamp->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Hearth/Watch/Waylamp.Waylamp")));
		const FTransform Bracket(FRotator(0,247.5,0), FRotator(0,225,0).RotateVector(FVector(375,375*Corner,721)), FVector(.56));
		Lamp->SetWorldTransform(Bracket * Tower);
		Lamp->RegisterComponent();
		auto* Glow = NewObject<UPointLightComponent>(&Owner);
		Glow->SetWorldLocation(Lamp->GetComponentTransform().TransformPosition(FVector(84,0,243)));
		Glow->SetIntensityUnits(ELightUnits::Candelas);
		Glow->SetIntensity(7.f);
		Glow->SetLightColor(FLinearColor(1.f,.46f,.19f), false);
		Glow->SetAttenuationRadius(398);
		Glow->SetSourceRadius(13.f);
		Glow->SetCastShadows(false);
		Glow->SetSpecularScale(.49f);
		Glow->SetVolumetricScatteringIntensity(.12f);
		Glow->SetMaxDrawDistance(5500);
		Glow->SetMaxDistanceFadeRange(1000);
		Glow->RegisterComponent();
	}
}

void FHearthWatch::Create(AActor& Owner)
{
	using namespace HearthWatch;
	FTransform Tower;
	if (Guards[0].IsValid()) { return; }
	if (!FindTower(Owner.GetWorld(), Tower))
	{
		UE_LOG(LogTemp, Warning, TEXT("Hearth watch: no tagged Watchtower in this level"));
		return;
	}
	auto* Armour = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Dale/Knight/SK_Harness.SK_Harness"));
	auto* Sallet = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Dale/Knight/SM_HelmShadow.SM_HelmShadow"));
	if (!Armour || !Sallet) { return; }
	const FReferenceSkeleton& Skeleton = Armour->GetRefSkeleton();
	Head = Skeleton.FindBoneIndex(TEXT("Head"));
	Chest = Skeleton.FindBoneIndex(TEXT("Spine01"));
	const int32 Hips = Skeleton.FindBoneIndex(TEXT("Hips"));
	const int32 Left = Skeleton.FindBoneIndex(TEXT("LeftArm"));
	const int32 Right = Skeleton.FindBoneIndex(TEXT("RightArm"));
	if (Head < 0 || Chest < 0 || Hips < 0 || Left < 0 || Right < 0) { return; }
	TArray<FTransform> Rest = Skeleton.GetRefBonePose();
	for (int32 I = 0; I < Rest.Num(); ++I)
	{
		const int32 P = Skeleton.GetParentIndex(I);
		if (P != INDEX_NONE) { Rest[I] *= Rest[P]; }
	}
	// Harness.glb's original standing pose includes both hands and planted
	// boots. Only the head and upper spine depart from that pose.
	const FVector Across = Rest[Right].GetLocation() - Rest[Left].GetLocation();
	if (Across.Size2D() < UE_SMALL_NUMBER) { return; }
	const FQuat Facing = FRotationMatrix::MakeFromZY(FVector::UpVector, Across).ToQuat().Inverse();
	const double Scale = 44.04 / Across.Size2D();
	const FVector Offset = FVector(0,0,104.53) - Facing.RotateVector(Rest[Hips].GetLocation() * Scale);
	const FTransform ToFeet(Facing, Offset, FVector(Scale));
	HeadBind = Facing * Rest[Head].GetRotation();
	ChestBind = Facing * Rest[Chest].GetRotation();

	Platform(Owner, Tower);
	for (int32 I = 0; I < 2; ++I)
	{
		const FVector Foot = FRotator(0,Faces[I],0).RotateVector(FVector(317,I ? 12 : -6,Deck));
		const FTransform Post = FTransform(FRotator(0,Faces[I]+(I ? -6 : 3),0), Foot, FVector(I ? .96 : 1.01)) * Tower;
		auto* Body = NewObject<UPoseableMeshComponent>(&Owner);
		Prepare(*Body);
		Body->SetSkinnedAssetAndUpdate(Armour);
		Body->SetWorldTransform(ToFeet * Post);
		Body->SetCullDistance(7900);
		Body->RegisterComponent();
		Body->SetComponentTickEnabled(false);
		Guards[I] = Body;
		auto* Helmet = NewObject<UStaticMeshComponent>(&Owner);
		Prepare(*Helmet);
		Helmet->SetStaticMesh(Sallet);
		Helmet->SetupAttachment(Body, TEXT("Head"));
		Helmet->SetRelativeRotation(HeadBind.Inverse() * Facing);
		Helmet->SetRelativeLocation((Rest[Head] * ToFeet).InverseTransformVector(FVector(0,0,-6.8)));
		Helmet->SetCullDistance(7900);
		Helmet->RegisterComponent();
		for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot)
		{
			if (Body->GetMaterial(Slot) != Helmet->GetMaterial(0)) { continue; }
			if (auto* Finish = Body->CreateDynamicMaterialInstance(Slot))
			{
				Finish->SetVectorParameterValue(TEXT("Black cloth"), I ? FLinearColor(.23f,.044f,.026f) : FLinearColor(.047f,.113f,.15f));
				Finish->SetVectorParameterValue(TEXT("Anthracite"), I ? FLinearColor(.51f,.44f,.34f) : FLinearColor(.43f,.49f,.55f));
				Helmet->SetMaterial(0, Finish);
			}
			break;
		}
		Midpoint += Post.TransformPosition(FVector(0,0,132)) * .5;
		UE_LOG(LogTemp, Display, TEXT("Hearth watch %d feet %s, yaw %.1f"), I + 1, *Post.GetLocation().ToString(), Post.Rotator().Yaw);
	}
	Tick(Midpoint, 0.f);
}

void FHearthWatch::Tick(const FVector& Viewer, float Dt)
{
	if (!Guards[0].IsValid()) { return; }
	Time += Dt;
	const double Distance = FVector::DistSquared(Viewer, Midpoint);
	if (Distance > FMath::Square(7900.)) { return; }
	for (int32 I = 0; I < 2; ++I)
	{
		auto* Body = Guards[I].Get();
		if (!Body) { continue; }
		const auto& Rest = Body->GetSkinnedAsset()->GetRefSkeleton().GetRefBonePose();
		const double Breath = FMath::Sin(Time * (I ? 1.31 : 1.57) + I*2.4);
		const double Scan = FMath::Sin(Time * (I ? .47 : .37) + I*2.9);
		const double Turn = FMath::SmoothStep(-.54, .54, Scan);
		const double Yaw = I ? FMath::Lerp(-21., 16., Turn) : FMath::Lerp(-18., 24., Turn);
		const double Pitch = (I ? -8. : -4.) + FMath::Sin(Time*.91 + I*3.) * 3.4;
		auto Rotate = [&](int32 Bone, FQuat Bind, FRotator Angles)
		{
			const FQuat Delta = Bind.Inverse() * Angles.Quaternion() * Bind;
			Body->BoneSpaceTransforms[Bone].SetRotation((Rest[Bone].GetRotation() * Delta).GetNormalized());
		};
		Rotate(Chest, ChestBind, FRotator(.75*Breath, Yaw*.11, 0));
		Rotate(Head, HeadBind, FRotator(Pitch, Yaw, 0));
		Body->RefreshBoneTransforms();
	}
}
