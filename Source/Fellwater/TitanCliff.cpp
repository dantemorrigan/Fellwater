#include "TitanCliff.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PoseableMeshComponent.h"
#include "FellCombatHUD.h"
#include "FellLevel.h"
#include "FellSoundscape.h"
#include "FellSword.h"
#include "FellSwordReview.h"
#include "Fellwater.h"
#include "InputCoreTypes.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if !UE_BUILD_SHIPPING
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Misc/FileHelper.h"
#include "RenderTimer.h"
#include "RenderUtils.h"
#include "SceneView.h"
#include "SceneViewExtension.h"

// Read the local player's resolved settings after camera and volume blending.
class FTitanGradeMeter final : public FWorldSceneViewExtension
{
public:
	FTitanGradeMeter(const FAutoRegister& Register, UWorld* World)
		: FWorldSceneViewExtension(Register, World) {}

	FString Pending;
	void SetupView(FSceneViewFamily& Family, FSceneView& View) override
	{
		if (Pending.IsEmpty() || View.bIsSceneCapture) { return; }
		const auto& PP = View.FinalPostProcessSettings;
		FBlendableEntry* Entry = nullptr;
		int32 Passes = 0;
		while (PP.BlendableManager.IterateBlendables<FPostProcessMaterialNode>(Entry)) { ++Passes; }
		UE_LOG(LogTemp, Display, TEXT("TitanGrade %s eye=%s rotation=%s PP=%d bloom=%d %.3f threshold=%.3f scale=%.2f grain=%.3f manual=%d bias=%.3f saturation=%.3f motion=%.3f passes=%d AA=%d mobile=%d RT=%d"),
			*Pending, *View.ViewLocation.ToString(), *View.ViewRotation.ToString(),
			int32(Family.EngineShowFlags.PostProcessing), int32(Family.EngineShowFlags.Bloom),
			PP.BloomIntensity, PP.BloomThreshold, PP.BloomSizeScale, PP.FilmGrainIntensity,
			int32(PP.AutoExposureMethod == AEM_Manual), PP.AutoExposureBias, PP.ColorSaturation.W,
			PP.MotionBlurAmount, Passes, int32(View.AntiAliasingMethod),
			int32(View.GetFeatureLevel() <= ERHIFeatureLevel::ES3_1), int32(IsRayTracingEnabled()));
		Pending.Reset();
	}
};
#endif

namespace
{
	const FName Stations[] = { TEXT("Pass"), TEXT("Visor"), TEXT("Lament"), TEXT("Watch"),
		TEXT("Steeple"), TEXT("Tarn"), TEXT("Devourer"), TEXT("Crown"), TEXT("Chasm") };
}

FTitanCliff::FTitanCliff(UWorld& World)
{
	TArray<AActor*> Cells;
	UGameplayStatics::GetAllActorsWithTag(&World, TEXT("CliffSquall"), Cells);
	if (!Cells.IsEmpty()) { Flurries = Cells[0]; }
#if !UE_BUILD_SHIPPING
	if (World.WorldType != EWorldType::Game) { return; }
	const TCHAR* Args = FCommandLine::Get();
	bWalk = FParse::Param(Args, TEXT("TitanWalk"));
	if (bWalk || FParse::Param(Args, TEXT("TitanSurvey"))) { Shot = 0; }
	if (FParse::Param(Args, TEXT("TitanStudy"))) { PairStep = 0; }
	if (bWalk || FParse::Param(Args, TEXT("TitanGrade")))
	{
		GradeMeter = FSceneViewExtensions::NewExtension<FTitanGradeMeter>(&World);
		if (!bWalk) { PairStep = 0; }
	}
#endif
}

FName FTitanCliff::ViewTag(int32 Index)
{
	return Stations[Index];
}

void FTitanCliff::Follow(const AFellwaterWalker& Knight)
{
	if (Flurries.IsValid())
	{
#if !UE_BUILD_SHIPPING
		if (PairStep >= 0 && StudyCamera.IsValid()) { return; }
#endif
		Flurries->SetActorLocation(Knight.GetActorLocation());
	}
}

