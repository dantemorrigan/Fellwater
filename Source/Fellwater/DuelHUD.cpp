#include "FellCombatHUD.h"
#include "Engine/Canvas.h"
#include "FellHints.h"
#include "FellInterface.h"
#include "FellSword.h"
#include "FellWight.h"
#include "Fellwater.h"

#define LOCTEXT_NAMESPACE "FellDuel"

void AFellCombatHUD::DrawLesson(const AFellwaterWalker& Knight)
{
	using Player = AFellwaterWalker;
	const auto& Enemy = *Knight.Opponent;
	const auto& Sword = *Knight.Sword;
	const bool Pad = Knight.bPadInput;
	const float Now = Knight.BoutTime;
	const int32 W = Canvas->SizeX, H = Canvas->SizeY;
	const float S = FellUI::CanvasScale(W,H,.88f) * (1080.f / 768.f);
	const float X = .95f - 132.f*S/W;
	const float Y = 1.f - 129.f*S/H;
	if (Sword.IsLodged() || Sword.CanExecute(Enemy)) { return; }
	if (Enemy.GetMove()==EWightMove::Stagger)
	{
		FFellHints::Prompt(*this,W,H,LOCTEXT("Close","Face him at sword’s reach"),Y,-1.f,X);
		return;
	}
	if (Enemy.Down() || Sword.IsSheathed() || Sword.CastingBlend()>.05) { return; }
	if (Knight.bExhausted && !Sword.HasCounter()) { return; }
	if (Enemy.GuardBroken())
	{
		FFellHints::Prompt(*this,W,H,Pad ? LOCTEXT("OpenPad","[RT] Strike now") : LOCTEXT("Open","[LMB] Strike now"),Y,-1.f,X);
		return;
	}
	if (Sword.ChargeMeter()>0.f || Knight.DuelStepLeft>0.f) { return; }

	// An unlearned action gets one short cue per bout. A parry can
	// interrupt a less urgent cue before the counter window closes.
	const uint8 Learned = Knight.DuelLessons;
	const uint8 Pending = uint8(~(Learned | Duel.Shown));
	const bool Close = FVector::DistSquared2D(Knight.GetActorLocation(),Enemy.GetActorLocation()) < FMath::Square(320.);
	const float Duration = 3.9f;
	if ((Learned & Duel.Lesson) || Now-Duel.LessonAt >= Duration)
	{
		if (Duel.Lesson) { Duel.NextLesson = Now+.85f; }
		Duel.Lesson = 0;
	}
	uint8 Next = 0;
	if (Sword.HasCounter() && (Pending & Player::LearnRiposte)) { Next = Player::LearnRiposte; }
	else if (Close && (Pending & Player::LearnGuard) && Duel.Lesson!=Player::LearnRiposte) { Next = Player::LearnGuard; }
	else if (!Duel.Lesson && Now >= Duel.NextLesson)
	{
		if ((Pending & Player::LearnLock) && !Knight.bLocked) { Next = Player::LearnLock; }
		else if (Knight.IsKitDuel() && (Pending & Player::LearnCharge)) { Next = Player::LearnCharge; }
		else if (Knight.IsKitDuel() && (Pending & Player::LearnStep)) { Next = Player::LearnStep; }
		else if (Close && (Pending & Player::LearnLight)) { Next = Player::LearnLight; }
		else if (Close && (Pending & Player::LearnHeavy)) { Next = Player::LearnHeavy; }
		else if (!Knight.IsKitDuel() && (Pending & Player::LearnFire) && Sword.Heat()<=0 && Sword.Recharge()<=0) { Next = Player::LearnFire; }
	}
	if (Next)
	{
		Duel.Lesson = Next;
		Duel.Shown |= Next;
		Duel.LessonAt = Now;
	}
	if (!Duel.Lesson) { return; }
	FText Text;
	switch (Duel.Lesson)
	{
	case Player::LearnLock:
		Text = Pad ? LOCTEXT("FocusPad","Press [RS] to lock on") : LOCTEXT("Focus","[MMB] Lock on"); break;
	case Player::LearnGuard:
		Text = Pad ? LOCTEXT("TapPad","Tap [LT] as the blade arrives") : LOCTEXT("Tap","Tap [F] as the blade arrives"); break;
	case Player::LearnRiposte:
		Text = Pad ? LOCTEXT("ClashPad","[RT] Riposte after a parry") : LOCTEXT("Clash","[LMB] Riposte after a parry"); break;
	case Player::LearnLight:
		Text = Pad ? LOCTEXT("CutPad","[RT] Quick cut") : LOCTEXT("Cut","[LMB] Quick cut"); break;
	case Player::LearnHeavy:
		Text = Pad ? LOCTEXT("HeavyPad","[RB] Heavy cut") : LOCTEXT("Heavy","[RMB] Heavy cut"); break;
	case Player::LearnCharge:
		Text = Pad ? LOCTEXT("LoadPad","Hold [RB] to break guard") : LOCTEXT("Load","Hold [RMB] to break guard"); break;
	case Player::LearnStep:
		Text = Pad ? LOCTEXT("StepPad","[D-pad Down] Quickstep") : LOCTEXT("Step","[Left Alt] Quickstep"); break;
	case Player::LearnFire:
		Text = Pad ? LOCTEXT("KindlePad","[B] Kindle blade") : LOCTEXT("Kindle","[C] Kindle blade"); break;
	default: return;
	}
	const float Age = Now-Duel.LessonAt;
	const float In = Duel.Lesson == Player::LearnRiposte ? 1.f : FMath::SmoothStep(0.f,.23f,Age);
	FFellHints::Prompt(*this,W,H,Text,Y,-1.f,X,In*(1.f-FMath::SmoothStep(Duration-.42f,Duration,Age)));
}

