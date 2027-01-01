#include "FellMenu.h"

#include "FellInterface.h"
#include "FellLevel.h"
#include "FellSoundscape.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCanvas.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "FellMenu"

namespace FellMenuStyle
{
	using namespace FellUI;

	const FButtonStyle* FlatButton()
	{
		return &FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder");
	}

	TSharedRef<SWidget> Ornament(FName Name, float Width, float Height, FLinearColor Tint)
	{
		return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
		[
			SNew(SImage).Image(Art(Name)).ColorAndOpacity(Tint)
		];
	}

	class SFellVeil : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SFellVeil) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&) {}
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const float W = Geometry.GetLocalSize().X;
			const float H = Geometry.GetLocalSize().Y;
			const FPaintGeometry Area = Geometry.ToPaintGeometry();
			FSlateDrawElement::MakeGradient(Out, Layer, Area, {
				{FVector2f(0,0), Ink},
				{FVector2f(W*.22f,0), Ink.CopyWithNewOpacity(.96f)},
				{FVector2f(W*.37f,0), Ink.CopyWithNewOpacity(.85f)},
				{FVector2f(W*.55f,0), Ink.CopyWithNewOpacity(.38f)},
				{FVector2f(W*.73f,0), Ink.CopyWithNewOpacity(.035f)},
				{FVector2f(W,0), Ink.CopyWithNewOpacity(.12f)}}, Orient_Vertical);
			FSlateDrawElement::MakeGradient(Out, Layer+1, Area, {
				{FVector2f(0,0), Ink.CopyWithNewOpacity(.50f)},
				{FVector2f(0,H*.28f), Ink.CopyWithNewOpacity(.04f)},
				{FVector2f(0,H*.63f), Ink.CopyWithNewOpacity(0)},
				{FVector2f(0,H), Ink.CopyWithNewOpacity(.91f)}}, Orient_Horizontal);
			return Layer+1;
		}
	};

	TSharedRef<SWidget> Legend(FText Key, FText Label, bool bPad)
	{
		const bool bDirection = Key.IsEmpty();
		const float Width = bPad ? 38.f : (Key.ToString().Len() > 3 ? 101.f : 70.f);
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(Width).HeightOverride(38)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[ SNew(SImage).Image(Art(bDirection ? TEXT("DPad") : bPad ? TEXT("Pad") : TEXT("Key"))).ColorAndOpacity(Gold) ]
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0,0,0,2)
					[ SNew(STextBlock).Text(Key).Font(Type(EFace::Key, 16)).ColorAndOpacity(Light) ]
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(13,0,0,0).VAlign(VAlign_Center)
			[ SNew(STextBlock).Text(Label).Font(Type(EFace::Book,19)).ColorAndOpacity(Bone) ];
	}
}

void SFellMenu::Construct(const FArguments&, AFellwaterWalker* InWalker)
{
	Walker = InWalker;
	if (InWalker->bAtTitle) { InWalker->Soundscape->PauseTitleAmbience(true); }
	bGamepad = InWalker->bPadInput;
	Quill = SNew(SBox).WidthOverride(76).HeightOverride(76)
	[
		SNew(SImage).Image(FellUI::Art(TEXT("Quill"))).Visibility_Lambda([this]
		{
			return bGamepad ? EVisibility::Hidden : EVisibility::HitTestInvisible;
		})
	];
	SetCursor(EMouseCursor::Default);
	ChildSlot
	[
		SNew(SBackgroundBlur).BlurStrength_Lambda([this]
		{
			if (Current == EPage::Preview) { return 0.f; }
			if (Current == EPage::Settings || Current == EPage::Controls || Current == EPage::Calibration) { return 6.f; }
			return Walker.IsValid() && Walker->bAtTitle ? 0.f : 2.8f;
		}).Padding(0)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SHorizontalBox).Visibility(EVisibility::HitTestInvisible)
				+ SHorizontalBox::Slot().FillWidth(.22f)[ SNew(SBox) ]
				+ SHorizontalBox::Slot().FillWidth(.78f)
				[
					SNew(SScaleBox).Stretch(EStretch::ScaleToFill).HAlign(HAlign_Center).VAlign(VAlign_Center)
					.Clipping(EWidgetClipping::ClipToBounds)
					[ SAssignNew(Landscapes, SOverlay) ]
				]
			]
			+ SOverlay::Slot()[ SNew(FellMenuStyle::SFellVeil).Visibility_Lambda([this]
			{
				return Current == EPage::Preview ? EVisibility::Hidden : EVisibility::HitTestInvisible;
			}) ]
			+ SOverlay::Slot()
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(1920.f / FellUI::MenuScale).HeightOverride(1080.f / FellUI::MenuScale)
					.HAlign(HAlign_Center).VAlign(VAlign_Center)
					[ SAssignNew(Page, SBox).WidthOverride(1920).HeightOverride(1080) ]
				]
			]
		]
	];
	bFirstCalibration = InWalker->bAtTitle && InWalker->GetWorld()->WorldType == EWorldType::Game
		&& !InWalker->Settings->Calibration.bComplete && InWalker->Settings->Enabled(FFellSettings::ImageCalibration);
#if !UE_BUILD_SHIPPING
	// Other standalone review scripts start on the title page and never complete onboarding.
	const TCHAR* Args = FCommandLine::Get();
	if (FParse::Param(Args, TEXT("GraphicsAudit"))) { bFirstCalibration = false; }
	FString Token;
	while (bFirstCalibration && FParse::Token(Args, Token, false))
	{
		if (Token.StartsWith(TEXT("-")) && Token.EndsWith(TEXT("Review")) && !Token.Equals(TEXT("-CalibrationReview"), ESearchCase::IgnoreCase))
		{
			bFirstCalibration = false;
		}
	}
#endif
	if (bFirstCalibration)
	{
		Draft = *InWalker->Settings;
		ShowCalibration();
	}
	else { ShowHome(); }
}

void SFellMenu::BeginPage(EPage PageType)
{
	Current = PageType;
	Actions.Reset();
	Selected = 0;
	HoveredRow = INDEX_NONE;
	Message = FText::GetEmpty();
}

TSharedRef<SWidget> SFellMenu::KeyGuide() const
{
	using FellMenuStyle::Legend;
	const bool bSettings = Current == EPage::Settings || Current == EPage::Calibration;
	const bool bBack = Current != EPage::Home && !(Current == EPage::Calibration && bFirstCalibration);
	auto Guide = SNew(SOverlay);
	for (bool bPad : {false, true})
	{
		auto Keys = SNew(SHorizontalBox);
		const FText Direction = bSettings ? LOCTEXT("Adjust","Adjust") : LOCTEXT("Navigate","Navigate");
		Keys->AddSlot().AutoWidth().Padding(0,0,36,0)
		[
			Legend(bPad ? FText::GetEmpty() : (bSettings ? INVTEXT("A / D") : INVTEXT("W / S")), Direction, bPad)
		];
		Keys->AddSlot().AutoWidth()
		[
			Legend(bPad ? INVTEXT("A") : LOCTEXT("EnterKey","Enter"), LOCTEXT("Select","Select"), bPad)
		];
		if (bBack || !Walker->bAtTitle)
		{
			Keys->AddSlot().AutoWidth().Padding(36,0,0,0)
			[
				Legend(bPad ? INVTEXT("B") : LOCTEXT("EscapeKey","Esc"),
					bBack ? LOCTEXT("Back","Back") : LOCTEXT("Resume","Resume"), bPad)
			];
		}
		Keys->SetVisibility(TAttribute<EVisibility>::CreateLambda([this, bPad]
		{
			return bGamepad == bPad ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		}));
		Guide->AddSlot()[ Keys ];
	}
	return Guide;
}

