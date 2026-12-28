#pragma once

#include "FellSettings.h"
#include "Widgets/SCompoundWidget.h"

class AFellwaterWalker;
class SBox;
struct FSlateDynamicImageBrush;

class SFellMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFellMenu) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, AFellwaterWalker* InWalker);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual TOptional<TSharedRef<SWidget>> OnMapCursor(const FCursorReply& Reply) const override;

private:
	enum class EAction { Play, Explore, Valley, Moonfall, Hearth, Blackwater, Title, Spawn, Remove, Settings, Controls, Keyboard, Gamepad, Quit, Apply, Defaults, Back };
	enum class EPage { Home, Places, Settings, Controls };
	void ShowHome(EAction Focus = EAction::Play);
	void ShowPlaces();
	void ShowSettings(bool bReturning = false);
	void ShowControls();
	void BeginPage(EPage PageType);
	void ShowList(TSharedRef<SWidget> Choices, FText Heading);
	FText Description() const;
	const FSlateBrush* Landscape() const;
	TSharedRef<SWidget> KeyGuide() const;
	void SelectRow(int32 Row);
	void Activate(EAction Action);
	void Change(int32 Row, int32 Direction);
	TSharedRef<SWidget> Button(EAction Action, FText Text, FName Icon);
	TSharedRef<SWidget> Option(int32 Row);

	TWeakObjectPtr<AFellwaterWalker> Walker;
	TSharedPtr<SBox> Page;
	TSharedPtr<SWidget> Quill;
	TMap<EAction, TSharedPtr<FSlateDynamicImageBrush>> Views;
	TArray<EAction> Actions;
	FFellSettings Draft;
	FText Message;
	int32 Selected = 0;
	int32 HoveredRow = INDEX_NONE;
	EPage Current = EPage::Home;
	bool bGamepad = false;
};
