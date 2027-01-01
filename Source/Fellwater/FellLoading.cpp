#include "FellLoading.h"

#include "Brushes/SlateDynamicImageBrush.h"
#include "Engine/Texture2D.h"
#include "FellCombatHUD.h"
#include "FellInterface.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "MoviePlayer.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Widgets/SLeafWidget.h"

namespace FellLoading
{
	const FVector2f AtlasSize(1800, 1552);

	static float Scale(float Width, float Height)
	{
		return FellUI::CanvasScale(Width, Height) * .75f;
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
		const FVector2f Still(640, 400), Water(360, 64);
		const FVector2f WaterUV(Water.X * (Frame % 5), Still.Y + Water.Y * (Frame / 5));

		// Sample an empty patch of the atlas so the margins use the same gamma as the art.
		Tile(FVector2f::ZeroVector, FVector2f(Width, Height), FVector2f(4, 4), FVector2f(4, 4));
		Tile(Center - Still * (.5f * S), Still * S, FVector2f::ZeroVector, Still);
		Tile(Center + FVector2f(-Water.X * .5f, 18) * S, Water * S, WaterUV, Water);
	}

	// The game thread cannot draw its HUD while Unreal is replacing the world.
	class SMapLoading : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMapLoading) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, FName Path)
		{
			Atlas = MakeShared<FSlateDynamicImageBrush>(Path, AtlasSize);
			ForceVolatile(true);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			// Slate applies the window DPI transform to these local coordinates.
			// At 1440p the final boxes land on whole pixels, one texel per pixel.
			const FVector2f Size = Geometry.GetLocalSize();
			FellLoading::Paint(Size.X, Size.Y, [&](FVector2f Position, FVector2f Extent, FVector2f UV, FVector2f Span)
			{
				FSlateBrush Brush = *Atlas;
				Brush.SetUVRegion(FBox2f(UV / AtlasSize, (UV + Span) / AtlasSize));
				FSlateDrawElement::MakeBox(Out, Layer++, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Position)),
					&Brush);
			});
			return Layer - 1;
		}

	private:
		TSharedPtr<FSlateDynamicImageBrush> Atlas;
	};

	void PrepareMap()
	{
		const FName Path(*(FPaths::ProjectContentDir() / TEXT("Interface/Canvas/Loading.png")));
		// Upload on the game thread before the loading thread starts painting.
		if (FSlateApplication::Get().GetRenderer()->GenerateDynamicImageResource(Path) == FIntPoint::ZeroValue) { return; }
		FLoadingScreenAttributes Screen;
		Screen.WidgetLoadingScreen = SNew(SMapLoading, Path);
		GetMoviePlayer()->SetupLoadingScreen(Screen);
	}

	void Draw(AFellCombatHUD& Hud, UTexture2D* Atlas, float Width, float Height)
	{
		if (!Atlas)
		{
			// Cover the warm-up cameras even if the interface files are missing.
			Hud.DrawRect(FellUI::Ink, 0, 0, Width, Height);
			const FString Label = NSLOCTEXT("FellLoading", "Pipelines", "Preparing graphics").ToString();
			float W, H;
			Hud.GetTextSize(Label, W, H);
			Hud.DrawText(Label, FellUI::Bone, (Width - W) * .5f, (Height - H) * .5f);
			return;
		}
		Paint(Width, Height, [&](FVector2f Position, FVector2f Extent, FVector2f UV, FVector2f Span)
		{
			const FVector2f Origin = UV / AtlasSize;
			const FVector2f Size = Span / AtlasSize;
			Hud.DrawTexture(Atlas, Position.X, Position.Y, Extent.X, Extent.Y, Origin.X, Origin.Y,
				Size.X, Size.Y, FLinearColor::White, BLEND_Opaque);
		});
	}
}
