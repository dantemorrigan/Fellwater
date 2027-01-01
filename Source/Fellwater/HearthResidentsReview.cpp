#include "HearthResidentsReview.h"

#if !UE_BUILD_SHIPPING
#include "AssetCompilingManager.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/World.h"
#include "Fellwater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HearthResidents.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

namespace ResidentReview
{
	const FVector FirstFarmer(4208,-1007,-6.58);
	const FVector SecondFarmer(4352,-1026,-1.88);
	const FVector MonkSeat(8521,-1572,339);

	UPoseableMeshComponent* ResidentAt(AHearthResidents& Residents, FVector Anchor)
	{
		UPoseableMeshComponent* Nearest = nullptr;
		double Best = 100.;
		for (auto* Body : TInlineComponentArray<UPoseableMeshComponent*>(&Residents))
		{
			if (!Body->IsVisible() || Body->GetBoneIndex(TEXT("Hips")) == INDEX_NONE) { continue; }
			const double Distance = FVector::Dist2D(Body->GetBoneLocation(TEXT("Hips")), Anchor);
			if (Distance < Best) { Best = Distance; Nearest = Body; }
		}
		if (!Nearest) { UE_LOG(LogTemp, Warning, TEXT("ResidentsReview: missing resident at %s"), *Anchor.ToCompactString()); }
		return Nearest;
	}

	// Check the posed sole, not the ankle pivot. Pick a low bind vertex on
	// each heel and toe, then measure those samples against the walkable floor.
	void CheckBoots(AHearthResidents& Residents, FVector Anchor, const TCHAR* Name)
	{
		auto* Body = ResidentAt(Residents, Anchor);
		if (!Body) { return; }
		const auto* Mesh = Body->GetSkeletalMeshRenderData();
		if (!Mesh || Mesh->LODRenderData.IsEmpty()) { return; }
		const auto& LOD = Mesh->LODRenderData[0];
		const auto& Positions = LOD.StaticVertexBuffers.PositionVertexBuffer;
		auto* Weights = Body->GetSkinWeightBuffer(0);
		if (!Weights || !Weights->GetNeedsCPUAccess() || !Positions.GetAllowCPUAccess())
		{
			UE_LOG(LogTemp, Warning, TEXT("ResidentsReview: %s sole vertices unavailable"), Name);
			return;
		}
		const int32 Bones[] = { Body->GetBoneIndex(TEXT("LeftFoot")), Body->GetBoneIndex(TEXT("LeftToeBase")),
			Body->GetBoneIndex(TEXT("RightFoot")), Body->GetBoneIndex(TEXT("RightToeBase")) };
		int32 Index[] = {INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE};
		double Low[] = {DBL_MAX, DBL_MAX, DBL_MAX, DBL_MAX};
		const FTransform& LocalToWorld = Body->GetComponentTransform();
		for (const auto& Section : LOD.RenderSections)
		{
			if (Section.bDisabled || !Section.MaxBoneInfluences) { continue; }
			for (uint32 V = Section.BaseVertexIndex; V < Section.BaseVertexIndex + Section.NumVertices; ++V)
			{
				int32 Strongest = 0;
				for (int32 J = 1; J < Section.MaxBoneInfluences; ++J)
				{
					if (Weights->GetBoneWeight(V,J) > Weights->GetBoneWeight(V,Strongest)) { Strongest = J; }
				}
				const int32 Bone = Section.BoneMap[Weights->GetBoneIndex(V,Strongest)];
				for (int32 I = 0; I < 4; ++I)
				{
					if (Bone != Bones[I]) { continue; }
					const double Z = LocalToWorld.TransformPosition(FVector(Positions.VertexPosition(V))).Z;
					if (Z < Low[I]) { Low[I] = Z; Index[I] = int32(V); }
				}
			}
		}
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(ResidentBoots), true, &Residents);
		for (int32 I = 0; I < 4; ++I)
		{
			if (Index[I] == INDEX_NONE) { continue; }
			const FVector Sole = LocalToWorld.TransformPosition(FVector(Body->GetSkinnedVertexPosition(Body, Index[I], LOD, *Weights)));
			FHitResult Floor;
			const bool Found = Residents.GetWorld()->LineTraceSingleByChannel(Floor, Sole + FVector(0,0,25),
				Sole - FVector(0,0,90), ECC_Pawn, Query);
			UE_LOG(LogTemp, Display, TEXT("ResidentsReview: %s %s at %s ground=%d gap=%.2f cm"), Name,
				*Body->GetBoneName(Bones[I]).ToString(), *Sole.ToCompactString(), int32(Found), Found ? Sole.Z - Floor.ImpactPoint.Z : 0.);
		}
	}
}

