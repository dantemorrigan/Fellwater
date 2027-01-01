#include "EnvironmentReview.h"

#if !UE_BUILD_SHIPPING
#include "AssetCompilingManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellMenuReview.h"
#include "FellSettings.h"
#include "Fellwater.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "RenderUtils.h"
#include "SceneViewExtension.h"
#include "TemporalUpscaler.h"
#include "UnrealClient.h"
#include <atomic>

namespace
{
	constexpr const TCHAR* PictureNames[] = {
		TEXT("Off"), TEXT("FXAA"), TEXT("TAA"), TEXT("TSR"), TEXT("SMAA"), TEXT("FSR"),
		TEXT("High"), TEXT("Virtual"), TEXT("Ultra")
	};

	float PictureCVar(const TCHAR* Name)
	{
		const auto* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		return Var ? Var->GetFloat() : -1.f;
	}

	void PictureShot(const FString& Name)
	{
		const FString Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
		FScreenshotRequest::RequestScreenshot(Folder / (TEXT("Picture") + Name + TEXT(".png")), false, false);
	}

	bool PicturePairReady(const TCHAR* Name, const FFellCalibration& Image)
	{
		const auto Output = FFellSettings::FOutput::Current();
		const bool bWindowed = Output.Mode == EWindowMode::Windowed;
		const float DLSSG = PictureCVar(TEXT("r.Streamline.DLSSG.Enable"));
		const float FSRFG = PictureCVar(TEXT("r.FidelityFX.FI.Enabled"));
		UE_LOG(LogTemp, Display, TEXT("PicturePair %s windowed=%d viewport=%dx%d DLSSG=%.0f FSRFG=%.0f calibration=%d,%d,%d"),
			Name, int32(bWindowed), Output.Size.X, Output.Size.Y, DLSSG, FSRFG, Image.Black, Image.White, Image.Gamma);
		return bWindowed && Output.Size == FIntPoint(2560, 1440) && DLSSG <= 0.f && FSRFG <= 0.f
			&& Image.bComplete && Image.Black == 3 && Image.White == -2 && Image.Gamma == 235;
	}
}

// Read the resolved view after all plugins have had a chance to install their upscaler.
class FFellPictureMeter final : public FWorldSceneViewExtension
{
public:
	FFellPictureMeter(const FAutoRegister& Register, UWorld* World) : FWorldSceneViewExtension(Register, World) {}
	std::atomic<int32> Pending { INDEX_NONE };

	void PreRenderView_RenderThread(FRDGBuilder&, FSceneView& View) override
	{
		if (View.bIsSceneCapture || !View.Family) { return; }
		const int32 Index = Pending.exchange(INDEX_NONE);
		if (Index == INDEX_NONE) { return; }
		const auto* Upscaler = View.Family->GetTemporalUpscalerInterface();
		const auto& PP = View.FinalPostProcessSettings;
		UE_LOG(LogTemp, Display, TEXT("PictureReview %s view=%dx%d AA=%d provider=%s bloom=%.2f FFT=%d kernel=%d DoF=%d grain=%.2f CA=%.2f motion=%.2f"),
			PictureNames[Index], View.UnscaledViewRect.Width(), View.UnscaledViewRect.Height(), int32(View.AntiAliasingMethod),
			Upscaler ? Upscaler->GetDebugName() : TEXT("Engine"), PP.BloomIntensity, int32(PP.BloomMethod == BM_FFT),
			int32(PP.BloomConvolutionTexture != nullptr), int32(PP.DepthOfFieldEnabled), PP.FilmGrainIntensity,
			PP.SceneFringeIntensity, PP.MotionBlurAmount);
	}
};