TSharedRef<SWidget> SFellMenu::Button(EAction Action, FText Text, FName Icon)
{
	using namespace FellUI;
	const bool bSmall = Current == EPage::Settings || Current == EPage::Controls;
	const float Height = bSmall ? 62.f : Current == EPage::Places ? 64.f : 82.f;
	const int32 Index = Actions.Add(Action) + (Current == EPage::Settings ? FFellSettings::Count : 0);
	const float Size = bSmall ? 32.f : 45.f;
	return SNew(SBox).HeightOverride(Height)
	[
		SNew(SButton).ButtonStyle(FellMenuStyle::FlatButton()).ContentPadding(0).IsFocusable(false)
		.Tag(Action == EAction::Apply ? FName(TEXT("ApplySettings")) : NAME_None)
		.HAlign(HAlign_Fill).VAlign(VAlign_Fill).Cursor(EMouseCursor::Hand)
		.OnHovered_Lambda([this, Index] { HoveredRow = Index; })
		.OnUnhovered_Lambda([this, Index] { if (HoveredRow == Index) { HoveredRow = INDEX_NONE; } })
		.OnClicked_Lambda([this, Action] { Activate(Action); return FReply::Handled(); })
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SImage).Image(Art(TEXT("Selection"))).Visibility_Lambda([this,Index]
				{
					return Selected == Index ? EVisibility::HitTestInvisible : EVisibility::Hidden;
				})
			]
			+ SOverlay::Slot().Padding(bSmall ? 32 : 76,0,0,0).VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(Size).HeightOverride(Size)
					[
						SNew(SImage).Image(Art(Icon)).ColorAndOpacity_Lambda([this, Index]
						{
							return FSlateColor(Selected == Index ? Gold : Silver.CopyWithNewOpacity(.86f));
						})
					]
				]
				+ SHorizontalBox::Slot().VAlign(VAlign_Center).Padding(bSmall ? 16 : 28,0,0,3)
				[
					SNew(STextBlock).Text(Text).Font(Type(EFace::Caps,bSmall ? 24 : 33,44))
					.ShadowOffset(FVector2D(0,2)).ShadowColorAndOpacity(Ink)
					.ColorAndOpacity_Lambda([this, Index] { return FSlateColor(Selected == Index ? Light : Bone); })
				]
			]
		]
	];
}

void SFellMenu::ShowHome(EAction Focus)
{
	BeginPage(EPage::Home);
	const bool bTitle = Walker->bAtTitle;
	const bool bEnemy = IsValid(Walker->Opponent);
	const bool bDuel = !bTitle && !Walker->Story;
	auto Choices = SNew(SVerticalBox);
	if (bTitle)
	{
		Choices->AddSlot().AutoHeight()[ Button(EAction::Play, LOCTEXT("Start","Start Demo"), TEXT("Marks/Story")) ];
		Choices->AddSlot().AutoHeight()[ Button(EAction::Explore, LOCTEXT("Explore","Free Exploration"), TEXT("Marks/Explore")) ];
		Choices->AddSlot().AutoHeight()[ Button(EAction::Duel, LOCTEXT("Duel","Duel Arena"), TEXT("Marks/Summon")) ];
	}
	else
	{
		Choices->AddSlot().AutoHeight()[ Button(EAction::Play, LOCTEXT("Resume","Resume"), TEXT("Marks/Resume")) ];
		if (Walker->bArena)
		{
			Choices->AddSlot().AutoHeight()[ Button(EAction::Duel, LOCTEXT("Rematch","Restart Duel"), TEXT("Marks/Summon")) ];
		}
		else if (bDuel)
		{
			Choices->AddSlot().AutoHeight()[ Button(EAction::Spawn, bEnemy ? LOCTEXT("Respawn","Respawn Enemy") : LOCTEXT("Spawn","Spawn Enemy"), TEXT("Marks/Summon")) ];
			if (bEnemy) { Choices->AddSlot().AutoHeight()[ Button(EAction::Remove, LOCTEXT("Remove","Remove Enemy"), TEXT("Marks/Banish")) ]; }
		}
		if (!Walker->bArena && Walker->CanRecover())
		{
			Choices->AddSlot().AutoHeight()[ Button(EAction::SafeGround, LOCTEXT("Unstuck","Unstuck"), TEXT("Marks/Explore")) ];
		}
	}
	Choices->AddSlot().AutoHeight().Padding(0,12,0,0)[ Button(EAction::Settings, LOCTEXT("Settings","Settings"), TEXT("Marks/Settings")) ];
	if (!bTitle) { Choices->AddSlot().AutoHeight()[ Button(EAction::Title, LOCTEXT("TitleMenu","Main Menu"), TEXT("Marks/Home")) ]; }
	Choices->AddSlot().AutoHeight()[ Button(EAction::Quit, LOCTEXT("Quit","Exit Game"), TEXT("Marks/Quit")) ];
	Selected = Actions.IndexOfByKey(Focus);
	ShowList(Choices, bTitle ? FText::GetEmpty() : bDuel ? LOCTEXT("Encounter","Encounter") : LOCTEXT("Pause","Paused"));
}

void SFellMenu::ShowPlaces()
{
	BeginPage(EPage::Places);
	if (Views.IsEmpty())
	{
		auto View = [this](EAction Action, const TCHAR* File)
		{
			const FString Path = FPaths::ProjectContentDir() / TEXT("Interface/Views") / File;
			FPreview& Preview = Views.AddDefaulted_GetRef();
			Preview.Place = Action;
			Preview.Brush = MakeShared<FSlateDynamicImageBrush>(FName(*Path), FVector2f(1920,1080));
			Landscapes->AddSlot()[ SAssignNew(Preview.Layer, SImage).Image(Preview.Brush.Get()).RenderOpacity(0.f) ];
		};
		View(EAction::Valley, TEXT("Valley.png"));
		View(EAction::Moonfall, TEXT("Chapel.png"));
		View(EAction::Hearth, TEXT("Hearth.png"));
		View(EAction::Blackwater, TEXT("Blackwater.png"));
		View(EAction::GreatHall, TEXT("GreatHall.png"));
		View(EAction::Stillreach, TEXT("Stillreach.png"));
		View(EAction::NPCRoom, TEXT("Shepherd.png"));
	}
	auto Choices = SNew(SVerticalBox);
	Choices->AddSlot().AutoHeight()[ Button(EAction::Valley, LOCTEXT("Valley","Fellwater Valley"), TEXT("Marks/Valley")) ];
	Choices->AddSlot().AutoHeight()[ Button(EAction::Moonfall, LOCTEXT("Moonfall","Moonfall Chapel"), TEXT("Marks/Chapel")) ];
	Choices->AddSlot().AutoHeight()[ Button(EAction::Hearth, LOCTEXT("Hearth","Hearth Vale"), TEXT("Marks/Hearth")) ];
	Choices->AddSlot().AutoHeight()[ Button(EAction::Blackwater, LOCTEXT("Blackwater","Blackwater Wood"), TEXT("Marks/Blackwater")) ];
	Choices->AddSlot().AutoHeight()[ Button(EAction::GreatHall, LOCTEXT("GreatHall","Blackspire Hall"), TEXT("Marks/Hearth")) ];
	Choices->AddSlot().AutoHeight()[ Button(EAction::Stillreach, LOCTEXT("Stillreach","Stillreach"), TEXT("Marks/Stillreach")) ];
	if (!UE_BUILD_SHIPPING || FPackageName::DoesPackageExist(TEXT("/Game/Lab/NPCRoom")))
	{
		Choices->AddSlot().AutoHeight()[ Button(EAction::NPCRoom, LOCTEXT("NPCRoom","Shepherd's Lane"), TEXT("Marks/Explore")) ];
	}
	Choices->AddSlot().AutoHeight().Padding(0,12,0,0)[ Button(EAction::Back, LOCTEXT("Back","Back"), TEXT("Marks/Back")) ];
	ShowList(Choices, LOCTEXT("Explore","Free Exploration"));
}

void SFellMenu::Tick(const FGeometry& Geometry, double Now, float Delta)
{
	SCompoundWidget::Tick(Geometry, Now, Delta);
	if (bTravelling) { return; }
	if (Walker.IsValid() && Walker->bAtTitle)
	{
		TitleScore.Tick(*Walker.Get(), EFellScore::Title, false, false, Delta);
	}
	if (Views.IsEmpty()) { return; }
	const EAction Target = Current == EPage::Places && Actions.IsValidIndex(Selected) ? Actions[Selected] : EAction::Back;
	const float Blend = 1.f - FMath::Exp(-20.f * FMath::Min(Delta, .05f));
	// Convert each preview's weight to opacity from front to back. A quick
	// change of direction keeps the current mix instead of flashing the glade.
	float Available = 1.f;
	for (int32 I = Views.Num() - 1; I >= 0; --I)
	{
		FPreview& Preview = Views[I];
		const float Goal = Preview.Place == Target ? 1.f : 0.f;
		Preview.Weight = FMath::Lerp(Preview.Weight, Goal, Blend);
		if (FMath::Abs(Goal - Preview.Weight) < .001f) { Preview.Weight = Goal; }
		Preview.Layer->SetRenderOpacity(Available > .001f ? FMath::Min(Preview.Weight / Available, 1.f) : 0.f);
		Available -= Preview.Weight;
	}
}

