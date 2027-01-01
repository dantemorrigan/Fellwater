#include "FellMenu.h"

#include "FellInterface.h"
#include "FellSoundscape.h"
#include "Fellwater.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FellImageCalibration"

namespace
{
	using namespace FellUI;
	constexpr int32 PreviewRow = 3, ResetRow = 4, ContinueRow = 5;

	// Slate draws after scene calibration. Only these test patches mirror the display curve.
	class SFellTestPattern final : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SFellTestPattern) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&, int32 Channel, const FFellCalibration* Values)
		{
			Index = Channel;
			Curve = Values;
			ForceVolatile(true);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return {440, 240}; }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const float W = Geometry.GetLocalSize().X;
			const float H = Geometry.GetLocalSize().Y;
			auto Area = [&](float X, float Y, float Width, float Height)
			{
				return Geometry.ToPaintGeometry(FVector2f(Width, Height), FSlateLayoutTransform(FVector2f(X, Y)));
			};
			auto Gray = [&](int32 Code)
			{
				const uint8 V = uint8(FMath::RoundToInt(255.f * Curve->Map(Code / 255.f)));
				return FLinearColor::FromSRGBColor(FColor(V, V, V));
			};
			auto Box = [&](int32 Z, FPaintGeometry Rect, FLinearColor Tint)
			{
				FSlateDrawElement::MakeBox(Out, Layer + Z, Rect, FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Tint);
			};
			if (Index == 0)
			{
				Box(0, Area(0, 0, W, H), FLinearColor::Black);
				FSlateDrawElement::MakeBox(Out, Layer + 1, Area(.18f*W, .11f*H, .64f*W, .61f*H),
					Art(TEXT("Egrets")), ESlateDrawEffect::None, Gray(13));
				for (int32 I = 0; I < 5; ++I) { Box(1, Area(I*W/5, .84f*H, W/5, .16f*H), Gray(I*6)); }
			}
			else if (Index == 1)
			{
				for (int32 I = 0; I < 5; ++I) { Box(0, Area(I*W/5, 0, W/5, H), Gray(231 + I*6)); }
			}
			else
			{
				// The outer bands are an uncorrected reference for the adjustable centre.
				Box(0, Area(0, 0, W, H), FLinearColor::FromSRGBColor(FColor(128,128,128)));
				Box(1, Area(W/3, 0, W/3, H), Gray(128));
				TArray<FSlateGradientStop> Stops;
				for (int32 I = 0; I <= 32; ++I) { Stops.Emplace(FVector2f(I*W/32, 0), Gray(FMath::Min(I*8,255))); }
				FSlateDrawElement::MakeGradient(Out, Layer+2, Area(0, .7f*H, W, .3f*H), MoveTemp(Stops), Orient_Vertical);
			}
			return Layer+2;
		}
	private:
		int32 Index = 0;
		const FFellCalibration* Curve = nullptr;
	};

	const FSliderStyle& CalibrationSlider()
	{
		static const FSliderStyle Style = []()
		{
			FSlateBrush Handle = *Art(TEXT("Fader"));
			Handle.SetImageSize(FVector2f(26,36));
			const auto& Line = *FCoreStyle::Get().GetBrush("WhiteBrush");
			FSliderStyle Slider;
			Slider.SetNormalThumbImage(Handle).SetHoveredThumbImage(Handle);
			Slider.SetNormalBarImage(Line).SetHoveredBarImage(Line).SetBarThickness(2);
			return Slider;
		}();
		return Style;
	}
}

