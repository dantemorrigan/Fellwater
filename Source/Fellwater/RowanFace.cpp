#include "RowanFace.h"

#include "Animation/MorphTarget.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RowanMotion.h"

void FRowanFace::Initialize(UPoseableMeshComponent& Body, const TArray<FTransform>& Rest, int32 HeadBone)
{
	Head = HeadBone;
	HeadBind = Rest[Head].GetRotation();
	for (int32 I = 0; I < 2; ++I)
	{
		FEye& Eye = Eyes[I];
		Eye.Bone = Body.GetBoneIndex(I == 0 ? TEXT("EyeL") : TEXT("EyeR"));
		if (Eye.Bone == INDEX_NONE) { continue; }
		Eye.Bind = Rest[Eye.Bone].GetRotation();
		Eye.Pivot = Rest[Head].InverseTransformPosition(Rest[Eye.Bone].GetLocation());
	}

	static const FName Names[] = {
		TEXT("BlinkL"), TEXT("BlinkR"), TEXT("BrowUpL"), TEXT("BrowUpR"), TEXT("BrowKnit"),
		TEXT("CheekL"), TEXT("CheekR"), TEXT("Frown"), TEXT("WideEyes"), TEXT("Squint"),
		TEXT("LipSeal"), TEXT("LipWide"), TEXT("LipRound"), TEXT("LipPurse"), TEXT("LipBite"),
		TEXT("LipOpen"), TEXT("LipTongue")
	};
	static_assert(UE_ARRAY_COUNT(Names) == ShapeCount);
	for (int32& Index : Target) { Index = INDEX_NONE; }
	const auto& Shapes = Body.GetSkinnedAsset()->GetMorphTargets();
	TArray<FString> Imported;
	for (int32 I = 0; I < Shapes.Num(); ++I)
	{
		if (!Shapes[I]) { continue; }
		const FString Name = Shapes[I]->GetName();
		Imported.Add(Name);
		int32 Prefix = INDEX_NONE;
		Name.FindLastChar(TEXT('_'), Prefix);
		const FName Key(*Name.Mid(Prefix + 1));
		for (int32 J = 0; J < ShapeCount; ++J)
		{
			if (Names[J] == Key) { Target[J] = I; break; }
		}
	}
	for (int32 I = 0; I < ShapeCount; ++I)
	{
		if (Target[I] == INDEX_NONE) { UE_LOG(LogTemp, Warning, TEXT("Rowan: missing morph %s"), *Names[I].ToString()); }
	}

	Speech.Reset();
	auto ReadTrack = [&](const TCHAR* File, bool Visemes)
	{
		TArray<FString> Rows;
		FFileHelper::LoadFileToStringArray(Rows, *(FPaths::ProjectContentDir() / TEXT("Forest") / File));
		for (const FString& Row : Rows)
		{
			TArray<FString> Cells;
			if (Row.ParseIntoArray(Cells, TEXT(",")) < 2) { continue; }
			FSpeech& Track = Speech.FindOrAdd(FName(*Cells[0]));
			for (int32 I = 1; I < Cells.Num(); ++I)
			{
				if (Visemes) { Track.Cues.Add(Cells[I][0]); }
				else { Track.Levels.Add(uint8(FMath::Clamp(FCString::Atoi(*Cells[I]), 0, 255))); }
			}
		}
		return Rows.Num();
	};
	const int32 Levels = ReadTrack(TEXT("RowanSpeech.csv"), false);
	const int32 Cues = ReadTrack(TEXT("RowanVisemes.csv"), true);
	UE_LOG(LogTemp, Display, TEXT("Rowan: eyes %d/%d, %d level and %d viseme tracks, %d morphs: %s"),
		Eyes[0].Bone, Eyes[1].Bone, Levels, Cues, Imported.Num(), *FString::Join(Imported, TEXT(", ")));
}