void SFellMenu::BeginTravel()
{
	bTravelling = true;
	const float Fade = TitleScore.FadeOut();
	if (Fade > 0.f) { TitleFadeEnd = FPlatformTime::Seconds() + Fade; }
	SetVisibility(EVisibility::HitTestInvisible);
}

void SFellMenu::LoadingDrawn()
{
	if (!Walker.IsValid() || GetVisibility() == EVisibility::Collapsed) { return; }
	// The HUD already covers this world. Let the music fade before OpenLevel
	// flushes audio. PostRender continues to call us while Slate is hidden.
	if (TitleFadeEnd > FPlatformTime::Seconds())
	{
		SetVisibility(EVisibility::Hidden);
		return;
	}
	SetVisibility(EVisibility::Collapsed);
	if (Destination.IsNone())
	{
		// Free exploration in the valley stays in the title world.
		Walker->Soundscape->PauseTitleAmbience(false);
		if (auto* Viewport = Walker->GetWorld()->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(AsShared());
		}
		Walker->Menu.Reset();
		return;
	}

	GEngine->OnTravelFailure().AddWeakLambda(Walker.Get(), [Weak = Walker](UWorld* World, ETravelFailure::Type, const FString&)
	{
		if (!Weak.IsValid() || Weak->GetWorld() != World || !Weak->Menu || !Weak->Menu->bTravelling) { return; }
		if (auto* Player = Weak->GetController<APlayerController>())
		{
			const auto& Menu = Weak->Menu;
			Menu->bTravelling = false;
			Menu->Destination = NAME_None;
			Menu->bStoryTravel = false;
			Menu->bInsideKeep = false;
			Menu->Message = LOCTEXT("MissingMap", "Level unavailable. Check the game files.");
			Menu->SetVisibility(EVisibility::Visible);
			if (!Weak->bAtTitle) { Player->SetPause(true); }
			Player->SetShowMouseCursor(true);
			Player->SetInputMode(FInputModeUIOnly().SetWidgetToFocus(Menu).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
		}
	});
	// OpenLevel queues travel for the next engine tick. Present this opaque
	// HUD first, then skip UE's redundant pre-unload viewport redraw.
	FString Options = bInsideKeep ? TEXT("quiet?InsideKeep") : bStoryTravel ? (bGamepad ? TEXT("quiet?Story?Pad") : TEXT("quiet?Story")) : TEXT("quiet");
	if (Destination == FName(FellLevel::Duel)) { Options = Walker->DuelOptions(bGamepad); }
	if (Destination == FName(FellLevel::Stillreach) && bGamepad) { Options += TEXT("?Pad"); }
	UGameplayStatics::OpenLevel(Walker.Get(), Destination, true, Options);
}

FText SFellMenu::Description() const
{
	if (!Message.IsEmpty() || !Walker.IsValid() || !Actions.IsValidIndex(Selected)) { return Message; }
	if (Current == EPage::ConfirmDisplay)
	{
		const int32 Remaining = FMath::Max(0, FMath::CeilToInt32(ConfirmUntil - FPlatformTime::Seconds()));
		return FText::Format(LOCTEXT("PreviewTimer", "{0} · {1}\nReverting in {2} s"),
			Draft.ValueText(FFellSettings::WindowMode), Draft.ValueText(FFellSettings::Resolution), Remaining);
	}
	switch (Actions[Selected])
	{
	case EAction::Play: return Walker->bAtTitle ? LOCTEXT("StoryDesc","Drive the empty highway to Green Forest.") : LOCTEXT("ResumeDesc","Return to the game.");
	case EAction::Explore: return LOCTEXT("ExploreDesc","Choose a place to explore outside the story.");
	case EAction::Duel: return Walker->bArena ? LOCTEXT("RestartDuel","Restore both knights and begin another bout.") :
		LOCTEXT("DuelDesc","Face a knight in your own armour beneath the walls of Blackspire.");
	case EAction::Valley: return LOCTEXT("ValleyDesc","Follow the brook through the sunlit pasture.");
	case EAction::Moonfall: return LOCTEXT("ChapelDesc","Climb the moonlit trail to the chapel.");
	case EAction::Hearth: return LOCTEXT("HearthDesc","Walk the empty village road to Blackspire.");
	case EAction::GreatHall: return LOCTEXT("GreatHallDesc","Search the ruined hall for a way down to the catacombs.");
	case EAction::Stillreach: return LOCTEXT("StillreachDesc","Cross the storm plain beneath the Watcher and the twin spires.");
	case EAction::NPCRoom: return LOCTEXT("RoomDesc","Meet Rowan, a shepherd looking for a lost ewe after dark. NPC test scene.");
	case EAction::Blackwater: return LOCTEXT("BlackwaterDesc","Follow a damp trail through the spruce at dusk.");
	case EAction::Spawn: return LOCTEXT("SpawnHint","Face open ground to summon a wight.");
	case EAction::Remove: return LOCTEXT("RemoveHint","Dismiss the wight and restore your health.");
	case EAction::SafeGround: return LOCTEXT("FootingHint","Stuck? Return to a safe spot on your recent path.");
	case EAction::Settings: return LOCTEXT("SettingsDesc","Adjust graphics, display and sound or view controls.");
	case EAction::Title: return Walker->Story ? LOCTEXT("Restart","Leave the story. Your next run starts on the highway.") : LOCTEXT("Leave","Leave this location and return to the title.");
	case EAction::Quit: return LOCTEXT("ExitDesc","Quit to desktop.");
	default: return FText::GetEmpty();
	}
}

void SFellMenu::ShowList(TSharedRef<SWidget> Choices, FText Heading)
{
	using namespace FellUI;
	using FellMenuStyle::Ornament;
	const bool bLogo = Heading.IsEmpty();
	auto Header = SNew(SVerticalBox);
	if (bLogo)
	{
		Header->AddSlot().AutoHeight().HAlign(HAlign_Center)
		[ Ornament(TEXT("Egrets"), 240, 125, Gold) ];
		Header->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,10,0,0)
		[ Ornament(TEXT("Fellwater"), 652, 134, FLinearColor::White) ];
	}
	else
	{
		Header->AddSlot().AutoHeight().HAlign(HAlign_Center)
		[ Ornament(TEXT("Egrets"), 150, 78, Gold) ];
		Header->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0,12,0,0)
		[
			SNew(STextBlock).Text(Heading).Font(Type(EFace::Caps, 52, 49)).ColorAndOpacity(Light)
			.ShadowOffset(FVector2D(1,2)).ShadowColorAndOpacity(Ink)
		];
	}
	Page->SetContent(
		SNew(SOverlay)
		+ SOverlay::Slot().VAlign(VAlign_Center).HAlign(HAlign_Left).Padding(100,0,0,64)
		[
			SNew(SBox).WidthOverride(680)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ Header ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,bLogo ? 56 : 34,0,0)
				[ SNew(SBox).WidthOverride(560)[ Choices ] ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,21,0,13)
				[ Ornament(TEXT("Rule"), 506, 29, Gold.CopyWithNewOpacity(.72f)) ]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(72)
					[
						SNew(STextBlock).Font(Type(EFace::Italic,22)).ColorAndOpacity(Bone)
						.Justification(ETextJustify::Center).WrapTextAt(670).Text(this,&SFellMenu::Description)
					]
				]
			]
		]
		+ SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Left).Padding(100,0,0,62)
		[ SNew(SBox).WidthOverride(680).HAlign(HAlign_Center)[ KeyGuide() ] ]
	);
}

