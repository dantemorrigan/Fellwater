#include "ContactReview.h"

#if !UE_BUILD_SHIPPING
#include "FellLevel.h"
#include "FellSolids.h"
#include "Fellwater.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "UnrealClient.h"

namespace FellContactReview
{
	bool HasBend(const UMaterialInterface& Material)
	{
		if (!Material.IsUsingWorldPositionOffset_Concurrent(GMaxRHIShaderPlatform)) { return false; }
#if WITH_EDITORONLY_DATA
		const UMaterial* Base = Material.GetMaterial();
		if (!Base) { return false; }
		for (const auto& Expression : Base->GetExpressions())
		{
			const auto* Node = Cast<UMaterialExpressionCustom>(Expression.Get());
			if (Node && Node->Description == TEXT("Fellwater | Brush contact")) { return true; }
		}
		return false;
#else
		return true;
#endif
	}

	void CheckPlants(UWorld& World)
	{
		TSet<UStaticMesh*> Species;
		int32 Instances = 0, Missing = 0;
		for (TActorIterator<AActor> Actor(&World); Actor; ++Actor)
		{
			TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(*Actor);
			for (auto* Batch : Groups)
			{
				UStaticMesh* Mesh = Batch->GetStaticMesh();
				if (!Mesh || Batch->GetInstanceCount() == 0) { continue; }
				const FString Path = Mesh->GetPathName();
				if (!Path.Contains(TEXT("/3D_Plants/")) && !Path.Contains(TEXT("/Meshes/Plants/"))
					&& !Path.Contains(TEXT("/Frostscape/Meshes/")) && !Path.Contains(TEXT("/Broadleaf/"))
					&& !Path.Contains(TEXT("/PN_interactiveSpruceForest/")) && !Path.Contains(TEXT("/Branch/"))
					&& !Path.Contains(TEXT("/IcelandicMossClusters/"))) { continue; }
				Species.Add(Mesh);
				Instances += Batch->GetInstanceCount();
				for (int32 I = 0; I < Batch->GetNumMaterials(); ++I)
				{
					const UMaterialInterface* Mat = Batch->GetMaterial(I);
					if (Mat && Mat->GetName().Contains(TEXT("imposter"))) { continue; }
					if (Batch->bEvaluateWorldPositionOffset && Mat && HasBend(*Mat)) { continue; }
					if (++Missing <= 8)
					{
						UE_LOG(LogTemp, Warning, TEXT("ContactReview: check material %s on %s"),*GetNameSafe(Mat),*Mesh->GetName());
					}
				}
			}
		}
		UE_LOG(LogTemp, Display, TEXT("ContactReview: %s plant meshes=%d instances=%d missing slots=%d"),
			*World.GetMapName(),Species.Num(),Instances,Missing);
	}

	// A nearer prop can mask a perfectly solid instance. Count it separately
	// and require the actual target component and instance ID for a hit.
	void ProbeProps(AFellwaterWalker& Walker, const FCollisionQueryParams& AboveGround)
	{
		struct FProbes { int32 Hits = 0, Floors = 0, Masked = 0, Misses = 0; };
		TMap<FString, FProbes> Results;
		UWorld* World = Walker.GetWorld();
		const FCollisionShape Shape = Walker.GetCapsuleComponent()->GetCollisionShape();
		const FCollisionQueryParams Down(SCENE_QUERY_STAT(ContactSurface), false, &Walker);
		for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
		{
			TInlineComponentArray<UStaticMeshComponent*> Parts(*Actor);
			for (auto* Part : Parts)
			{
				if (!Part->GetStaticMesh() || !Part->IsQueryCollisionEnabled() || FellLevel::IsTerrain(Part)
					|| Part->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) { continue; }
				const FString Name = Part->GetStaticMesh()->GetName();
				auto& Probe = Results.FindOrAdd(Name);
				const bool bTrunk = Name.StartsWith(TEXT("spruce_")) || Name.StartsWith(TEXT("tree_small_"));
				const auto* Batch = Cast<UInstancedStaticMeshComponent>(Part);
				const int32 Count = Batch ? Batch->GetInstanceCount() : 1;
				for (int32 I = 0; I < Count && Probe.Hits + Probe.Masked + Probe.Misses < 24; I += FMath::Max(1, Count / 8))
				{
					FTransform Pose = Part->GetComponentTransform();
					if (Batch && !Batch->GetInstanceTransform(I, Pose, true)) { continue; }
					const FBox Box = Part->GetStaticMesh()->GetBoundingBox().TransformBy(Pose);
					const FVector Aim = bTrunk ? Pose.TransformPosition(FVector(0,0,90)) : Box.GetCenter();
					const FVector Offset = bTrunk ? FVector(180,0,0) : FVector(0,0,Box.GetExtent().Z + 120.);
					FHitResult Hit;
					if (!World->SweepSingleByChannel(Hit, Aim + Offset, Aim - Offset, FQuat::Identity, ECC_Pawn,
						Shape, bTrunk ? AboveGround : Down))
					{
						if (++Probe.Misses == 1) { UE_LOG(LogTemp, Warning, TEXT("ContactReview: missed %s[%d] at %s"), *Name, I, *Aim.ToString()); }
					}
					else if (Hit.bStartPenetrating || Hit.GetComponent() != Part || (Batch && Hit.Item != I)) { ++Probe.Masked; }
					else
					{
						++Probe.Hits;
						if (!bTrunk && Walker.GetCharacterMovement()->IsWalkable(Hit)) { ++Probe.Floors; }
					}
				}
			}
		}
		for (const auto& Pair : Results)
		{
			const auto& P = Pair.Value;
			UE_LOG(LogTemp, Display, TEXT("ContactReview: %s %s blocks=%d walkable=%d masked=%d misses=%d"),
				*World->GetMapName(), *Pair.Key, P.Hits, P.Floors, P.Masked, P.Misses);
		}
	}

