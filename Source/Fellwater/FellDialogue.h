#pragma once

#include "CoreMinimal.h"
#include "CanvasTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "FellDialogue.generated.h"

class AActor;
class UAudioComponent;
class UCanvas;
class UFont;
class USoundWave;

struct FFellSubtitle
{
	float Start = 0.f;
	float End = 0.f; // Zero means the next cue or the end of the recording.
	FText Text;
};

struct FFellLine
{
	FName Id;
	FText Speaker;
	TArray<FFellSubtitle> Cues; // If empty, read the Sound Wave's own subtitles.
};

UCLASS()
class FELLWATER_API UFellDialogue : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// One voice per actor. A preloaded recording can be shared by multiple lines.
	bool Play(AActor& Actor, const FFellLine& Line, USoundWave* Recording = nullptr);
	void Skip(AActor& Actor);
	void DrawSubtitles(UCanvas& Canvas, bool bStoryPrompt);
	virtual void OnWorldEndPlay(UWorld& InWorld) override;

#if !UE_BUILD_SHIPPING
	float ReviewPosition() const { return Playing.IsEmpty() ? -1.f : Playing.Last().Position; }
#endif

private:
	struct FPlayback
	{
		TWeakObjectPtr<UAudioComponent> Voice;
		FText Speaker;
		TArray<FFellSubtitle> Cues;
		float Position = -1.f;
	};
	TArray<FPlayback> Playing;
	void Progress(const UAudioComponent* Source, const USoundWave* Wave, float Fraction);
	void DrawCue(UCanvas& Canvas, const FText& Speaker, const FFellSubtitle& Cue, float Position, bool bStoryPrompt);

	UPROPERTY(Transient) TObjectPtr<UFont> SpeechFont;
	UPROPERTY(Transient) TObjectPtr<UFont> NameFont;
	FIntPoint ViewSize = FIntPoint::ZeroValue;
	FString LastText, LastSpeaker, Prefix;
	float PrefixWidth = 0.f;
	TArray<FWrappedStringElement> Rows;
};