void SFellMenu::SelectRow(int32 Row)
{
	if (Selected == Row) { return; }
	if (Current == EPage::Settings) { Message = FText::GetEmpty(); }
	Selected = Row;
	if (Walker.IsValid()) { Walker->Soundscape->MenuClick(false); }
}

void SFellMenu::Activate(EAction Action)
{
	if (!Walker.IsValid() || bTravelling || RestoreUntil > 0.) { return; }
	Walker->Soundscape->MenuClick(true);
	switch (Action)
	{
	case EAction::Play:
		if (Walker->bAtTitle)
		{
			bStoryTravel = true;
			Destination = FName(FellLevel::Approach);
			Walker->CloseMenu(true);
			break;
		}
		Walker->CloseMenu();
		break;
	case EAction::Explore:
		ShowPlaces();
		break;
	case EAction::Valley:
		Walker->bPadInput = bGamepad;
		Walker->CloseMenu();
		break;
	case EAction::Hearth:
	case EAction::GreatHall:
	case EAction::Stillreach:
	case EAction::Blackwater:
	case EAction::Moonfall:
	case EAction::NPCRoom:
	case EAction::Duel:
	case EAction::Title:
	{
		const TCHAR* Map = FellLevel::Valley;
		if (Action == EAction::Duel) { Map = FellLevel::Duel; }
		if (Action == EAction::Moonfall) { Map = FellLevel::Chapel; }
		if (Action == EAction::NPCRoom) { Map = TEXT("/Game/Lab/NPCRoom"); }
		if (Action == EAction::Hearth) { Map = FellLevel::Hearth; }
		if (Action == EAction::GreatHall) { Map = FellLevel::Hearth; }
		if (Action == EAction::Stillreach) { Map = FellLevel::Stillreach; }
		if (Action == EAction::Blackwater) { Map = FellLevel::Blackwater; }
		if (!FPackageName::DoesPackageExist(Map))
		{
			Message = LOCTEXT("MissingMap", "Level unavailable. Check the game files.");
			break;
		}
		bInsideKeep = Action == EAction::GreatHall;
		Destination = FName(Map);
		Walker->CloseMenu(true);
		break;
	}
	case EAction::Spawn:
		if (Walker->SpawnOpponent()) { Walker->CloseMenu(); }
		else { Message = LOCTEXT("NoSpot", "Cannot spawn here. Turn toward open ground and try again."); }
		break;
	case EAction::Remove:
		Walker->ClearDuel();
		Walker->CloseMenu();
		break;
	case EAction::SafeGround:
		if (Walker->RecoverFooting()) { Walker->CloseMenu(); }
		else { Message = LOCTEXT("NoGround","There is no clear footing behind you."); }
		break;
	case EAction::Settings:
		ShowSettings();
		break;
	case EAction::Quit:
		UKismetSystemLibrary::QuitGame(Walker.Get(), Walker->GetController<APlayerController>(), EQuitPreference::Quit, false);
		break;
	case EAction::Defaults:
		Draft = FFellSettings();
		Draft.Calibration = Walker->Settings->Calibration;
		Draft.PreviewAudio(*Walker->Soundscape);
		break;
	case EAction::Controls:
		ShowControls();
		break;
	case EAction::Keyboard:
	case EAction::Gamepad:
		SelectRow(Actions.IndexOfByKey(Action));
		break;
	case EAction::Apply:
		PendingOutput = Draft.SelectedOutput();
		if (!PendingOutput.IsActive()) { PreviewDisplay(); break; }
		[[fallthrough]];
	case EAction::Keep:
		if (Current == EPage::ConfirmDisplay)
		{
			if (FPlatformTime::Seconds() >= ConfirmUntil || !PendingOutput.IsActive()) { RevertDisplay(); break; }
			Draft.ReadWindowMode();
			Draft.RefreshUpscaling();
		}
		Draft.ApplyVideo();
		if (!Draft.Save())
		{
			Walker->Settings->ApplyVideo();
			Walker->ApplyLens();
			Walker->Settings->PreviewAudio(*Walker->Soundscape);
			if (Current == EPage::ConfirmDisplay) { RevertDisplay(); }
			Message = LOCTEXT("WriteError", "Could not save settings. Check the user settings file and try again.");
			return;
		}
		*Walker->Settings = Draft;
		Walker->ApplyCalibration(Draft.Calibration);
		Walker->ApplyLens();
		Draft.PreviewAudio(*Walker->Soundscape);
		ShowHome(EAction::Settings);
		break;
	case EAction::Back:
		if (Current == EPage::Preview || Current == EPage::Calibration) { LeaveCalibration(false); }
		else if (Current == EPage::ConfirmDisplay) { RevertDisplay(); }
		else if (Current == EPage::Controls) { ShowSettings(true); }
		else if (Current == EPage::Places) { ShowHome(EAction::Explore); }
		else
		{
			Walker->Settings->PreviewAudio(*Walker->Soundscape);
			ShowHome(EAction::Settings);
		}
		break;
	}
}

void SFellMenu::PreviewDisplay()
{
	PreviousOutput = FFellSettings::FOutput::Current();
	if (!PendingOutput.IsActive()) { PendingOutput.Request(); }
	if (PendingOutput.Mode == EWindowMode::WindowedFullscreen && PendingOutput.IsActive()) { Draft.ReadWindowMode(); }
	BeginPage(EPage::ConfirmDisplay);
	const double Started = FPlatformTime::Seconds();
	ConfirmUntil = Started + 15.;
	auto Choices = SNew(SVerticalBox);
	Choices->AddSlot().AutoHeight()[ Button(EAction::Keep, LOCTEXT("Keep", "Keep Changes"), TEXT("Marks/Apply")) ];
	Choices->AddSlot().AutoHeight()[ Button(EAction::Back, LOCTEXT("Revert", "Revert"), TEXT("Marks/Back")) ];
	ShowList(Choices, LOCTEXT("DisplayTitle", "Display"));

	// A hidden or minimized window may not paint. The core ticker also runs while paused.
	TWeakPtr<SFellMenu> WeakMenu = SharedThis(this);
	FTSTicker::GetCoreTicker().AddTicker(TEXT("FellDisplayPreview"), .1f, [WeakMenu, Started, Deadline = ConfirmUntil](float)
	{
		const auto Menu = WeakMenu.Pin();
		if (!Menu || Menu->Current != EPage::ConfirmDisplay || Menu->ConfirmUntil != Deadline) { return false; }
		const double Now = FPlatformTime::Seconds();
		if (Menu->RestoreUntil > 0.)
		{
			if (Now < Menu->RestoreUntil && !Menu->PreviousOutput.IsActive()) { return true; }
			Menu->FinishRevert();
			return false;
		}
		// Allow two seconds for the swap chain to settle before rejecting a mismatched mode.
		if (Now < Deadline && (Now < Started + 2. || Menu->PendingOutput.IsActive())) { return true; }
		Menu->RevertDisplay();
		return Menu->RestoreUntil > 0.;
	});
}

void SFellMenu::RevertDisplay()
{
	if (!PreviousOutput.IsActive()) { PreviousOutput.Request(); }
	// Restoring an exclusive mode may also take several frames.
	if (PreviousOutput.IsActive()) { FinishRevert(); return; }
	RestoreUntil = FPlatformTime::Seconds() + 2.;
	Message = LOCTEXT("Restoring", "Restoring previous display settings…");
}

void SFellMenu::FinishRevert()
{
	RestoreUntil = 0.;
	const bool bRestored = PreviousOutput.IsActive();
	if (!bRestored)
	{
		// The original monitor may no longer be connected.
		auto Safe = FFellSettings::FOutput::Current();
		Safe.Mode = EWindowMode::Windowed;
		Safe.Size = FIntPoint(1280, 720);
		Safe.Request();
	}
	Draft.ReadWindowMode();
	SettingsGroup = 0;
	ShowSettings(true);
	Selected = FFellSettings::Resolution;
	Message = bRestored
		? LOCTEXT("Reverted", "Previous display settings restored.")
		: LOCTEXT("DisplayFailed", "Display changed. Check the current window size before applying.");
}

TOptional<TSharedRef<SWidget>> SFellMenu::OnMapCursor(const FCursorReply& Reply) const
{
	if (Reply.GetCursorType() == EMouseCursor::Default || Reply.GetCursorType() == EMouseCursor::Hand)
	{
		return Quill.ToSharedRef();
	}
	return SCompoundWidget::OnMapCursor(Reply);
}