void SFellMenu::ShowCalibration(int32 Focus)
{
	using namespace FellUI;
	BeginPage(EPage::Calibration);
	Selected = Focus;
	const FText Labels[] = { LOCTEXT("Black", "Black level"), LOCTEXT("White", "White level"), LOCTEXT("Gamma", "Gamma") };
	const FText Instructions[] = {
		LOCTEXT("BlackGuide", "Lower the level until the birds are barely visible against the black background."),
		LOCTEXT("WhiteGuide", "Keep all five light bands distinct, including the two brightest on the right."),
		LOCTEXT("GammaGuide", "Match the centre grey to the sides. Check for a smooth gradient below.")
	};
	auto Columns = SNew(SHorizontalBox);
	for (int32 Row = 0; Row < 3; ++Row)
	{
		auto& Curve = Draft.Calibration;
		int32* Value = Row == 0 ? &Curve.Black : Row == 1 ? &Curve.White : &Curve.Gamma;
		const int32 Base = Row == 2 ? 180 : -10;
		const int32 Step = Row == 2 ? 5 : 1;
		const int32 Range = Row == 2 ? 80 : 20;
		Columns->AddSlot().Padding(20,0)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0,0,0,15)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().VAlign(VAlign_Center)
				[ SNew(STextBlock).Font(Type(EFace::Caps,31,55)).Text(Labels[Row]).ColorAndOpacity_Lambda([this,Row] { return FSlateColor(Row == Selected ? Gold : Light); }) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Type(EFace::Book,30)).ColorAndOpacity(Gold)
					.Text_Lambda([Row,Value]
					{
						if (Row != 2) { return FText::AsNumber(*Value); }
						FNumberFormattingOptions Format;
						Format.SetMinimumFractionalDigits(2).SetMaximumFractionalDigits(2);
						return FText::AsNumber(*Value / 100.f, &Format);
					})
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
				.ContentPadding(0).IsFocusable(false).HAlign(HAlign_Fill)
				.OnClicked_Lambda([this,Row] { SelectRow(Row); return FReply::Handled(); })
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(2)
					.BorderBackgroundColor_Lambda([this,Row] { return FSlateColor(Selected == Row ? Gold : Silver.CopyWithNewOpacity(.26f)); })
					[ SNew(SFellTestPattern, Row, &Curve) ]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0,20,0,14)
			[
				SNew(SSlider).IsFocusable(false).Style(&CalibrationSlider()).IndentHandle(true)
				.SliderHandleColor(Gold).SliderBarColor_Lambda([this,Row] { return FSlateColor(Selected == Row ? Gold : Silver.CopyWithNewOpacity(.58f)); })
				.Value_Lambda([Value,Base,Range] { return float(*Value - Base) / Range; })
				.OnMouseCaptureBegin_Lambda([this,Row] { SelectRow(Row); })
				.OnValueChanged_Lambda([Value,Base,Step,Range](float V) { *Value = Base + Step * FMath::RoundToInt(V * Range / Step); })
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).HeightOverride(106)
				[ SNew(STextBlock).Text(Instructions[Row]).AutoWrapText(true).Font(Type(EFace::Book,22)).ColorAndOpacity(Bone) ]
			]
		];
	}

	auto Action = [this](int32 Row, FName Mark, FText Label)
	{
		return SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
			.IsFocusable(false).Cursor(EMouseCursor::Hand).ContentPadding(0)
			.OnHovered_Lambda([this,Row] { HoveredRow = Row; })
			.OnUnhovered_Lambda([this,Row] { if (HoveredRow == Row) { HoveredRow = INDEX_NONE; } })
			.OnClicked_Lambda([this,Row] { CalibrationAction(Row); return FReply::Handled(); })
			[
				SNew(SBorder).BorderImage(Art(TEXT("Selection"))).Padding(28,10)
				.BorderBackgroundColor_Lambda([this,Row] { return FSlateColor(Selected == Row ? FLinearColor::White : FLinearColor::Transparent); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[ SNew(SBox).WidthOverride(36).HeightOverride(36)[ SNew(SImage).Image(Art(Mark)).ColorAndOpacity(Gold) ] ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(15,0,0,0)
					[ SNew(STextBlock).Text(Label).Font(Type(EFace::Caps,28,60)).ColorAndOpacity(Row == ContinueRow ? Gold : Light) ]
				]
			];
	};
	auto Footer = SNew(SHorizontalBox);
	if (!bFirstCalibration) { Footer->AddSlot().AutoWidth()[ Action(6, TEXT("Marks/Back"), LOCTEXT("Back","Back")) ]; }
	Footer->AddSlot().FillWidth(1)[ SNew(SBox) ];
	Footer->AddSlot().AutoWidth()[ Action(PreviewRow, TEXT("Marks/Display"), LOCTEXT("Preview","Preview")) ];
	Footer->AddSlot().AutoWidth().Padding(12,0)[ Action(ResetRow, TEXT("Marks/Defaults"), LOCTEXT("Reset","Reset")) ];
	Footer->AddSlot().AutoWidth()[ Action(ContinueRow, TEXT("Marks/Apply"),
		bFirstCalibration ? LOCTEXT("Continue","Continue") : LOCTEXT("UseLevels","Use settings")) ];

	Page->SetContent(
		SNew(SBox).Padding(104,42).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink.CopyWithNewOpacity(.96f)).Padding(65,52)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(20,0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[ SNew(SBox).WidthOverride(160).HeightOverride(84)[ SNew(SImage).Image(Art(TEXT("Egrets"))).ColorAndOpacity(Gold) ] ]
					+ SHorizontalBox::Slot().Padding(35,0).VAlign(VAlign_Center)
					[ SNew(STextBlock).Font(Type(EFace::Caps,49,60)).Text(LOCTEXT("Heading","Image calibration")).ColorAndOpacity(Light) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ KeyGuide() ]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,22,0,44)
				[ SNew(STextBlock).Font(Type(EFace::Italic,24)).Text_Lambda([this]
					{
						return Message.IsEmpty() ? LOCTEXT("Guide","Adjust the image in your usual lighting. Preview the scene before you continue.") : Message;
					}).ColorAndOpacity(Silver) ]
				+ SVerticalBox::Slot().AutoHeight()[ Columns ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0,12,0,14).HAlign(HAlign_Center)
				[ SNew(SBox).WidthOverride(920).HeightOverride(37)[ SNew(SImage).Image(Art(TEXT("Rule"))).ColorAndOpacity(Gold.CopyWithNewOpacity(.67f)) ] ]
				+ SVerticalBox::Slot().AutoHeight()[ Footer ]
			]
		]);
}

