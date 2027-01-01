#pragma once

#include "CoreMinimal.h"
#include "CanvasTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "FellScore.h"
#include "FellMixReview.h"
#include "FellDialogue.generated.h"

class AActor;
class AFellwaterWalker;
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

FFellLine FellHeroLine(FName Id);

UCLASS()
class FELLWATER_API UFellDialogue : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// One voice per actor. A preloaded recording can be shared by multiple lines.
	bool Play(AActor& Actor, const FFellLine& Line, USoundWave* Recording = nullptr);
	void Skip(AActor& Actor);
	void Update(AFellwaterWalker& Knight, float DeltaSeconds);
	void Damage(AFellwaterWalker& Knight);
	bool IsSpeaking() const { return !Playing.IsEmpty(); }
	float PlaybackPosition() const { return Playing.IsEmpty() ? -1.f : Playing.Last().Position; }
	void DrawSubtitles(UCanvas& Canvas, float PromptHeight);
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void OnWorldEndPlay(UWorld& InWorld) override;

#if !UE_BUILD_SHIPPING
	float ReviewPosition() const { return PlaybackPosition(); }
#endif

private:
	struct FPlayback
	{
		TWeakObjectPtr<UAudioComponent> Voice;
		FName Id;
		FText Speaker;
		TArray<FFellSubtitle> Cues;
		float Position = -1.f;
	};
	TArray<FPlayback> Playing;
	FFellScore Score;
	EFellScore LocationMusic = EFellScore::Silent;
#if !UE_BUILD_SHIPPING
	FFellMixReview MixReview;
#endif
	TSet<FName> Spoken;
	float Silence = 0.f;
	float LookingDown = 0.f;
	float NextHurt = 0.f;
	bool bSecondHurt = false;
	bool bSawFire = false;
	void SayOnce(AFellwaterWalker& Knight, FName Id);
	void StoryAudio(AFellwaterWalker& Knight, float Dt, EFellScore& Scene, bool& bDanger);
	void Progress(const UAudioComponent* Source, const USoundWave* Wave, float Fraction);
	void DrawCue(UCanvas& Canvas, const FText& Speaker, const FFellSubtitle& Cue, float Position, float PromptHeight);

	UPROPERTY(Transient) TObjectPtr<UFont> SpeechFont;
	UPROPERTY(Transient) TObjectPtr<UFont> NameFont;
	FIntPoint ViewSize = FIntPoint::ZeroValue;
	FString LastText, LastSpeaker, Prefix;
	float PrefixWidth = 0.f;
	TArray<FWrappedStringElement> Rows;
};