FReply SFellMenu::OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() == EKeys::RightMouseButton && Current != EPage::Home) { Activate(EAction::Back); }
	return FReply::Handled().SetUserFocus(AsShared());
}

FReply SFellMenu::OnMouseMove(const FGeometry&, const FPointerEvent& Event)
{
	// Slate synthesizes hover events when a page opens under a stationary pointer.
	if (!Event.GetCursorDelta().IsNearlyZero())
	{
		// A pointer crossing the tabs must not undo a D-pad selection.
		if (Current != EPage::Controls && HoveredRow != INDEX_NONE) { SelectRow(HoveredRow); }
		bGamepad = false;
	}
	return FReply::Unhandled();
}

FReply SFellMenu::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
	if (bTravelling) { return FReply::Handled(); }
	const FKey Key = Event.GetKey();
	bGamepad = Key.IsGamepadKey();
	if (Current == EPage::Calibration || Current == EPage::Preview) { return HandleCalibrationKey(Event); }
	if (Current == EPage::Settings) { return SettingsKey(Event); }
	const int32 Total = Actions.Num();
	if (Key == EKeys::Home) { SelectRow(0); }
	else if (Key == EKeys::End) { SelectRow(Total - 1); }
	else if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up)
	{
		SelectRow((Selected + Total - 1) % Total);
	}
	else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down)
	{
		SelectRow((Selected + 1) % Total);
	}
	else if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left)
	{
		if (Current == EPage::Controls || Current == EPage::ConfirmDisplay) { SelectRow(FMath::Max(0, Selected - 1)); }
	}
	else if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right)
	{
		if (Current == EPage::Controls || Current == EPage::ConfirmDisplay) { SelectRow(FMath::Min(Total - 1, Selected + 1)); }
	}
	else if (!Event.IsRepeat() && (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom))
	{
		Activate(Actions[Selected]);
	}
	else if (!Event.IsRepeat() && (Key == EKeys::Escape || Key == EKeys::Tab || Key == EKeys::Gamepad_FaceButton_Right
		|| Key == EKeys::Gamepad_Special_Left || Key == EKeys::Gamepad_Special_Right))
	{
		if (Current != EPage::Home) { Activate(EAction::Back); }
		else if (Walker.IsValid() && !Walker->bAtTitle) { Activate(EAction::Play); }
	}
	else { return FReply::Unhandled(); }
	return FReply::Handled();
}

void SFellMenu::Change(int32 Row, int32 Direction)
{
	Message = FText::GetEmpty();
	if (Row == FFellSettings::ImageCalibration)
	{
		if (Walker.IsValid() && Draft.Enabled(Row))
		{
			PreviousCalibration = Draft.Calibration;
			Walker->Soundscape->MenuClick(true);
			ShowCalibration();
		}
		return;
	}
	const int32 Previous = Draft.Rows[Row].Value;
	Draft.Adjust(Row, Direction);
	if (!Walker.IsValid() || (Draft.Rows[Row].Value == Previous && Row != FFellSettings::VSync)) { return; }
	if (Row >= FFellSettings::Master) { Draft.PreviewAudio(*Walker->Soundscape); }
	Walker->Soundscape->MenuClick(true);
}

TSharedRef<SWidget> SFellMenu::Option(int32 Row)
{
	using namespace FellUI;
	const auto Arrow = [this, Row](int32 Direction)
	{
		return SNew(SBox).WidthOverride(35)
		[
			SNew(SButton).ButtonStyle(FellMenuStyle::FlatButton()).IsFocusable(false).ContentPadding(0)
			.HAlign(HAlign_Center).VAlign(VAlign_Center).Cursor(EMouseCursor::Hand)
			.OnClicked_Lambda([this, Row, Direction] { Change(Row, Direction); return FReply::Handled(); })
			[ FellMenuStyle::Ornament(Direction < 0 ? TEXT("Left") : TEXT("Right"), 20, 23, Gold) ]
		];
	};
	auto Controls = SNew(SHorizontalBox);
	const bool bVolume = Row >= FFellSettings::Master;
	const bool bSlider = bVolume || Row == FFellSettings::Bloom || Row == FFellSettings::Grain
		|| Row == FFellSettings::Aberration || Row == FFellSettings::DLSSSharpness || Row == FFellSettings::FSRSharpness;
	if (bSlider)
	{
		static const FSliderStyle VolumeStyle = []()
		{
			FSlateBrush Thumb = *Art(TEXT("Fader"));
			Thumb.SetImageSize(FVector2f(21,29));
			FSliderStyle Style;
			Style.SetNormalBarImage(*FCoreStyle::Get().GetBrush("WhiteBrush"))
				.SetHoveredBarImage(*FCoreStyle::Get().GetBrush("WhiteBrush")).SetBarThickness(2.f)
				.SetNormalThumbImage(Thumb).SetHoveredThumbImage(Thumb);
			return Style;
		}();
		Controls->AddSlot().VAlign(VAlign_Center).Padding(0,0,14,0)
		[
			SNew(SSlider).Style(&VolumeStyle).IsFocusable(false).IndentHandle(true)
			.OnMouseCaptureBegin_Lambda([this, Row] { Selected = Row; })
			.OnMouseCaptureEnd_Lambda([this]
			{
				if (Current == EPage::Settings && Walker.IsValid()) { Walker->Soundscape->MenuClick(true); }
			})
			.SliderBarColor(Silver.CopyWithNewOpacity(.7f)).SliderHandleColor(Gold)
			.Value_Lambda([this, Row] { return float(Draft.Rows[Row].Value) / Draft.Rows[Row].Max; })
			.OnValueChanged_Lambda([this, Row](float Value)
			{
				Draft.Rows[Row].Value = FMath::RoundToInt(Value * Draft.Rows[Row].Max);
				if (Row >= FFellSettings::Master && Walker.IsValid()) { Draft.PreviewAudio(*Walker->Soundscape); }
			})
		];
	}
	else if (Row != FFellSettings::ImageCalibration) { Controls->AddSlot().AutoWidth()[ Arrow(-1) ]; }
	else { Controls->AddSlot().AutoWidth()[ SNew(SBox).WidthOverride(35) ]; }
	Controls->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		SNew(SBox).WidthOverride(bSlider ? 90 : 254)
		[
			SNew(STextBlock).Font(Type(EFace::Book,20)).Justification(ETextJustify::Center).ColorAndOpacity(Light)
			.Text_Lambda([this, Row] { return Draft.ValueText(Row); })
		]
	];
	if (!bSlider) { Controls->AddSlot().AutoWidth()[ Arrow(1) ]; }

	return SNew(SBox).HeightOverride(58)
	[
		SNew(SButton).ButtonStyle(FellMenuStyle::FlatButton()).IsFocusable(false).ContentPadding(0)
		.HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		// The row stays hoverable so a mouse user can read why it is locked.
		.OnHovered_Lambda([this, Row] { HoveredRow = Row; })
		.OnUnhovered_Lambda([this, Row] { if (HoveredRow == Row) { HoveredRow = INDEX_NONE; } })
		.OnClicked_Lambda([this, Row] { Change(Row, 1); return FReply::Handled(); })
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SImage).Image(Art(TEXT("Selection"))).Visibility_Lambda([this,Row]
				{
					return Selected == Row ? EVisibility::HitTestInvisible : EVisibility::Hidden;
				})
			]
			+ SOverlay::Slot().Padding(72,0,17,0)
			[
				SNew(SHorizontalBox)
				.IsEnabled_Lambda([this, Row] { return Draft.Enabled(Row); })
				.Visibility_Lambda([this, Row] { return Draft.Enabled(Row) ? EVisibility::Visible : EVisibility::HitTestInvisible; })
				+ SHorizontalBox::Slot().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Type(EFace::Book,24)).Text(Draft.Rows[Row].Label)
					.ColorAndOpacity_Lambda([this, Row] { return FSlateColor(Selected == Row ? Light : Bone); })
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[ SNew(SBox).WidthOverride(324)[ Controls ] ]
			]
		]
	];
}

