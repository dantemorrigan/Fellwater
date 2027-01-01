#include "NPCDialogue.h"

#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "FellInterface.h"

#define LOCTEXT_NAMESPACE "FellNPCDialogue"

namespace Rowan
{
	enum EPage { Greeting, Again, Bell, Nell, Oven, Bread, Afraid, Winter, Relieved, PageCount };
	struct FChoice
	{
		FText Line;
		ENPCReply Reply;
		EPage Next = Greeting;
	};
	struct FExchange
	{
		FText Line;
		FChoice Choices[4];
	};

	const FExchange& Exchange(int32 Page)
	{
		static const FChoice HeardBell{ LOCTEXT("HeardBell", "I heard a bell down the lane."), ENPCReply::Continue, Bell };
		static const FChoice Awake{ LOCTEXT("Awake", "Who else is awake at this hour?"), ENPCReply::Continue, Oven };
		static const FChoice Wolf{ LOCTEXT("Wolf", "A wolf! Get inside!"), ENPCReply::Panic };
		static const FChoice Dog{ LOCTEXT("Dog", "It's the miller's dog. You're safe."), ENPCReply::Calm };
		static const FExchange Pages[] = {
			{ LOCTEXT("Greeting", "Have you seen a ewe with one black ear? She's slipped the pen again. Wears a little brass bell."), {
				HeardBell, Awake, Wolf,
				{ LOCTEXT("Watch", "I'll keep an eye out."), ENPCReply::Leave }
			} },
			{ LOCTEXT("Again", "Back already? I've half a mind to sleep by the gate till that ewe comes home."), {
				HeardBell, Awake, Wolf,
				{ LOCTEXT("Goodnight", "Good night, Rowan."), ENPCReply::Leave }
			} },
			{ LOCTEXT("Bell", "Like a spoon tapping a pot? That's her. Nell tied that bell on with her best ribbon."), {
				{ LOCTEXT("Hurry", "Quick! She's off to the fields."), ENPCReply::Run },
				{ LOCTEXT("Follow", "Let's walk the lane. You lead."), ENPCReply::Walk },
				{ LOCTEXT("Who", "Who's Nell?"), ENPCReply::Continue, Nell },
				{ LOCTEXT("Wait", "I'll wait here in case she returns."), ENPCReply::Leave }
			} },
			{ LOCTEXT("Nell", "Nell's my youngest. She fed that lamb by hand last spring. Now it'll follow her anywhere for a crust."), {
				{ LOCTEXT("Crust", "Where can we find bread this late?"), ENPCReply::Continue, Oven },
				{ LOCTEXT("Look", "Let's look together. Lead on."), ENPCReply::Walk },
				Wolf,
				{ LOCTEXT("Sleep", "Let Nell sleep. I'll take a look."), ENPCReply::Leave }
			} },
			{ LOCTEXT("Oven", "Try the bakehouse. We take turns firing the oven at night. Half the village bakes in it by dawn."), {
				{ LOCTEXT("Turn", "Whose turn is it tonight?"), ENPCReply::Continue, Bread },
				{ LOCTEXT("Company", "Walk with me a while?"), ENPCReply::Walk },
				HeardBell,
				{ LOCTEXT("Try", "I'll try there. Thank you."), ENPCReply::Leave }
			} },
			{ LOCTEXT("Bread", "My brother's. He saves me the heel of the first loaf. Still hot, with a bit of salt butter."), {
				{ LOCTEXT("Lure", "Would a crust tempt your ewe?"), ENPCReply::Continue, Nell },
				HeardBell, Wolf,
				{ LOCTEXT("Hungry", "Now I'm hungry. Good night."), ENPCReply::Leave }
			} },
			{ LOCTEXT("Afraid", "Keep your voice down. Is it still out there? I've got six lambs in that pen."), {
				Dog,
				{ LOCTEXT("Before", "Have wolves come this close before?"), ENPCReply::Continue, Winter },
				{ LOCTEXT("Near", "It's coming back! Run!"), ENPCReply::Panic },
				{ LOCTEXT("Stay", "Stay here. I'll check the lane."), ENPCReply::Leave }
			} },
			{ LOCTEXT("Winter", "Took two lambs last winter. Come morning, there were paw prints on our doorstep."), {
				Dog,
				{ LOCTEXT("Help", "Run and fetch your neighbours."), ENPCReply::Run },
				{ LOCTEXT("Behind", "Behind you! Run!"), ENPCReply::Panic },
				{ LOCTEXT("Stand", "I'll stand watch tonight."), ENPCReply::Leave }
			} },
			{ LOCTEXT("Relieved", "Thanks for looking. That old dog used to sleep by our fire. Ought to know him in the dark."), {
				HeardBell, Awake,
				{ LOCTEXT("Walk", "Let's walk a bit. You go ahead."), ENPCReply::Walk },
				{ LOCTEXT("Safe", "Sleep well, Rowan."), ENPCReply::Leave }
			} }
		};
		static_assert(UE_ARRAY_COUNT(Pages) == PageCount);
		return Pages[Page];
	}
}

