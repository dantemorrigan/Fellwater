#include "FellStory.h"

#if !UE_BUILD_SHIPPING
#include "FellForest.h"
#include "FellLeafContact.h"
#include "FellSedan.h"
#include "FellSettings.h"
#include "Fellwater.h"
#include "Components/SpotLightComponent.h"
#include "Containers/Ticker.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"
#include "Slate/SlateViewportProvider.h"
#include "UnrealClient.h"

namespace NightTrail
{
	// A green-channel grid covers the final SDR game window including Slate.
	// Keep only three grids and six asynchronous staging buffers, never a film.
	struct FGrid
	{
		float Tiles[8 * 6]{};
		float Mean = 0.f;
	};

	struct FMeter
	{
		struct FSlot
		{
			TUniquePtr<FRHIGPUTextureReadback> Copy;
			FString Label;
		};
		FSlot Slots[6];
		int32 Next = 0, Skipped = 0;
		FString Label, Reading;
		FGrid Older, Last;
		int32 Samples = 0, Spikes = 0, PeakTiles = 0;
		float PeakMean = 0.f;

		void Measure(const FGrid& Frame)
		{
			if (++Samples >= 3)
			{
				int32 Flashes = 0;
				for (int32 I = 0; I < UE_ARRAY_COUNT(Frame.Tiles); ++I)
				{
					const float A = Older.Tiles[I], B = Last.Tiles[I], C = Frame.Tiles[I];
					if (FMath::Abs(A-C) < 3.f && FMath::Abs(B-A) > 8.f && FMath::Abs(B-C) > 8.f) { ++Flashes; }
				}
				PeakTiles = FMath::Max(PeakTiles, Flashes);
				const float Excursion = FMath::Abs(Last.Mean - .5f * (Older.Mean + Frame.Mean));
				PeakMean = FMath::Max(PeakMean, Excursion);
				if (Flashes >= 12 || (Excursion > 4.f && FMath::Abs(Older.Mean-Frame.Mean) < 2.f)) { ++Spikes; }
			}
			Older = Last;
			Last = Frame;
		}

		void Report()
		{
			if (Reading.IsEmpty()) { return; }
			UE_LOG(LogTemp,Display,TEXT("NightTrail %s presents=%d spikes=%d peakTiles=%d/48 peakMean=%.3f/255 skipped=%d"),
				*Reading,Samples,Spikes,PeakTiles,PeakMean,Skipped);
			Samples = Spikes = PeakTiles = Skipped = 0;
			PeakMean = 0.f;
		}

		void Present(FRHITexture* Image)
		{
			if (!Image || Image->GetSizeX() != 2560 || Image->GetSizeY() != 1440) { return; }
			const bool TenBit = Image->GetFormat() == PF_A2B10G10R10;
			if (!TenBit && Image->GetFormat() != PF_B8G8R8A8 && Image->GetFormat() != PF_R8G8B8A8) { return; }
			FSlot& Slot = Slots[Next];
			if (!Slot.Label.IsEmpty())
			{
				if (!Slot.Copy->IsReady()) { ++Skipped; return; }
				if (Reading != Slot.Label) { Report(); Reading = Slot.Label; }
				int32 Pitch = 0;
				const auto* Pixels = static_cast<const uint32*>(Slot.Copy->Lock(Pitch));
				if (!Pixels) { return; }
				FGrid Frame;
				for (int32 Y=4; Y<1440; Y+=8)
				{
					for (int32 X=4; X<2560; X+=8)
					{
						const uint32 Green = (Pixels[Y*Pitch+X] >> (TenBit ? 12 : 8)) & 255;
						Frame.Tiles[(Y/240)*8 + X/320] += Green;
					}
				}
				Slot.Copy->Unlock();
				for (float& Tile : Frame.Tiles) { Tile /= 1200.f; Frame.Mean += Tile/48.f; }
				Measure(Frame);
			}
			Slot.Label = Label;
			if (!Label.IsEmpty())
			{
				if (!Slot.Copy) { Slot.Copy = MakeUnique<FRHIGPUTextureReadback>(TEXT("NightTrail")); }
				auto& Cmd = FRHICommandListImmediate::Get();
				Cmd.Transition(FRHITransitionInfo(Image, ERHIAccess::Unknown, ERHIAccess::CopySrc));
				Slot.Copy->EnqueueCopy(Cmd,Image,FIntVector::ZeroValue,0,FIntVector(2560,1440,1));
			}
			Next = (Next+1) % UE_ARRAY_COUNT(Slots);
		}
	};
}

