#include "FellDialogue.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "FellEpilogue.h"
#include "FellFire.h"
#include "FellForest.h"
#include "FellSedan.h"
#include "FellSoundscape.h"
#include "FellStory.h"
#include "Fellwater.h"

#define LOCTEXT_NAMESPACE "FellHero"

FFellLine FellHeroLine(FName Id)
{
	FFellLine Line{Id, {}, {}};
	if (Id == TEXT("Dream"))
	{
		Line.Cues = {{.10f, 1.30f, LOCTEXT("Dream.01", "I had a dream.")}};
	}
	else if (Id == TEXT("DreamsStay"))
	{
		Line.Cues = {
			{.07f, 3.82f, LOCTEXT("DreamsStay.01", "One of those dreams that stay with you for a long time,")},
			{3.97f, 5.44f, LOCTEXT("DreamsStay.02", "and you can’t forget them.")}};
	}
	else if (Id == TEXT("ForestCube"))
	{
		Line.Cues = {
			{.10f, 1.77f, LOCTEXT("ForestCube.01", "I saw the forest.")},
			{2.09f, 4.95f, LOCTEXT("ForestCube.02", "And then something strange happened.")},
			{5.27f, 8.12f, LOCTEXT("ForestCube.03", "It was as if someone had given me some kind of…")},
			{8.15f, 9.01f, LOCTEXT("ForestCube.04", "cube.")}};
	}
	else if (Id == TEXT("DejaVu"))
	{
		Line.Cues = {
			{.08f, 4.97f, LOCTEXT("DejaVu.01", "I wouldn’t have moved a muscle if it weren’t for that striking sense of déjà vu.")},
			{5.44f, 8.62f, LOCTEXT("DejaVu.02", "This place… it feels so familiar.")}};
	}
	else if (Id == TEXT("Here"))
	{
		Line.Cues = {{.06f, 1.22f, LOCTEXT("Here.01", "That’s why I’m here.")}};
	}
	else if (Id == TEXT("Where"))
	{
		Line.Cues = {{.11f, 1.91f, LOCTEXT("Where.01", "What is this place?")}};
	}
	else if (Id == TEXT("Armor"))
	{
		Line.Cues = {{.08f, 2.46f, LOCTEXT("Armor.01", "Am I… in armor?")}};
	}
	else if (Id == TEXT("Sword"))
	{
		Line.Cues = {{.1f, 2.14f, LOCTEXT("Sword.01", "A stunning sword.")}};
	}
	else if (Id == TEXT("HouseHint"))
	{
		Line.Cues = {{.08f, 2.99f, LOCTEXT("HouseHint.01", "It seems worth taking a look around this house.")}};
	}
	else if (Id == TEXT("Magic"))
	{
		Line.Cues = {{.05f, 2.16f, LOCTEXT("Magic.01", "Damn it… Magic?")}};
	}
	else if (Id == TEXT("Wow"))
	{
		Line.Cues = {{.12f, 1.14f, LOCTEXT("Wow.01", "Wow.")}};
	}
	else if (Id == TEXT("Castle"))
	{
		Line.Cues = {{.07f, 3.04f, LOCTEXT("Castle.01", "It seems the quest is leading me to that castle.")}};
	}
	return Line;
}
#undef LOCTEXT_NAMESPACE

void UFellDialogue::SayOnce(AFellwaterWalker& Knight, FName Id)
{
	if (Silence < .5f || IsSpeaking() || Spoken.Contains(Id)) { return; }
	// A missing take is reported once, never retried every frame.
	Spoken.Add(Id);
	Play(Knight, FellHeroLine(Id));
	Silence = 0.f;
}

void UFellDialogue::Damage(AFellwaterWalker& Knight)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (IsSpeaking() || Now < NextHurt) { return; }
	Play(Knight, FellHeroLine(bSecondHurt ? TEXT("HurtB") : TEXT("HurtA")));
	bSecondHurt = !bSecondHurt;
	NextHurt = Now + 3.f;
	Silence = 0.f;
}

