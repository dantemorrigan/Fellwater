#include "FellSoundscape.h"
#include "FellSwordReview.h"
#include "Misc/CommandLine.h"

bool FFellSwordReview::RecordMix()
{
	static const bool Enabled = !UE_BUILD_SHIPPING && FParse::Param(FCommandLine::Get(), TEXT("SwordMixReview"));
	return Enabled;
}

#if !UE_BUILD_SHIPPING

#include "Audio.h"
#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "FellMenuReview.h"
#include "Fellwater.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/PlatformMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	bool SaveGameMix(FAudioDevice& Device, const TCHAR* Filename)
	{
		float Channels = 0, Rate = 0;
		const auto& Mix = Device.StopRecording(nullptr, Channels, Rate);
		if (Channels < 1 || Rate <= 0 || Mix.IsEmpty()) { return false; }
		TArray<int16> PCM;
		PCM.Reserve(Mix.Num());
		float Peak = 0;
		for (float Sample : Mix)
		{
			Peak = FMath::Max(Peak, FMath::Abs(Sample));
			PCM.Add(int16(FMath::RoundToInt(FMath::Clamp(Sample, -1.f, 1.f) * 32767.f)));
		}
		TArray<uint8> Wav;
		SerializeWaveFile(Wav, reinterpret_cast<const uint8*>(PCM.GetData()), PCM.Num() * sizeof(int16), int32(Channels), int32(Rate));
		UE_LOG(LogTemp, Display, TEXT("Fell mix: %.2fs, %.0f channels at %.0f Hz, peak=%.4f"),
			Mix.Num() / (Channels * Rate), Channels, Rate, Peak);
		return FFileHelper::SaveArrayToFile(Wav, *(FPaths::ProjectSavedDir() / TEXT("Profiling") / Filename)) && Peak > 0 && Peak < 1;
	}
}