struct FNightTrailReview
{
	TSharedRef<NightTrail::FMeter, ESPMode::ThreadSafe> Meter = MakeShared<NightTrail::FMeter, ESPMode::ThreadSafe>();
	FDelegateHandle Handle;
	TArray<float> Times;

	explicit FNightTrailReview(UGameViewportClient& Client)
	{
		Handle = FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().AddLambda(
			[Window=Client.GetWindow().Get(), Probe=Meter](SWindow& Current, ISlateViewportProvider& Viewport)
			{
				if (Window == &Current) { Probe->Present(Viewport.GetBackBufferResource()); }
			});
	}

	void Observe(FString Label)
	{
		ENQUEUE_RENDER_COMMAND(NightTrailObserve)([Probe=Meter, Label=MoveTemp(Label)](FRHICommandListImmediate&)
		{
			Probe->Label = Label;
		});
	}

	~FNightTrailReview()
	{
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().Remove(Handle);
		}
		ENQUEUE_RENDER_COMMAND(NightTrailFinish)([Probe=Meter](FRHICommandListImmediate&) { Probe->Report(); });
	}
};

void FFellStory::ReviewNightTrail(APlayerController& Pad, float Dt, bool& Use)
{
	using F = FFellSettings;
	F& Options = *Knight.Settings;
	static const bool Detail = FParse::Param(FCommandLine::Get(),TEXT("NightTrailDetail"));
	if (!Sedan || Age > 55.f)
	{
		UE_LOG(LogTemp,Error,TEXT("NightTrail requires GreenForest?Story and game focus (step %d)"),Step);
		FPlatformMisc::RequestExit(false);
		return;
	}
	auto Key = [&](FKey Button, bool Down)
	{
		Pad.InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Button,
			Down ? IE_Pressed : IE_Released,Down ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
	};
	auto Next = [&]() { ++Step; Wait = 0; };
	if (Step == 0)
	{
		const auto Output = F::FOutput::Current();
		const auto* Branch = GConfig->FindBranch(TEXT("GameUserSettings"), GGameUserSettingsIni);
		if (Output.Mode != EWindowMode::Windowed || Output.Size != FIntPoint(2560,1440) || !Branch
			|| !FPaths::IsSamePath(Branch->IniPath, FPaths::ProjectSavedDir()/TEXT("NightTrailReview.ini")))
		{
			UE_LOG(LogTemp,Error,TEXT("NightTrail needs a 2560x1440 window and isolated Saved/NightTrailReview.ini"));
			FPlatformMisc::RequestExit(false);
			return;
		}
		UE_LOG(LogTemp,Display,TEXT("NightTrail windowed=%dx%d loaded=%s sprint=%s"),Output.Size.X,Output.Size.Y,
			*Options.ValueText(F::Preset).ToString(),*Options.ValueText(F::SprintMode).ToString());
		Sedan->ReviewStation(90.);
		Next();
	}
	if (!Forest)
	{
		if (Step == 1 && Age > 1.f && Sedan->Parked()) { Key(EKeys::E,true); Next(); }
		else if (Step == 2) { Key(EKeys::E,false); Next(); }
		return;
	}
	if (!FApp::HasFocus()) { return; }
	auto Place = [&](double X, double Y, FRotator Aim)
	{
		Stop();
		const FVector Feet = Forest->OnTrail(FVector(X,Y,100.));
		Knight.SetActorLocation(Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
		Knight.ResetFooting();
		Knight.Head.LastPosition = Knight.GetActorLocation();
		Knight.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Pad.SetControlRotation(Aim);
	};
	auto Shot = [&](FString Name)
	{
		const FString File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/NightTrail")/(Name+TEXT(".png")));
		FScreenshotRequest::RequestScreenshot(File,false,false);
	};
	auto Apply = [&](int32 Level, int32 Generation)
	{
		Options.SetPlaying(false);
		Options.SetPreset(Level);
		if (Detail && Generation) { Options.Rows[F::UpscaleQuality].Value = 1; }
		Options.Rows[F::FrameGeneration].Value = Generation;
		Options.ApplyVideo();
		Knight.ApplyLens();
		Options.SetPlaying(true);
		auto Var = [](const TCHAR* Name)
		{
			const auto* CVar = IConsoleManager::Get().FindConsoleVariable(Name);
			return CVar ? CVar->GetFloat() : -1.f;
		};
		UE_LOG(LogTemp,Display,TEXT("NightTrail %s %s %s scale=%.2f FG=%.0f RT=%.0f DoF=%.0f motion=%.0f sharpen=%.2f"),
			*Options.ValueText(F::Preset).ToString(),*Options.ValueText(F::Upscaler).ToString(),
			*Options.ValueText(F::UpscaleQuality).ToString(), Var(TEXT("r.ScreenPercentage")), Var(TEXT("r.FidelityFX.FI.Enabled")),
			Var(TEXT("r.RayTracing.Shadows")),Var(TEXT("r.DepthOfFieldQuality")),Var(TEXT("r.MotionBlurQuality")),Var(TEXT("r.Tonemapper.Sharpen")));
	};
	Wait += Dt;
	auto Cross = [&](float T) { return Wait >= T && Wait-Dt < T; };
	if (Step <= 3)
	{
		NightTrail = MakeShared<FNightTrailReview>(*Knight.GetWorld()->GetGameViewport());
		Apply(3,0);
		Place(1210.,102.,FRotator(-59.,8.,0.));
		// Same ground, same load and light for the two tread designs.
		for (int32 I=0; I<2 && Knight.LeafContact.IsValid(); ++I)
		{
			const FVector Point(1327.-4.*I,103.+26.*I,0.);
			FHitResult Floor;
			if (Knight.GetWorld()->LineTraceSingleByChannel(Floor,Point+FVector(0,0,100),Point-FVector(0,0,100),
				ECC_Pawn,FCollisionQueryParams(SCENE_QUERY_STAT(TreadReview),true,&Knight)))
			{
				Knight.LeafContact->PlantBoot(Floor,FRotator(0.,8.,0.).Vector(),true,1.f,I==1);
			}
		}
		Step = 4;
		Wait = 0;
		return;
	}
	if (Step == 4)
	{
		if (Detail)
		{
			if (Cross(.6f)) { Shot(TEXT("Treads")); }
			if (Cross(1.35f)) { Pad.SetControlRotation(FRotator(-87.,-82.,0.)); Key(EKeys::D,true); }
			if (Cross(2.27f)) { Key(EKeys::D,false); Key(EKeys::A,true); }
			if (Cross(3.27f)) { Key(EKeys::A,false); }
			if (Cross(3.75f)) { Place(1180.,95.,FRotator(-51.,7.,0.)); Use = true; }
			if (Cross(5.8f)) { Shot(TEXT("TreadsLit")); }
			if (Cross(6.5f))
			{
				Apply(3,1);
				Place(1200.,95.,FRotator(-11.,9.,0.));
				Next();
			}
			return;
		}
		if (Cross(.68f)) { Shot(TEXT("Treads")); }
		if (Cross(.9f)) { Pad.SetControlRotation(FRotator(-87.,-90.,0.)); Key(EKeys::D,true); }
		if (Cross(1.57f)) { Shot(TEXT("Sidestep")); }
		if (Cross(1.82f)) { Key(EKeys::D,false); Key(EKeys::A,true); }
		if (Cross(2.82f)) { Key(EKeys::A,false); }
		if (Cross(3.2f))
		{
			Place(1360.,136.,FRotator(7.,-88.,0.));
			Use = true;
			// Diagnostic control: change only the beam shadow path.
			Forest->Beam->SetCastRaytracedShadows(ECastRayTracedShadow::UseProjectSetting);
		}
		if (Cross(5.2f)) { Shot(TEXT("RayControl")); }
		if (Cross(5.55f)) { Forest->Beam->SetCastRaytracedShadows(ECastRayTracedShadow::Disabled); }
		if (Cross(6.5f)) { Shot(TEXT("Ultra")); }
		if (Cross(6.9f)) { Apply(2,0); }
		if (Cross(8.1f)) { Shot(TEXT("High")); }
		if (Wait > 8.5f)
		{
			if (Forest->LightPower() < .99f || Forest->CrowTime() < 4.7f) { UE_LOG(LogTemp,Error,TEXT("NightTrail missing night or beam")); }
			Next();
		}
		return;
	}

	if (Detail)
	{
		// Match the RT / DLSS Quality / FSR combination used during the report.
		const double X = Knight.GetActorLocation().X;
		const double Yaw = 9.-35.*FMath::SmoothStep(1580.,1920.,X)
			+36.*FMath::SmoothStep(2460.,2910.,X)+13.*FMath::SmoothStep(3700.,4160.,X);
		Pad.SetControlRotation(FRotator(-9.,Yaw,0.));
		if (Cross(1.f)) { Key(EKeys::W,true); Key(EKeys::Gamepad_LeftThumbstick,true); }
		if (Cross(1.13f)) { Key(EKeys::Gamepad_LeftThumbstick,false); }
		if (Cross(1.35f)) { NightTrail->Observe(TEXT("CustomRTQualityFSR2x")); }
		if (Cross(7.8f))
		{
			NightTrail->Observe(TEXT(""));
			UE_LOG(LogTemp,Display,TEXT("NightTrail L3 toggle speed=%.0f pos=%s"),
				Knight.GetVelocity().Size2D(),*Knight.GetActorLocation().ToCompactString());
			Key(EKeys::W,false);
		}
		if (Cross(8.4f))
		{
			NightTrail.Reset();
			Knight.OpenMenu(Pad,false);
			FTSTicker::GetCoreTicker().AddTicker(TEXT("NightTrailMenu"),.5f,[Tick=0](float) mutable
			{
				auto Press = [](FKey K)
				{
					const FKeyEvent Event(K,FModifierKeysState(),0,false,0,0);
					FSlateApplication::Get().ProcessKeyDownEvent(Event);
					FSlateApplication::Get().ProcessKeyUpEvent(Event);
				};
				if (Tick == 0) { Press(EKeys::End); Press(EKeys::Up); Press(EKeys::Up); Press(EKeys::Enter); }
				if (Tick == 1)
				{
					const auto File = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/NightTrail/SprintMode.png"));
					FScreenshotRequest::RequestScreenshot(File,true,false,false,FIntRect(),true);
				}
				if (++Tick == 4) { FPlatformMisc::RequestExit(false); return false; }
				return true;
			});
		}
		return;
	}

	// Match the route and turn by distance. Compare High with and without
	// interpolation, then the identical ungenerated route at Ultra.
	const int32 Pass = (Step-5)/2;
	if (Pass >= 3)
	{
		if (NightTrail && Wait > .25f) { NightTrail.Reset(); }
		if (Wait > .65f) { FPlatformMisc::RequestExit(false); }
		return;
	}
	const TCHAR* Names[] = {TEXT("HighRun"),TEXT("HighFSR2x"),TEXT("UltraRun")};
	if (Step % 2)
	{
		Place(1200.,95.,FRotator(-11.,9.,0.));
		Apply(Pass == 2 ? 3 : 2,Pass == 1 ? 1 : 0);
		Options.Rows[F::SprintMode].Value = Pass == 1 ? 0 : 1;
		Options.Save();
		F Loaded;
		Loaded.Load();
		if (Loaded.UsesSprintToggle() != Options.UsesSprintToggle() || !Loaded.MatchesPreset())
		{
			UE_LOG(LogTemp,Error,TEXT("NightTrail failed to restore sprint mode or preset"));
		}
		Next();
		return;
	}
	const double X = Knight.GetActorLocation().X;
	Pad.SetControlRotation(FRotator(-11.,9.-35.*FMath::SmoothStep(1580.,1920.,X),0.));
	if (Cross(.85f)) { Key(EKeys::W,true); Key(EKeys::LeftShift,true); }
	if (Pass != 1 && Cross(.98f)) { Key(EKeys::LeftShift,false); }
	if (Cross(1.14f)) { NightTrail->Observe(Names[Pass]); }
	if (Wait > 1.14f && Wait < 3.22f) { NightTrail->Times.Add(Dt*1000.f); }
	if (Cross(3.22f))
	{
		NightTrail->Observe(TEXT(""));
		auto& Times = NightTrail->Times;
		Times.Sort();
		if (!Times.IsEmpty())
		{
			UE_LOG(LogTemp,Display,TEXT("NightTrail %s frames=%d median=%.2f p95=%.2f ms speed=%.0f pos=%s"),
				Names[Pass],Times.Num(),Times[Times.Num()/2],Times[FMath::CeilToInt(.95*Times.Num())-1],
				Knight.GetVelocity().Size2D(),*Knight.GetActorLocation().ToCompactString());
			Times.Reset();
		}
		if (Pass == 2) { Shot(TEXT("Running")); }
		if (Pass == 1) { Key(EKeys::LeftShift,false); }
		else { Key(EKeys::Gamepad_LeftThumbstick,true); }
	}
	if (Pass != 1 && Cross(3.36f)) { Key(EKeys::Gamepad_LeftThumbstick,false); }
	if (Wait >= 3.86f)
	{
		UE_LOG(LogTemp,Display,TEXT("NightTrail %s after %s speed=%.0f"), Names[Pass],
			Pass == 1 ? TEXT("Shift release") : TEXT("L3 tap"), Knight.GetVelocity().Size2D());
		Key(EKeys::W,false);
		Next();
	}
}
#endif