namespace FellMenuStyle
{
	struct FGroup
	{
		FText Name;
		FName Icon;
		TArray<int32> Rows;
	};

	const TArray<FGroup>& Groups()
	{
		using F = FFellSettings;
		static const TArray<FGroup> List = {
			{ LOCTEXT("Display","Display"), TEXT("Marks/Display"),
				{ F::WindowMode, F::Resolution, F::VSync, F::FrameLimit, F::ImageCalibration } },
			{ LOCTEXT("QualityPage","Quality"), TEXT("Marks/Graphics"),
				{ F::Preset, F::Distance, F::Textures, F::Anisotropy, F::Effects, F::PostProcess } },
			{ LOCTEXT("LightingPage","Lighting & shadows"), TEXT("Marks/Chapel"),
				{ F::Shadows, F::RayShadows, F::ShadowMethod } },
			{ LOCTEXT("ReconstructPage","Upscaling & AA"), TEXT("Marks/Explore"),
				{ F::Upscaler, F::UpscaleQuality, F::DLSSSharpness, F::FSRSharpness, F::RenderScale, F::AntiAliasing, F::FrameGeneration, F::Reflex } },
			{ LOCTEXT("OpticsPage","Post-processing"), TEXT("Marks/Valley"),
				{ F::Diffusion, F::BloomMethod, F::Bloom, F::CinematicDOF, F::Grain, F::Aberration, F::MotionBlur } },
			{ LOCTEXT("PlayAudio","Gameplay & audio"), TEXT("Marks/Audio"),
				{ F::SprintMode, F::Subtitles, F::Master, F::Music, F::Voice, F::Radio, F::Ambience, F::SoundEffects } }
		};
		return List;
	}
}

FIntPoint SFellMenu::OptionLocation(int32 Row)
{
	const auto& Groups = FellMenuStyle::Groups();
	for (int32 I = 0; I < Groups.Num(); ++I)
	{
		const int32 Offset = Groups[I].Rows.IndexOfByKey(Row);
		if (Offset != INDEX_NONE) { return FIntPoint(I, Offset); }
	}
	return FIntPoint::ZeroValue;
}

void SFellMenu::ChangeGroup(int32 Group)
{
	const auto& Groups = FellMenuStyle::Groups();
	SettingsGroup = (Group + Groups.Num()) % Groups.Num();
	HoveredRow = INDEX_NONE;
	SelectRow(Groups[SettingsGroup].Rows[0]);
}

FReply SFellMenu::SettingsKey(const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	const auto& Rows = FellMenuStyle::Groups()[SettingsGroup].Rows;
	constexpr int32 First = FFellSettings::Count;
	const int32 Last = First + Actions.Num() - 1;
	const bool bPrevious = Key == EKeys::Q || Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::PageUp;
	const bool bNext = Key == EKeys::E || Key == EKeys::Gamepad_RightShoulder || Key == EKeys::PageDown;
	const bool bUp = Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up;
	const bool bDown = Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down;
	const bool bLeft = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left;
	const bool bRight = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right;
	if (bPrevious || bNext) { ChangeGroup(SettingsGroup + (bNext ? 1 : -1)); }
	else if (Key == EKeys::Home) { ChangeGroup(0); }
	else if (Key == EKeys::End) { SelectRow(Last); }
	else if (bDown || bUp)
	{
		const int32 Count = Rows.Num() + Actions.Num();
		const int32 CurrentRow = Selected < First ? Rows.IndexOfByKey(Selected) : Rows.Num() + Selected - First;
		const int32 Next = (CurrentRow + Count + (bDown ? 1 : -1)) % Count;
		SelectRow(Next < Rows.Num() ? Rows[Next] : First + Next - Rows.Num());
	}
	else if (bLeft || bRight)
	{
		const int32 Direction = bRight ? 1 : -1;
		if (Selected < First) { Change(Selected, Direction); }
		else { SelectRow(FMath::Clamp(Selected + Direction, First, Last)); }
	}
	else if (!Event.IsRepeat())
	{
		if (Key == EKeys::Y || Key == EKeys::Gamepad_FaceButton_Top) { Activate(EAction::Apply); }
		else if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Tab
			|| Key == EKeys::Gamepad_Special_Left || Key == EKeys::Gamepad_Special_Right) { Activate(EAction::Back); }
		else if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_FaceButton_Bottom)
		{
			if (Selected < First) { Change(Selected, 1); }
			else { Activate(Actions[Selected - First]); }
		}
		else { return FReply::Unhandled(); }
	}
	return FReply::Handled();
}

void SFellMenu::ShowSettings(bool bReturning)
{
	using namespace FellUI;
	using FellMenuStyle::Ornament;
	using F = FFellSettings;
	BeginPage(EPage::Settings);
	if (!bReturning)
	{
		Draft = *Walker->Settings;
		Draft.ReadWindowMode();
		SettingsGroup = 0;
	}
	OutputStatus = Draft.DisplayStatus();
	const auto& Groups = FellMenuStyle::Groups();
	Selected = Groups[SettingsGroup].Rows[0];
	auto Index = SNew(SVerticalBox);
	auto Sheets = SNew(SWidgetSwitcher).WidgetIndex_Lambda([this] { return SettingsGroup; });
	for (int32 I = 0; I < Groups.Num(); ++I)
	{
		if (I == 1 || I == 5)
		{
			Index->AddSlot().AutoHeight().Padding(24,19,0,9)
			[
				SNew(STextBlock).Font(Type(EFace::Caps,20,135)).ColorAndOpacity(Gold)
				.Text(I == 1 ? LOCTEXT("Graphics","Graphics") : LOCTEXT("OtherCategory","Other"))
			];
		}
		const auto& Group = Groups[I];
		Index->AddSlot().AutoHeight().Padding(0,2)
		[
			SNew(SBox).HeightOverride(65)
			[
				SNew(SButton).ButtonStyle(FellMenuStyle::FlatButton()).ContentPadding(0)
				.IsFocusable(false).Cursor(EMouseCursor::Hand).HAlign(HAlign_Fill)
				.Tag(Group.Icon)
				.OnClicked_Lambda([this,I] { ChangeGroup(I); return FReply::Handled(); })
				[
					SNew(SBorder).BorderImage(Art(TEXT("Selection"))).Padding(32,0,14,0).VAlign(VAlign_Center)
					.BorderBackgroundColor_Lambda([this,I] { return FSlateColor(SettingsGroup == I ? FLinearColor::White : FLinearColor::Transparent); })
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Ornament(Group.Icon,34,34,Gold) ]
						+ SHorizontalBox::Slot().Padding(18,0).VAlign(VAlign_Center)
						[ SNew(STextBlock).Text(Group.Name).Font(Type(EFace::Book,25)).ColorAndOpacity_Lambda([this,I]
							{ return FSlateColor(I == SettingsGroup ? Light : Bone); }) ]
					]
				]
			]
		];
		auto Rows = SNew(SVerticalBox);
		for (int32 Row : Group.Rows) { Rows->AddSlot().AutoHeight()[ Option(Row) ]; }
		Sheets->AddSlot()[ Rows ];
	}

	auto Footer = SNew(SHorizontalBox);
	Footer->AddSlot().AutoWidth()[ SNew(SBox).WidthOverride(246)[ Button(EAction::Back,LOCTEXT("Discard","Discard"),TEXT("Marks/Back")) ] ];
	Footer->AddSlot().AutoWidth()[ SNew(SBox).WidthOverride(272)[ Button(EAction::Controls,LOCTEXT("Controls","Controls"),TEXT("Marks/Controls")) ] ];
	Footer->AddSlot().FillWidth(1)[ SNew(SBox) ];
	Footer->AddSlot().AutoWidth()[ SNew(SBox).WidthOverride(226)[ Button(EAction::Defaults,LOCTEXT("Reset","Reset"),TEXT("Marks/Defaults")) ] ];
	Footer->AddSlot().AutoWidth().Padding(24,0,0,0)
	[
		SNew(SBox).WidthOverride(280)
		[
			SNew(SBorder).BorderImage(Art(TEXT("Selection"))).Padding(0)
			[ Button(EAction::Apply, LOCTEXT("ApplyAll","Apply   [Y]"), TEXT("Marks/Apply")) ]
		]
	];
	if (bReturning) { Selected = F::Count + Actions.IndexOfByKey(EAction::Controls); }
	Page->SetContent(
		SNew(SBox).Padding(113,55).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink.CopyWithNewOpacity(.94f)).Padding(52,38)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(20,0,20,28)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Ornament(TEXT("Egrets"),144,75,Gold) ]
					+ SHorizontalBox::Slot().Padding(32,0).VAlign(VAlign_Center)
					[ SNew(STextBlock).Text(LOCTEXT("Settings","Settings")).Font(Type(EFace::Caps,50,70)).ColorAndOpacity(Light) ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ KeyGuide() ]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SBox).WidthOverride(455)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[ Index ]
							+ SVerticalBox::Slot().AutoHeight().Padding(28,27,0,0)
							[ SNew(STextBlock).Font(Type(EFace::Italic,20)).ColorAndOpacity(Silver)
								.Text_Lambda([this] { return bGamepad ? LOCTEXT("PadPage","LB / RB   Change category") : LOCTEXT("KeyPage","Q / E   Change category"); }) ]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(28,8)
					[ SNew(SBox).WidthOverride(1)[ SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(Gold.CopyWithNewOpacity(.28f)) ] ]
					+ SHorizontalBox::Slot().Padding(6,0,20,0)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(28,0,17,12)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot()[ SNew(STextBlock).Font(Type(EFace::Caps,31,65)).ColorAndOpacity(Gold)
								.Text_Lambda([this] { return FellMenuStyle::Groups()[SettingsGroup].Name; }) ]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[ SNew(STextBlock).Font(Type(EFace::Italic,20)).ColorAndOpacity(Silver).Text_Lambda([this]
								{
									if (SettingsGroup == 0) { return OutputStatus; }
									if (SettingsGroup == 1 || SettingsGroup == 5) { return FText::GetEmpty(); }
									return FText::Format(LOCTEXT("ActivePreset","Preset   {0}"), Draft.ValueText(F::Preset));
								}) ]
						]
						+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).HeightOverride(470).VAlign(VAlign_Top)[ Sheets ] ]
						+ SVerticalBox::Slot().AutoHeight().Padding(40,8,14,0)
						[
							SNew(SBox).HeightOverride(78).VAlign(VAlign_Center)
							[ SNew(STextBlock).Font(Type(EFace::Italic,21)).ColorAndOpacity(Silver).AutoWrapText(true)
								.Text_Lambda([this]
								{
									if (!Message.IsEmpty()) { return Message; }
									if (Selected < F::Count) { return Draft.DisplayHint(Selected); }
									if (!Actions.IsValidIndex(Selected - F::Count)) { return FText::GetEmpty(); }
									switch (Actions[Selected - F::Count])
									{
									case EAction::Apply: return LOCTEXT("ApplyHelp","Save changes across all categories. A new display mode needs confirmation.");
									case EAction::Back: return LOCTEXT("DiscardHelp","Leave settings and discard all unsaved changes.");
									case EAction::Defaults: return LOCTEXT("ResetHelp","Stage default settings. Your saved image calibration is preserved.");
									default: return LOCTEXT("ControlsHelp","View keyboard and gamepad controls without losing your changes.");
									}
								}) ]
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,8,0,10)
				[ Ornament(TEXT("Rule"),920,36,Gold.CopyWithNewOpacity(.68f)) ]
				+ SVerticalBox::Slot().AutoHeight()[ Footer ]
			]
		]);
}


