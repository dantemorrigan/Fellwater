#include "FellAuditMetrics.h"

#if !UE_BUILD_SHIPPING
#include "ContentStreaming.h"
#include "DynamicRHI.h"
#include "Engine/World.h"
#include "FellAuditFlash.h"
#include "FellSettings.h"
#include "FXRenderingUtils.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "RenderTimer.h"
#include "RenderUtils.h"
#include "RHIGlobals.h"
#include "RHIStats.h"
#include "SceneViewExtension.h"
#include "TemporalUpscaler.h"
#if FELL_WITH_NVIDIA
#include "StreamlineLibraryDLSSG.h"
#endif

// Read the primary view on the render thread, without staging any image data.
class FFellAuditView final : public FWorldSceneViewExtension
{
public:
	FFellAuditView(const FAutoRegister& Register, UWorld* World) : FWorldSceneViewExtension(Register, World), Flash(*World) {}

	FFellAuditFlash Flash;
	void PostRenderView_RenderThread(FRDGBuilder& Graph, FSceneView& SceneView) override
	{
		Flash.Scene(Graph, SceneView);
	}

	struct FReading
	{
		FIntPoint Input = FIntPoint::ZeroValue, Output = FIntPoint::ZeroValue;
		FString Provider;
		int32 AA = -1, BloomFFT = -1, DOF = -1, ExposureMode = -1;
		float Bloom = 0, Grain = 0, Fringe = 0, Blur = 0, ExposureBias = 0;
		float MinExposure = 0, MaxExposure = 0, MinLuminance = 0, MaxLuminance = 0;
	};

	void Begin()
	{
		FScopeLock Lock(&Mutex);
		Reading = FReading();
		bActive = true;
	}

	FReading End()
	{
		FScopeLock Lock(&Mutex);
		bActive = false;
		return MoveTemp(Reading);
	}

	void PreRenderView_RenderThread(FRDGBuilder&, FSceneView& SceneView) override
	{
		if (!SceneView.bIsViewInfo || SceneView.bIsSceneCapture || !SceneView.Family) { return; }
		FScopeLock Lock(&Mutex);
		if (!bActive) { return; }
		Reading.Input = UE::FXRenderingUtils::GetRawViewRectUnsafe(SceneView).Size();
		Reading.Output = SceneView.UnscaledViewRect.Size();
		const auto* Upscaler = SceneView.Family->GetTemporalUpscalerInterface();
		Reading.Provider = Upscaler ? Upscaler->GetDebugName() : TEXT("Engine");
		Reading.AA = int32(SceneView.AntiAliasingMethod);
		const auto& PP = SceneView.FinalPostProcessSettings;
		Reading.BloomFFT = int32(PP.BloomMethod == BM_FFT);
		Reading.Bloom = PP.BloomIntensity;
		Reading.DOF = int32(PP.DepthOfFieldEnabled);
		Reading.Grain = PP.FilmGrainIntensity;
		Reading.Fringe = PP.SceneFringeIntensity;
		Reading.Blur = PP.MotionBlurAmount;
		Reading.ExposureMode = int32(PP.AutoExposureMethod);
		Reading.ExposureBias = PP.AutoExposureBias;
		// UE returns zero when the previous eye adaptation result is unavailable.
		const auto Track = [](float Value, float& Low, float& High)
		{
			if (Value <= 0.f) { return; }
			Low = Low > 0.f ? FMath::Min(Low, Value) : Value;
			High = FMath::Max(High, Value);
		};
		Track(SceneView.GetLastEyeAdaptationExposure(), Reading.MinExposure, Reading.MaxExposure);
		Track(SceneView.GetLastAverageSceneLuminance(), Reading.MinLuminance, Reading.MaxLuminance);
	}

private:
	FCriticalSection Mutex;
	FReading Reading;
	bool bActive = false;
};

namespace
{
	float AuditCVar(const TCHAR* Name)
	{
		const auto* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		return Var ? Var->GetFloat() : -1.f;
	}

	struct FAuditRow
	{
		FString Header, Values, Log;

		void Add(const TCHAR* Key, const FString& Value)
		{
			if (!Header.IsEmpty()) { Header += TEXT(","); Values += TEXT(","); }
			Header += Key;
			Values += Value.Contains(TEXT(",")) || Value.Contains(TEXT("\""))
				? FString::Printf(TEXT("\"%s\""), *Value.Replace(TEXT("\""), TEXT("\"\""))) : Value;
			Log += FString::Printf(TEXT(" %s=%s"), Key, *Value);
		}

		void Add(const TCHAR* Key, double Value)
		{
			Add(Key, FString::SanitizeFloat(FMath::RoundToDouble(Value * 10000.) / 10000., 0));
		}

