#include "FellHints.h"

#include "Engine/Font.h"
#include "FellCombatHUD.h"
#include "FellInterface.h"
#include "FellWarmup.h"

namespace FellHintStyle
{
	using namespace FellUI;

	UFont* Face(EFace Role, float Points)
	{
		// Draw at the output resolution, including the larger end card.
		static TWeakObjectPtr<UFont> Fonts[int(EFace::Count)];
		auto& Cache = Fonts[int(Role)];
		const int32 Size = FMath::Max(1, FMath::RoundToInt(Points));
		if (Cache.IsValid() && Cache->LegacyFontSize == Size) { return Cache.Get(); }
		UFont* Font = NewObject<UFont>(GetTransientPackage(), NAME_None, RF_Transient);
		Font->FontCacheType = EFontCacheType::Runtime;
		Font->LegacyFontSize = Size;
		Font->LegacyFontName = TEXT("Regular");
		Font->GetMutableInternalCompositeFont() = FCompositeFont(Font->LegacyFontName,
			FontPath(Role), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		Cache = Font;
		return Font;
	}

	void Caption(AFellCombatHUD& Hud, const FText& Text, UFont* Font, float X, float Y, FLinearColor Tint)
	{
		const FString Label = Text.ToString();
		float W, H;
		Hud.GetTextSize(Label, W, H, Font);
		Hud.DrawText(Label, Tint, FMath::RoundToFloat(X-W*.5f), FMath::RoundToFloat(Y-H*.5f), Font);
	}
}

void FFellHints::Prompt(AFellCombatHUD& Hud, int32 Width, int32 Height, const FText& Text,
	float Level, float Remaining, float CenterX, float Alpha)
{
	if (Alpha <= .001f) { return; }
	using namespace FellHintStyle;
	struct FRun
	{
		FString Label;
		UFont* Font;
		bool Key;
		float W = 0, H = 0, Span = 0;
	};
	TArray<FRun, TInlineAllocator<6>> Runs;
	const FString Source = Text.ToString();
	const float S = FMath::Min(FMath::Max(.78f,Height / 1080.f),Width / 900.f);
	float Total = 0;
	auto Append = [&](FString Label, bool Key)
	{
		Label.TrimStartAndEndInline();
		if (Label.IsEmpty()) { return; }
		const bool Icon = Key && (Label == TEXT("Mouse") || Label == TEXT("LS") || Label == TEXT("RS"));
		FRun& Run = Runs.Add_GetRef({MoveTemp(Label), Face(Key ? EFace::Key : EFace::Book,(Key ? 17.f : 24.f)*S), Key});
		Hud.GetTextSize(Run.Label, Run.W, Run.H, Run.Font);
		Run.Span = Icon ? 48.f*S : Key ? FMath::Max(44.f*S, Run.W + 27.f*S) : Run.W;
		Total += Run.Span + 15.f*S;
	};
	int32 Cursor = 0;
	while (Cursor < Source.Len())
	{
		const int32 Open = Source.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromStart, Cursor);
		if (Open == INDEX_NONE) { break; }
		const int32 Close = Source.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Open + 1);
		if (Close == INDEX_NONE) { break; }
		Append(Source.Mid(Cursor, Open - Cursor), false);
		Append(Source.Mid(Open + 1, Close - Open - 1), true);
		Cursor = Close + 1;
	}
	Append(Source.Mid(Cursor), false);
	if (Runs.IsEmpty()) { return; }
	Total -= 15.f*S;
	const float Y = Height * Level;
	const float Mid = Width * CenterX;
	const float Left = Mid - Total*.5f;
	const float Band = Total + 244*S;
	Hud.Stamp(TEXT("Wash"), Mid, Y, Band, 111*S, FLinearColor::White.CopyWithNewOpacity(Alpha));
	float X = Left;
	for (const FRun& Run : Runs)
	{
		const float Center = X + Run.Span*.5f;
		if (Run.Key && (Run.Label == TEXT("LS") || Run.Label == TEXT("RS")))
		{
			Hud.Stamp(TEXT("Stick"),Center,Y,48*S,44*S,Gold.CopyWithNewOpacity(Gold.A*Alpha));
			Caption(Hud,FText::FromString(Run.Label.Left(1)),Run.Font,Center,Y-6*S,Light.CopyWithNewOpacity(Light.A*Alpha));
		}
		else if (Run.Key && Run.Label == TEXT("Mouse"))
		{
			Hud.Stamp(TEXT("Mouse"),Center,Y,44*S,44*S,Gold.CopyWithNewOpacity(Gold.A*Alpha));
		}
		else
		{
			if (Run.Key)
			{
				const bool bFace = Run.Label == TEXT("A") || Run.Label == TEXT("X") || Run.Label == TEXT("Y");
				const bool bShoulder = Run.Label == TEXT("LB") || Run.Label == TEXT("LT");
				const FName Cap = bFace ? TEXT("Pad") : bShoulder ? TEXT("Shoulder") : TEXT("Key");
				Hud.Stamp(Cap, Center, Y, bFace ? 44*S : Run.Span, 44*S, Gold.CopyWithNewOpacity(Gold.A*Alpha));
			}
			Hud.DrawText(Run.Label, Light.CopyWithNewOpacity(Light.A*Alpha), FMath::RoundToFloat(Center - Run.W*.5f),
				FMath::RoundToFloat(Y - Run.H*.5f - (Run.Key ? S : 0.f)), Run.Font);
		}
		X += Run.Span + 15*S;
	}
	if (Remaining >= 0.f)
	{
		const float Reach = (Total + 62*S)*FMath::Clamp(Remaining,0.f,1.f);
		Hud.DrawRect(Gold, Mid-Reach*.5f, Y+35*S, Reach, 3*S);
	}
}