#if !UE_BUILD_SHIPPING
bool FTitanCliff::ExtraView(AFellwaterWalker& Knight, APlayerController& Player)
{
	const FKey Keys[] = {EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	for (int32 I = 0; I < UE_ARRAY_COUNT(Keys); ++I)
	{
		if (Player.WasInputKeyJustPressed(Keys[I])) { return Knight.GoToView(Stations[I+4]); }
	}
	return false;
}

void FTitanCliff::Review(AFellwaterWalker& Knight, APlayerController& Player, FSwordInput& Combat, float Dt)
{
	if (Shot < 0) { CompareViews(Knight.GetWorld()); return; }
	if (FScreenshotRequest::IsScreenshotRequested()) { return; }
	const int32 Route[] = {0,4,7};
	const int32 Stops = bWalk ? UE_ARRAY_COUNT(Route) : UE_ARRAY_COUNT(Stations);
	if (Shot == Stops)
	{
		if (PairStep < 0) { Player.ConsoleCommand(TEXT("quit")); }
		Shot = -1;
		return;
	}
	const int32 Index = bWalk ? Route[Shot] : Shot;
	const FString Label = (bWalk ? TEXT("Knight") : TEXT("")) + Stations[Index].ToString();
	if (!Frames++)
	{
		if (Shot) { Knight.GoToView(Stations[Index]); }
		Since = FPlatformTime::Seconds();
		Start = Knight.GetActorLocation();
		Elapsed = 0.;
	}
	const double Previous = Elapsed;
	Elapsed += Dt;
	if (bWalk)
	{
		const FRotator Views[] = {{4.,-21.,0.},{-5.,-28.,0.},{6.,-3.,0.}};
		Player.SetControlRotation(Views[Shot]);
		if (Shot == 1)
		{
			Combat.MagicPressed = Previous < .85 && Elapsed >= .85;
			Combat.MagicHeld = Elapsed >= .85 && Elapsed < 1.08;
		}
		if (Frames == 84) { GradeMeter->Pending = Label; }
	}
	// Use the same acceleration, braking and head motion as live input.
	const double Stop = Shot ? .56 : 2.35;
	if (Elapsed < Stop)
	{
		Knight.Move({1.,0.}, !Shot && Elapsed > .8, false);
	}
	const double RealTime = FPlatformTime::Seconds() - Since;
	if (Frames < 90 || Elapsed < Stop + 1.82 || RealTime < 2.) { return; }
	const auto* Movement = Knight.GetCharacterMovement();
	const auto* Surface = Cast<UStaticMeshComponent>(Movement->CurrentFloor.HitResult.GetComponent());
	const bool Possessed = Player.GetPawn() == &Knight && Player.GetViewTarget() == &Knight;
	const bool Body = Knight.Armour->GetNumBones() > 0 && Knight.Armour->IsVisible()
		&& Knight.StrongHand->GetStaticMesh() && Knight.WeakHand->GetStaticMesh();
	const FVector Eye = Player.PlayerCameraManager->GetCameraLocation();
	UE_LOG(LogTemp, Display, TEXT("TitanWalk %s pawn=%s hud=%s cameraOnKnight=%d eye=%s FOV=%.2f body=%d drawn=%d spell=%.2f sound=%d snow=%d ground=%d trail=%d moved=%.0f cm %.1f FPS"),
		*Label, *Knight.GetClass()->GetName(), *GetNameSafe(Player.GetHUD()), int32(Possessed), *Eye.ToString(),
		Player.PlayerCameraManager->GetFOVAngle(), int32(Body), int32(!Knight.Sword->IsSheathed()),
		Knight.Sword->CastingBlend(), int32(Knight.Soundscape->IsRegistered()), int32(Flurries.IsValid()),
		int32(Movement->IsMovingOnGround()), int32(FellLevel::IsTerrain(Surface)),
		FVector::Dist2D(Start,Knight.GetActorLocation()), Frames / RealTime);
	const FString Folder = FParse::Param(FCommandLine::Get(),TEXT("RouteReview")) ? FFellSwordReview::ScreenshotFolder() :
		FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/Titans"));
	FScreenshotRequest::RequestScreenshot(Folder / (Label + TEXT(".png")), false, false);
	++Shot;
	Frames = 0;
}

// Compare either meshes or the optical pass. Hold weather nearly still
// and keep the same camera throughout each pair.
void FTitanCliff::CompareViews(UWorld* World)
{
	if (FScreenshotRequest::IsScreenshotRequested()) { return; }
	struct FStudy { const TCHAR* Mesh; FVector Eye, Target; float Fov; };
	const FStudy Surfaces[] = {
		{TEXT("Tarn"), {490, 142, 35.5}, {516, 172, 42}, 53.f},
		{TEXT("CorniceBank"), {390.9, 46, 33.55}, {386.85, 41, 32.43}, 64.f},
		{TEXT("SeveredSpan"), {812.9, -81.37, 192.94}, {818.1, -82.89, 192.69}, 54.f}
	};
	const FName Lookouts[] = {Stations[0], Stations[4], Stations[7]};
	const bool bGrade = GradeMeter.IsValid();
	auto* PC = World->GetFirstPlayerController();
	const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/Titans"));
	const int32 Count = bGrade ? UE_ARRAY_COUNT(Lookouts) : UE_ARRAY_COUNT(Surfaces);
	if (PairStep == Count*2)
	{
		FFileHelper::SaveStringToFile(Measurements, *(Folder / (bGrade ? TEXT("Grade.csv") : TEXT("Geometry.csv"))));
		PC->ConsoleCommand(TEXT("quit"));
		return;
	}
	const int32 Index = PairStep / 2;
	const FString Name = bGrade ? Lookouts[Index].ToString() : FString(Surfaces[Index].Mesh);
	const bool Before = PairStep % 2 == 0;
	const FString Phase = Before ? TEXT("Before") : TEXT("After");
	const FString Label = (bGrade ? TEXT("Grade") : TEXT("")) + Name + Phase;
	if (!PairStep && !Frames)
	{
		UGameplayStatics::SetGlobalTimeDilation(World, .0001f);
		Measurements = bGrade ? TEXT("Lookout") : TEXT("Mesh");
		Measurements += TEXT(",Version,Samples,FrameMs,GameMs,RenderMs,RHIMs,GPUMs\n");
	}
	if (!Frames && bGrade)
	{
		if (Before)
		{
			StudyCamera.Reset();
			for (TActorIterator<ACameraActor> It(World); It; ++It)
			{
				if (It->ActorHasTag(Lookouts[Index])) { StudyCamera = *It; break; }
			}
			if (!StudyCamera.IsValid()) { PC->ConsoleCommand(TEXT("quit")); return; }
			PC->SetViewTarget(StudyCamera.Get());
		}
		int32 Switched = 0;
		for (TActorIterator<APostProcessVolume> It(World); It; ++It)
		{
			const bool Optical = It->ActorHasTag(TEXT("CliffOptics"));
			if (Optical) { It->bEnabled = !Before; ++Switched; }
			const auto& PP = It->Settings;
			UE_LOG(LogTemp, Display, TEXT("TitanVolume %s optics=%d on=%d global=%d weight=%.2f priority=%.1f overrides(bloom,grain,exposure,saturation)=%d,%d,%d,%d"),
				*Label, int32(Optical), int32(It->bEnabled), int32(It->bUnbound), It->BlendWeight, It->Priority,
				int32(PP.bOverride_BloomIntensity), int32(PP.bOverride_FilmGrainIntensity),
				int32(PP.bOverride_AutoExposureBias), int32(PP.bOverride_ColorSaturation));
		}
		if (Switched != 1) { PC->ConsoleCommand(TEXT("quit")); return; }
	}
	if (!Frames && !bGrade)
	{
		const FStudy& View = Surfaces[Index];
		if (!StudyCamera.IsValid())
		{
			StudyCamera = World->SpawnActor<ACameraActor>();
			PC->SetViewTarget(StudyCamera.Get());
		}
		StudyCamera->SetActorLocationAndRotation(View.Eye*100., (View.Target-View.Eye).Rotation());
		StudyCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
		StudyCamera->GetCameraComponent()->SetFieldOfView(View.Fov);
		const FString Base = FString(TEXT("Before_")) + Name;
		const FString VariantName = Before ? Base : Name;
		const FString Path = FString(TEXT("/Game/Titans/")) + VariantName + TEXT(".") + VariantName;
		UStaticMesh* Variant = LoadObject<UStaticMesh>(nullptr, *Path);
		int32 Swapped = 0;
		for (TActorIterator<AActor> It(World); Variant && It; ++It)
		{
			TInlineComponentArray<UStaticMeshComponent*> Components(*It);
			for (auto* Part : Components)
			{
				if (!Part->GetStaticMesh() || Part->GetStaticMesh()->GetName() != (Before ? FString(View.Mesh) : Base)) { continue; }
				Part->UnregisterComponent();
				Swapped += Part->SetStaticMesh(Variant) ? 1 : 0;
				Part->RegisterComponent();
			}
		}
		UE_LOG(LogTemp, Display, TEXT("TitanStudy %s %s swapped %d"), View.Mesh, *Phase, Swapped);
		if (!Swapped) { PC->ConsoleCommand(TEXT("quit")); return; }
	}
	if (!Frames)
	{
		if (Flurries.IsValid()) { Flurries->SetActorLocation(StudyCamera->GetActorLocation()); }
		Since = FPlatformTime::Seconds();
		GameMs = DrawMs = RhiMs = GpuMs = FrameMs = 0.;
	}
	++Frames;
	if (bGrade && Frames == 150) { GradeMeter->Pending = Label; }
	const double Now = FPlatformTime::Seconds();
	const double Delta = Now - LastFrame;
	LastFrame = Now;
	constexpr int32 Warmup = 180, Samples = 180;
	if (Frames <= Warmup || Now - Since < 1.5)
	{
		Frames = FMath::Min(Frames, Warmup);
		return;
	}
	GameMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
	DrawMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
	RhiMs += FPlatformTime::ToMilliseconds(GRHIThreadTime);
	GpuMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	FrameMs += Delta * 1000.;
	if (Frames < Warmup + Samples) { return; }
	Measurements += FString::Printf(TEXT("%s,%s,%d,%.3f,%.3f,%.3f,%.3f,%.3f\n"), *Name, *Phase, Samples,
		FrameMs/Samples, GameMs/Samples, DrawMs/Samples, RhiMs/Samples, GpuMs/Samples);
	FScreenshotRequest::RequestScreenshot(Folder / (Label + TEXT(".png")), false, false);
	++PairStep;
	Frames = 0;
}
#endif