void FNPCDialogue::Reset()
{
	Page = NextGreeting = Rowan::Greeting;
	Cursor = 0;
}

void FNPCDialogue::Begin(bool bScared)
{
	Page = bScared ? Rowan::Afraid : NextGreeting;
	NextGreeting = Rowan::Again;
	Cursor = 0;
}

void FNPCDialogue::Step(int32 Delta)
{
	Cursor = (Cursor + Delta % 4 + 4) % 4;
}

ENPCReply FNPCDialogue::Choose(int32 Index)
{
	if (Index < 0 || Index >= 4) { return ENPCReply::Continue; }
	const auto& Choice = Rowan::Exchange(Page).Choices[Index];
	if (Choice.Reply == ENPCReply::Calm) { NextGreeting = Rowan::Relieved; }
	Page = Choice.Next;
	Cursor = 0;
	return Choice.Reply;
}

FName FNPCDialogue::VoiceLine() const
{
	static const FName Names[] = { TEXT("RowanGreeting"), TEXT("RowanAgain"), TEXT("RowanBell"),
		TEXT("RowanNell"), TEXT("RowanOven"), TEXT("RowanBread"), TEXT("RowanAfraid"),
		TEXT("RowanWinter"), TEXT("RowanRelieved") };
	static_assert(UE_ARRAY_COUNT(Names) == Rowan::PageCount);
	return Names[Page];
}

void FNPCDialogue::Draw(UCanvas* Canvas) const
{
	if (!Canvas || Canvas->SizeX <= 0 || Canvas->SizeY <= 0) { return; }
	using namespace FellUI;
	const float S = FellUI::CanvasScale(Canvas->SizeX, Canvas->SizeY) * 1.5f;
	const auto& Talk = Rowan::Exchange(Page);
	UFont* Title = FellHintStyle::Face(EFace::Caps, 18*S);
	UFont* Speech = FellHintStyle::Face(EFace::Italic, 19*S);
	UFont* Answer = FellHintStyle::Face(EFace::Book, 17*S);
	UFont* Key = FellHintStyle::Face(EFace::Key, 14*S);

	// Keep the reply keys still while stepping through the conversation.
	FTextSizingParameters Bounds(0.f, 0.f, 496*S, 0.f, Speech);
	TArray<FWrappedStringElement> Lines;
	Canvas->WrapString(Bounds, 0.f, Talk.Line.ToString(), Lines);
	const float LineHeight = 34.f;
	const float Rule = 68.f + FMath::Max(3, Lines.Num()) * LineHeight;
	const FVector2D Origin(Canvas->SizeX * .75f - 276*S, Canvas->SizeY * .55f - (Rule + 23.f)*S);
	auto Panel = [&](float X, float Y, float W, float H, FLinearColor Tint)
	{
		Canvas->K2_DrawTexture(nullptr, Origin + FVector2D(X,Y)*S, FVector2D(W,H)*S,
			FVector2D::ZeroVector, FVector2D::UnitVector, Tint);
	};
	auto Label = [&](const FString& Text, UFont* Font, float X, float Y, float Width, FLinearColor Color)
	{
		const double W = Canvas->K2_StrLen(Font, Text).X;
		const double Scale = W > Width*S ? Width*S/W : 1.;
		const FVector2D Pos = Origin + FVector2D(X,Y)*S;
		Canvas->K2_DrawText(Font, Text, FVector2D(FMath::RoundToFloat(Pos.X), FMath::RoundToFloat(Pos.Y)), FVector2D(Scale,Scale),
			Color, 0.f, FLinearColor::Transparent, FVector2D::ZeroVector, false, true);
	};

	Panel(0, 0, 552, Rule+236, Ink.CopyWithNewOpacity(.88f));
	Label(LOCTEXT("Shepherd", "Rowan  ·  Shepherd").ToString(), Title, 28, 30, 496, Gold);
	for (int32 I = 0; I < Lines.Num(); ++I)
	{
		Label(Lines[I].Value, Speech, 28, 69 + I*LineHeight, 496, Light);
	}
	Panel(28, Rule, 496, 1, Gold.CopyWithNewOpacity(.45f));
	static const TCHAR* Keys[] = { TEXT("1  /  Y"), TEXT("2  /  X"), TEXT("3  /  B"), TEXT("4  /  A") };
	for (int32 I = 0; I < 4; ++I)
	{
		const float Y = Rule + 39.f + I*52.f;
		if (Cursor == I)
		{
			Panel(14, Y-23, 524, 46, Gold.CopyWithNewOpacity(.13f));
			Panel(14, Y-23, 3, 46, Gold);
		}
		Label(Keys[I], Key, 32, Y, 55, Cursor == I ? Light : Silver);
		Label(Talk.Choices[I].Line.ToString(), Answer, 102, Y, 422, Cursor == I ? Gold : Bone);
	}
}

#undef LOCTEXT_NAMESPACE