	// Locate the authored instance, so a replant cannot silently invalidate the walk.
	bool FindPlant(UWorld* World, FName Mesh, const FVector& Marker, FVector& Out)
	{
		for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
		{
			TInlineComponentArray<UInstancedStaticMeshComponent*> Groups(*Actor);
			for (const auto* Batch : Groups)
			{
				if (!Batch->GetStaticMesh() || Batch->GetStaticMesh()->GetFName() != Mesh) { continue; }
				for (int32 I = 0; I < Batch->GetInstanceCount(); ++I)
				{
					FTransform Pose;
					if (!Batch->GetInstanceTransform(I, Pose, true) || FVector::Dist2D(Pose.GetLocation(), Marker) > 8.) { continue; }
					Out = Pose.GetLocation();
					UE_LOG(LogTemp, Display, TEXT("ContactReview: %s[%d] at %s"), *Mesh.ToString(), I, *Out.ToString());
					return true;
				}
			}
		}
		UE_LOG(LogTemp, Error, TEXT("ContactReview: missing %s near %s"), *Mesh.ToString(), *Marker.ToString());
		return false;
	}
}

void FContactReview::Survey(AFellwaterWalker& Walker)
{
	UWorld* World = Walker.GetWorld();
	const bool bWood = Walker.bBlackwater;
	FellSolids::Review(*World);
	FellContactReview::CheckPlants(*World);
	FCollisionQueryParams Props(SCENE_QUERY_STAT(ContactProps), false, &Walker);
	for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parts(*Actor);
		for (auto* Part : Parts)
		{
			if (FellLevel::IsTerrain(Part)) { Props.AddIgnoredComponent(Part); }
			const auto* Batch = Cast<UInstancedStaticMeshComponent>(Part);
			if (!bWood || !Batch || !Batch->GetStaticMesh() || !Batch->GetStaticMesh()->GetName().StartsWith(TEXT("SM_CreeperIvy_"))) { continue; }
			for (int32 I = 0; I < Batch->GetInstanceCount(); ++I)
			{
				FTransform Pose;
				if (Batch->GetInstanceTransform(I, Pose, true) && Pose.GetLocation().X < 900.)
				{
					Ivy.Add(Batch->GetStaticMesh()->GetBoundingBox().TransformBy(Pose));
				}
			}
		}
	}
	const FCollisionShape Capsule = Walker.GetCapsuleComponent()->GetCollisionShape();
	int32 Views = 0, Blocked = 0;
	for (TActorIterator<ACameraActor> Camera(World); Camera; ++Camera)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			const FName Tag = Walker.ViewTag(I);
			if (!Camera->ActorHasTag(Tag)) { continue; }
			++Views;
			const FVector Center = Camera->GetCameraComponent()->GetComponentLocation() - FVector(0,0,Walker.BaseEyeHeight);
			TArray<FOverlapResult> Overlaps;
			if (!World->OverlapMultiByChannel(Overlaps, Center, FQuat::Identity, ECC_Pawn, Capsule, Props)) { continue; }
			++Blocked;
			for (const auto& Hit : Overlaps)
			{
				const auto* Part = Cast<UStaticMeshComponent>(Hit.GetComponent());
				if (Hit.bBlockingHit && Part)
				{
					UE_LOG(LogTemp, Error, TEXT("ContactReview: %s at %s overlaps %s[%d]"),
						*Tag.ToString(), *Center.ToString(), *GetNameSafe(Part->GetStaticMesh()), Hit.GetItemIndex());
				}
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("ContactReview: %s cameras=%d blocked=%d"), *World->GetMapName(), Views, Blocked);
	FellContactReview::ProbeProps(Walker, Props);
}