void SFellMenu::CalibrationAction(int32 Row)
{
	using namespace FellUI;
	if (!Walker.IsValid()) { return; }
	Walker->Soundscape->MenuClick(true);
	if (Row < PreviewRow) { SelectRow(Row + 1); return; }
	if (Row == ResetRow)
	{
		Draft.Calibration = FFellCalibration();
		Selected = ResetRow;
		return;
	}
	if (Row == PreviewRow)
	{
		BeginPage(EPage::Preview);
		Walker->ApplyCalibration(Draft.Calibration);
		Page->SetContent(
			SNew(SBox).VAlign(VAlign_Bottom).HAlign(HAlign_Center).Padding(0,0,0,58)
			[
				SNew(SButton).ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
				.IsFocusable(false).OnClicked_Lambda([this] { LeaveCalibration(false); return FReply::Handled(); })
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink.CopyWithNewOpacity(.9f)).Padding(36,14)
					[
						SNew(STextBlock).Font(Type(EFace::Caps,25,60)).ColorAndOpacity(Gold)
						.Text_Lambda([this] { return bGamepad ? LOCTEXT("ReturnPad","B    Return to calibration") : LOCTEXT("Return","Esc    Return to calibration"); })
					]
				]
			]);
		return;
	}
	LeaveCalibration(Row == ContinueRow);
}

void SFellMenu::LeaveCalibration(bool bSave)
{
	if (!Walker.IsValid()) { return; }
	if (Current == EPage::Preview)
	{
		Walker->ApplyCalibration(Walker->Settings->Calibration);
		ShowCalibration(PreviewRow);
		return;
	}
	if (bFirstCalibration && !bSave) { return; }
	if (bFirstCalibration)
	{
		Draft.Calibration.Confirm();
		if (!Draft.Calibration.bComplete)
		{
			Message = LOCTEXT("CalibrationWriteError","Could not save calibration. Check the user settings file and try again.");
			return;
		}
		Walker->Settings->Calibration = Draft.Calibration;
		Walker->ApplyCalibration(Draft.Calibration);
		bFirstCalibration = false;
		ShowHome();
	}
	else
	{
		if (bSave) { Draft.Calibration.bComplete = true; }
		else { Draft.Calibration = PreviousCalibration; }
		ShowSettings(true);
		Selected = FFellSettings::ImageCalibration;
	}
}

FReply SFellMenu::HandleCalibrationKey(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	const bool bAccept = Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom;
	const bool bBack = Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right;
	if (!Event.IsRepeat() && (bBack || (bAccept && Current == EPage::Preview))) { LeaveCalibration(false); }
	else if (Current == EPage::Calibration)
	{
		const int32 Total = bFirstCalibration ? 6 : 7;
		if (Key == EKeys::Home) { SelectRow(0); }
		else if (Key == EKeys::End) { SelectRow(ContinueRow); }
		else if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up) { SelectRow((Selected + Total - 1) % Total); }
		else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down) { SelectRow((Selected + 1) % Total); }
		else if (bAccept && !Event.IsRepeat()) { CalibrationAction(Selected); }
		else
		{
			const bool bLeft = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left;
			const bool bRight = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right;
			if (!bLeft && !bRight) { return FReply::Unhandled(); }
			const int32 Step = bRight ? 1 : -1;
			auto& Values = Draft.Calibration;
			if (Selected == 0) { Values.Black = FMath::Clamp(Values.Black + Step, -10, 10); }
			else if (Selected == 1) { Values.White = FMath::Clamp(Values.White + Step, -10, 10); }
			else if (Selected == 2) { Values.Gamma = FMath::Clamp(Values.Gamma + 5 * Step, 180, 260); }
			else if (Selected == 6) { SelectRow(bRight ? PreviewRow : ContinueRow); }
			else if (Selected == PreviewRow && bLeft && !bFirstCalibration) { SelectRow(6); }
			else { SelectRow(FMath::Clamp(Selected + Step, PreviewRow, ContinueRow)); }
		}
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
