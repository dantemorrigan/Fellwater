#include "FellCombatHUD.h"
#include "FellDialogue.h"
#include "FellHints.h"
#include "FellInterface.h"
#include "GreatHall.h"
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
	if (Knight->RiftVeil > 0.f && !(Knight->Menu && Knight->Menu->IsTravelling()))
	{
		const float Fade = FMath::SmoothStep(0.f,1.f,Knight->RiftVeil);
		const float Width = Canvas->SizeX;
		const float Height = Canvas->SizeY;
		DrawRect(FLinearColor(.42f,.56f,.69f,Fade),0.f,0.f,Width,Height);
		const double Time = FPlatformTime::Seconds();
		for (int32 I=1; I<=72; ++I)
		{
			const float Depth = FMath::Frac(I*.618 + Time*(.17 + .03*(I%7)));
			const float Radius = Width*(.02f+.69f*Depth*Depth);
			const float Angle = I*2.39996f + .21f*Depth;
			const float Size = Width*(.0016f+.007f*Depth);
			Stamp(TEXT("Star"),Width*.5f+Radius*FMath::Cos(Angle),Height*.5f+Radius*FMath::Sin(Angle),
				Size,Size,FLinearColor(.87f,.96f,1.f,Fade*.74f*FMath::Sin(UE_PI*Depth)));
		}
		if (Knight->Warmup) { Knight->Warmup->OverlayDrawn(); }
		return;
	}
	const bool bStoryTravel = Knight->Story && Knight->Story->IsTravelling();
	const bool bTravel = Knight->Menu && Knight->Menu->IsTravelling();
	// Hold the same surface across the handoff, including the new pawn
	// before its first Tick. LoadingDrawn may release the old menu.
	const bool bVillageHandoff = Knight->bHearth && Knight->FramesBeforeInterpolation > 2;
	if (bStoryTravel || bTravel || !Knight->bInitializedView || Knight->Warmup || bVillageHandoff)
	{
		FellLoading::Draw(*this, CanvasMark(TEXT("Loading")), Canvas->SizeX, Canvas->SizeY,
			bStoryTravel || bTravel ? nullptr : Knight->Warmup.Get());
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
	if (Knight->Menu || Knight->Sword->Executing() || Knight->Profile) { return; }
	if (Knight->bArena || Knight->bLocked || Knight->Sword->Heat()>0.) { DrawDuel(*Knight); }
	if (Knight->Health <= 0 || Knight->ResultTime > 0.f) { return; }
	if ((!Knight->Settings || Knight->Settings->SubtitlesEnabled()) && !(Knight->Story && Knight->Story->Ended()))
	{
		if (auto* Dialogue = GetWorld()->GetSubsystem<UFellDialogue>())
		{
			Dialogue->DrawSubtitles(*Canvas, Knight->Story ? Knight->Story->ReservedPromptHeight() : 0.f);
		}
	}
	if (Knight->Story && Knight->Story->Draw(*this,Canvas->SizeX,Canvas->SizeY)) { return; }
	if (!Knight->Story && Knight->GreatHall && !Knight->GreatHall->Prompt().IsEmpty())
	{
		FFellHints::Prompt(*this,Canvas->SizeX,Canvas->SizeY,Knight->GreatHall->Prompt());
		return;
	}
	if (Knight->bFriendlyInSight) { return; }
	if (!IsValid(Knight->Opponent) && Knight->Sword->IsSheathed() && !Knight->Sword->CastingBlend()) { return; }

	const float X = .5f * Canvas->SizeX;
	const float Y = .5f * Canvas->SizeY;
	const float Scale = FellUI::PromptScale(Canvas->SizeX, Canvas->SizeY);
	const float Size = FMath::RoundToFloat(5.f * Scale) * 2.f;
	if (!Knight->bLocked || Knight->Sword->CastingBlend()>0.) { Stamp(TEXT("Aim"), X, Y, Size, Size, FLinearColor::White); }

	const bool Stuck = Knight->Sword->IsLodged();
	const AFellWight* Target = Knight->Opponent;
	if (!Stuck && (!IsValid(Target) || !Knight->Sword->CanExecute(*Target))) { return; }

	const FText Action = Stuck ? NSLOCTEXT("FellCombat","Release","Pull free") :
		Knight->bArena ? (Knight->Sword->Heat()>.02 ? NSLOCTEXT("FellCombat","Verdict","Iron Verdict") :
			NSLOCTEXT("FellCombat","Vigil","Last Vigil")) :
		NSLOCTEXT("FellCombat","Finish","Execute");
	const FText Key = FText::FromString(Knight->bPadInput ? TEXT("Y") : TEXT("E"));
	const float Remaining = Stuck ? -1.f : 1.f-FMath::Clamp(float(Target->GetMoveTime()/FWightMotion::Duration(EWightMove::Stagger)),0.f,1.f);
	FFellHints::Prompt(*this, Canvas->SizeX, Canvas->SizeY,
		FText::Format(NSLOCTEXT("FellCombat","Prompt","[{0}] {1}"),Key,Action),.72f,Remaining);
}
