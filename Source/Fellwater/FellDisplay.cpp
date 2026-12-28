#include "FellSettings.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

#if FELL_WITH_NVIDIA
#include "DLSSLibrary.h"
#include "StreamlineLibraryDLSSG.h"
#include "StreamlineLibraryReflex.h"
#endif

#define LOCTEXT_NAMESPACE "FellDisplay"

namespace
{
	constexpr const TCHAR* FSRActive = TEXT("r.FidelityFX.FSR.Enabled");
	constexpr const TCHAR* Interpolation = TEXT("r.FidelityFX.FI.Enabled");

	void SetDisplayVar(const TCHAR* Name, int32 Value)
	{
		auto* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		if (Var && Var->GetInt() != Value) { Var->Set(Value, ECVF_SetByGameOverride, TEXT("Fellwater.Menu")); }
	}

#if FELL_WITH_NVIDIA
	constexpr EStreamlineDLSSGMode GenerationModes[] = {
		EStreamlineDLSSGMode::Off, EStreamlineDLSSGMode::Off, EStreamlineDLSSGMode::On2X,
		EStreamlineDLSSGMode::On3X, EStreamlineDLSSGMode::On4X, EStreamlineDLSSGMode::On5X, EStreamlineDLSSGMode::On6X
	};
#endif
}

void FFellSettings::DetectDisplay()
{
	// PIE shares the editor's render settings and viewport. Only take ownership in a game process.
	if (GIsEditor || !GDynamicRHI || GDynamicRHI->GetInterfaceType() != ERHIInterfaceType::D3D12
		|| GMaxRHIFeatureLevel < ERHIFeatureLevel::SM6) { return; }

	bFSR = FModuleManager::Get().IsModuleLoaded(TEXT("FFXFSRTemporalUpscaling"))
		&& FModuleManager::Get().IsModuleLoaded(TEXT("FFXD3D12Backend"));
#if FELL_WITH_NVIDIA
	if (UDLSSLibrary::IsDLSSSupported())
	{
		constexpr UDLSSMode Modes[] = { UDLSSMode::DLAA, UDLSSMode::Quality, UDLSSMode::Balanced,
			UDLSSMode::Performance, UDLSSMode::UltraPerformance };
		FVector2D Size = FVector2D::ZeroVector;
		if (GEngine && GEngine->GameViewport) { GEngine->GameViewport->GetViewportSize(Size); }
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Modes); ++Index)
		{
			bool bSupported, bFixed;
			float Optimal, Min, Max, Sharpness;
			UDLSSLibrary::GetDLSSModeInformation(Modes[Index], Size, bSupported, Optimal, bFixed, Min, Max, Sharpness);
			if (bSupported) { DLSSScale[Index] = Optimal; }
		}
	}
	bReflex = UStreamlineLibraryReflex::IsReflexSupported();
	if (bReflex && UStreamlineLibraryDLSSG::IsDLSSGSupported())
	{
		for (int32 Frames = 2; Frames < UE_ARRAY_COUNT(GenerationModes); ++Frames)
		{
			if (!UStreamlineLibraryDLSSG::IsDLSSGModeSupported(GenerationModes[Frames])) { break; }
			MaxDLSSFrames = Frames;
		}
	}
#endif
}

bool FFellSettings::Supports(int32 Index, int32 Value) const
{
	if (Index == Upscaler) { return Value == Native || (Value == DLSS ? DLSSScale[1] > 0 : bFSR); }
	if (Index == UpscaleQuality) { return Rows[Upscaler].Value != DLSS || DLSSScale[Value] > 0; }
	if (Index == Reflex) { return Value == 0 || bReflex; }
	if (Index != FrameGeneration || !Value) { return true; }
	if (Value >= 2) { return Value <= MaxDLSSFrames; }

	// AMD installs its presenter on the first draw. Keep a saved choice through initial loading.
	const auto* Ready = IConsoleManager::Get().FindConsoleVariable(TEXT("r.FidelityFX.FI.PresenterReady"));
	return bFSR && Ready && Ready->GetInt() != 0;
}

int32 FFellSettings::EffectiveReflex() const
{
	const int32 Minimum = Rows[FrameGeneration].Value >= 2 ? 1 : 0;
	return FMath::Max(Minimum, Rows[Reflex].Value);
}

void FFellSettings::ApplyDisplay() const
{
	const int32 Method = Rows[Upscaler].Value;
	const int32 Quality = Rows[UpscaleQuality].Value;
	// FSR saves and restores screen percentage on its enable edge. Release it before setting DLSS or native scale.
	if (bFSR && Method != FSR) { SetDisplayVar(FSRActive, 0); }
#if FELL_WITH_NVIDIA
	if (DLSSScale[1] > 0 && UDLSSLibrary::IsDLSSEnabled() != (Method == DLSS))
	{
		UDLSSLibrary::EnableDLSS(Method == DLSS);
	}
	if (bReflex)
	{
		constexpr EStreamlineReflexMode Modes[] = {
			EStreamlineReflexMode::Off, EStreamlineReflexMode::Enabled, EStreamlineReflexMode::Boost
		};
		UStreamlineLibraryReflex::SetReflexMode(Modes[EffectiveReflex()]);
	}
#endif
	const int32 AA = Rows[AntiAliasing].Value;
	SetDisplayVar(TEXT("r.AntiAliasingMethod"), Method != Native || AA == 3 ? 4 : AA);
	if (Method == FSR)
	{
		SetDisplayVar(TEXT("r.FidelityFX.FSR.QualityMode"), Quality);
		SetDisplayVar(FSRActive, 1);
	}
	else if (auto* Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))
	{
		const float Percent = Method == DLSS ? DLSSScale[Quality] : 50.f + 5.f * Rows[RenderScale].Value;
		Scale->Set(Percent, ECVF_SetByGameOverride, TEXT("Fellwater.Menu"));
	}
}

void FFellSettings::SetPlaying(bool bPlaying) const
{
	const int32 Mode = bPlaying ? Rows[FrameGeneration].Value : 0;
	if (bFSR && Mode != 1) { SetDisplayVar(Interpolation, 0); }
#if FELL_WITH_NVIDIA
	if (MaxDLSSFrames && UStreamlineLibraryDLSSG::GetDLSSGMode() != GenerationModes[Mode])
	{
		UStreamlineLibraryDLSSG::SetDLSSGMode(GenerationModes[Mode]);
	}
#endif
	if (Mode == 1 && Supports(FrameGeneration, Mode)) { SetDisplayVar(Interpolation, 1); }
}

FText FFellSettings::DisplayHint(int32 Index) const
{
	if (GIsEditor) { return LOCTEXT("Standalone", "Use standalone play for DLSS, FSR and Reflex."); }
	if (Index == Reflex && bReflex)
	{
		return Rows[FrameGeneration].Value >= 2
			? LOCTEXT("ReflexRequired", "DLSS frame generation requires Reflex.")
			: LOCTEXT("ReflexHelp", "Reflex reduces input latency. Boost keeps GPU clocks high.");
	}
	if (Index == FrameGeneration || (Index == VSync && !Enabled(VSync)))
	{
		if (!Enabled(FrameGeneration)) { return LOCTEXT("NoFG", "Frame generation is unavailable on this display path."); }
		return LOCTEXT("FGHelp", "Frame generation runs during play with VSync off.");
	}
	if (Rows[Upscaler].Value != Native || Index == Upscaler || Index == UpscaleQuality)
	{
		return LOCTEXT("UpscaleHelp", "DLSS and FSR control render scale and anti-aliasing.");
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
