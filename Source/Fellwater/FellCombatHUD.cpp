#include "FellCombatHUD.h"
#include "FellDialogue.h"
#include "FellHints.h"
#include "FellLoading.h"
#include "FellMenu.h"
#include "FellMenuReview.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "FellSword.h"
#include "FellStory.h"
#include "FellWarmup.h"
#include "Fellwater.h"
#include "FellWight.h"
#include "GameFramework/PlayerController.h"

UTexture2D* AFellCombatHUD::CanvasMark(FName Name)
{
	if (!Marks.Contains(Name))
	{
		const FString File = FPaths::ProjectContentDir() / TEXT("Interface/Canvas") / (Name.ToString() + TEXT(".png"));
		Marks.Add(Name, FImageUtils::ImportFileAsTexture2D(File));
	}
	return Marks[Name];
}

void AFellCombatHUD::Stamp(FName Name, float CenterX, float CenterY, float Width, float Height, FLinearColor Tint)
{
	if (UTexture2D* Texture = CanvasMark(Name))
	{
		DrawTexture(Texture, CenterX - Width*.5f, CenterY - Height*.5f, Width, Height, 0, 0, 1, 1, Tint);
	}
}

void AFellCombatHUD::PostRender()
{
	// The travel handoff must still run when ShowHUD disables DrawHUD.
	Super::PostRender();
	const auto* Knight = PlayerOwner ? Cast<AFellwaterWalker>(PlayerOwner->GetPawn()) : nullptr;
	if (!Canvas || !Knight) { return; }
	const bool bStoryTravel = Knight->Story && Knight->Story->IsTravelling();
	const bool bTravel = Knight->Menu && Knight->Menu->IsTravelling();
	// Hold the same surface across the handoff, including the new pawn
	// before its first Tick. LoadingDrawn may release the old menu.
	const bool bVillageHandoff = Knight->bHearth && Knight->FramesBeforeInterpolation > 2;
	if (bStoryTravel || bTravel || !Knight->bInitializedView || Knight->Warmup || bVillageHandoff)
	{
		FellLoading::Draw(*this, CanvasMark(TEXT("Loading")), Canvas->SizeX, Canvas->SizeY);
		if (Knight->Warmup) { Knight->Warmup->OverlayDrawn(); }
#if !UE_BUILD_SHIPPING
		MarkLoadingReview();
#endif
		if (bStoryTravel) { Knight->Story->LoadingDrawn(); }
		else if (bTravel) { Knight->Menu.ToSharedRef()->LoadingDrawn(); }
	}
	else if (const float Fade = Knight->Boundary.Fade(); Fade > 0.f)
	{
		DrawRect(FLinearColor(0,0,0,Fade),0,0,Canvas->SizeX,Canvas->SizeY);
	}
}

void AFellCombatHUD::DrawHUD()
{
	Super::DrawHUD();
	const auto* Knight = PlayerOwner ? Cast<AFellwaterWalker>(PlayerOwner->GetPawn()) : nullptr;
	if (!Canvas || !Knight || !Knight->bInitializedView || Knight->Warmup) { return; }
	if (Knight->Story && Knight->Story->IsTravelling()) { return; }
	if (Knight->Menu || Knight->Health <= 0 || Knight->Sword->Executing() || Knight->Profile) { return; }
	if ((!Knight->Settings || Knight->Settings->SubtitlesEnabled()) && !(Knight->Story && Knight->Story->Ended()))
	{
		if (auto* Dialogue = GetWorld()->GetSubsystem<UFellDialogue>())
		{
			Dialogue->DrawSubtitles(*Canvas, Knight->Story ? Knight->Story->ReservedPromptHeight() : 0.f);
		}
	}
	if (Knight->Story && Knight->Story->Draw(*this,Canvas->SizeX,Canvas->SizeY)) { return; }
	if (!IsValid(Knight->Opponent) && Knight->Sword->IsSheathed() && !Knight->Sword->CastingBlend()) { return; }

	const float X = .5f * Canvas->SizeX;
	const float Y = .5f * Canvas->SizeY;
	const float Scale = FMath::Clamp(Canvas->SizeY / 1080.f, .78f, 2.4f);
	const float Size = FMath::RoundToFloat(5.f * Scale) * 2.f;
	Stamp(TEXT("Aim"), X, Y, Size, Size, FLinearColor::White);

	const bool Stuck = Knight->Sword->IsLodged();
	const AFellWight* Target = Knight->Opponent;
	if (!Stuck && (!IsValid(Target) || !Knight->Sword->CanExecute(*Target))) { return; }

	const FText Action = Stuck ? NSLOCTEXT("FellCombat","Release","Pull free") :
		NSLOCTEXT("FellCombat","Finish","Execute");
	const FText Key = FText::FromString(Knight->bPadInput ? TEXT("Y") : TEXT("E"));
	const float Remaining = Stuck ? -1.f : 1.f-FMath::Clamp(float(Target->GetMoveTime()/FWightMotion::Duration(EWightMove::Stagger)),0.f,1.f);
	FFellHints::Prompt(*this, Canvas->SizeX, Canvas->SizeY,
		FText::Format(NSLOCTEXT("FellCombat","Prompt","[{0}] {1}"),Key,Action),.72f,Remaining);
}
