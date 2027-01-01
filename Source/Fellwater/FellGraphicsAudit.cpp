#include "FellGraphicsAudit.h"

#if !UE_BUILD_SHIPPING
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fellwater.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void FFellGraphicsAudit::Plan(const FFellSettings& Base, const FString& Scene)
{
	using F = FFellSettings;
	const TCHAR* Presets[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Ultra") };
	Location = Scene;
	Cases.Reserve(36);
	for (int32 I = 0; I < UE_ARRAY_COUNT(Presets); ++I)
	{
		auto& Options = Cases.Add_GetRef(FCase{ Presets[I], Base }).Options;
		Options.SetPreset(I);
		for (int32 Row : { F::FrameLimit, F::VSync, F::FrameGeneration }) { Options.Rows[Row].Value = 0; }
	}

	const bool bField = Scene == TEXT("Valley");
	const bool bNight = Scene == TEXT("NightForest");
	if (!bField && !bNight && Scene != TEXT("Crypt")) { return; }
	const F High = Cases[2].Options;
	auto Add = [&](const FString& Name) -> F& { return Cases.Add_GetRef(FCase{ Name, High }).Options; };
	// Keep view distance, lighting and reconstruction fixed for the shadow comparison.
	if (High.Enabled(F::ShadowMethod)) { Add(TEXT("VSM")).Rows[F::ShadowMethod].Value = 1; }
	if (High.Enabled(F::RayShadows)) { Add(TEXT("RT")).Rows[F::RayShadows].Value = 1; }
	Add(TEXT("Unshadowed")).Rows[F::Shadows].Value = High.Rows[F::Shadows].Max;
	if (!bField && !bNight) { return; }
	Add(TEXT("VSync")).Rows[F::VSync].Value = 1;
	for (const int32 Mode : { 1, 2 })
	{
		if (High.Supports(F::FrameGeneration, Mode))
		{
			Add(Mode == 1 ? TEXT("FSR-FG") : TEXT("DLSS-FG")).Rows[F::FrameGeneration].Value = Mode;
		}
	}
	const TCHAR* AANames[] = { TEXT("NoAA"), TEXT("FXAA"), TEXT("TAA"), TEXT("TSR"), TEXT("SMAA") };
	for (int32 AA = 0; AA < UE_ARRAY_COUNT(AANames); ++AA)
	{
		if ((!bField && AA != 2 && AA != 3) || !High.Supports(F::AntiAliasing, AA)) { continue; }
		auto& Native = Add(AANames[AA]);
		Native.Rows[F::Upscaler].Value = F::Native;
		Native.Rows[F::AntiAliasing].Value = AA;
		Native.Rows[F::RenderScale].Value = 10;
	}
	for (int32 Method : { F::DLSS, F::FSR })
	{
		if (!High.Supports(F::Upscaler, Method)) { continue; }
		const bool bDLSS = Method == F::DLSS;
		const FString Name = bDLSS ? TEXT("DLSS") : TEXT("FSR");
		for (int32 Quality = 0; Quality <= High.Rows[F::UpscaleQuality].Max; ++Quality)
		{
			if ((Quality == 1 && bDLSS) || (!bField && Quality != 1)) { continue; }
			F Variant = High;
			Variant.Rows[F::Upscaler].Value = Method;
			if (!Variant.Supports(F::UpscaleQuality, Quality)) { continue; }
			Variant.Rows[F::UpscaleQuality].Value = Quality;
			Add(Name + FString::FromInt(Quality)) = Variant;
			if (!bDLSS && Quality == 1 && High.Supports(F::FrameGeneration, 1))
			{
				F& Interpolated = Add(TEXT("FSR1-FG"));
				Interpolated = Variant;
				Interpolated.Rows[F::FrameGeneration].Value = 1;
			}
		}
		if (bField)
		{
			auto& Sharp = Add(Name + TEXT("-Sharp50"));
			Sharp.Rows[F::Upscaler].Value = Method;
			Sharp.Rows[bDLSS ? F::DLSSSharpness : F::FSRSharpness].Value = 50;
		}
	}
	if (!bField) { return; }
	for (int32 Filter = 1; Filter < High.Rows[F::Anisotropy].Max; ++Filter)
	{
		Add(FString::Printf(TEXT("AF%d"), 1 << (Filter - 1))).Rows[F::Anisotropy].Value = Filter;
	}
	if (High.Enabled(F::BloomMethod)) { Add(TEXT("FFT")).Rows[F::BloomMethod].Value = 1; }
	auto& Optics = Add(TEXT("Optics"));
	Optics.Rows[F::CinematicDOF].Value = 1;
	Optics.Rows[F::Grain].Value = 10;
	Optics.Rows[F::Aberration].Value = 15;
	Optics.Rows[F::MotionBlur].Value = 3;
}

FFellGraphicsAudit::~FFellGraphicsAudit()
{
	if (Shot.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(Shot); }
}

void FFellGraphicsAudit::Capture(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	if (Width != 2560 || Height != 1440 || Pixels.Num() != Width * Height)
	{
		UE_LOG(LogTemp, Error, TEXT("GraphicsAudit unexpected screenshot size %dx%d"), Width, Height);
		FPlatformMisc::RequestExit(false);
		return;
	}
	// The four native crops share a single file. Statistics use the original pixels before JPEG encoding.
	if (Index == 0) { Sheet.SetNumUninitialized(4 * Pixels.Num()); }
	int32 Dark = 0, White = 0, Channel = 0;
	double Sum = 0.;
	for (FColor C : Pixels)
	{
		const float Luma = .2126f*C.R + .7152f*C.G + .0722f*C.B;
		Sum += Luma;
		Dark += Luma <= 4;
		White += Luma >= 253;
		Channel += FMath::Max3(C.R, C.G, C.B) == 255;
	}
	UE_LOG(LogTemp, Display, TEXT("GraphicsAudit still %s/%s mean=%.2f dark=%.4f white=%.4f channel=%.4f"),
		*Location, *Cases[Index].Name, Sum/Pixels.Num(), 100.*Dark/Pixels.Num(), 100.*White/Pixels.Num(), 100.*Channel/Pixels.Num());
	for (int32 Y = 0; Y < Height; ++Y)
	{
		const int32 Offset = (Y + (Index/2)*Height)*2*Width + (Index%2)*Width;
		FMemory::Memcpy(Sheet.GetData()+Offset, Pixels.GetData()+Y*Width, Width*sizeof(FColor));
	}
	if (Index == 3)
	{
		const FString Folder = FPaths::ProjectSavedDir() / TEXT("Screenshots/GraphicsAudit");
		IFileManager::Get().MakeDirectory(*Folder, true);
		const FString Path = Folder / (Location + TEXT(".jpg"));
		if (!FImageUtils::SaveImageByExtension(*Path, FImageView(Sheet.GetData(), 2*Width, 2*Height), 95))
		{
			UE_LOG(LogTemp, Error, TEXT("GraphicsAudit could not write %s"), *Path);
		}
		Sheet.Empty();
	}
	Step = EStep::Save;
}

bool FFellGraphicsAudit::Tick(AFellwaterWalker& Walker, APlayerController& Player, const FString& Scene)
{
	if (Scene == TEXT("Stillreach") && FParse::Param(FCommandLine::Get(), TEXT("StillreachEffects")))
	{
		return InspectStillreach(Walker, Player);
	}
	const double Now = FPlatformTime::Seconds();
	if (Cases.IsEmpty())
	{
		const auto Output = FFellSettings::FOutput::Current();
		if (Output.Mode != EWindowMode::Windowed || Output.Size != FIntPoint(2560,1440))
		{
			UE_LOG(LogTemp, Error, TEXT("GraphicsAudit requires a 2560x1440 client window"));
			FPlatformMisc::RequestExit(false);
			return false;
		}
		Aim = Player.GetControlRotation();
		Plan(*Walker.Settings, Scene);
		if (FParse::Param(FCommandLine::Get(), TEXT("AuditFollowup")) && (Scene == TEXT("DayForest")
			|| Scene == TEXT("Valley") || Scene == TEXT("NightForest")))
		{
			if (Scene == TEXT("DayForest"))
			{
				Location = TEXT("ForestReach");
				const auto Low = Cases[0].Options;
				Cases = { { TEXT("OldLow"), Low }, { TEXT("TwoNear"), Low },
					{ TEXT("OneFar"), Low }, { TEXT("ForestLow"), Low } };
			}
			else { Cases.RemoveAll([](const FCase& Test) { return Test.Options.Rows[FFellSettings::FrameGeneration].Value == 0; }); }
			if (Cases.IsEmpty()) { return true; }
		}
		Metrics.Initialize(*Walker.GetWorld());
	}
	const auto& Variant = Cases[Index];
	const double Elapsed = Now - Start;
	switch (Step)
	{
	case EStep::Apply:
		Walker.Settings->SetPlaying(false);
		*Walker.Settings = Variant.Options;
		Walker.Settings->ApplyVideo();
		Walker.ApplyLens();
		if (Location == TEXT("ForestReach") && Index < 3)
		{
			FFellSettings::ApplyFloat(TEXT("r.Shadow.DistanceScale"), Index == 2 ? .50f : .36f);
			FFellSettings::ApplyCVar(TEXT("r.Shadow.CSM.MaxCascades"), Index == 1 ? 2 : 1);
		}
		Walker.Settings->SetPlaying(true);
		Start = FPlatformTime::Seconds();
		Step = EStep::Settle;
		break;
	case EStep::Settle:
		if (Elapsed >= (Index == 0 ? 2.0 : 1.1))
		{
			Metrics.Begin(Scene, Variant.Name);
			Start = Now;
			Step = EStep::Measure;
		}
		break;
	case EStep::Measure:
	{
		Metrics.Sample();
		const double Hold = Scene == TEXT("NightForest") ? 1.6 : .85;
		const double Pan = FMath::Clamp((Elapsed - Hold) / 1.35, 0., 1.);
		Player.SetControlRotation(Aim + FRotator(0., 3.*FMath::Sin(2.*UE_DOUBLE_PI*Pan), 0.));
		if (Pan >= 1.)
		{
			Metrics.End();
			Start = FPlatformTime::Seconds();
			Step = Cases.Num() >= 4 && Index < 4 ? EStep::Still : EStep::Save;
		}
		break;
	}
	case EStep::Still:
		if (!Shot.IsValid() && Elapsed > .45)
		{
			Shot = UGameViewportClient::OnScreenshotCaptured().AddRaw(this, &FFellGraphicsAudit::Capture);
			FScreenshotRequest::RequestScreenshot(false);
		}
		if (Elapsed > 10.) { UE_LOG(LogTemp, Error, TEXT("GraphicsAudit missing screenshot")); FPlatformMisc::RequestExit(false); }
		break;
	case EStep::Save:
		if (Shot.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(Shot); Shot.Reset(); }
		Step = EStep::Apply;
		return ++Index == Cases.Num();
	}
	return false;
}
#endif
