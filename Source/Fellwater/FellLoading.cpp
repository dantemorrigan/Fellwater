#include "FellLoading.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Engine/Texture2D.h"
#include "FellCombatHUD.h"
#include "FellInterface.h"
#include "FellWarmup.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "MoviePlayer.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/SLeafWidget.h"

namespace FellLoading
{
	const FVector2f AtlasSize(1800, 1552);
	constexpr float CaptionPoints = 35.f;
	const FLinearColor Lettering = FLinearColor::FromSRGBColor(FColor(239, 228, 207));
	const FLinearColor Track = FLinearColor::FromSRGBColor(FColor(80, 72, 59));
	const FLinearColor Highlight = FLinearColor::FromSRGBColor(FColor(244, 206, 153));

	static FText Caption(bool bGraphics)
	{
		return bGraphics ? NSLOCTEXT("FellLoading", "Graphics", "Preparing Graphics")
			: NSLOCTEXT("FellLoading", "Loading", "Loading");
	}

	static float Scale(float Width, float Height)
	{
		return FMath::Min(Width / 2560.f, Height / 1440.f);
	}

	float CaptionY(float Width, float Height)
	{
		return Height * .5f + 131.f * Scale(Width, Height);
	}

	// Use the same clock and pixel coordinates on both sides of OpenLevel.
	// Tools/loading_art.py stores the still and only the 90 moving water strips.
	template<typename TDraw>
	void Paint(float Width, float Height, TDraw Tile)
	{
		const float S = Scale(Width, Height);
		const FVector2f Center(Width * .5f, Height * .5f);
		const int32 Frame = int32(FMath::Fmod(FPlatformTime::Seconds() * 25., 90.));
		// The original 640 x 400 still includes a caption below the water.
		// Keep its origin and sample just the illustration, as in CacheWindow.
		const FVector2f Art(640, 290), Water(360, 64);
		const FVector2f WaterUV(Water.X * (Frame % 5), 400 + Water.Y * (Frame / 5));

		// Sample an empty patch of the atlas so the margins use the same gamma as the art.
		Tile(FVector2f::ZeroVector, FVector2f(Width, Height), FVector2f(4, 4), FVector2f(4, 4));
		Tile(Center - FVector2f(320, 200) * S, Art * S, FVector2f::ZeroVector, Art);
		Tile(Center + FVector2f(-Water.X * .5f, 18) * S, Water * S, WaterUV, Water);
	}

	template<typename TDraw>
	void PaintBar(float Width, float Height, TOptional<float> Progress, TDraw Rect)
	{
		const float S = Scale(Width, Height);
		const float W = 360.f * S;
		const float H = FMath::Max(1.f, 4.f * S);
		const FVector2f Origin((Width - W) * .5f, Height * .5f + 186.f * S - H * .5f);
		Rect(Origin, FVector2f(W, H), Track);
		if (Progress.IsSet())
		{
			const float Filled = W * Progress.GetValue();
			if (Filled > 0.f) { Rect(Origin, FVector2f(Filled, H), Highlight); }
			return;
		}
		// Both rendering paths sample the same clock across the map handoff.
		const float Phase = .5f - .5f * float(FMath::Cos(FPlatformTime::Seconds() * UE_DOUBLE_PI / 1.6));
		Rect(Origin + FVector2f(.76f * W * Phase, 0), FVector2f(.24f * W, H), Highlight);
	}