namespace FellMenuStyle
{
	TSharedRef<SWidget> Device(bool bPad)
	{
		auto Canvas = SNew(SCanvas);
		Canvas->AddSlot().Position(FVector2D::ZeroVector).Size(FVector2D(840,520))
		[ SNew(SImage).Image(Art(bPad ? TEXT("Gamepad") : TEXT("Keyboard"))) ];

		auto Letter = [&](float X, float Y, FString Key, float Size, FLinearColor Color)
		{
			Canvas->AddSlot().Position(FVector2D(X-60,Y-25)).Size(FVector2D(120,50))
			[
				SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[ SNew(STextBlock).Text(FText::AsCultureInvariant(Key)).Font(Type(EFace::Key,Size)).ColorAndOpacity(Color) ]
			];
		};
		if (bPad)
		{
			Letter(218,32,TEXT("LT"),20,Light);
			Letter(622,32,TEXT("RT"),20,Light);
			Letter(218,81,TEXT("LB"),20,Light);
			Letter(622,81,TEXT("RB"),20,Light);
			Letter(206,211,TEXT("LS"),20,Light);
			Letter(519,315,TEXT("RS"),20,Light);
			Letter(634,159,TEXT("Y"),21,Light);
			Letter(582,211,TEXT("X"),21,Light);
			Letter(686,211,TEXT("B"),21,Silver);
			Letter(634,263,TEXT("A"),21,Light);
		}
		else
		{
			const FString Active = TEXT(" Esc Tab 1 2 3 4 Q W E R A S D F Shift Space ");
			auto Row = [&](int Y, const TCHAR* Layout)
			{
				TArray<FString> Keys;
				FString(Layout).ParseIntoArrayWS(Keys);
				float X = 17;
				for (const FString& Token : Keys)
				{
					FString Key = Token, Units;
					const float W = Token.Split(TEXT(":"), &Key, &Units) ? 45 * FCString::Atof(*Units) : 45;
					const bool Lit = Active.Contains(TEXT(" ") + Key + TEXT(" "), ESearchCase::CaseSensitive);
					Canvas->AddSlot().Position(FVector2D(X,Y)).Size(FVector2D(W-3,42))
					[ SNew(SImage).Image(Art(Lit ? TEXT("LitKey") : TEXT("Key"))).ColorAndOpacity(Lit ? Light : Silver.CopyWithNewOpacity(.46f)) ];
					Letter(X+(W-3)/2,Y+20,Key,Key.Len() > 1 ? 13 : 17,Lit ? Light : Silver.CopyWithNewOpacity(.59f));
					X += W;
				}
			};
			Row(124,TEXT("Esc 1 2 3 4 5 6 7 8 9 0 - = Back:2"));
			Row(169,TEXT("Tab:1.5 Q W E R T Y U I O P [ ] \\:1.5"));
			Row(214,TEXT("Caps:1.75 A S D F G H J K L ; ' Enter:2.25"));
			Row(259,TEXT("Shift:2.25 Z X C V B N M , . / SHIFT:2.75"));
			Row(304,TEXT("Ctrl:1.25 Win:1.25 Alt:1.25 Space:6.25 Alt:1.25 Fn:1.25 Win:1.25 Ctrl:1.25"));
			Letter(743,211,TEXT("L"),17,Light);
			Letter(804,211,TEXT("R"),17,Light);
		}
		return SNew(SBox).WidthOverride(840).HeightOverride(520)[ Canvas ];
	}