bool FContactReview::Approach(AFellwaterWalker& Walker, APlayerController& Player)
{
	UWorld* World = Walker.GetWorld();
	const bool bWood = Walker.bBlackwater;
	const bool bValley = !Walker.IsNight() && !bWood;
	if (bValley)
	{
		if (!FellContactReview::FindPlant(World, TEXT("SM_Bush_C"), {1837,1296,0}, Plant)
			|| !FellContactReview::FindPlant(World, TEXT("tree_small_02_1k"), {2200,1300,0}, Target)) { return false; }
		const FVector Ahead = (Target - Plant).GetSafeNormal2D();
		const FCollisionShape Capsule = Walker.GetCapsuleComponent()->GetCollisionShape();
		FHitResult Floor;
		const FVector Lift(0,0,340);
		const FCollisionQueryParams Ground(SCENE_QUERY_STAT(ContactStart), false, &Walker);
		// The raised bank extends under the shrubs. Start on the nearest safe
		// surface, including a walkable rock, rather than assuming bare terrain.
		bool bClear = false;
		for (const double Back : {194., 168., 144., 120., 96., 72.})
		{
			const FVector From = Plant - Ahead * Back;
			if (!World->SweepSingleByChannel(Floor, From + Lift, From - Lift, FQuat::Identity, ECC_Pawn, Capsule, Ground)
				|| !Walker.GetCharacterMovement()->IsWalkable(Floor)) { continue; }
			if (World->OverlapBlockingTestByChannel(Floor.Location + FVector(0,0,2), FQuat::Identity, ECC_Pawn, Capsule, Ground)) { continue; }
			bClear = true;
			break;
		}
		if (!bClear)
		{
			UE_LOG(LogTemp, Error, TEXT("ContactReview: unsafe approach near %s"), *Plant.ToString());
			return false;
		}
		const auto* Surface = Cast<UStaticMeshComponent>(Floor.GetComponent());
		UE_LOG(LogTemp, Display, TEXT("ContactReview: approach on %s at %s"),
			Surface ? *GetNameSafe(Surface->GetStaticMesh()) : TEXT("unknown"), *Floor.Location.ToString());
		Walker.SetActorLocation(Floor.Location + FVector(0,0,2), false, nullptr, ETeleportType::TeleportPhysics);
		Walker.Head.LastPosition = Walker.GetActorLocation();
		Player.SetControlRotation(FRotator(-12., Ahead.Rotation().Yaw, 0));
	}
	else if (bWood)
	{
		if (bWalkOnly)
		{
			Target = FVector(5900,-60,0);
			return Walker.GoToView(TEXT("Ridge"));
		}
		if (!FellContactReview::FindPlant(World, TEXT("SM_FernB_00"), {334,71,0}, Plant)) { return false; }
		Target = FVector(875,27,0);
	}
	else
	{
		Target = Walker.GetActorLocation() + FRotator(0,Walker.bHearth ? 23. : -17.,0).Vector() * 245.;
	}
	return true;
}

bool FContactReview::FernView(const FVector& Position, FMinimalViewInfo& View) const
{
	// Watch the same fronds before, during and after a step. Only the review
	// camera is fixed. Movement and the plant response still follow the pawn.
	if (Stage != EStage::Walk || Position.X < Plant.X-204. || Position.X > Plant.X+175.) { return false; }
	View.Location = Plant + FVector(-42.,-83.,156.);
	View.Rotation = (Plant + FVector(0.,0.,24.) - View.Location).Rotation();
	View.FOV = 61.f;
	return true;
}

