#include "FellGraphicsAudit.h"

#if !UE_BUILD_SHIPPING
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fellwater.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FFellGraphicsAudit::PlanStillreach(const FFellSettings& Saved)
{
	using F = FFellSettings;
	F Base = Saved;
	Base.SetPreset(3);
	for (int32 Row : { F::FrameLimit, F::VSync, F::FrameGeneration, F::Upscaler, F::RayShadows,
		F::ShadowMethod, F::Diffusion, F::CinematicDOF, F::Grain, F::Aberration, F::MotionBlur })
	{
		Base.Rows[Row].Value = 0;
	}
	Base.Rows[F::AntiAliasing].Value = 1;
	Base.Rows[F::Bloom].Value = 65;
	Cases.Reserve(36);
	auto Add = [&](const TCHAR* Name) -> F&
	{
		return Cases.Add_GetRef(FCase{ Name, Base }).Options;
	};
	Add(TEXT("Reference"));
	Add(TEXT("NoiseFloor"));
	Add(TEXT("Diffusion")).Rows[F::Diffusion].Value = 4;
	Add(TEXT("BloomOff")).Rows[F::Bloom].Value = 0;
	if (Base.Enabled(F::BloomMethod)) { Add(TEXT("Convolution")).Rows[F::BloomMethod].Value = 1; }
	Add(TEXT("DOF")).Rows[F::CinematicDOF].Value = 1;
	Add(TEXT("Grain")).Rows[F::Grain].Value = 20;
	Add(TEXT("Fringe")).Rows[F::Aberration].Value = 30;
	Add(TEXT("Near")).Rows[F::Distance].Value = 0;
	Add(TEXT("LowFX")).Rows[F::Effects].Value = 0;
	Add(TEXT("LowPost")).Rows[F::PostProcess].Value = 0;
	Add(TEXT("AF1")).Rows[F::Anisotropy].Value = 1;
	Add(TEXT("NoShadows")).Rows[F::Shadows].Value = Base.Rows[F::Shadows].Max;
	if (Base.Enabled(F::ShadowMethod)) { Add(TEXT("Virtual")).Rows[F::ShadowMethod].Value = 1; }
	if (Base.Enabled(F::RayShadows)) { Add(TEXT("RayTraced")).Rows[F::RayShadows].Value = 1; }
	Add(TEXT("LowTextures")).Rows[F::Textures].Value = 0;
	Add(TEXT("Scale70")).Rows[F::RenderScale].Value = 4;
	const TCHAR* Methods[] = { TEXT("AAoff"), TEXT("FXAA"), TEXT("TAA"), TEXT("TSR"), TEXT("SMAA") };
	for (int32 AA = 0; AA < UE_ARRAY_COUNT(Methods); ++AA)
	{
		if (AA != 1 && Base.Supports(F::AntiAliasing, AA)) { Add(Methods[AA]).Rows[F::AntiAliasing].Value = AA; }
	}
	const TCHAR* Presets[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Ultra") };
	for (int32 I = 0; I < UE_ARRAY_COUNT(Presets); ++I)
	{
		Add(Presets[I]).SetPreset(I);
	}
	for (int32 Method : { F::DLSS, F::FSR })
	{
		if (!Base.Supports(F::Upscaler, Method)) { continue; }
		const bool bDLSS = Method == F::DLSS;
		F Upscaled = Base;
		Upscaled.Rows[F::Upscaler].Value = Method;
		Upscaled.Rows[F::UpscaleQuality].Value = 1;
		const int32 Sharp = bDLSS ? F::DLSSSharpness : F::FSRSharpness;
		Upscaled.Rows[Sharp].Value = 0;
		Add(bDLSS ? TEXT("DLSS") : TEXT("FSR")) = Upscaled;
		Add(bDLSS ? TEXT("DLSSSharp") : TEXT("FSRSharp")) = Upscaled;
		Cases.Last().Options.Rows[Sharp].Value = 70;
		if (Upscaled.Supports(F::UpscaleQuality, 3))
		{
			Upscaled.Rows[F::UpscaleQuality].Value = 3;
			Add(bDLSS ? TEXT("DLSSPerformance") : TEXT("FSRPerformance")) = Upscaled;
		}
	}
	Add(TEXT("Pan"));
	Add(TEXT("MotionBlur")).Rows[F::MotionBlur].Value = 5;
}

void FFellGraphicsAudit::CompareStillreach(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	if (Width != 2560 || Height != 1440 || Pixels.Num() != Width*Height)
	{
		UE_LOG(LogTemp, Error, TEXT("StillreachFX: invalid viewport %dx%d"), Width, Height);
		FPlatformMisc::RequestExit(false);
		return;
	}
	const FString& Name = Cases[Index].Name;
	// Keep only one reference in memory. Compare sharpening within the same provider.
	if (!Index || Name == TEXT("DLSS") || Name == TEXT("FSR") || Name == TEXT("Pan"))
	{
		Sheet = Pixels;
		Location = Name;
	}
	else
	{
		int64 Delta = 0;
		int32 Changed = 0;
		for (int32 I = 0; I < Pixels.Num(); ++I)
		{
			const auto& A = Sheet[I];
			const auto& B = Pixels[I];
			const int32 R = FMath::Abs(A.R-B.R), G = FMath::Abs(A.G-B.G), Blue = FMath::Abs(A.B-B.B);
			Delta += R+G+Blue;
			Changed += FMath::Max3(R,G,Blue) >= 4;
		}
		UE_LOG(LogTemp, Display, TEXT("StillreachFX: %s vs %s RGB_MAE=%.4f changed4=%.3f%%"),
			*Name,*Location,Delta/(3.*Pixels.Num()),100.*Changed/Pixels.Num());
	}
	Step = EStep::Save;
}

bool FFellGraphicsAudit::InspectStillreach(AFellwaterWalker& Walker, APlayerController& Player)
{
	if (FScreenshotRequest::IsScreenshotRequested()) { return false; }
	const double Now = FPlatformTime::Seconds();
	// Use the saved profile for the live views. Revisit the zenith without
	// moving the camera so wind is distinguishable from a change in viewpoint.
	struct FView { const TCHAR* Key; const TCHAR* File; float Pitch, Yaw, Hold; };
	const FView Views[] = {
		{ TEXT("Strand"), TEXT("Shelf"), 6.32f, 0.f, 5.f },
		{ TEXT("Strand"), TEXT("Crown"), 42.f, 0.f, 2.3f },
		{ TEXT("Strand"), TEXT("Zenith"), 86.f, 0.f, 2.3f },
		{ nullptr, TEXT("Wind"), 86.f, 0.f, 6.f },
		{ TEXT("Shallows"), TEXT("Gravel"), -27.f, -16.f, 2.4f },
		{ TEXT("Cleft"), TEXT("Crag"), 29.f, -28.f, 2.4f }
	};
	if (SkyView < UE_ARRAY_COUNT(Views))
	{
		const auto& View = Views[SkyView];
		if (!Start)
		{
			if (View.Key && !Walker.GoToView(FName(View.Key))) { return true; }
			Player.SetControlRotation(FRotator(View.Pitch,View.Yaw,0.f));
			if (!SkyView) { Metrics.Initialize(*Walker.GetWorld()); }
			Metrics.Begin(TEXT("Stillreach"),View.File);
			Start = Now;
		}
		Metrics.Sample();
		if (Now-Start < View.Hold) { return false; }
		Metrics.End();
		const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/Stillreach"));
		FScreenshotRequest::RequestScreenshot(Dir/(FString(View.File)+TEXT(".png")), SkyView == 1, false);
		++SkyView;
		Start = 0.;
		return false;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("SkyOnly"))) { return true; }

	auto* World = Walker.GetWorld()->GetWorldSettings();
	if (Cases.IsEmpty())
	{
		PlanStillreach(*Walker.Settings);
		Walker.GoToView(TEXT("Strand"));
		Aim = FRotator(-8.f,5.f,0.f);
		NormalTime = World->TimeDilation;
		World->SetTimeDilation(.0001f);
	}
	const auto& Trial = Cases[Index];
	const bool bPan = Trial.Name == TEXT("Pan") || Trial.Name == TEXT("MotionBlur");
	switch (Step)
	{
	case EStep::Apply:
		Player.SetControlRotation(Aim);
		if (bPan) { World->SetTimeDilation(NormalTime); }
		Walker.Settings->SetPlaying(false);
		*Walker.Settings = Trial.Options;
		Walker.Settings->ApplyVideo();
		Walker.ApplyLens();
		Walker.Settings->SetPlaying(true);
		Start = FPlatformTime::Seconds();
		Step = EStep::Settle;
		break;
	case EStep::Settle:
		if (Now-Start >= (Index ? .65 : 1.25))
		{
			Metrics.Begin(TEXT("Stillreach"),Trial.Name);
			SweepFrame = 0;
			Step = EStep::Measure;
		}
		break;
	case EStep::Measure:
		Metrics.Sample();
		++SweepFrame;
		if (bPan) { Player.SetControlRotation(Aim+FRotator(0.,SweepFrame*.64,0.)); }
		if (SweepFrame < 24) { return false; }
		Metrics.End();
		Shot = UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FFellGraphicsAudit::CompareStillreach);
		FScreenshotRequest::RequestScreenshot(false);
		Start = Now;
		Step = EStep::Still;
		break;
	case EStep::Still:
		if (Now-Start > 8.)
		{
			UE_LOG(LogTemp, Error, TEXT("StillreachFX: no pixels for %s"),*Trial.Name);
			return true;
		}
		break;
	case EStep::Save:
		UGameViewportClient::OnScreenshotCaptured().Remove(Shot);
		Shot.Reset();
		Step = EStep::Apply;
		return ++Index == Cases.Num();
	}
	return false;
}
#endif
