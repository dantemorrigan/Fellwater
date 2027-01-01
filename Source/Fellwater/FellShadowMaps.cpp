#include "FellSettings.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Light.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FellLevel.h"
#include "RenderUtils.h"
#include "RHI.h"

bool FFellSettings::SupportsVirtualShadows()
{
	// The non-Nanite check includes VSM shader support. Both paths must
	// be cooked so switching back keeps conventional casters visible.
	const EShaderPlatform Platform = GMaxRHIShaderPlatform;
	return DoesPlatformSupportClassicShadowMaps(Platform)
		&& DoesPlatformSupportNonNaniteVirtualShadowMaps(Platform)
		&& DoesRuntimeSupportNanite(Platform, true, true);
}

void FFellSettings::ApplyShadows() const
{
	const int32 Shadow = Rows[Shadows].Value;
	constexpr int32 ShadowFilter[] = { 3, 4, 4, 5, 0 };
	ApplyCVar(TEXT("r.ShadowQuality"), ShadowFilter[Shadow]);

	const bool bRayShadows = Enabled(RayShadows) && Rows[RayShadows].Value;
	const bool bVirtual = Enabled(ShadowMethod) && Rows[ShadowMethod].Value;
	// Switching methods recreates the scene's cached shadow draw commands.
	// Disable the outgoing method first and leave the saved choice intact.
	if (!bRayShadows) { ApplyCVar(TEXT("r.RayTracing.Shadows"), 0); }
	ApplyCVar(TEXT("r.Shadow.Virtual.Enable"), bVirtual);
	if (bRayShadows) { ApplyCVar(TEXT("r.RayTracing.Shadows"), 1); }

	// Conventional cascades redraw the whole tree line, even behind the
	// camera. Budget their reach independently from visible foliage.
	constexpr int32 Cascades[] = { 1, 2, 2, 3, 0 };
	constexpr int32 CascadeResolution[] = { 768, 1024, 1280, 1536, 512 };
	constexpr float Range[] = { .36f, .50f, .70f, .90f, 0.f };
	ApplyCVar(TEXT("r.Shadow.CSM.MaxCascades"), Cascades[Shadow]);
	ApplyCVar(TEXT("r.Shadow.MaxCSMResolution"), CascadeResolution[Shadow]);
	ApplyCVar(TEXT("r.Shadow.CSMCaching"), Shadow != Rows[Shadows].Max
		&& !bRayShadows && !UseVirtualShadowMaps(GMaxRHIShaderPlatform));
	ApplyFloat(TEXT("r.Shadow.DistanceScale"), Range[Shadow]);
}

void FFellSettings::ApplyLightSources(UWorld& World) const
{
	// The forest sun has a short 84 m shadow range. A 30 m cutoff leaves
	// the far bank of the first bend lit through the canopy on Low.
	if (FellLevel::IsBlackwater(&World) && Rows[Shadows].Value == 0 &&
		!(bRayCapable && Rows[RayShadows].Value) && !UseVirtualShadowMaps(GMaxRHIShaderPlatform))
	{
		ApplyFloat(TEXT("r.Shadow.DistanceScale"), .50f);
		ApplyCVar(TEXT("r.Shadow.CSM.MaxCascades"), 2);
	}

	// Preserve authored interior lighting, including the catacombs under Hearth.
	if (FellLevel::IsGreatHall(&World) || FellLevel::IsHearth(&World)) { return; }

	// Only placed light actors. Torches, car lights and spell effects
	// attached to gameplay actors already have their own emitter sizes.
	for (TActorIterator<ALight> It(&World); It; ++It)
	{
		auto* Light = It->GetLightComponent();
		if (!Light || It->IsHidden() || !Light->IsVisible() || !Light->IsMovable()
			|| !Light->CastShadows || !Light->CastDynamicShadows) { continue; }

		if (auto* Sun = Cast<UDirectionalLightComponent>(Light))
		{
			Sun->SetLightSourceAngle(FMath::Clamp(Sun->LightSourceAngle, .5357f, 1.f));
		}
		else if (auto* Local = Cast<UPointLightComponent>(Light))
		{
			// Spot lights also derive from UPointLightComponent. Radii are in cm.
			Local->SetSourceRadius(FMath::Clamp(Local->SourceRadius, 1.f, 14.f));
		}
		else { continue; }

		if (Light->GetCastRaytracedShadow() == ECastRayTracedShadow::Enabled)
		{
			Light->SetCastRaytracedShadows(ECastRayTracedShadow::UseProjectSetting);
		}
	}
}