void FContactReview::Tick(AFellwaterWalker& Walker, APlayerController& Player)
{
	UWorld* World = Walker.GetWorld();
	const bool bWood = Walker.bBlackwater;
	const bool bValley = !Walker.IsNight() && !bWood;
	const bool bRidge = bWood && bWalkOnly;
	const double Now = FPlatformTime::Seconds();
	const double Elapsed = Now - Start;
	const FVector Position = Walker.GetActorLocation();
	auto Capture = [&](const TCHAR* Label)
	{
		const FString File = FPaths::ProjectSavedDir() / TEXT("Screenshots") / (World->GetMapName() + Label + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(File), false, false);
		UE_LOG(LogTemp, Display, TEXT("ContactReview: %s at %s"), *File, *Position.ToString());
		LastFrame = 0.; // Omit PNG readback from walking frame times.
	};
	switch (Stage)
	{
	case EStage::Survey:
	{
		if (AHUD* HUD = Player.GetHUD()) { HUD->bShowHUD = false; }
		bWalkOnly = FParse::Param(FCommandLine::Get(),TEXT("BrushWalkOnly"));
		if (!bWalkOnly) { Survey(Walker); }
		if (!Approach(Walker, Player)) { Stage = EStage::Travel; return; }
		Origin = Walker.GetActorLocation();
		Start = Now;
		Stage = EStage::Settle;
		break;
	}
	case EStage::Settle:
		if (Elapsed < 1.6) { return; }
		if (bValley) { Capture(TEXT("BrushBefore")); }
		Start = Now;
		Stage = EStage::Walk;
		break;
	case EStage::Walk:
	{
		if (LastFrame > 0.) { SampleTime += Now - LastFrame; ++Frames; }
		LastFrame = Now;
		const double Distance = FVector::Dist2D(Position, Target);
		if (bRidge)
		{
			if (Position.X < Target.X - 13. && Elapsed < 12.)
			{
				const FVector Next = Position.X < 4573. ? FVector(4600,130,0) :
					Position.X < 4973. ? FVector(5000,205,0) : Position.X < 5373. ? FVector(5400,135,0) : Target;
				Player.SetControlRotation(FRotator(-15.,(Next - Position).Rotation().Yaw,0.));
				Walker.Move(FVector2D(1.,0.),false,false);
				return;
			}
			Capture(TEXT("RidgeClearance"));
			Start = Now;
			Stage = EStage::Finish;
			break;
		}
		if (bValley || bWood) { Closest = FMath::Min(Closest, FVector::Dist2D(Position, Plant)); }
		// Bounds give a conservative clearance, not evidence that a leaf was touched.
		for (const FBox& Box : Ivy)
		{
			const auto* Capsule = Walker.GetCapsuleComponent();
			if (FVector::Dist2D(Position, Box.GetClosestPointTo(Position)) <= Capsule->GetScaledCapsuleRadius())
			{
				IvyMargin = FMath::Min(IvyMargin, Box.Min.Z - Position.Z - Capsule->GetScaledCapsuleHalfHeight());
			}
		}
		const FVector Aim = ((bWood && Position.X < Plant.X - 10. ? Plant : Target) - Position).GetSafeNormal2D();
		double Pitch = -27.;
		if (bValley)
		{
			Pitch = -12. - 52. * FMath::SmoothStep(1688., 1988., Position.X)
				+ 73. * FMath::SmoothStep(2038., 2081., Position.X);
		}
		if (bWood) { Pitch = -57. + 75. * FMath::SmoothStep(335., 520., Position.X); }
		Player.SetControlRotation(FRotator(Pitch, Aim.Rotation().Yaw, 0));
		if (bWood && !bFernBefore && Position.X >= Plant.X-133.)
		{
			Capture(TEXT("FernBefore"));
			bFernBefore = true;
		}
		if (!bThrough && Closest < (bWood ? 10. : 39.))
		{
			Capture(bWood ? TEXT("Fern") : TEXT("BrushThrough"));
			bThrough = true;
		}
		if (bWood && !bFernAfter && Position.X >= Plant.X+149.)
		{
			Capture(TEXT("FernAfter"));
			bFernAfter = true;
		}
		if (bThrough && !bDetail && Distance < (bWood ? 350. : 155.))
		{
			Capture(bWood ? TEXT("Arch") : TEXT("Grass"));
			bDetail = true;
		}
		if (bDetail && !bBough && Distance < (bWood ? 245. : 112.))
		{
			Capture(bWood ? TEXT("Ivy") : TEXT("LowOak"));
			bBough = true;
		}
		if (Distance > (bValley ? 25. : 15.) && Elapsed < (bValley ? 3.65 : 8.))
		{
			Walker.Move(FVector2D(1.,0.), false, false);
			return;
		}
		Start = Now;
		Stage = EStage::Finish;
		break;
	}
	case EStage::Finish:
	{
		if (Elapsed < .45) { return; }
		const bool bGrounded = Walker.GetCharacterMovement()->IsMovingOnGround();
		if (IvyMargin < UE_DOUBLE_BIG_NUMBER)
		{
			UE_LOG(LogTemp, Display, TEXT("ContactReview: lowest SM_CreeperIvy bounds over capsule %.1f cm"), IvyMargin);
		}
		UE_LOG(LogTemp, Display, TEXT("ContactReview: %s walked=%.1f cm plantGap=%.1f cm grounded=%d %.1f FPS over %.2f s at %s"),
			*World->GetMapName(), FVector::Dist2D(Position, Origin), Walker.IsNight() || bRidge ? -1. : Closest, int32(bGrounded),
			Frames / FMath::Max(.001,SampleTime), SampleTime, *Position.ToString());
		if (!bGrounded || FVector::Dist2D(Position, Target) > (bValley ? 80. : 45.) || (!Walker.IsNight() && !bRidge && Closest > 22.))
		{
			UE_LOG(LogTemp, Error, TEXT("ContactReview: check route to %s"), *Target.ToString());
		}
		Stage = EStage::Travel;
		if (bValley)
		{
			const FCollisionQueryParams Probe(SCENE_QUERY_STAT(ContactStop),false,&Walker);
			FHitResult Stop;
			World->SweepSingleByChannel(Stop, Position, FVector(Target.X,Target.Y,Position.Z), FQuat::Identity,
				ECC_Pawn, Walker.GetCapsuleComponent()->GetCollisionShape(),Probe);
			auto* Trunk = Cast<UStaticMeshComponent>(Stop.GetComponent());
			UE_LOG(LogTemp, Display, TEXT("ContactReview: stop against %s gap=%.1f cm penetrating=%d"),
				Trunk ? *GetNameSafe(Trunk->GetStaticMesh()) : TEXT("none"), Stop.Distance, int32(Stop.bStartPenetrating));
			// Find a walkable cap on a real boulder. Drop the actual character
			// the last 40 cm and inspect the movement component's floor.
			for (const FVector2D P : {FVector2D(2300,1100), FVector2D(1400,1400), FVector2D(1500,1450)})
			{
				FHitResult Top;
				const FCollisionQueryParams Rock(SCENE_QUERY_STAT(ContactLanding),false,&Walker);
				if (!World->SweepSingleByChannel(Top,FVector(P,500.),FVector(P,-250.),FQuat::Identity,
					ECC_Pawn,Walker.GetCapsuleComponent()->GetCollisionShape(),Rock)) { continue; }
				auto* Surface = Cast<UStaticMeshComponent>(Top.GetComponent());
				if (!Surface || !GetNameSafe(Surface->GetStaticMesh()).Contains(TEXT("Icelandic"))
					|| !Walker.GetCharacterMovement()->IsWalkable(Top)) { continue; }
				Walker.SetActorLocation(Top.Location + FVector(0,0,40),false,nullptr,ETeleportType::TeleportPhysics);
				Walker.Head.LastPosition = Walker.GetActorLocation();
				Walker.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
				Player.SetControlRotation(FRotator(-68.,-106.,0.));
				Stage = EStage::Land;
				Start = Now;
				return;
			}
			UE_LOG(LogTemp, Warning, TEXT("ContactReview: no clear boulder for landing"));
		}
		break;
	}
	case EStage::Land:
	{
		if (Elapsed < .9) { return; }
		const auto* Movement = Walker.GetCharacterMovement();
		const auto* Rock = Cast<UStaticMeshComponent>(Movement->CurrentFloor.HitResult.GetComponent());
		const FString Name = Rock ? GetNameSafe(Rock->GetStaticMesh()) : TEXT("none");
		UE_LOG(LogTemp, Display, TEXT("ContactReview: landing floor=%s grounded=%d at %s"),
			*Name,int32(Movement->IsMovingOnGround()),*Position.ToString());
		if (!Movement->IsMovingOnGround() || !Name.Contains(TEXT("Icelandic")))
		{
			UE_LOG(LogTemp, Error, TEXT("ContactReview: failed boulder landing"));
		}
		Capture(TEXT("Rock"));
		Stage = EStage::Travel;
		break;
	}
	case EStage::Travel:
		if (bWood)
		{
			UE_LOG(LogTemp, Display, TEXT("ContactReview: complete"));
			Player.ConsoleCommand(TEXT("quit"));
		}
		else { UGameplayStatics::OpenLevel(World, bWalkOnly ? FellLevel::Blackwater : bValley ? FellLevel::Chapel : Walker.bMoonfall ? FellLevel::Hearth : FellLevel::Blackwater); }
		break;
	}
}
#endif