void AFellCombatHUD::DrawDuel(const AFellwaterWalker& Knight)
{
	using namespace FellUI;
	const int32 W = Canvas->SizeX, H = Canvas->SizeY;
	const float S = FellUI::CanvasScale(W,H,.88f) * (1080.f / 768.f);
	const float Mid = W*.5f;
	const auto* Enemy = Knight.Opponent.Get();
	const auto& Sword = *Knight.Sword;
	const bool Pad = Knight.bPadInput;
	if (Knight.ResultTime>0.f)
	{
		const float Fade = FMath::SmoothStep(.48f,1.25f,Knight.ResultTime);
		DrawRect(Ink.CopyWithNewOpacity(.33f*Fade),0,0,W,H);
		FFellHints::End(*this,W,H,Knight.Health>0.f ? LOCTEXT("Victory","VICTORY") : LOCTEXT("Defeat","DEFEAT"),Fade);
		FFellHints::Prompt(*this,W,H,Pad ? LOCTEXT("AgainPad","[A] Rematch     [Menu] Pause") :
			LOCTEXT("Again","[Enter] Rematch     [Esc] Pause"),.72f,-1.f,.5f,Fade);
		return;
	}
	const float Heat = Sword.Heat();
	const auto Label = [&](const FText& Text, float X, float Y, float Alpha = 1.f)
	{
		UFont* Font = FellHintStyle::Face(EFace::Caps,18*S);
		float Width, Height;
		GetTextSize(Text.ToString(),Width,Height,Font);
		DrawText(Text.ToString(),Ink.CopyWithNewOpacity(Alpha),X-Width*.5f+S,Y-Height*.5f+S,Font);
		DrawText(Text.ToString(),Light.CopyWithNewOpacity(Alpha),X-Width*.5f,Y-Height*.5f,Font);
	};
	const float Hair = FMath::Max(1.f,S);
	const FLinearColor Brass(.54f,.32f,.115f);
	const auto HealthBar = [&](float L, float Y, float Span, float Health, float Trail, float Plate)
	{
		DrawRect(Brass,L-2*S,Y-2*S,Span+4*S,11*S);
		DrawRect(Ink,L-S,Y-S,Span+2*S,9*S);
		DrawRect(FLinearColor(.061f,.015f,.013f),L,Y,Span,7*S);
		// The leading edge is exact. The pale gap recedes behind a fresh wound.
		if (Trail>Health) { DrawRect(Gold,L+Span*Health,Y,Span*(Trail-Health),7*S); }
		DrawRect(FLinearColor(.47f,.023f,.018f),L,Y,Span*Health,7*S);
		DrawRect(FLinearColor(.81f,.094f,.051f),L,Y,Span*Health,2*S);
		DrawRect(Ink,L,Y+11*S,Span,3*S);
		DrawRect(Silver,L,Y+11*S,Span*Plate,2*S);
		Stamp(TEXT("Star"),L-6*S,Y+4*S,13*S,19*S,Gold);
		Stamp(TEXT("Star"),L+Span+6*S,Y+4*S,13*S,19*S,Gold);
	};
	if (Knight.bArena && IsValid(Enemy))
	{
		const float Now = Knight.BoutTime;
		if (Now<Duel.LastTime) { Duel = {}; }
		const float Dt = Now-Duel.LastTime;
		Duel.LastTime = Now;
		const float Health = FMath::Clamp(Knight.Health*.01f,0.f,1.f);
		const float Foe = FMath::Clamp(Enemy->GetHealth()*.01f,0.f,1.f);
		const float Stamina = FMath::Clamp(Knight.Stamina*.01f,0.f,1.f);
		const float Decay = 1.f-FMath::Exp(-5.3f*Dt);
		Duel.Health = FMath::Lerp(Duel.Health,Health,Decay);
		Duel.EnemyHealth = FMath::Lerp(Duel.EnemyHealth,Foe,Decay);
		Duel.Stamina = FMath::Lerp(Duel.Stamina,Stamina,1.f-FMath::Exp(-17.f*Dt));
		if (Health<=.25f && !Duel.bCritical) { Duel.HurtAt = Now; }
		if (Knight.bExhausted && !Duel.bSpent) { Duel.SpentAt = Now; }
		Duel.bCritical = Health<=.25f;
		Duel.bSpent = Knight.bExhausted;

		const float Top = .05f*H;
		Stamp(TEXT("Wash"),Mid,Top+34*S,557*S,111*S,FLinearColor::White.CopyWithNewOpacity(.89f));
		Label(LOCTEXT("Enemy","The Ashen Knight"),Mid,Top+15*S);
		HealthBar(Mid-177*S,Top+32*S,354*S,Foe,Duel.EnemyHealth,Enemy->PlateFraction());
		const float Balance = 167*S*Enemy->BalanceFraction();
		DrawRect(Gold,Mid-Balance,Top+50*S,2*Balance,Hair*2);
		Stamp(TEXT("Star"),Mid,Top+51*S,10*S,15*S,Gold);
		if (Enemy->GuardBroken()) { Label(LOCTEXT("Broken","Guard broken"),Mid,Top+76*S); }

		// Offset the shorter green track and notch its quarters. The silver
		// thread stays with the red health bar on both sides of the duel.
		const float L = .05f*W + 13*S;
		Stamp(TEXT("Wash"),L+100*S,Top+33*S,354*S,94*S,FLinearColor::White.CopyWithNewOpacity(.81f));
		HealthBar(L,Top+17*S,207*S,Health,Duel.Health,Knight.PlayerPlate);
		const float Track = Top+39*S;
		const float Reach = 172*S;
		const FLinearColor Jade = Knight.bExhausted ? Brass : FLinearColor(.071f,.415f,.236f);
		DrawRect(Ink,L-S,Track-S,Reach+2*S,8*S);
		DrawRect(Jade,L,Track,Reach*Duel.Stamina,6*S);
		DrawRect(Knight.bExhausted ? Gold : FLinearColor(.34f,.76f,.44f),L,Track,Reach*Duel.Stamina,Hair);
		for (int32 I=1; I<4; ++I) { DrawRect(Ink,L+I*Reach*.25f,Track,2*S,6*S); }
		DrawLine(L+Reach+3*S,Track,L+Reach+8*S,Track+3*S,Brass,Hair);
		DrawLine(L+Reach+8*S,Track+3*S,L+Reach+3*S,Track+6*S,Brass,Hair);
		const bool Spent = Duel.SpentAt >= Duel.HurtAt;
		const float Age = Now - (Spent ? Duel.SpentAt : Duel.HurtAt);
		if (Age<2.25f && (Spent ? Duel.bSpent : Duel.bCritical))
		{
			const float Opacity = FMath::SmoothStep(0.f,.13f,Age)*(1.f-FMath::SmoothStep(1.54f,2.25f,Age));
			Label(Spent ? LOCTEXT("Spent","Exhausted") : LOCTEXT("Wounded","Low health"),L+97*S,Top+75*S,Opacity);
		}
		if (Knight.IsKitDuel())
		{
			const float Power = Sword.ChargeMeter();
			if (Power>0.f)
			{
				DrawRect(Ink,Mid-78*S,Top+68*S,156*S,6*S);
				DrawRect(Power>=1.f ? Gold : Brass,Mid-78*S,Top+69*S,156*S*Power,4*S);
				if (Power>=1.f) { Label(LOCTEXT("Release","Release"),Mid,Top+92*S); }
			}
			Label(LOCTEXT("Style","Longsword trial"),.88f*W,Top+20*S);
		}
		const double Lead = Enemy->StrikeLead();
		if (!Knight.bExhausted && !Knight.bGuardDown && Knight.DuelStepLeft <= 0.f &&
			!Sword.IsAttacking() && !Sword.IsSheathed() && !Sword.CanParry() && !Sword.HasCounter() &&
			Lead <= .24 && Lead > .015)
		{
			Label(Knight.bPadInput ? LOCTEXT("ParryPad","Tap LT") : LOCTEXT("Parry","Tap F"),Mid,Top+92*S);
		}
		DrawLesson(Knight);
	}
	if (Knight.bLocked && IsValid(Enemy))
	{
		const FVector Point = Project(Enemy->Point(TEXT("Chest"))+FVector(0,0,6));
		if (Point.Z>0) { Stamp(TEXT("Aim"),Point.X,Point.Y,25*S,25*S,Gold); }
	}
	if (Heat>0.f || (Knight.bArena && Sword.Recharge()>0.f))
	{
		const float X = .95f*W-88*S;
		Stamp(TEXT("Wash"),X,H-60*S,283*S,86*S,FLinearColor::White.CopyWithNewOpacity(.78f));
		Label(Heat>0.f ? LOCTEXT("Fire","Flamebound") : LOCTEXT("Cooling","Cooling"),X,H-68*S);
		DrawRect(Ink,X-88*S,H-50*S,176*S,6*S);
		DrawRect(Heat>0.f ? FLinearColor(1,.26f,.035f) : Silver,X-88*S,H-50*S,176*S*(Heat>0.f ? Heat : 1.f-Sword.Recharge()/6.f),4*S);
	}
}
#undef LOCTEXT_NAMESPACE
