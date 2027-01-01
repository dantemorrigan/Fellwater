#include "FellSettings.h"
#include "Engine/Scene.h"

void FFellSettings::ApplyOpticsQuality() const
{
	ApplyCVar(TEXT("r.BloomQuality"), Rows[Bloom].Value ? 4 : 0);
	ApplyCVar(TEXT("r.MotionBlurQuality"), Rows[MotionBlur].Value ? 3 : 0);
	ApplyCVar(TEXT("r.DepthOfFieldQuality"), Rows[CinematicDOF].Value ? 2 : 0);
	if (Rows[CinematicDOF].Value)
	{
		// Keep first-person hands and weapons sharp even next to the camera.
		ApplyFloat(TEXT("r.DOF.Kernel.MaxForegroundRadius"), 0.f);
	}

	// Low and Medium suppress grain and colour fringing during final view setup.
	const bool bHigh = Rows[PostProcess].Value >= 2;
	ApplyCVar(TEXT("r.Tonemapper.Quality"), bHigh ? 5 : (Rows[Grain].Value ? 4 : 2));
	ApplyCVar(TEXT("r.SceneColorFringeQuality"), bHigh || Rows[Aberration].Value ? 1 : 0);
}

void FFellSettings::ApplyCamera(FPostProcessSettings& Glass) const
{
	Glass.bOverride_BloomMethod = Glass.bOverride_BloomIntensity = true;
	Glass.BloomMethod = Rows[BloomMethod].Value ? BM_FFT : BM_SOG;
	Glass.BloomIntensity = Rows[Bloom].Value / 100.f;

	Glass.bOverride_FilmGrainIntensity = true;
	Glass.FilmGrainIntensity = Rows[Grain].Value / 100.f;
	Glass.bOverride_SceneFringeIntensity = Glass.bOverride_ChromaticAberrationStartOffset = true;
	// The desktop tonemapper skips the entire pass at or below 0.01.
	const int32 Fringe = Rows[Aberration].Value;
	Glass.SceneFringeIntensity = Fringe == 1 ? .0101f : Fringe / 100.f;
	Glass.ChromaticAberrationStartOffset = .55f;

	const int32 Shutter = Rows[MotionBlur].Value;
	Glass.bOverride_MotionBlurAmount = Glass.bOverride_MotionBlurMax = true;
	Glass.MotionBlurAmount = Shutter ? .15f + .05f * Shutter : 0.f;
	Glass.MotionBlurMax = Shutter ? 1.f : 0.f; // Percent of screen width.

	Glass.bOverride_DepthOfFieldEnabled = true;
	Glass.DepthOfFieldEnabled = Rows[CinematicDOF].Value != 0;
	if (Glass.DepthOfFieldEnabled)
	{
		// Stop down the lens and use distance-based blur, half strength at 100 m.
		Glass.bOverride_DepthOfFieldFocalDistance = Glass.bOverride_DepthOfFieldFstop = true;
		Glass.DepthOfFieldFocalDistance = 1000.f;
		Glass.DepthOfFieldFstop = 16.f;
		Glass.bOverride_DepthOfFieldDepthBlurAmount = Glass.bOverride_DepthOfFieldDepthBlurRadius = true;
		Glass.DepthOfFieldDepthBlurAmount = .1f;
		Glass.DepthOfFieldDepthBlurRadius = 2.f;
	}
}