void FEnvironmentReview::TickPicture(AFellwaterWalker& Walker, APlayerController& Player)
{
	using F = FFellSettings;
	F& Settings = *Walker.Settings;
	const double Now = FPlatformTime::Seconds();
	if (!PictureMeter)
	{
		FString Ini;
		const TCHAR* Expected = bPicturePair ? TEXT("CalibrationReview.ini") : TEXT("PictureReview.ini");
		const auto* Branch = GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni);
		if (!FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Ini) || !Branch
			|| !FPaths::IsSamePath(Ini, Branch->IniPath)
			|| !FPaths::IsSamePath(Ini, FPaths::ProjectSavedDir() / Expected))
		{
			UE_LOG(LogTemp, Error, TEXT("PictureReview needs an isolated Saved/%s"), Expected);
			FPlatformMisc::RequestExit(false);
			return;
		}
		if (bPicturePair) { Sweep = 6; }
		PictureMeter = FSceneViewExtensions::NewExtension<FFellPictureMeter>(Walker.GetWorld());
		Facing = Player.GetControlRotation();
		Settings.SetPlaying(false);
		Settings.Rows[F::FrameGeneration].Value = Settings.Rows[F::VSync].Value = Settings.Rows[F::FrameLimit].Value = 0;
	}

	if (Sweep >= UE_ARRAY_COUNT(PictureNames))
	{
		Walker.OpenMenu(Player, false);
		FinishPictureReview();
		return;
	}
	const TCHAR* Name = PictureNames[Sweep];
	const bool bMeasure = Sweep >= 6;
	if (Stage == EStage::View)
	{
		Settings.SetPreset(Sweep == 8 ? 3 : 2);
		if ((Sweep < 5 && !Settings.Supports(F::AntiAliasing, Sweep))
			|| (Sweep == 5 && !Settings.Supports(F::Upscaler, F::FSR))
			|| (Sweep == 7 && !Settings.Enabled(F::ShadowMethod)))
		{
			UE_LOG(LogTemp, Warning, TEXT("PictureReview %s unavailable"), Name);
			++Sweep;
			return;
		}
		if (Sweep < 5)
		{
			Settings.Rows[F::Upscaler].Value = F::Native;
			Settings.Rows[F::AntiAliasing].Value = Sweep;
			Settings.Rows[F::Anisotropy].Value = Sweep + 1;
		}
		if (Sweep == 5)
		{
			Settings.Rows[F::Upscaler].Value = F::FSR;
			Settings.Rows[F::FSRSharpness].Value = 15;
		}
		if (Sweep == 7) { Settings.Rows[F::ShadowMethod].Value = 1; }
		Settings.ApplyVideo();
		Walker.ApplyLens();
		Player.SetControlRotation(Facing - FRotator(0., 12., 0.));
		Start = Now;
		Stage = EStage::Settle;
		return;
	}

	if (Stage == EStage::Settle)
	{
		if (Now - Start < (bMeasure ? 2. : .6) || (Now - Start < 30. && FAssetCompilingManager::Get().GetNumRemainingAssets())) { return; }
		if (bPicturePair && !PicturePairReady(Name, Settings.Calibration))
		{
			UE_LOG(LogTemp, Error, TEXT("PicturePair requires a calibrated 2560x1440 window with frame generation off"));
			FPlatformMisc::RequestExit(false);
			return;
		}
		PictureMeter->Pending.store(Sweep);
		UE_LOG(LogTemp, Display, TEXT("PictureReview %s preset=%s AA=%.0f temporal=%.0f DLSS=%.0f FSR=%.0f scale=%.2f AF=%.0f sharp=%.2f RCAS=%.2f RT=%.0f VSM=%d FG=%.0f"),
			Name, *Settings.ValueText(F::Preset).ToString(), PictureCVar(TEXT("r.AntiAliasingMethod")), PictureCVar(TEXT("r.TemporalAA.Upscaler")),
			PictureCVar(TEXT("r.NGX.DLSS.Enable")), PictureCVar(TEXT("r.FidelityFX.FSR.Enabled")), PictureCVar(TEXT("r.ScreenPercentage")),
			PictureCVar(TEXT("r.MaxAnisotropy")), PictureCVar(TEXT("r.Tonemapper.Sharpen")), PictureCVar(TEXT("r.FidelityFX.FSR.Sharpness")),
			PictureCVar(TEXT("r.RayTracing.Shadows")), int32(UseVirtualShadowMaps(GMaxRHIShaderPlatform)), PictureCVar(TEXT("r.FidelityFX.FI.Enabled")));
		if (!bPicturePair && Sweep >= 4)
		{
			Settings.Save();
			F Restored;
			Restored.Load();
			for (int32 Row = F::Distance; Row <= F::FSRSharpness; ++Row)
			{
				if (Settings.Rows[Row].Key && Restored.Rows[Row].Value != Settings.Rows[Row].Value)
				{
					UE_LOG(LogTemp, Error, TEXT("PictureReview %s failed to restore %s"), Name, Settings.Rows[Row].Key);
				}
			}
		}
		if (!bMeasure) { ++Sweep; Stage = EStage::View; return; }
		for (TActorIterator<ADirectionalLight> It(Walker.GetWorld()); It; ++It)
		{
			const auto* Sun = It->FindComponentByClass<UDirectionalLightComponent>();
			if (!Sun || !Sun->IsVisible() || !Sun->CastShadows) { continue; }
			UE_LOG(LogTemp, Display, TEXT("PictureReview %s sun=%s angle=%.2f forcedRT=%d"), Name, *It->GetName(),
				Sun->LightSourceAngle, int32(Sun->GetCastRaytracedShadow() == ECastRayTracedShadow::Enabled));
		}
		Stage = EStage::Turn;
		FrameMs.Reset();
		GpuMs.Reset();
		Start = Previous = Now;
		return;
	}

	// The same pan ends on the authored camera. Keep capture stalls outside the sample.
	if (Stage == EStage::Turn)
	{
		const double Seconds = Now - Start;
		Player.SetControlRotation(Facing + FRotator(0., FMath::Min(0., 6. * Seconds - 12.), 0.));
		if (Seconds > .25)
		{
			FrameMs.Add((Now - Previous) * 1000.);
			GpuMs.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
		}
		Previous = Now;
		if (Seconds < 2.) { return; }
		FrameMs.Sort();
		GpuMs.Sort();
		const int32 N = FrameMs.Num();
		const int32 P95 = FMath::CeilToInt(.95 * N) - 1;
		UE_LOG(LogTemp, Display, TEXT("PictureReview %s frames=%d median/p95 frame=%.2f/%.2f ms GPU=%.2f/%.2f ms"),
			Name, N, FrameMs[N / 2], FrameMs[P95], GpuMs[N / 2], GpuMs[P95]);
		if (bPicturePair) { PictureShot(FString(TEXT("1440")) + Name); }
		else { PictureShot(Name); }
		Start = Now;
		Stage = EStage::Detail;
		return;
	}
	if (Now - Start < .45) { return; }
	if (bPicturePair)
	{
		if (Sweep == 8) { FPlatformMisc::RequestExit(false); return; }
		Sweep = 8;
		Stage = EStage::View;
		return;
	}
	if (Sweep != 8) { PictureShot(FString(Name) + TEXT("Still")); }
	Stage = EStage::View;
	++Sweep;
}
#endif
