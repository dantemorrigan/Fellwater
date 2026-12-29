#include "FellHints.h"

#include "Engine/Font.h"
#include "FellCombatHUD.h"
#include "FellInterface.h"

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
