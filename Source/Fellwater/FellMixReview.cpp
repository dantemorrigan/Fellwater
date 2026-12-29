#include "FellMixReview.h"

#if !UE_BUILD_SHIPPING
#include "Audio.h"
#include "AudioDevice.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	constexpr float JourneyMixSeconds = 75.f;
}

void FFellMixReview::Tick(UWorld& World, float DeltaSeconds)
{
	static const bool bEnabled = FParse::Param(FCommandLine::Get(), TEXT("JourneyMix"));
	if (!bEnabled || World.WorldType != EWorldType::Game || DeltaSeconds <= 0.f) { return; }

	// The master bus follows the device clock even when game time slows down.
	const double Now = World.GetRealTimeSeconds();
	if (StartedAt < 0.)
	{
		StartedAt = Now;
		if (FAudioDevice* Device = World.GetAudioDeviceRaw())
		{
			Device->StartRecording(nullptr, JourneyMixSeconds);
			bRecording = true;
			UE_LOG(LogTemp, Display, TEXT("JourneyMix: recording %s"), *World.GetMapName());
		}
	}
	else if (bRecording && Now - StartedAt >= JourneyMixSeconds) { Stop(World); }

	// JourneyReview requests its frames during the story tick. Let it go first.
	if (!PendingShot.IsNone() && !FScreenshotRequest::IsScreenshotRequested())
	{
		const FString File = TEXT("Voice") + FPaths::MakeValidFileName(PendingShot.ToString()) + TEXT(".png");
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots") / File);
		FScreenshotRequest::RequestScreenshot(Path, false, false, false, FIntRect(), true);
		Captured.Add(PendingShot);
		PendingShot = NAME_None;
	}
}

void FFellMixReview::Cue(FName Id, float Position)
{
	if (StartedAt >= 0. && Position >= .65f && PendingShot.IsNone() && !Captured.Contains(Id))
	{
		PendingShot = Id;
	}
}

void FFellMixReview::Stop(UWorld& World)
{
	if (!bRecording) { return; }
	bRecording = false;
	FAudioDevice* Device = World.GetAudioDeviceRaw();
	if (!Device) { return; }

	float Channels = 0.f, Rate = 0.f;
	const auto& Mix = Device->StopRecording(nullptr, Channels, Rate);
	if (Channels < 1.f || Rate <= 0.f || Mix.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("JourneyMix: no samples for %s"), *World.GetMapName());
		return;
	}
	const int32 Count = FMath::Min(Mix.Num(), int32(JourneyMixSeconds * Rate * Channels));
	TArray<int16> PCM;
	PCM.SetNumUninitialized(Count);
	float Peak = 0.f;
	for (int32 I = 0; I < Count; ++I)
	{
		Peak = FMath::Max(Peak, FMath::Abs(Mix[I]));
		PCM[I] = int16(FMath::RoundToInt(FMath::Clamp(Mix[I], -1.f, 1.f) * 32767.f));
	}
	TArray<uint8> Wav;
	SerializeWaveFile(Wav, reinterpret_cast<const uint8*>(PCM.GetData()), Count * sizeof(int16), int32(Channels), int32(Rate));

	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Profiling");
	IFileManager::Get().MakeDirectory(*Folder, true);
	const FString Base = Folder / (TEXT("JourneyMix_") + FPaths::MakeValidFileName(World.GetMapName()));
	FString File = Base + TEXT(".wav");
	for (int32 Visit = 2; FPaths::FileExists(File); ++Visit)
	{
		File = FString::Printf(TEXT("%s_%d.wav"), *Base, Visit);
	}
	if (FFileHelper::SaveArrayToFile(Wav, *File))
	{
		UE_LOG(LogTemp, Display, TEXT("JourneyMix: %s, %.2f s, peak %.4f"), *File, Count / (Channels * Rate), Peak);
	}
	else { UE_LOG(LogTemp, Warning, TEXT("JourneyMix: could not write %s"), *File); }
}
#endif