bool FHearthResidentsReview::Tick(AHearthResidents& Residents)
{
	using namespace ResidentReview;
	UWorld* World = Residents.GetWorld();
	APlayerController* Player = World->GetFirstPlayerController();
	auto* Walker = Player ? Cast<AFellwaterWalker>(Player->GetPawn()) : nullptr;
	if (!Walker || !Player->PlayerCameraManager || !Walker->bInitializedView || Walker->Warmup || Walker->FramesBeforeInterpolation ||
		FScreenshotRequest::IsScreenshotRequested()) { return false; }
	if (Walker->Story || !Walker->bHearth) { return true; }
	const double Now = FPlatformTime::Seconds();
	const bool First = Start == 0.;
	if (First) { Start = Now; }
	const double Elapsed = Now - Start;
	const auto Next = [&](EStage StageAfter)
	{
		Stage = StageAfter;
		Start = LastFrame = 0.;
	};
	const auto Cut = [&](AActor* View)
	{
		Player->SetViewTarget(View);
		Player->PlayerCameraManager->SetGameCameraCutThisFrame();
	};
	const auto Aim = [&](FVector Eye, FVector Target, float FOV)
	{
		Camera->SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
		Camera->GetCameraComponent()->SetFieldOfView(FOV);
		if (First) { Cut(Camera.Get()); }
	};
	const auto Capture = [&](const TCHAR* Label, EStage StageAfter)
	{
		const FString Path = FPaths::ProjectSavedDir() / TEXT("Screenshots/HearthResidents") / (FString(Label) + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Path), false, false);
		UE_LOG(LogTemp, Display, TEXT("ResidentsReview: %s at %s"), Label, *Player->PlayerCameraManager->GetCameraLocation().ToCompactString());
		Next(StageAfter);
	};
	auto* Movement = Walker->GetCharacterMovement();
	if (Stage != EStage::Loading && !Camera.IsValid()) { Stage = EStage::Done; }
	switch (Stage)
	{
	case EStage::Loading:
		if (FAssetCompilingManager::Get().GetNumRemainingAssets() ||
			(GShaderCompilingManager && GShaderCompilingManager->IsCompiling()))
		{
			if (Elapsed < 180.) { return false; }
			UE_LOG(LogTemp, Error, TEXT("ResidentsReview: asset warmup timed out"));
			if (FParse::Param(FCommandLine::Get(), TEXT("ExitAfterReview"))) { FPlatformMisc::RequestExit(false); }
			return true;
		}
		Camera = World->SpawnActor<ACameraActor>();
		if (auto* HUD = Player->GetHUD()) { ShowHUD = HUD->bShowHUD; HUD->bShowHUD = false; }
		if (!Camera.IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("ResidentsReview: camera unavailable"));
			Next(EStage::Done);
			break;
		}
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("Screenshots/HearthResidents")), true);
		Next(EStage::Empty);
		break;
	case EStage::Empty:
	case EStage::Populated:
	{
		const bool Visible = Stage == EStage::Populated;
		if (First) { Residents.SetResidentsVisible(Visible); }
		Aim({4100,-233,162}, {4290,-880,83}, 66.f);
		if (Elapsed < 1.3) { break; }
		if (LastFrame > 0.) { FrameMs.Add(1000. * (Now - LastFrame)); }
		LastFrame = Now;
		if (Elapsed < 3.9 || FrameMs.Num() < 2) { break; }
		double Sum = 0.;
		for (double Ms : FrameMs) { Sum += Ms; }
		FrameMs.Sort();
		const int32 Count = FrameMs.Num();
		UE_LOG(LogTemp, Display, TEXT("ResidentsReview: visible=%d frames=%d fps=%.1f mean=%.2f p95=%.2f p99=%.2f ms"),
			int32(Visible), Count, 1000. * Count / Sum, Sum / Count,
			FrameMs[FMath::CeilToInt(Count * .95) - 1], FrameMs[FMath::CeilToInt(Count * .99) - 1]);
		FrameMs.Reset();
		if (Visible) { Capture(TEXT("Crossroads"), EStage::Carrier); }
		else { Next(EStage::Populated); }
		break;
	}
	case EStage::Neighbours:
		Aim({4270,-790,140}, {4280,-1018,123}, 60.f);
		if (Elapsed > 1.4) { Capture(TEXT("Neighbours"), EStage::Portrait); }
		break;
	case EStage::Portrait:
		Aim({4304,-902,155}, FirstFarmer + FVector(0,0,153), 42.f);
		if (Elapsed > 1.3)
		{
			if (auto* Subject = ResidentAt(Residents, FirstFarmer))
			{
				FVector2D Pixel;
				int32 Width, Height;
				Player->GetViewportSize(Width, Height);
				const bool InView = Player->ProjectWorldLocationToScreen(Subject->GetBoneLocation(TEXT("Head")), Pixel)
					&& Pixel.X > .1*Width && Pixel.X < .9*Width && Pixel.Y > .1*Height && Pixel.Y < .9*Height;
				UE_LOG(LogTemp, Display, TEXT("ResidentsReview: portrait head in view=%d"), int32(InView));
			}
			Capture(TEXT("Portrait"), EStage::Boots);
		}
		break;
	case EStage::Boots:
		Aim({4270,-803,39}, {4280,-1018,17}, 61.f);
		if (Elapsed > 1.)
		{
			CheckBoots(Residents, FirstFarmer, TEXT("First"));
			CheckBoots(Residents, SecondFarmer, TEXT("Second"));
			Capture(TEXT("Boots"), EStage::Approach);
		}
		break;
	case EStage::Carrier:
	case EStage::Stride:
	{
		const FVector Feet = Residents.CarrierPosition();
		const bool Detail = Stage == EStage::Stride;
		if (Detail) { Aim(Feet + FVector(0,146,40), Feet + FVector(0,0,21), 52.f); }
		else { Aim(Feet + FVector(56,360,142), Feet + FVector(0,0,93), 59.f); }
		if (Elapsed < 1.45) { break; }
		if (Detail)
		{
			CheckBoots(Residents, Feet, TEXT("Carrier"));
			Capture(TEXT("Stride"), EStage::Neighbours);
		}
		else { Capture(TEXT("Carrier"), EStage::Stride); }
		break;
	}
	case EStage::Approach:
		if (First)
		{
			// Start on the same surveyed lane as VespersReview. The pawn
			// must negotiate the turn, the six steps and the aisle itself.
			FHitResult Floor;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(ResidentsLane), false, Walker);
			if (!World->SweepSingleByChannel(Floor, {7710,245,714}, {7710,245,-906}, FQuat::Identity,
				ECC_Pawn, Walker->GetCapsuleComponent()->GetCollisionShape(), Query) || !Movement->IsWalkable(Floor))
			{
				UE_LOG(LogTemp, Error, TEXT("ResidentsReview: blocked Vespers approach"));
				Next(EStage::Bench);
				break;
			}
			Movement->StopMovementImmediately();
			Walker->SetActorLocation(Floor.Location + FVector(0,0,2), false, nullptr, ETeleportType::TeleportPhysics);
			Walker->Head = {};
			Walker->Head.LastPosition = Walker->GetActorLocation();
			Walker->ResetFooting();
			Movement->SetMovementMode(MOVE_Walking);
			Player->SetControlRotation((FVector(8710,-1195,809) - Walker->GetPawnViewLocation()).Rotation());
			Cut(Walker);
		}
		if (Elapsed > 1.5) { Capture(TEXT("Approach"), EStage::Walk); }
		break;
	case EStage::Walk:
	{
		static const FVector2D Route[] = {{8070,30},{8285,-245},{8525,-435},{8710,-545},
			{8710,-735},{8710,-1085},{8710,-1700}};
		const FVector2D Here(Walker->GetActorLocation());
		const FVector2D To = Route[Waypoint] - Here;
		if (Movement->IsFalling()) { ++Airborne; }
		if (Elapsed > 19.)
		{
			UE_LOG(LogTemp, Error, TEXT("ResidentsReview: blocked near waypoint %d at %s"), Waypoint, *Here.ToString());
			Next(EStage::Bench);
			break;
		}
		const FVector Focus = Waypoint < 4 ? FVector(8710,-1080,540) : FVector(8710,-2065,457);
		const FRotator Look = (Focus - Walker->GetPawnViewLocation()).Rotation();
		Player->SetControlRotation(Look);
		if (To.Size() > 18.) { Walker->Move(To.GetSafeNormal().GetRotated(-Look.Yaw), false, false); }
		else if (++Waypoint == UE_ARRAY_COUNT(Route))
		{
			Movement->StopMovementImmediately();
			UE_LOG(LogTemp, Display, TEXT("ResidentsReview: aisle reached in %.2f s, airborne=%d, grounded=%d"),
				Elapsed, Airborne, int32(Movement->IsMovingOnGround()));
			Capture(TEXT("Aisle"), EStage::Bench);
		}
		break;
	}
	case EStage::Bench:
		if (First) { Walker->GoToView(TEXT("Village")); }
		Aim({8657,-1710,423}, MonkSeat + FVector(0,-12,49), 54.f);
		if (Elapsed > 1.6)
		{
			CheckBoots(Residents, MonkSeat, TEXT("Monk"));
			Capture(TEXT("Bench"), EStage::Tower);
		}
		break;
	case EStage::Tower:
		Aim({10385,-1630,260}, Residents.WatchCenter(), 55.f);
		if (Elapsed > 1.6) { Capture(TEXT("Tower"), EStage::Gallery); }
		break;
	case EStage::Gallery:
		Aim(Residents.WatchCenter() + FVector(-310,-298,18), Residents.WatchCenter(), 60.f);
		if (Elapsed > 1.7) { Capture(TEXT("Gallery"), EStage::Gate); }
		break;
	case EStage::Gate:
		if (First)
		{
			if (!Walker->GoToView(TEXT("Gate"))) { Next(EStage::Done); break; }
			Cut(Walker);
		}
		if (Elapsed > 2.4) { Capture(TEXT("Gate"), EStage::Done); }
		break;
	case EStage::Done:
		Residents.SetResidentsVisible(true);
		Cut(Walker);
		if (auto* HUD = Player->GetHUD()) { HUD->bShowHUD = ShowHUD; }
		if (Camera.IsValid()) { Camera->Destroy(); }
		Walker->GoToView(TEXT("Village"));
		UE_LOG(LogTemp, Display, TEXT("ResidentsReview: complete"));
		if (FParse::Param(FCommandLine::Get(), TEXT("ExitAfterReview"))) { FPlatformMisc::RequestExit(false); }
		return true;
	}
	return false;
}
#endif
