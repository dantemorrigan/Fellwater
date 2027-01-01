#include "FellCalibration.h"

#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GlobalShader.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "PostProcess/PostProcessMaterialInputs.h"
#include "SceneViewExtension.h"
#include "ScreenPass.h"
#include "ShaderParameterStruct.h"
#include "UnrealClient.h"
#include <atomic>

IMPLEMENT_MODULE(FDefaultModuleImpl, FellCalibration)

class FFellCalibrationPS : public FGlobalShader
{
public:
	DECLARE_GLOBAL_SHADER(FFellCalibrationPS);
	SHADER_USE_PARAMETER_STRUCT(FFellCalibrationPS, FGlobalShader);

	BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
		SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SourceColor)
		SHADER_PARAMETER_SAMPLER(SamplerState, SourceSampler)
		SHADER_PARAMETER(FVector3f, Calibration)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
};

IMPLEMENT_GLOBAL_SHADER(FFellCalibrationPS, "/Project/Private/FellCalibration.usf", "CalibratePS", SF_Pixel);

namespace FellCalibration
{
	static bool UsesSRGB(const FRenderTarget* Target)
	{
		static const auto* FixedGamma = IConsoleManager::Get().FindTConsoleVariableDataFloat(TEXT("r.TonemapperGamma"));
		return Target && !Target->GetSceneHDREnabled() && Target->GetDisplayOutputFormat() == EDisplayOutputFormat::SDR_sRGB
			&& FixedGamma && FixedGamma->GetValueOnAnyThread() <= 0.f;
	}

	bool SupportsSDR()
	{
		return GEngine && GEngine->GameViewport && UsesSRGB(GEngine->GameViewport->Viewport);
	}

	static FScreenPassTexture Render(FRDGBuilder& Graph, const FSceneView& View,
		const FPostProcessMaterialInputs& Inputs, FVector3f Curve)
	{
		const FScreenPassTexture Source = FScreenPassTexture::CopyFromSlice(Graph, Inputs.GetInput(EPostProcessMaterialInput::SceneColor));
		FScreenPassRenderTarget Output = Inputs.OverrideOutput;
		if (!Output.IsValid())
		{
			Output = FScreenPassRenderTarget::CreateFromInput(Graph, Source, View.GetOverwriteLoadAction(), TEXT("FellCalibration"));
		}

		auto* Params = Graph.AllocParameters<FFellCalibrationPS::FParameters>();
		Params->SourceColor = Source.Texture;
		Params->SourceSampler = TStaticSamplerState<SF_Point>::GetRHI();
		Params->Calibration = Curve;
		Params->RenderTargets[0] = Output.GetRenderTargetBinding();

		auto* Shaders = GetGlobalShaderMap(View.GetShaderPlatform());
		TShaderMapRef<FScreenPassVS> VertexShader(Shaders);
		TShaderMapRef<FFellCalibrationPS> PixelShader(Shaders);
		AddDrawScreenPass(Graph, RDG_EVENT_NAME("FellCalibration"), View,
			FScreenPassTextureViewport(Output), FScreenPassTextureViewport(Source),
			FScreenPassPipelineState(VertexShader, PixelShader), Params,
			[PixelShader, Params](FRHICommandList& Commands)
			{
				SetShaderParameters(Commands, PixelShader, PixelShader.GetPixelShader(), *Params);
#if !UE_BUILD_SHIPPING
				static const bool bReview = FParse::Param(FCommandLine::Get(), TEXT("CalibrationReview"));
				static std::atomic<bool> Logged{false};
				if (bReview && !Logged.exchange(true))
				{
					const FVector3f Values = Params->Calibration;
					UE_LOG(LogTemp, Display, TEXT("FellCalibration SDR draw Black=%.0f White=%.0f Gamma=%.0f"), Values.X, Values.Y, Values.Z);
				}
#endif
			});
		return Output;
	}

	class FCalibrationView final : public FWorldSceneViewExtension
	{
	public:
		FCalibrationView(const FAutoRegister& AutoRegister, UWorld* InWorld, FVector3f InCurve)
			: FWorldSceneViewExtension(AutoRegister, InWorld), Curve(InCurve) {}

		bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override
		{
			if (!Context.Viewport || !FWorldSceneViewExtension::IsActiveThisFrame_Internal(Context)) { return false; }
			const auto* Client = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
			return Client && Client->Viewport == Context.Viewport;
		}

		void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View,
			FPostProcessingPassDelegateArray& Callbacks, bool bIsPassEnabled) override
		{
			if (Pass == EPostProcessingPass::Tonemap && bIsPassEnabled && View.bIsGameView &&
				!View.bIsSceneCapture && !View.bIsReflectionCapture && !View.bIsPlanarReflection &&
				UsesSRGB(View.Family->RenderTarget))
			{
				Callbacks.Add(FPostProcessingPassDelegate::CreateStatic(&Render, Curve));
			}
		}

	private:
		const FVector3f Curve;
	};

	TSharedPtr<ISceneViewExtension> Create(UWorld& World, int32 Black, int32 White, int32 Gamma)
	{
		if (Black == 0 && White == 0 && Gamma == 220) { return nullptr; }
		const auto* Client = World.GetGameViewport();
		if (!Client || !UsesSRGB(Client->Viewport)) { return nullptr; }
		const FVector3f Curve(FMath::Clamp(Black, -10, 10), FMath::Clamp(White, -10, 10), FMath::Clamp(Gamma, 180, 260));
		return FSceneViewExtensions::NewExtension<FCalibrationView>(&World, Curve);
	}
}