void UFellDialogue::StoryAudio(AFellwaterWalker& Knight, float Dt, EFellScore& Scene, bool& bDanger)
{
	const FFellStory& Story = *Knight.Story;
	if (Story.IsTravelling() || Story.Ended())
	{
		Skip(Knight);
		Scene = EFellScore::Silent;
		return;
	}
	if (Story.InCar())
	{
		const FFellSedan& Car = *Story.Sedan;
		Scene = Car.AnimationTime() < 1.2f ? EFellScore::Radio : EFellScore::Silent;
		bDanger = Car.UntilStag() <= 5.4 && Car.UntilStag() > -2.;
		if (bDanger || Car.AnimationTime() > 0.f) { return; }

		// Leave the stag and its warning in the gap after the second sentence.
		struct FBeat { double Start; FName Id; };
		static const FBeat Drive[] = {
			{2.9, TEXT("Dream")}, {5.9, TEXT("DreamsStay")}, {22., TEXT("ForestCube")},
			{39., TEXT("DejaVu")}, {55., TEXT("Here")}
		};
		for (const FBeat& Beat : Drive)
		{
			const double Since = Car.DriveTime() - Beat.Start;
			if (Since >= 0. && Since < 3.) { SayOnce(Knight, Beat.Id); }
		}
	}
	else if (Story.Forest)
	{
		const float Crows = Story.Forest->CrowTime();
		bDanger = (Crows >= 0.f && Crows < 4.7f) || Story.Forest->RustleTime() >= 0.f;
		if (Story.Forest->TakeTime() >= 0.f) { Scene = EFellScore::Silent; }
	}
	else if (Story.Storm)
	{
		bDanger = Story.Weather >= 7.f && Story.Weather < 14.f;
		if (Story.Burn >= 0.f) { Scene = EFellScore::Silent; }
		if (Story.Age >= 1.36f) { SayOnce(Knight, TEXT("Where")); }
		const bool bDown = Story.CanMove() && Knight.GetControlRotation().GetNormalized().Pitch < -55.;
		LookingDown = bDown ? LookingDown + Dt : 0.f;
		if (LookingDown > .25f && !bDanger) { SayOnce(Knight, TEXT("Armor")); }
	}
	else if (Story.House)
	{
		bDanger = Story.bScene || Story.bDoorOpened;
		if (Story.Epilogue && Story.Epilogue->Locked()) { Scene = EFellScore::Silent; }
		if (bDanger) { return; }
		if (Story.Age >= 2.95f && Story.Steel < 0.f) { SayOnce(Knight, TEXT("HouseHint")); }
		if (Story.Steel >= 1.85f) { SayOnce(Knight, TEXT("Sword")); }
		// A short cast during another line still gets a reaction after the line.
		if (!bSawFire)
		{
			const auto* Fire = Knight.FindComponentByClass<UFellFire>();
			bSawFire = Fire && Fire->Charge() > .04 && Fire->ThrowTime() < 0.;
		}
		if (bSawFire) { SayOnce(Knight, TEXT("Magic")); }
	}
	else if (Knight.bHearth)
	{
		const FVector ToKeep = FVector(46982, 0, 14900) - Knight.GetPawnViewLocation();
		const bool bFacingKeep = ToKeep.GetSafeNormal().Dot(Knight.GetControlRotation().Vector()) > .72;
		if (Story.Epilogue->Locked()) { Scene = EFellScore::Silent; return; }
		if (!bFacingKeep || Story.Age < 5.55f) { return; }
		SayOnce(Knight, TEXT("Wow"));
		if (Knight.GetActorLocation().X - Story.Start.X >= 4500.) { SayOnce(Knight, TEXT("Castle")); }
	}
}

void UFellDialogue::Update(AFellwaterWalker& Knight, float DeltaSeconds)
{
	Playing.RemoveAll([](const FPlayback& Track) { return !Track.Voice.IsValid(); });
	Silence = IsSpeaking() ? 0.f : Silence + DeltaSeconds;
	EFellScore Scene = Knight.bHearth ? EFellScore::Village :
		(Knight.bBlackwater || Knight.bMoonfall) ? EFellScore::House : EFellScore::Field;
	bool bDanger = false;
	if (Knight.Story) { StoryAudio(Knight, DeltaSeconds, Scene, bDanger); }

	const float Level = Knight.Soundscape->VoiceVolume();
	for (FPlayback& Track : Playing)
	{
		if (Track.Voice->VolumeMultiplier != Level) { Track.Voice->SetVolumeMultiplier(Level); }
	}
	Score.Tick(Knight, Scene, IsSpeaking() && Level > 0.f, bDanger, DeltaSeconds);
#if !UE_BUILD_SHIPPING
	if (Knight.Story) { MixReview.Tick(*GetWorld(), DeltaSeconds); }
#endif
}