		void Timings(const TCHAR* Label, TArray<double>& Times)
		{
			const int32 N = Times.Num();
			Times.Sort();
			double Tail = 0.;
			// 1% low FPS = 1000 / mean of the slowest ceil(N / 100) frame times in ms.
			const int32 Count = (N + 99) / 100;
			for (int32 I = 0; I < Count; ++I) { Tail += Times.Last(I); }
			Add(*FString::Printf(TEXT("%s_median_ms"), Label), N ? .5 * (Times[(N - 1) / 2] + Times[N / 2]) : -1.);
			Add(*FString::Printf(TEXT("%s_p95_ms"), Label), N ? Times[FMath::CeilToInt(.95 * N) - 1] : -1.);
			Add(*FString::Printf(TEXT("%s_low1_fps"), Label), Tail > 0. ? 1000. * Count / Tail : -1.);
		}

		void Write() const
		{
			// A single audit crosses worlds and may create a new metrics object after each travel.
			static bool bStarted = false;
			const TCHAR* File = FParse::Param(FCommandLine::Get(), TEXT("AuditRestart"))
				? TEXT("GraphicsFollowup.csv") : TEXT("GraphicsAudit.csv");
			if (FParse::Param(FCommandLine::Get(), TEXT("StillreachEffects"))) { File = TEXT("StillreachEffects.csv"); }
			const FString Path = FPaths::ProjectSavedDir() / File;
			FString Text = bStarted ? FString() : Header + LINE_TERMINATOR;
			Text += Values + LINE_TERMINATOR;
			if (FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM,
				&IFileManager::Get(), bStarted ? FILEWRITE_Append : FILEWRITE_None))
			{
				bStarted = true;
			}
			else { UE_LOG(LogTemp, Error, TEXT("GraphicsAudit: cannot write %s"), *Path); }
			UE_LOG(LogTemp, Display, TEXT("GraphicsAudit:%s"), *Log);
		}
	};
}

void FFellAuditMetrics::Initialize(UWorld& World)
{
	View = FSceneViewExtensions::NewExtension<FFellAuditView>(&World);
}

void FFellAuditMetrics::Begin(const FString& Scene, const FString& Variant)
{
	SceneName = Scene;
	VariantName = Variant;
	FrameMs.Reset(256);
	GpuMs.Reset(256);
	LocalPeak = LocalUsed = LocalBudget = 0;
	DLSSGPresents = 0;
	PeakStreamingRequests = 0;
	bDLSSG = AuditCVar(TEXT("r.Streamline.DLSSG.Enable")) > 0.f;
	View->Begin();
	View->Flash.Begin(Scene + TEXT("/") + Variant);
	LastFrame = GFrameCounter;
	FirstPresent = LastPresent = GRHIPresentCounter;
	Start = Previous = FPlatformTime::Seconds();
}

void FFellAuditMetrics::Sample()
{
	if (LastFrame == GFrameCounter) { return; }
	LastFrame = GFrameCounter;
	const double Now = FPlatformTime::Seconds();
	LastPresent = GRHIPresentCounter;
	FrameMs.Add((Now - Previous) * 1000.);
	Previous = Now;
	const double GPU = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	if (GPU > 0.) { GpuMs.Add(GPU); }
#if FELL_WITH_NVIDIA
	if (bDLSSG)
	{
		float Rate = 0.f;
		int32 Presented = 0;
		UStreamlineLibraryDLSSG::GetDLSSGFrameTiming(Rate, Presented);
		DLSSGPresents += Presented;
	}
#endif
	FRHIMemoryStats Memory;
	PeakStreamingRequests = FMath::Max(PeakStreamingRequests, IStreamingManager::Get().GetNumWantingResources());
	RHIGetMemoryStats(Memory);
	if (Memory.BudgetLocal)
	{
		LocalUsed = Memory.UsedLocal;
		LocalPeak = FMath::Max(LocalPeak, LocalUsed);
		LocalBudget = Memory.BudgetLocal;
	}
}