	// The game thread cannot draw its HUD while Unreal is replacing the world.
	class SMapLoading : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMapLoading) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, FName Path)
		{
			if (!Path.IsNone()) { Atlas = MakeShared<FSlateDynamicImageBrush>(Path, AtlasSize); }
			// Resolve text and measure it before the loading thread starts. OpenLevel
			// has no reliable total, and polling the package loader here can block it.
			const FText Text = Caption(false);
			Label = Text.ToString();
			Font = FellUI::Type(FellUI::EFace::Caps, CaptionPoints);
			LabelSize = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
			ForceVolatile(true);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			// Slate applies the window DPI transform to these local coordinates.
			// At 1440p the final boxes land on whole pixels, one texel per pixel.
			const FVector2f Size = Geometry.GetLocalSize();
			auto Rect = [&](FVector2f Position, FVector2f Extent, FLinearColor Color)
			{
				FSlateDrawElement::MakeBox(Out, Layer++, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Position)),
					&Solid, ESlateDrawEffect::None, Color);
			};
			if (Atlas)
			{
				FellLoading::Paint(Size.X, Size.Y, [&](FVector2f Position, FVector2f Extent, FVector2f UV, FVector2f Span)
				{
					FSlateBrush Brush = *Atlas;
					Brush.SetUVRegion(FBox2f(UV / AtlasSize, (UV + Span) / AtlasSize));
					FSlateDrawElement::MakeBox(Out, Layer++, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Position)), &Brush);
				});
			}
			else { Rect(FVector2f::ZeroVector, Size, FellUI::Ink); }
			const float S = Scale(Size.X, Size.Y);
			const FVector2f Center(Size.X * .5f, CaptionY(Size.X, Size.Y));
			const FSlateLayoutTransform Layout(S, Center - LabelSize * (.5f * S));
			FSlateDrawElement::MakeText(Out, Layer++, Geometry.ToPaintGeometry(LabelSize, Layout),
				Label, Font, ESlateDrawEffect::None, Lettering);
			PaintBar(Size.X, Size.Y, {}, Rect);
			return Layer - 1;
		}

	private:
		TSharedPtr<FSlateDynamicImageBrush> Atlas;
		FSlateColorBrush Solid{FLinearColor::White};
		FString Label;
		FSlateFontInfo Font;
		FVector2f LabelSize;
	};

	void PrepareMap()
	{
		const FName Path(*(FPaths::ProjectContentDir() / TEXT("Interface/Canvas/Loading.png")));
		// Upload on the game thread before the loading thread starts painting.
		const bool bLoaded = FSlateApplication::Get().GetRenderer()->GenerateDynamicImageResource(Path) == FIntPoint(1800, 1552);
		FLoadingScreenAttributes Screen;
		Screen.WidgetLoadingScreen = SNew(SMapLoading, bLoaded ? Path : FName());
		GetMoviePlayer()->SetupLoadingScreen(Screen);
		UE_LOG(LogTemp, Verbose, TEXT("Map loading: Slate overlay ready, atlas %d"), int32(bLoaded));
	}

	void Draw(AFellCombatHUD& Hud, UTexture2D* Atlas, float Width, float Height, const FFellWarmup* Warmup)
	{
		if (Atlas && Atlas->GetSizeX() == 1800 && Atlas->GetSizeY() == 1552)
		{
			Paint(Width, Height, [&](FVector2f Position, FVector2f Extent, FVector2f UV, FVector2f Span)
			{
				const FVector2f Origin = UV / AtlasSize;
				const FVector2f Size = Span / AtlasSize;
				Hud.DrawTexture(Atlas, Position.X, Position.Y, Extent.X, Extent.Y, Origin.X, Origin.Y,
					Size.X, Size.Y, FLinearColor::White, BLEND_Opaque);
			});
		}
		else
		{
			// Cover the warm-up cameras even if the interface files are missing.
			Hud.DrawRect(FellUI::Ink, 0, 0, Width, Height);
		}
		const FString Label = Caption(Warmup && Warmup->PreparingGraphics()).ToString();
		UFont* Font = FellHintStyle::Face(FellUI::EFace::Caps, CaptionPoints * Scale(Width, Height));
		float W, H;
		Hud.GetTextSize(Label, W, H, Font);
		Hud.DrawText(Label, Lettering, FMath::RoundToFloat((Width - W) * .5f),
			FMath::RoundToFloat(CaptionY(Width, Height) - H * .5f), Font);
		PaintBar(Width, Height, Warmup ? Warmup->StageProgress() : TOptional<float>(), [&](FVector2f Position, FVector2f Extent, FLinearColor Color)
		{
			Hud.DrawRect(Color, Position.X, Position.Y, Extent.X, Extent.Y);
		});
	}
}
