#include "FellDialogue.h"

#include "Algo/BinarySearch.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "FellSoundscape.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Actor.h"
#include "Misc/PackageName.h"
#include "Sound/SoundWave.h"

#include "GameFramework/Pawn.h"

#if !UE_BUILD_SHIPPING
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#endif

namespace
{
	TArray<FFellSubtitle> DialogueCues(const FFellLine& Line, const USoundWave& Wave)
	{
		TArray<FFellSubtitle> Cues = Line.Cues;
		if (Cues.IsEmpty())
		{
			for (const FSubtitleCue& Cue : Wave.Subtitles)
			{
				Cues.Add({Cue.Time, 0.f, Cue.Text});
			}
		}

		const float Duration = Wave.GetDuration();
		Cues.RemoveAll([Duration](const FFellSubtitle& Cue)
		{
			return !FMath::IsFinite(Cue.Start) || Cue.Start < 0.f || Cue.Start >= Duration ||
				!FMath::IsFinite(Cue.End) || (Cue.End != 0.f && Cue.End <= Cue.Start);
		});
		Cues.StableSort([](const FFellSubtitle& A, const FFellSubtitle& B) { return A.Start < B.Start; });
		// Keep empty markers until this pass so authors can mark silence in a Sound Wave.
		float Next = Duration;
		for (int32 I = Cues.Num() - 1; I >= 0; --I)
		{
			FFellSubtitle& Cue = Cues[I];
			Cue.End = Cue.End > 0.f ? FMath::Min(Cue.End, Next) : Next;
			Next = Cue.Start;
		}
		Cues.RemoveAll([](const FFellSubtitle& Cue) { return Cue.Text.IsEmptyOrWhitespace() || Cue.Start >= Cue.End; });
		return Cues;
	}
}

bool UFellDialogue::Play(AActor& Actor, const FFellLine& Line, USoundWave* Recording)
{
	if (Actor.GetWorld() != GetWorld() || Line.Id.IsNone()) { return false; }
	if (!Recording)
	{
		const FString Id = Line.Id.ToString();
		const FString Package = TEXT("/Game/Dale/Audio/Dialogue/") + Id;
		if (FPackageName::DoesPackageExist(Package))
		{
			Recording = LoadObject<USoundWave>(nullptr, *(Package + TEXT(".") + Id));
		}
	}
	if (!IsValid(Recording) || Recording->IsLooping() || Recording->GetDuration() <= 0.f)
	{
		UE_LOG(LogTemp, Warning, TEXT("Dialogue: expected a one-shot Sound Wave for %s"), *Line.Id.ToString());
		return false;
	}

	auto* Voice = NewObject<UAudioComponent>(&Actor);
	Voice->SetAutoActivate(false);
	Voice->bAutoDestroy = true;
	Voice->bStopWhenOwnerDestroyed = true;
	Voice->bAllowSpatialization = false;
	Voice->bIsUISound = false;
	Voice->bSuppressSubtitles = true;
	Voice->SetSound(Recording);
	const auto* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const auto* Mix = Player ? Player->FindComponentByClass<UFellSoundscape>() : nullptr;
	Voice->SetVolumeMultiplier(Mix ? Mix->VoiceVolume() : 1.f);
	Voice->RegisterComponent();
	Voice->OnAudioPlaybackPercentNative.AddUObject(this, &UFellDialogue::Progress);
	// Stopped also covers a rejected start, for which OnAudioFinished never fires.
	Voice->OnAudioPlayStateChangedNative.AddWeakLambda(this,
		[this](const UAudioComponent* Source, EAudioComponentPlayState State)
		{
			if (State != EAudioComponentPlayState::Stopped) { return; }
			Playing.RemoveAll([Source](const FPlayback& Track)
			{
				return !Track.Voice.IsValid() || Track.Voice.Get() == Source;
			});
		});

	Skip(Actor);
	Playing.Add({Voice, Line.Id, Line.Speaker, DialogueCues(Line, *Recording)});
	Voice->Play();
	if (Voice->IsPlaying())
	{
		UE_LOG(LogTemp, Display, TEXT("Dialogue: playing %s (%.3f s)"), *Line.Id.ToString(), Recording->GetDuration());
		return true;
	}
	Skip(Actor);
	if (IsValid(Voice)) { Voice->DestroyComponent(); }
	return false;
}