void FFellHints::End(AFellCombatHUD& Hud, int32 Width, int32 Height, const FText& Text, float Alpha)
{
	using namespace FellHintStyle;
	const float S = FMath::Min(Height / 1080.f, Width / 930.f);
	const float X = Width*.5f, Y = Height*.49f;
	Hud.Stamp(TEXT("Egrets"), X, Y-164*S, 314*S, 164*S, Gold.CopyWithNewOpacity(Alpha));
	Caption(Hud, Text, Face(EFace::Caps, 58*S), X, Y, Light.CopyWithNewOpacity(Alpha));
	Hud.Stamp(TEXT("Rule"), X, Y+90*S, 560*S, 32*S, Gold.CopyWithNewOpacity(Alpha));
}

void FFellHints::Loading(AFellCombatHUD& Hud, int32 Width, int32 Height, const FFellLoadProgress& Progress)
{
	using namespace FellHintStyle;
	using EStage = FFellLoadProgress::EStage;
	Hud.DrawRect(Ink, 0, 0, Width, Height);
	const float S = FMath::Min(Height / 1080.f, Width / 650.f);
	const float X = Width*.5f, Y = Height*.46f;
	// Waiting for streaming pauses game time. The star dips once for each expanding ring.
	const float Phase = float(FMath::Frac(FPlatformTime::Seconds() / 2.4));
	const float Pulse = .5f + .5f*FMath::Cos(Phase * 2.f * UE_PI);
	Hud.Stamp(TEXT("Star"), X, Y-(76-14*Pulse)*S, 90*S, 135*S, Gold.CopyWithNewOpacity(.69f+.31f*Pulse));
	for (int32 I = 0; I < 2; ++I)
	{
		const float Wave = FMath::Frac(Phase+I*.5f);
		const float Alpha = (1.f-Wave)*FMath::SmoothStep(0.f,.12f,Wave);
		Hud.Stamp(TEXT("Wake"), X, Y+11*S, (75+300*Wave)*S, (15+57*Wave)*S, Gold.CopyWithNewOpacity(Alpha));
	}
	FText Heading;
	switch (Progress.Stage)
	{
	case EStage::Shaders: Heading = NSLOCTEXT("FellLoading","Shaders","Compiling shaders"); break;
	case EStage::Pipelines: Heading = NSLOCTEXT("FellLoading","Pipelines","Preparing graphics"); break;
	case EStage::Scene: Heading = NSLOCTEXT("FellLoading","Scene","Loading the landscape"); break;
	case EStage::Finishing: Heading = NSLOCTEXT("FellLoading","Finishing","Finishing touches"); break;
	}
	Caption(Hud, Heading, Face(EFace::Caps, 29*S), X, Y+89*S, Bone);

	const float Span = 436*S, Left = X-Span*.5f, Track = Y+145*S;
	Hud.DrawRect(Gold.CopyWithNewOpacity(.24f), Left, Track-2*S, Span, 4*S);
	Hud.Stamp(TEXT("Star"), Left-14*S, Track, 9*S, 13*S, Gold);
	Hud.Stamp(TEXT("Star"), Left+Span+14*S, Track, 9*S, 13*S, Gold);
	const bool bCounted = Progress.Remaining > 0 && Progress.Peak > 0;
	if (bCounted)
	{
		const float Fraction = 1.f - float(Progress.Remaining) / Progress.Peak;
		const float End = Left + Span*Fraction;
		Hud.DrawRect(Gold, Left, Track-2*S, Span*Fraction, 4*S);
		Hud.Stamp(TEXT("Star"), End, Track, 14*S, 21*S, Light);
		const FText Detail = FText::Format(NSLOCTEXT("FellLoading","Remaining","{0} remaining   ·   {1}"),
			FText::AsNumber(Progress.Remaining), FText::AsPercent(FMath::FloorToInt(100.f*Fraction) / 100.0));
		Caption(Hud, Detail, Face(EFace::Italic, 20*S), X, Y+187*S, Silver);
	}
	else
	{
		// Uploads and the final render fence have no reliable work count.
		const float Center = Left+Span*(.1f+.8f*Pulse);
		Hud.DrawRect(Gold.CopyWithNewOpacity(.65f), Center-Span*.1f, Track-2*S, Span*.2f, 4*S);
		Hud.Stamp(TEXT("Star"), Center, Track, 14*S, 21*S, Light);
	}
}
