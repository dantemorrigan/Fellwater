#include "FellInterface.h"

#include "Brushes/SlateImageBrush.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"

namespace FellUI
{
	FString FontPath(EFace Face)
	{
		const TCHAR* Files[] = {
			TEXT("Alegreya-Medium.ttf"), TEXT("Alegreya-MediumItalic.ttf"),
			TEXT("AlegreyaSC-Medium.ttf"), TEXT("Alegreya-Bold.ttf")
		};
		static_assert(UE_ARRAY_COUNT(Files) == int(EFace::Count));
		return FPaths::ProjectContentDir() / TEXT("MenuFonts/Alegreya") / Files[int(Face)];
	}

	FSlateFontInfo Type(EFace Face, float Size, int32 Tracking)
	{
		static TSharedPtr<const FCompositeFont> Cache[int(EFace::Count)];
		auto& Family = Cache[int(Face)];
		if (!Family)
		{
			Family = MakeShared<FCompositeFont>(FName(TEXT("Regular")), FontPath(Face),
				EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
		FSlateFontInfo Font(Family, Size);
		Font.LetterSpacing = Tracking;
		return Font;
	}

	const FSlateBrush* Art(FName Name)
	{
		// SImage borrows its brush, and adding a new symbol can relocate a TMap entry.
		static TMap<FName, TUniquePtr<FSlateVectorImageBrush>> Brushes;
		auto& Brush = Brushes.FindOrAdd(Name);
		if (!Brush)
		{
			const FString Path = FPaths::ProjectContentDir() / TEXT("Interface") / (Name.ToString() + TEXT(".svg"));
			Brush = MakeUnique<FSlateVectorImageBrush>(Path, FVector2f(40,40));
		}
		return Brush.Get();
	}
}