void UFellDialogue::Progress(const UAudioComponent* Source, const USoundWave* Wave, float Fraction)
{
	for (FPlayback& Track : Playing)
	{
		if (Track.Voice.Get() == Source)
		{
			Track.Position = Fraction * Wave->GetDuration();
			break;
		}
	}
}

void UFellDialogue::Skip(AActor& Actor)
{
	for (int32 I = Playing.Num() - 1; I >= 0; --I)
	{
		UAudioComponent* Voice = Playing[I].Voice.Get();
		if (!Voice) { Playing.RemoveAt(I); continue; }
		if (Voice->GetOwner() == &Actor)
		{
			Playing.RemoveAt(I);
			Voice->Stop();
			return;
		}
	}
}

void UFellDialogue::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Only these maps have a music bed. The car radio is a separate story event.
	const FString Map = UGameplayStatics::GetCurrentLevelName(&InWorld, true);
	if (Map == TEXT("Fellwater")) { LocationMusic = EFellScore::Field; }
	else if (Map == TEXT("Moonfall")) { LocationMusic = EFellScore::House; }
	else if (Map == TEXT("Hearth")) { LocationMusic = EFellScore::Village; }
}

void UFellDialogue::OnWorldEndPlay(UWorld& InWorld)
{
#if !UE_BUILD_SHIPPING
	MixReview.Stop(InWorld);
#endif
	Score.Stop();
	// Stop can synchronously report a state change.
	TArray<FPlayback> Retiring = MoveTemp(Playing);
	for (const FPlayback& Track : Retiring)
	{
		if (UAudioComponent* Voice = Track.Voice.Get()) { Voice->Stop(); }
	}
	Super::OnWorldEndPlay(InWorld);
}

void UFellDialogue::DrawSubtitles(UCanvas& Canvas, float PromptHeight)
{
	// A second actor can speak over the first. Only yield the screen during
	// an actual cue, then return to the first recording at its current position.
	for (int32 I = Playing.Num() - 1; I >= 0; --I)
	{
		const FPlayback& Track = Playing[I];
		if (!Track.Voice.IsValid() || !Track.Voice->IsPlaying()) { continue; }
		const int32 Index = Algo::UpperBoundBy(Track.Cues, Track.Position, &FFellSubtitle::Start) - 1;
		if (Index >= 0 && Track.Position < Track.Cues[Index].End)
		{
			DrawCue(Canvas, Track.Speaker, Track.Cues[Index], Track.Position, PromptHeight);
#if !UE_BUILD_SHIPPING
			// During startup a mixer voice can briefly report the end of a clip.
			// Only capture a frame after a real caption has been painted.
			MixReview.Cue(Track.Id, Track.Position);
#endif
			return;
		}
	}
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs ReviewDialogue(
	TEXT("Fell.Dialogue"), TEXT("Play a dialogue ID, 'demo' for birdsong, or 'stop' to skip."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World || !World->IsGameWorld() || Args.Num() != 1) { return; }
		auto* Player = World->GetFirstPlayerController();
		APawn* Actor = Player ? Player->GetPawn().Get() : nullptr;
		auto* Dialogue = World->GetSubsystem<UFellDialogue>();
		if (!Actor || !Dialogue) { return; }
		if (Args[0] == TEXT("stop")) { Dialogue->Skip(*Actor); return; }
		if (Args[0] == TEXT("demo"))
		{
			auto* Bird = LoadObject<USoundWave>(nullptr, TEXT("/Game/Dale/Audio/Bird2.Bird2"));
			if (Bird)
			{
				Dialogue->Play(*Actor, {TEXT("Bird2"), NSLOCTEXT("FellDialogue", "Demo", "Demo"),
					{{0.f, 0.f, NSLOCTEXT("FellDialogue", "Bird", "[Birdsong]")}}}, Bird);
			}
			return;
		}
		Dialogue->Play(*Actor, FellHeroLine(FName(*Args[0])));
	}));
#endif