void FRowanFace::Aim(UPoseableMeshComponent& Body, ERowanMove Move, float Dt)
{
	const auto& Skeleton = Body.GetSkinnedAsset()->GetRefSkeleton();
	auto& Local = Body.BoneSpaceTransforms;
	// The component still holds last frame's world bones until RefreshBoneTransforms.
	FTransform HeadWorld = Local[Head];
	for (int32 P = Skeleton.GetParentIndex(Head); P != INDEX_NONE; P = Skeleton.GetParentIndex(P))
	{
		HeadWorld *= Local[P];
	}
	HeadWorld *= Body.GetComponentTransform();
	const FQuat Facing = HeadWorld.GetRotation() * HeadBind.Inverse();
	const bool Vigil = Move == ERowanMove::Vigil;
	const bool Talking = Move == ERowanMove::Speak;
	const bool Wary = Move == ERowanMove::Wary || (Talking && Line == TEXT("RowanAfraid"));
	const bool Attend = Talking || Move == ERowanMove::Wary || Move == ERowanMove::Idle || Move == ERowanMove::Relieved;
	if (!Vigil && Time >= NextGlance)
	{
		const float Range = Wary ? 5.2f : Talking ? 1.05f : 2.8f;
		Glance = FRotator(Timing.FRandRange(-.55f, .32f) * Range, Timing.FRandRange(-Range, Range), 0);
		NextGlance = Time + (Wary ? Timing.FRandRange(.32f, .86f) : Timing.FRandRange(.76f, 1.84f));
	}
	for (int32 I = 0; I < 2; ++I)
	{
		FEye& Eye = Eyes[I];
		if (Eye.Bone == INDEX_NONE) { continue; }
		FRotator AimAt = Glance;
		if (Attend && Focus.IsSet())
		{
			// Keep a relaxed binocular focus when the camera moves in for dialogue.
			const FVector Midpoint = (Eyes[0].Pivot + Eyes[1].Pivot) * .5;
			const FVector ToPlayer = Focus.GetValue() - HeadWorld.TransformPosition(FMath::Lerp(Midpoint, Eye.Pivot, .48));
			const FVector Sight = Facing.UnrotateVector(ToPlayer);
			if (Sight.X > 0.) { AimAt += Sight.Rotation(); }
		}
		AimAt.Pitch = FMath::Clamp(AimAt.Pitch + .16 * FMath::Sin(Time * 4.1f), -9., 9.);
		AimAt.Yaw = FMath::Clamp(AimAt.Yaw + .19 * FMath::Sin(Time * 3.4f), -12., 12.);
		// Abel keeps his attention on his folded hands, even when approached.
		if (Vigil) { AimAt = FRotator(-5.4 + .26 * FMath::Sin(Time * .8f), 0., 0.); }
		if (Move == ERowanMove::Fall) { AimAt = FRotator::ZeroRotator; }
		const double Ease = 1. - FMath::Exp(-Dt * (I == 0 ? 36.f : 29.f));
		Eye.Gaze += (AimAt - Eye.Gaze) * Ease;
		const FQuat BindLocal = Skeleton.GetRefBonePose()[Eye.Bone].GetRotation();
		Local[Eye.Bone].SetRotation((BindLocal * Eye.Bind.Inverse() * Eye.Gaze.Quaternion() * Eye.Bind).GetNormalized());
	}
}

float FRowanFace::Articulate(float Seconds, float& Energy)
{
	const FSpeech* Track = Speech.Find(Line);
	if (!Track) { return 0.f; }
	const float Frame = FMath::Max(0.f, Seconds) * 24.f;
	const int32 I = FMath::FloorToInt(Frame);
	const float T = Frame - I;
	auto Level = [&](int32 At) { return Track->Levels.IsValidIndex(At) ? Track->Levels[At] / 255.f : 0.f; };
	Energy = FMath::Lerp(Level(I), Level(I + 1), T);
	if (Track->Cues.IsEmpty())
	{
		Weight[LipOpen] = .62f * Energy;
		return .78f * Energy;
	}

	auto Cue = [&](int32 At) { return Track->Cues.IsValidIndex(At) ? Track->Cues[At] : TEXT('X'); };
	auto Closed = [](TCHAR C) { return C == TEXT('X') || C == TEXT('A'); };
	const TCHAR Current = Cue(I);
	if (Closed(Current))
	{
		Weight[LipSeal] = Current == TEXT('A') ? 1.f : .36f;
		return 0.f;
	}
	// Blend neighbouring vowels across frame boundaries. Anticipate M/B/P
	// and rests by one frame, with no jaw motion leaking into the closure.
	const TCHAR Previous = Cue(I - 1);
	const TCHAR Next = Cue(I + 1);
	TCHAR Neighbour = T < .5f ? Previous : Next;
	float Mix = FMath::SmoothStep(0.f, 1.f, FMath::Abs(2.f * T - 1.f)) * (Closed(Neighbour) ? 1.f : .5f);
	if (Previous == Current && Closed(Next))
	{
		Neighbour = Next;
		Mix = FMath::SmoothStep(.06f, .94f, T);
	}
	else if (Closed(Previous) && Next == Current)
	{
		Neighbour = Previous;
		Mix = 1.f - FMath::SmoothStep(0.f, .85f, T);
	}
	float Jaw = 0.f;
	auto Add = [&](TCHAR C, float Amount)
	{
		float Open = 0.f;
		switch (C)
		{
		case TEXT('A'): Weight[LipSeal] += Amount; break;
		case TEXT('B'): Weight[LipWide] += Amount * .56f; Open = .10f; break;
		case TEXT('C'): Weight[LipWide] += Amount * .39f; Open = .46f; break;
		case TEXT('D'): Weight[LipWide] += Amount * .18f; Open = .80f; break;
		case TEXT('E'): Weight[LipRound] += Amount * .86f; Open = .55f; break;
		case TEXT('F'):
			Weight[LipPurse] += Amount;
			Weight[LipRound] += Amount * .22f;
			Open = .315f;
			break;
		case TEXT('G'): Weight[LipBite] += Amount * .92f; Open = .07f; break;
		case TEXT('H'): Weight[LipTongue] += Amount * .87f; Open = .38f; break;
		default: Weight[LipSeal] += Amount * .36f; break;
		}
		Jaw += Amount * Open;
	};
	Add(Current, 1.f - Mix);
	Add(Neighbour, Mix);
	Jaw *= .83f + .17f * Energy;
	Weight[LipOpen] = Jaw;
	return Jaw;
}