void FFellAuditMetrics::End()
{
	View->Flash.End();
	const auto Reading = View->End();
	const double Seconds = Previous - Start;
	if (Seconds <= 0. || Reading.Provider.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("GraphicsAudit: no frame or view data for %s/%s"), *SceneName, *VariantName);
		return;
	}

	FAuditRow Row;
	Row.Add(TEXT("scene"), SceneName);
	Row.Add(TEXT("variant"), VariantName);
	Row.Add(TEXT("seconds"), Seconds);
	Row.Add(TEXT("frames"), FrameMs.Num());
	Row.Add(TEXT("engine_fps"), FrameMs.Num() / Seconds);
	Row.Timings(TEXT("frame"), FrameMs);
	Row.Add(TEXT("gpu_samples"), GpuMs.Num());
	Row.Timings(TEXT("gpu"), GpuMs);
	Row.Add(TEXT("rhi_presents_s"), LastPresent >= FirstPresent ? (LastPresent - FirstPresent) / Seconds : -1.);
	Row.Add(TEXT("dlssg_presents_s"), DLSSGPresents > 0 ? DLSSGPresents / Seconds : -1.);
	constexpr double MiB = 1024. * 1024.;
	Row.Add(TEXT("local_mib"), LocalBudget ? LocalUsed / MiB : -1.);
	Row.Add(TEXT("peak_local_mib"), LocalBudget ? LocalPeak / MiB : -1.);
	Row.Add(TEXT("budget_mib"), LocalBudget ? LocalBudget / MiB : -1.);
	Row.Add(TEXT("tex_stream_mib"), GRHIGlobals.StreamingTextureMemorySizeInKB / 1024.);
	Row.Add(TEXT("tex_nonstream_mib"), GRHIGlobals.NonStreamingTextureMemorySizeInKB / 1024.);
	Row.Add(TEXT("tex_pool_mib"), GTexturePoolSize / MiB);
	Row.Add(TEXT("peak_stream_wanted"), PeakStreamingRequests);
	const auto Output = FFellSettings::FOutput::Current();
	const auto Size = [](FIntPoint P) { return FString::Printf(TEXT("%dx%d"), P.X, P.Y); };
	Row.Add(TEXT("window_mode"), int32(Output.Mode));
	Row.Add(TEXT("viewport"), Size(Output.Size));
	Row.Add(TEXT("input"), Size(Reading.Input));
	Row.Add(TEXT("output"), Size(Reading.Output));
	Row.Add(TEXT("provider"), Reading.Provider);
	Row.Add(TEXT("aa"), Reading.AA);
	Row.Add(TEXT("vsm_active"), int32(UseVirtualShadowMaps(GMaxRHIShaderPlatform)));
	for (const TCHAR* Name : { TEXT("r.ScreenPercentage"), TEXT("r.AntiAliasingMethod"), TEXT("r.TemporalAA.Upscaler"),
		TEXT("r.MaxAnisotropy"), TEXT("r.RayTracing.Shadows"), TEXT("r.Shadow.Virtual.Enable"), TEXT("r.ShadowQuality"),
		TEXT("r.Shadow.DistanceScale"), TEXT("r.Shadow.CSM.MaxCascades"), TEXT("r.Shadow.MaxCSMResolution"), TEXT("r.Shadow.CSMCaching"),
		TEXT("r.RayTracing.Geometry.StaticMeshes.WPO"), TEXT("r.Shadow.Virtual.Clipmap.WPODisableDistance"), TEXT("r.Shadow.Virtual.Cache"),
		TEXT("r.NGX.DLSS.Enable"), TEXT("r.FidelityFX.FSR.Enabled"), TEXT("r.Streamline.DLSSG.Enable"),
		TEXT("r.Streamline.DLSSG.FramesToGenerate"), TEXT("r.FidelityFX.FI.Enabled"), TEXT("r.Tonemapper.Sharpen"),
		TEXT("r.FidelityFX.FSR.Sharpness"), TEXT("sg.PostProcessQuality"), TEXT("r.BloomQuality"), TEXT("r.DepthOfFieldQuality"),
		TEXT("r.MotionBlurQuality"), TEXT("r.Tonemapper.Quality"), TEXT("r.SceneColorFringeQuality"), TEXT("r.EyeAdaptationQuality"),
		TEXT("r.Streaming.PoolSize"), TEXT("r.VSync"), TEXT("t.MaxFPS") })
	{
		Row.Add(Name, AuditCVar(Name));
	}
	Row.Add(TEXT("bloom"), Reading.Bloom);
	Row.Add(TEXT("fft"), Reading.BloomFFT);
	Row.Add(TEXT("dof"), Reading.DOF);
	Row.Add(TEXT("grain"), Reading.Grain);
	Row.Add(TEXT("fringe"), Reading.Fringe);
	Row.Add(TEXT("blur"), Reading.Blur);
	Row.Add(TEXT("ae_mode"), Reading.ExposureMode);
	Row.Add(TEXT("ae_bias"), Reading.ExposureBias);
	Row.Add(TEXT("exposure_min"), Reading.MinExposure);
	Row.Add(TEXT("exposure_max"), Reading.MaxExposure);
	Row.Add(TEXT("luminance_min"), Reading.MinLuminance);
	Row.Add(TEXT("luminance_max"), Reading.MaxLuminance);
	Row.Write();
}
#endif
