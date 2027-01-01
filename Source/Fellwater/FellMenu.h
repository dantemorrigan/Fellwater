#pragma once

#include "FellSettings.h"
#include "FellScore.h"
#include "Widgets/SCompoundWidget.h"

class AFellwaterWalker;
class SBox;
class SImage;
class SOverlay;
struct FSlateDynamicImageBrush;

class SFellMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFellMenu) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, AFellwaterWalker* InWalker);
	virtual void Tick(const FGeometry& Geometry, double Now, float Delta) override;
	void BeginTravel();
	void LoadingDrawn();
	bool IsTravelling() const { return bTravelling; }
	static FIntPoint OptionLocation(int32 Row);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual TOptional<TSharedRef<SWidget>> OnMapCursor(const FCursorReply& Reply) const override;

private:
	enum class EAction { Play, Explore, Valley, Moonfall, Hearth, Blackwater, GreatHall, Stillreach, NPCRoom, Title, Spawn, Remove, SafeGround, Settings, Controls, Keyboard, Gamepad, Quit, Apply, Defaults, Back, Keep, Duel };
	friend void StartMenuReview(AFellwaterWalker& Walker, bool bMoonfall);
	friend void StartCalibrationReview(AFellwaterWalker& Walker);
	friend void StartGraphicsAudit(AFellwaterWalker& Walker);
	enum class EPage { Home, Places, Settings, Controls, ConfirmDisplay, Calibration, Preview };
	void ShowHome(EAction Focus = EAction::Play);
	void ShowPlaces();
	void ShowSettings(bool bReturning = false);
	void ChangeGroup(int32 Group);
	FReply SettingsKey(const FKeyEvent& Event);
	int32 SettingsGroup = 0;
	FText OutputStatus;
	FFellCalibration PreviousCalibration;
	void ShowCalibration(int32 Focus = 0);
	void CalibrationAction(int32 Row);
	void LeaveCalibration(bool bSave);
	FReply HandleCalibrationKey(const FKeyEvent& Event);
	bool bFirstCalibration = false;
	void PreviewDisplay();
	void RevertDisplay();
	void FinishRevert();
	void ShowControls();
	void BeginPage(EPage PageType);
	void ShowList(TSharedRef<SWidget> Choices, FText Heading);
	FText Description() const;
	TSharedRef<SWidget> KeyGuide() const;
	void SelectRow(int32 Row);
	void Activate(EAction Action);
	void Change(int32 Row, int32 Direction);
	TSharedRef<SWidget> Button(EAction Action, FText Text, FName Icon);
	TSharedRef<SWidget> Option(int32 Row);

	TWeakObjectPtr<AFellwaterWalker> Walker;
	FFellScore TitleScore;
	double TitleFadeEnd = 0.;
	TSharedPtr<SBox> Page;
	TSharedPtr<SWidget> Quill;
	struct FPreview
	{
		EAction Place;
		TSharedPtr<FSlateDynamicImageBrush> Brush;
		TSharedPtr<SImage> Layer;
		float Weight = 0.f;
	};
	TSharedPtr<SOverlay> Landscapes;
	TArray<FPreview> Views;
	TArray<EAction> Actions;
	FFellSettings Draft;
	FFellSettings::FOutput PreviousOutput;
	FFellSettings::FOutput PendingOutput;
	double ConfirmUntil = 0.;
	double RestoreUntil = 0.;
	FText Message;
	int32 Selected = 0;
	int32 HoveredRow = INDEX_NONE;
	EPage Current = EPage::Home;
	bool bGamepad = false;
	bool bTravelling = false;
	bool bStoryTravel = false;
	bool bInsideKeep = false;
	FName Destination;
};