float FRowanFace::Perform(UPoseableMeshComponent& Body, ERowanMove Move, float Seconds, float Dt)
{
	Time += Dt;
	Aim(Body, Move, Dt);
	for (int32 I = LipSeal; I < ShapeCount; ++I) { Weight[I] = 0.f; }
	const bool Talking = Move == ERowanMove::Speak;
	float Energy = 0.f;
	const float Jaw = Talking ? Articulate(Seconds, Energy) : 0.f;
	const bool Startled = Move == ERowanMove::Flinch;
	const bool Dead = Move == ERowanMove::Fall;
	const bool Vigil = Move == ERowanMove::Vigil;
	const bool Afraid = Move == ERowanMove::Wary || (Talking && Line == TEXT("RowanAfraid"));
	const bool Winter = Talking && Line == TEXT("RowanWinter");
	const bool Warm = Move == ERowanMove::Relieved || (Talking && (Line == TEXT("RowanRelieved") ||
		Line == TEXT("RowanBread") || Line == TEXT("RowanNell")));
	const float Accent = .5f + .5f * FMath::Sin(Time * 2.8f);
	const float Smile = Warm ? .36f + .18f * Accent : Talking && !Afraid && !Winter ? .07f + .08f * Energy : 0.f;
	const float Lift = Startled ? .85f : Afraid ? .48f : Talking ? .12f + .28f * Energy : .04f * Accent;
	auto Ease = [&](EShape Key, float Value)
	{
		Weight[Key] += ((Dead ? 0.f : Value) - Weight[Key]) * (1.f - FMath::Exp(-Dt * (Startled ? 19.f : 7.f)));
	};
	Ease(BrowUpL, Lift * (.85f + .15f * Accent));
	Ease(BrowUpR, Lift * (.88f - .13f * Accent));
	Ease(BrowKnit, Vigil ? 0.f : Winter ? .65f : Afraid || Startled ? .49f : Warm ? .02f : .12f + .08f * Accent);
	Ease(CheekL, Smile);
	Ease(CheekR, Smile * .78f);
	Ease(Frown, Winter ? .49f : Afraid || Startled ? .36f : .03f);
	const float Pitch = float(Eyes[0].Gaze.Pitch + Eyes[1].Gaze.Pitch) * .5f;
	Ease(WideEyes, Startled ? .85f : Afraid ? .42f + .17f * Accent : .021f * FMath::Max(0.f, Pitch));
	Ease(Squint, Winter ? .32f : Warm ? .17f : Afraid || Startled ? 0.f : .09f * Accent);

	if (Time > NextBlink + .25f) { NextBlink = Time + Timing.FRandRange(3.1f, 6.4f); }
	auto Blink = [&](float Delay)
	{
		if (Dead) { return FMath::SmoothStep(.28f, .72f, Seconds); }
		const float T = (Startled ? Seconds - .04f : Time - NextBlink) - Delay;
		const float Closed = FMath::SmoothStep(0.f, .057f, T) * (1.f - FMath::SmoothStep(.082f, .21f, T));
		const float Rest = Vigil ? .74f + .04f * Accent : .016f * FMath::Max(0.f, -Pitch);
		return FMath::Lerp(Rest, 1.f, Closed);
	};
	Weight[BlinkL] = Blink(0.f);
	Weight[BlinkR] = Blink(.008f);
	const auto& Shapes = Body.GetSkinnedAsset()->GetMorphTargets();
	Body.ActiveMorphTargets.Reset();
	Body.MorphTargetWeights.Init(0.f, Shapes.Num());
	for (int32 I = 0; I < ShapeCount; ++I)
	{
		const int32 Index = Target[I];
		if (!Shapes.IsValidIndex(Index)) { continue; }
		float Value = Weight[I];
		if (I == WideEyes || I == Squint) { Value *= 1.f - FMath::Max(Weight[BlinkL], Weight[BlinkR]); }
		if (Value < .001f) { continue; }
		Body.MorphTargetWeights[Index] = Value;
		Body.ActiveMorphTargets.Add(Shapes[Index].Get(), Index);
	}
	return Jaw;
}
