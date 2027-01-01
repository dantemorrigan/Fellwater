#include "FellJourneyAudio.h"

#include "Audio.h"
#include "Components/AudioComponent.h"
#include "FellSoundscape.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"
#include "Sound/SoundAttenuation.h"

namespace FellJourneyAudio
{
	static UAudioComponent* Start(AActor& Owner, const TCHAR* Name, float Volume, bool Loop,
		const FVector* At = nullptr, float Rate = 1.f, USoundAttenuation* Attenuation = nullptr)
	{
		const FString Path = FPaths::ProjectContentDir()/TEXT("JourneyAudio")/(FString(Name)+TEXT(".wav"));
		TArray<uint8> Bytes;
		FWaveModInfo Header;
		if (!FFileHelper::LoadFileToArray(Bytes,*Path) || !Header.ReadWaveInfo(Bytes.GetData(),Bytes.Num()) ||
			*Header.pFormatTag != FWaveModInfo::WAVE_INFO_FORMAT_PCM || *Header.pBitsPerSample != 16 ||
			*Header.pChannels < 1 || *Header.pChannels > 2 || *Header.pSamplesPerSec != 48000 ||
			!*Header.pBlockAlign || !Header.SampleDataSize || Header.SampleDataSize % *Header.pBlockAlign)
		{
			UE_LOG(LogTemp,Warning,TEXT("Journey: cannot play %s"),*Path);
			return nullptr;
		}
		const int32 First = int32(Header.SampleDataStart-Bytes.GetData());
		const int32 Last = First+int32(Header.SampleDataSize);
		const float Seconds = float(Header.SampleDataSize / *Header.pBlockAlign) / *Header.pSamplesPerSec;
		const float Mix = UFellSoundscape::EffectsVolumeFor(Owner.GetWorld());
		auto* Voice = NewObject<UAudioComponent>(&Owner);
		auto* Clip = NewObject<USoundWaveProcedural>(Voice);
		Clip->SetSampleRate(*Header.pSamplesPerSec);
		Clip->NumChannels = *Header.pChannels;
		Clip->Duration = Loop ? INDEFINITELY_LOOPING_DURATION : Seconds;
		Clip->bLooping = Loop;
		if (Loop) { Clip->VirtualizationMode = EVirtualizationMode::PlayWhenSilent; }
		// This is a FIFO for the edited recording. Keep the callback free
		// of file I/O and avoid sliding a full engine take on every read.
		Clip->OnSoundWaveProceduralUnderflow.BindLambda(
			[Recording=MoveTemp(Bytes), First, Last, Loop, Cursor=First](USoundWaveProcedural* Wave, int32 Samples) mutable
			{
				int32 Needed = 2*Samples - Wave->GetAvailableAudioByteCount();
				while (Needed > 0 && Cursor < Last)
				{
					const int32 Count = FMath::Min(Last-Cursor,FMath::Max(Needed,16384));
					Wave->QueueAudio(Recording.GetData()+Cursor,Count);
					Cursor += Count;
					Needed -= Count;
					if (Loop && Cursor == Last) { Cursor = First; }
				}
			});
		Voice->SetAutoActivate(false);
		Voice->bAutoDestroy = true;
		Voice->bStopWhenOwnerDestroyed = true;
		Voice->bAllowSpatialization = At != nullptr;
		if (At)
		{
			if (Attenuation) { Voice->SetAttenuationSettings(Attenuation); }
			else
			{
				FSoundAttenuationSettings Range;
				Range.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
				Range.AttenuationShapeExtents = FVector(115.,0.,0.);
				Range.FalloffDistance = 1380.f;
				Range.dBAttenuationAtMax = -13.f;
				Voice->AdjustAttenuation(Range);
			}
			Voice->SetWorldLocation(*At);
			Voice->SetPitchMultiplier(Rate);
		}
		Voice->SetSound(Clip);
		Voice->SetVolumeMultiplier(Mix*Volume);
		Voice->RegisterComponent();
		Voice->Play();
		if (!Loop) { Voice->StopDelayed(Seconds/Rate); }
		UE_LOG(LogTemp,Display,TEXT("Journey: %s, %.3f s, %d channels, loop=%d"),Name,Seconds,Clip->NumChannels,Loop);
		return Voice;
	}

	void Play(AActor& Owner, const TCHAR* Name, float Volume)
	{
		Start(Owner,Name,Volume,false);
	}

	UAudioComponent* At(AActor& Owner, const TCHAR* Name, FVector Position, float Volume, float Rate, USoundAttenuation* Attenuation)
	{
		return Start(Owner,Name,Volume,false,&Position,Rate,Attenuation);
	}

	void Steps(AActor& Owner, FVector At, float Amount, int32 Foot)
	{
		// Keep the sound at the plant point as the next support swings.
		const bool Front = Foot < 2;
		const float Weight = FMath::Lerp(.39f,1.f,FMath::Clamp(Amount,0.f,1.f));
		const float Pitch = (Front ? .76f : .93f) + .034f*FMath::Sin(float(At.X)*.093f);
		// One voice per limb, one passing branch and one twig. Cap the
		// tails even when several contact markers land in a long frame.
		static TWeakObjectPtr<UAudioComponent> Last[6];
		auto Contact = [&](int32 Slot, const TCHAR* Name, float Gain, float Rate)
		{
			if (Last[Slot].IsValid() && Last[Slot]->GetOwner()==&Owner)
			{
				Last[Slot]->FadeOut(.036f,0.f);
			}
			Last[Slot] = Start(Owner,Name,Gain,false,&At,Rate);
		};
		Contact(Foot,TEXT("Tread"),Weight*(Front ? .87f : .51f),Pitch);
		if (Foot == 1 && Amount < .86f)
		{
			Contact(4,TEXT("Brush"),.61f+.34f*Weight,.81f+.23f*Amount);
		}
		if (Foot == 0 && Amount < .57f)
		{
			Contact(5,TEXT("Twig"),.51f*Weight,.69f+.32f*Amount);
		}
	}

	UAudioComponent* StartEngine(AActor& Owner)
	{
		return Start(Owner,TEXT("Engine"),.47f,true);
	}
}
