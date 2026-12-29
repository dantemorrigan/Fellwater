#include "FellDialogue.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "FellInterface.h"
#include "GlobalRenderResources.h"

namespace
{
	void SubtitleWash(UCanvas& Canvas, float Width, float Top, float Bottom)
	{
		const float Left = (Canvas.SizeX - Width) * .5f;
		const float Right = Left + Width;
		const float Edge = Width * .075f;
		const FLinearColor Ink = FellUI::Ink.CopyWithNewOpacity(.68f);
		const FLinearColor Clear = Ink.CopyWithNewOpacity(0.f);
		FCanvasTriangleItem Wash(FCanvasUVTri{}, GWhiteTexture);
		Wash.BlendMode = SE_BLEND_Translucent;
		Wash.TriangleList.Reset(6);
		auto Strip = [&](float X, float End, FLinearColor A, FLinearColor B)
		{
			auto& Upper = Wash.TriangleList.AddDefaulted_GetRef();
			Upper.V0_Pos = {X, Top}; Upper.V0_Color = A;
			Upper.V1_Pos = {End, Top}; Upper.V1_Color = B;
			Upper.V2_Pos = {X, Bottom}; Upper.V2_Color = A;
			auto& Lower = Wash.TriangleList.AddDefaulted_GetRef();
			Lower.V0_Pos = {End, Bottom}; Lower.V0_Color = B;
			Lower.V1_Pos = {X, Bottom}; Lower.V1_Color = A;
			Lower.V2_Pos = {End, Top}; Lower.V2_Color = B;
		};
		Strip(Left, Left + Edge, Clear, Ink);
		Strip(Left + Edge, Right - Edge, Ink, Ink);
		Strip(Right - Edge, Right, Ink, Clear);
		Canvas.DrawItem(Wash);
	}

	void WrapSubtitle(UCanvas& Canvas, UFont* Font, const FString& Text, float Width, TArray<FWrappedStringElement>& Rows)
	{
		Rows.Reset();
		FTextSizingParameters Bounds(0.f, 0.f, Width, 0.f, Font);
		Canvas.WrapString(Bounds, 0.f, Text, Rows);
		if (Rows.Num() != 2 || Text.Contains(TEXT("\n"))) { return; }

		// Avoid a single word on the second line. Respect manual breaks and
		// never add a page just to balance the two lines.
		const float First = Rows[0].LineExtent.X;
		const float Second = Rows[1].LineExtent.X;
		if (Second < First * .8f)
		{
			Bounds.DrawXL = (First + Second) * .55f;
			TArray<FWrappedStringElement> Balanced;
			Canvas.WrapString(Bounds, 0.f, Text, Balanced);
			if (Balanced.Num() == 2) { Rows = MoveTemp(Balanced); }
		}
	}
}

void UFellDialogue::DrawCue(UCanvas& Canvas, const FText& Speaker, const FFellSubtitle& Cue, float Position, float PromptHeight)
{
	using namespace FellUI;
	const FIntPoint Size(Canvas.SizeX, Canvas.SizeY);
	if (Size.X <= 0 || Size.Y <= 0) { return; }
	const float S = FMath::Min3(Size.X / 1100.f, Size.Y / 960.f, FMath::Max(.74f, Size.Y / 1080.f));
	const FString& Text = Cue.Text.ToString();
	const FString& Name = Speaker.ToString();
	if (ViewSize != Size || !LastText.Equals(Text, ESearchCase::CaseSensitive) || !LastSpeaker.Equals(Name, ESearchCase::CaseSensitive))
	{
		ViewSize = Size;
		LastText = Text;
		LastSpeaker = Name;
		SpeechFont = FellHintStyle::Face(EFace::Book, 27.f * S);
		NameFont = FellHintStyle::Face(EFace::Caps, 23.f * S);
		const float Width = FMath::Min(.72f * Size.X, 1120.f * S);
		Prefix = Name.IsEmpty() ? FString() : Name + TEXT("  ·");
		PrefixWidth = Prefix.IsEmpty() ? 0.f : Canvas.K2_StrLen(NameFont, Prefix).X + 12.f * S;
		if (PrefixWidth > Width * .35f)
		{
			// Let an unusually long localized name wrap with the speech.
			WrapSubtitle(Canvas, SpeechFont, Prefix + TEXT(" ") + Text, Width, Rows);
			Prefix.Reset();
			PrefixWidth = 0.f;
		}
		else { WrapSubtitle(Canvas, SpeechFont, Text, Width - PrefixWidth, Rows); }
	}
	if (Rows.IsEmpty()) { return; }

	// Longer translations share the cue's time in pages of at most two rows.
	const int32 Pages = (Rows.Num() + 1) / 2;
	const float Elapsed = (Position - Cue.Start) / (Cue.End - Cue.Start);
	const int32 First = 2 * FMath::Clamp(FMath::FloorToInt(Elapsed * Pages), 0, Pages - 1);
	const bool bSecond = Rows.IsValidIndex(First + 1);
	const float FirstWidth = PrefixWidth + Rows[First].LineExtent.X;
	const float SecondWidth = bSecond ? Rows[First + 1].LineExtent.X : 0.f;
	const float PromptScale = FMath::Min(FMath::Max(.78f, Size.Y / 1080.f), Size.X / 900.f);
	// Follow the prompt's actual baseline. Reserve the same inset while
	// steering prompts fade, so the caption stays below the speed scale.
	const float Bottom = PromptHeight > 0.f ? Size.Y * PromptHeight - 74.f * PromptScale : Size.Y * .925f;
	const float Top = Bottom - (bSecond ? 106.f : 62.f) * S;
	SubtitleWash(Canvas, FMath::Max(FirstWidth, SecondWidth) + 160.f * S, Top, Bottom);

	auto Label = [&](UFont* Font, const FString& Line, float X, float Y, FLinearColor Color)
	{
		FCanvasTextStringViewItem Item(FVector2D(FMath::RoundToFloat(X), FMath::RoundToFloat(Y)), Line, Font, Color);
		Item.bCentreY = true;
		Item.EnableShadow(FLinearColor::Black, FVector2D(0, FMath::Max(1.f, 2.f * S)));
		Canvas.DrawItem(Item);
	};
	const float Left = (Size.X - FirstWidth) * .5f;
	const float Y = Top + 31.f * S;
	if (!Prefix.IsEmpty()) { Label(NameFont, Prefix, Left, Y, Gold); }
	Label(SpeechFont, Rows[First].Value, Left + PrefixWidth, Y, Light);
	if (bSecond) { Label(SpeechFont, Rows[First + 1].Value, (Size.X - SecondWidth) * .5f, Y + 44.f * S, Light); }
}