	// Routes and device artwork share one coordinate system, including at non-native DPI.
	class SLeaders : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLeaders) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&) {}
		virtual FVector2D ComputeDesiredSize(float) const override { return {1680,620}; }
		TArray<TArray<FVector2f>> Routes;

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
		{
			const auto Area = Geometry.ToPaintGeometry();
			for (const auto& Route : Routes)
			{
				const FVector2f Tip = Route[0];
				const FVector2f X(5,0), Y(0,5);
				const TArray<FVector2f> Diamond{Tip-X,Tip-Y,Tip+X,Tip+Y,Tip-X};
				for (int32 Pass = 0; Pass < 2; ++Pass)
				{
					const auto Color = Pass ? Gold : Ink;
					FSlateDrawElement::MakeLines(Out, Layer+Pass, Area, Route, ESlateDrawEffect::None, Color, true, Pass ? 2.f : 5.f);
					FSlateDrawElement::MakeLines(Out, Layer+Pass, Area, Diamond, ESlateDrawEffect::None, Color, true, Pass ? 3.f : 6.f);
				}
			}
			return Layer+1;
		}
	};

	TSharedRef<SWidget> ControlSheet(bool bPad, bool bToggleSprint)
	{
		auto Sheet = SNew(SCanvas);
		Sheet->AddSlot().Position(FVector2D(420,50)).Size(FVector2D(840,520))[ Device(bPad) ];
		auto Lines = SNew(SLeaders);
		Sheet->AddSlot().Position(FVector2D::ZeroVector).Size(FVector2D(1680,620))[ Lines ];
		enum class ESide { Left, Right, Above, Below };
		auto Label = [&](ESide Side, FText Action, TArray<FVector2f> Route)
		{
			const FVector2f End = Route.Last();
			Lines->Routes.Add(MoveTemp(Route));
			FVector2D Origin(End.X-170,End.Y-46);
			ETextJustify::Type Align = ETextJustify::Center;
			switch (Side)
			{
			case ESide::Left: Origin.X -= 185; Align = ETextJustify::Right; break;
			case ESide::Right: Origin.X += 185; Align = ETextJustify::Left; break;
			case ESide::Above: Origin.Y -= 50; break;
			case ESide::Below: Origin.Y += 50; break;
			}
			Sheet->AddSlot().Position(Origin).Size(FVector2D(340,92))
			[
				SNew(SBox).VAlign(VAlign_Center)
				[ SNew(STextBlock).Text(Action).Font(Type(EFace::Book,22)).ColorAndOpacity(Light).Justification(Align).WrapTextAt(340) ]
			];
		};

		const auto Cut = LOCTEXT("Cut","Cut / riposte / throw fireball");
		const auto Heavy = LOCTEXT("Heavy","Heavy cut");
		const auto Guard = LOCTEXT("Guard","Hold to guard");
		const auto Magic = LOCTEXT("Magic","Tap to toggle magic, hold to charge");
		const auto Move = LOCTEXT("Move","Move");
		const auto Run = bToggleSprint ? LOCTEXT("ToggleRun","Press to toggle run") : LOCTEXT("HoldRun","Hold to run");
		const auto Jump = LOCTEXT("Jump","Jump");
		const auto Look = LOCTEXT("Look","Look around / rotate cube");
		const auto Interact = LOCTEXT("Interact","Interact / free blade / execute");
		const auto Sword = LOCTEXT("Sword","Draw / sheathe sword");
		const auto Pause = LOCTEXT("Pause","Pause / resume");
		const auto Views = LOCTEXT("Views","Viewpoints in free exploration");
		if (bPad)
		{
			Label(ESide::Left, Guard, {{596,82},{500,82},{461,43},{355,43}});
			Label(ESide::Left, Magic, {{569,133},{485,133},{462,156},{355,156}});
			Label(ESide::Left, Move, {{577,245},{355,245}});
			Label(ESide::Left, Run, {{588,297},{539,346},{355,346}});
			Label(ESide::Left, Views, {{689,365},{604,450},{355,450}});
			Label(ESide::Below, Pause, {{779,285},{840,346},{840,500}});
			Lines->Routes.Add({{901,285},{840,346}});

			Label(ESide::Right, Cut, {{1084,82},{1180,82},{1219,43},{1325,43}});
			Label(ESide::Right, Heavy, {{1111,133},{1200,133},{1220,113},{1325,113}});
			Label(ESide::Right, Interact, {{1079,204},{1155,204},{1174,185},{1325,185}});
			Label(ESide::Right, Sword, {{1022,246},{1071,246},{1097,220},{1160,220},{1200,260},{1325,260}});
			Label(ESide::Right, Jump, {{1078,323},{1130,375},{1325,375}});
			Label(ESide::Right, Look, {{974,400},{1064,490},{1325,490}});
		}
		else
		{
			Label(ESide::Left, Views, {{636,178},{636,130},{437,130},{383,76},{355,76}});
			for (float X : {501.f,546.f,591.f}) { Lines->Routes.Add({{X,178},{X,130}}); }
			Label(ESide::Left, Pause, {{440,195},{404,195},{387,178},{355,178}});
			Lines->Routes.Add({{440,240},{404,240},{404,195}});
			Label(ESide::Left, Magic, {{512,254},{504,262},{406,262},{380,288},{355,288}});
			Label(ESide::Left, Run, {{440,330},{380,390},{355,390}});
			Label(ESide::Left, Move, {{582,302},{582,342},{604,354},{604,425},{529,500},{355,500}});
			Lines->Routes.Add({{537,302},{537,308},{627,308}});
			Lines->Routes.Add({{560,255},{560,308}});
			Lines->Routes.Add({{627,302},{627,308}});
			Label(ESide::Above, Interact, {{630,226},{658,215},{658,198},{658,145},{708,95}});
			Label(ESide::Above, Sword, {{677,225},{703,215},{703,136},{977,136},{1018,95}});
			Label(ESide::Below, Guard, {{683,299},{692,307},{898,307},{898,345},{886,355},{886,434},{944,492}});
			Label(ESide::Below, Jump, {{727,392},{727,455},{690,492}});
			Label(ESide::Right, Cut, {{1166,220},{1236,150},{1325,150}});
			Label(ESide::Right, Heavy, {{1243,260},{1325,260}});
			Label(ESide::Right, Look, {{1222,375},{1297,450},{1325,450}});
		}
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFit).HAlign(HAlign_Center).VAlign(VAlign_Center)
		[ SNew(SBox).WidthOverride(1680).HeightOverride(620)[ Sheet ] ];
	}
}

void SFellMenu::ShowControls()
{
	using namespace FellUI;
	using namespace FellMenuStyle;
	BeginPage(EPage::Controls);
	Selected = bGamepad ? 1 : 0;
	auto Navigation = [this](bool bPad)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0,0,48,0).VAlign(VAlign_Center)
			[ Legend(bPad ? FText::GetEmpty() : INVTEXT("A / D"), LOCTEXT("SwitchDevice","Switch device"), bPad) ]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton).ButtonStyle(FlatButton()).IsFocusable(false).Cursor(EMouseCursor::Hand)
				.OnClicked_Lambda([this]{ Activate(EAction::Back); return FReply::Handled(); })
				[ Legend(bPad ? INVTEXT("B") : LOCTEXT("EscapeKey","Esc"), LOCTEXT("Back","Back"), bPad) ]
			];
	};
	auto Tabs = SNew(SHorizontalBox);
	Tabs->AddSlot().AutoWidth()[ SNew(SBox).WidthOverride(310)[ Button(EAction::Keyboard,LOCTEXT("Keyboard","Keyboard"),TEXT("Marks/Keyboard")) ] ];
	Tabs->AddSlot().AutoWidth()[ SNew(SBox).WidthOverride(310)[ Button(EAction::Gamepad,LOCTEXT("Gamepad","Gamepad"),TEXT("Marks/Controls")) ] ];
	Page->SetContent(
		SNew(SBox).Padding(54,54)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Ink.CopyWithNewOpacity(.93f)).Padding(60,40)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Ornament(TEXT("Egrets"),144,75,Gold) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(30,0)
					[ SNew(STextBlock).Text(LOCTEXT("Controls","Controls")).Font(Type(EFace::Caps,54,70)).ColorAndOpacity(Light) ]
					+ SHorizontalBox::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center)[ Tabs ]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,22)
				[ Ornament(TEXT("Rule"),1050,36,Gold) ]
				+ SVerticalBox::Slot()
				[
					SNew(SWidgetSwitcher).WidgetIndex_Lambda([this]{ return Selected; })
					+ SWidgetSwitcher::Slot()[ ControlSheet(false, Draft.UsesSprintToggle()) ]
					+ SWidgetSwitcher::Slot()[ ControlSheet(true, Draft.UsesSprintToggle()) ]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(Type(EFace::Book,22)).ColorAndOpacity(Gold)
					.Text_Lambda([this]{ return Selected == 1 ?
						LOCTEXT("DuelPad","Press RS to lock on     •     B to kindle a drawn sword") :
						LOCTEXT("DuelKeys","Middle mouse to lock on     •     C to kindle a drawn sword"); })
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,16)
				[ Ornament(TEXT("Rule"),685,34,Gold) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SWidgetSwitcher).WidgetIndex_Lambda([this]{ return bGamepad ? 1 : 0; })
					+ SWidgetSwitcher::Slot()[ Navigation(false) ]
					+ SWidgetSwitcher::Slot()[ Navigation(true) ]
				]
			]
		]);
}

#undef LOCTEXT_NAMESPACE