// Use real gait, collision and listener updates. Capture the UE master bus only.
bool UFellSoundscape::ReviewWalk(FVector2D& Input, bool& bRun, bool& bJump)
{
	if (!bReview) { return false; }
	struct FLeg
	{
		const TCHAR* Name;
		double Duration;
		FVector2D Direction;
		const TCHAR* View = nullptr;
		bool bSprint = false;
		bool bJumpOnce = false;
	};
	static const FLeg Valley[] = {
		{TEXT("Warm up"), 3, {0,0}},
		{TEXT("Pasture"), 3, {0,0}},
		{TEXT("Approach"), 4, {.795,.605}},
		{TEXT("Bank"), 1.4, {0,0}, TEXT("Brook")},
		{TEXT("Shingle"), .72, {.777,-.629}},
		{TEXT("Wade"), 2.75, {.629,.777}},
		{TEXT("Water tail"), 1.75, {0,0}},
		{TEXT("Ridge"), 1.2, {0,0}, TEXT("Ridge")},
		{TEXT("Run"), 3.65, {.956,.292}, nullptr, true},
		{TEXT("Leap"), 1.6, {.956,.292}, nullptr, true, true},
		{TEXT("Recovery"), 2.8, {0,0}},
		{TEXT("High wind"), 3.5, {0,0}, TEXT("Summit")},
		{TEXT("Under trees"), 5, {0,0}, TEXT("Glade")}
	};
	static const FLeg Footsteps[] = {
		{TEXT("Warm up"), 3, {0,0}},
		{TEXT("Menu"), .9, {0,0}},
		// Place the right boot on the leaf drift and the left on the loam by the wall.
		{TEXT("Light steps"), 1.77, {.50,.04}},
		{TEXT("Loam"), 2.56, {.36,-.11}},
		{TEXT("Walk"), 2.85, {.99,.12}},
		{TEXT("Stone wall"), 1.55, {1,0}, TEXT("Wall")},
		{TEXT("Bank"), .65, {0,0}, TEXT("Brook")},
		{TEXT("Shingle"), .72, {.777,-.629}},
		{TEXT("Wade"), 2.75, {.629,.777}},
		{TEXT("Ridge"), .65, {0,0}, TEXT("Ridge")},
		{TEXT("Run"), 3.65, {.956,.292}, nullptr, true},
		{TEXT("Leap"), 1.6, {.956,.292}, nullptr, true, true},
		{TEXT("Recovery"), 2., {0,0}}
	};
	static const bool bSteps = FParse::Param(FCommandLine::Get(), TEXT("FootstepMix"));
	const TConstArrayView<FLeg> Route = bSteps ? MakeArrayView(Footsteps) : MakeArrayView(Valley);
	FAudioDevice* Device = GetWorld()->GetAudioDeviceRaw();
	AFellwaterWalker* Walker = CastChecked<AFellwaterWalker>(GetOwner());
	const double Now = GetWorld()->GetTimeSeconds();
	if (Segment < 0 || Now - SegmentStart >= Route[Segment].Duration)
	{
		if (Segment >= 1)
		{
			const auto Distance = [&](ELayer Layer)
			{
				return Beds[Layer] ? FVector::Distance(Walker->GetActorLocation(), Beds[Layer]->GetComponentLocation()) / 100.0 : -1.0;
			};
			UE_LOG(LogTemp, Display, TEXT("Fell beds: stream=%.1fm riffle=%.1fm tree=%.1fm grasshoppers=%.1fm wind=%.2f"),
				Distance(Stream), Distance(Riffle), Distance(Canopy), Distance(Insects), Beds[Wind] ? Beds[Wind]->VolumeMultiplier : 0.f);
		}
		SegmentStart = Now;
		++Segment;
		if (Segment >= Route.Num())
		{
			bReview = false;
			const bool bSaved = Device && SaveGameMix(*Device, bSteps ? TEXT("FootstepMix.wav") : TEXT("FellMix.wav"));
			UE_LOG(LogTemp, Display, TEXT("Fell audio review complete: saved clean mix=%d"), int32(bSaved));
			FPlatformMisc::RequestExit(false);
			return true;
		}
		if (Segment == 1 && Device)
		{
			Device->StartRecording(nullptr, 35.f);
			if (bSteps) { StartMenuReview(*Walker, false); }
		}
		const FLeg& Leg = Route[Segment];
		if (Leg.View) { Walker->GoToView(Leg.View); }
		if (bSteps && Leg.View && FName(Leg.View) == TEXT("Wall"))
		{
			// Drop onto the top of the dry stone wall, then walk along it.
			Walker->AddActorWorldOffset(FVector(0,-156,165), false, nullptr, ETeleportType::TeleportPhysics);
			Walker->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		}
		if (bSteps && Leg.bSprint && !Leg.bJumpOnce)
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(
				FPaths::ProjectSavedDir() / TEXT("Screenshots/FootstepRidge.png")), true, false, false, FIntRect(), true);
		}
		if (Leg.bJumpOnce) { bJump = true; }
		if (!bSteps && (Segment == 1 || Segment == Route.Num() - 1)) { BirdTime = 1.0f; }
		UE_LOG(LogTemp, Display, TEXT("Fell review: %s at %s"), Leg.Name, *Walker->GetActorLocation().ToString());
	}
	else if (Route[Segment].bJumpOnce) { Walker->StopJumping(); }
	Input = Route[Segment].Direction;
	bRun = Route[Segment].bSprint;
	return true;
}

#endif

void FFellSwordReview::BeginMix(UWorld* World)
{
#if !UE_BUILD_SHIPPING
	if (FAudioDevice* Device = World->GetAudioDeviceRaw()) { Device->StartRecording(nullptr, 48.f); }
#endif
}

void FFellSwordReview::EndMix(UWorld* World)
{
#if !UE_BUILD_SHIPPING
	FAudioDevice* Device = World->GetAudioDeviceRaw();
	const bool bSaved = Device && SaveGameMix(*Device, TEXT("SwordMix.wav"));
	UE_LOG(LogTemp, Display, TEXT("SwordMixReview saved clean mix=%d"), int32(bSaved));
#endif
}
