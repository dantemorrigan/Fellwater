#include "FellAuditFlash.h"

#if !UE_BUILD_SHIPPING
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/SlateRenderer.h"
#include "RenderingThread.h"
#include "RHIGPUReadback.h"
#include "ScreenPass.h"
#include "Slate/SlateViewportProvider.h"
#include "UnrealClient.h"

namespace FellFlash
{
	constexpr int32 Columns = 8, Rows = 6, Tiles = Columns * Rows;
	constexpr int32 Width = 128, Height = 72;

	struct FStamp
	{
		uint64 Frame = 0;
		double Time = 0.;
		float Exposure = 0.f;
		uint64 Sequence = 0;
	};

	struct FGrid
	{
		FStamp Stamp;
		float Mean = 0.f, Tile[Tiles]{};
	};

	struct FEvent
	{
		FStamp Stamp;
		int32 Duration, Count, Peak;
		float Delta, Local;
		bool bGlobal;
	};

	struct FChannel
	{
		struct FSlot
		{
			TUniquePtr<FRHIGPUTextureReadback> Readback;
			FStamp Stamp;
		};
		FSlot Slots[6];
		FGrid History[4];
		TArray<FEvent> Events;
		uint64 Issued = 0;
		int32 First = 0, Pending = 0, Samples = 0, Consecutive = 0, Skipped = 0, Full = 0, Local = 0;
		int32 Windows = 0, ExtraPresents = 0;
		float PeakMean = 0.f, PeakCenter = 0.f;

		void Inspect(int32 Duration)
		{
			const FGrid& A = History[2 - Duration];
			const FGrid& B = History[3 - Duration];
			const FGrid& C = History[2];
			const FGrid& D = History[3];
			// Both intervening samples must move together and return to the previous level.
			const auto Pulse = [](float Before, float FirstValue, float LastValue, float After)
			{
				if (FMath::Abs(Before - After) > 2.f) { return 0.f; }
				const float Base = (Before + After) * .5f;
				const float X = FirstValue - Base, Y = LastValue - Base;
				return X * Y > 0.f ? (FMath::Abs(X) < FMath::Abs(Y) ? X : Y) : 0.f;
			};
			const float Mean = Pulse(A.Mean, B.Mean, C.Mean, D.Mean);
			PeakMean = FMath::Max(PeakMean, FMath::Abs(Mean));
			int32 Coherent = 0, Count = 0, Peak = 0;
			float MaxDelta = 0.f;
			for (int32 I = 0; I < Tiles; ++I)
			{
				const float Delta = Pulse(A.Tile[I], B.Tile[I], C.Tile[I], D.Tile[I]);
				if (I == 3 * Columns + 4) { PeakCenter = FMath::Max(PeakCenter, FMath::Abs(Delta)); }
				if (FMath::Abs(Delta) >= 2.f && Mean * Delta > 0.f) { ++Coherent; }
				if (FMath::Abs(Delta) >= 8.f) { ++Count; }
				if (FMath::Abs(Delta) > FMath::Abs(MaxDelta)) { MaxDelta = Delta; Peak = I; }
			}
			const bool bGlobal = FMath::Abs(Mean) >= 3.f && Coherent >= Tiles / 2;
			if (!bGlobal && Count < 2 && FMath::Abs(MaxDelta) < 14.f) { return; }
			if (bGlobal) { ++Full; } else { ++Local; }
			if (Events.Num() < 16) { Events.Add(FEvent{B.Stamp, Duration, Count, Peak, Mean, MaxDelta, bGlobal}); }
		}

		void Read(FSlot& Slot)
		{
			int32 Pitch = 0;
			const FColor* Pixels = static_cast<const FColor*>(Slot.Readback->Lock(Pitch));
			if (!Pixels) { ++Skipped; Consecutive = 0; return; }
			// FSR's RHI path can present twice with the same render frame ID.
			// Detect missing captures by sequence and preserve both callbacks.
			const auto& Last = History[3].Stamp;
			if (Last.Sequence + 1 != Slot.Stamp.Sequence || Slot.Stamp.Frame > Last.Frame + 1) { Consecutive = 0; }
			if (Samples && Last.Frame == Slot.Stamp.Frame) { ++ExtraPresents; }
			for (int32 I = 0; I < 3; ++I) { History[I] = History[I+1]; }
			FGrid& Grid = History[3];
			Grid = FGrid();
			Grid.Stamp = Slot.Stamp;
			for (int32 Y = 0; Y < Height; ++Y)
			{
				for (int32 X = 0; X < Width; ++X)
				{
					const FColor P = Pixels[Y * Pitch + X];
					Grid.Tile[(Y * Rows / Height) * Columns + X * Columns / Width] += .2126f*P.R + .7152f*P.G + .0722f*P.B;
				}
			}
			Slot.Readback->Unlock();
			for (float& Tile : Grid.Tile) { Tile /= Width * Height / Tiles; Grid.Mean += Tile / Tiles; }
			++Samples;
			if (++Consecutive >= 3) { ++Windows; Inspect(1); }
			if (Consecutive >= 4) { Inspect(2); }
		}

		void Drain()
		{
			while (Pending && Slots[First].Readback->IsReady())
			{
				Read(Slots[First]);
				First = (First + 1) % UE_ARRAY_COUNT(Slots);
				--Pending;
			}
		}

		void Capture(FRDGBuilder& Graph, FRDGTextureRef Source, FStamp Stamp)
		{
			Stamp.Sequence = ++Issued;
			Drain();
			if (Pending == UE_ARRAY_COUNT(Slots) || !Source || Source->Desc.NumSamples != 1 || Source->Desc.ArraySize != 1)
			{
				++Skipped;
				return;
			}
			// D3D12 swap chain textures may lack an SRV. Only the 128x72 grid leaves the GPU.
			if (!EnumHasAnyFlags(Source->Desc.Flags, TexCreate_ShaderResource))
			{
				const auto Copy = FRDGTextureDesc::Create2D(Source->Desc.Extent, Source->Desc.Format, FClearValueBinding::None,
					TexCreate_ShaderResource | (Source->Desc.Flags & TexCreate_SRGB));
				auto* Scratch = Graph.CreateTexture(Copy, TEXT("FellFlash.Scratch"));
				AddCopyTexturePass(Graph, Source, Scratch, FRHICopyTextureInfo());
				Source = Scratch;
			}
			FSlot& Slot = Slots[(First + Pending++) % UE_ARRAY_COUNT(Slots)];
			if (!Slot.Readback) { Slot.Readback = MakeUnique<FRHIGPUTextureReadback>(TEXT("FellFlash")); }
			Slot.Stamp = Stamp;
			const auto Desc = FRDGTextureDesc::Create2D(FIntPoint(Width, Height), PF_B8G8R8A8, FClearValueBinding::None,
				TexCreate_RenderTargetable | TexCreate_ShaderResource | (Source->Desc.Flags & TexCreate_SRGB));
			FRDGTextureRef Grid = Graph.CreateTexture(Desc, TEXT("FellFlash.Grid"));
			AddDrawTexturePass(Graph, FScreenPassViewInfo(), FScreenPassTexture(Source),
				FScreenPassRenderTarget(Grid, ERenderTargetLoadAction::ENoAction));
			AddEnqueueCopyPass(Graph, Slot.Readback.Get(), Grid);
		}

		void Report(const FString& Label, const TCHAR* Stage)
		{
			Drain();
			UE_LOG(LogTemp, Display, TEXT("AuditFlash %s %s samples=%d dropped=%d pending=%d global=%d local=%d peakMean=%.2f/255 peak[4,3]=%.2f windows=%d extra=%d"),
				*Label, Stage, Samples, Skipped, Pending, Full, Local, PeakMean, PeakCenter, Windows, ExtraPresents);
			for (const FEvent& E : Events)
			{
				UE_LOG(LogTemp, Display, TEXT("AuditFlash %s %s %s frame=%llu t=%.4f length=%d mean=%+.2f tiles=%d/48 peak[%d,%d]=%+.2f exposure=%.5f"),
					*Label, Stage, E.bGlobal ? TEXT("global") : TEXT("local"), E.Stamp.Frame, E.Stamp.Time,
					E.Duration, E.Delta, E.Count, E.Peak % Columns, E.Peak / Columns, E.Local, E.Stamp.Exposure);
			}
		}
	};
}

// This state is confined to the render thread. Slate sees the application's
// backbuffer before Present, not extra frames generated inside a swap chain.
struct FFellFlashProbe
{
	SWindow* Window = nullptr;
	FString Label;
	FellFlash::FChannel Scene, Slate;
	double Start = 0.;
	float Exposure = 0.f;
	FVector Origin = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	double Travel = 0., Turn = 0.;

	FellFlash::FStamp Stamp() const { return {GFrameCounterRenderThread, FPlatformTime::Seconds() - Start, Exposure}; }

	void OnPresent(SWindow& Current, ISlateViewportProvider& Viewport)
	{
		if (Window != &Current || Label.IsEmpty()) { return; }
		FRHITexture* BackBuffer = Viewport.GetBackBufferResource();
		if (!BackBuffer) { ++Slate.Skipped; ++Slate.Issued; return; }
		FRDGBuilder Graph(FRHICommandListImmediate::Get(), RDG_EVENT_NAME("FellFlash.Slate"));
		auto* Input = RegisterExternalTexture(Graph, BackBuffer, TEXT("FellFlash.BackBuffer"));
		Slate.Capture(Graph, Input, Stamp());
		Graph.SetTextureAccessFinal(Input, ERHIAccess::Present);
		Graph.Execute();
	}

	void Finish()
	{
		UE_LOG(LogTemp, Display, TEXT("AuditFlash %s camera drift=%.2fcm %.3fdeg. Swap-chain generated frames are not observable."),
			*Label, Travel, Turn);
		Scene.Report(Label, TEXT("scene"));
		Slate.Report(Label, TEXT("prePresent"));
		for (const auto& A : Scene.Events)
		{
			for (const auto& B : Slate.Events)
			{
				if (A.Stamp.Frame == B.Stamp.Frame && A.Duration == B.Duration &&
					((A.bGlobal && B.bGlobal && A.Delta * B.Delta > 0.f) || (A.Peak == B.Peak && A.Local * B.Local > 0.f)))
				{
					UE_LOG(LogTemp, Display, TEXT("AuditFlash %s matched frame=%llu dt=%.2fms"), *Label,
						A.Stamp.Frame, 1000. * (B.Stamp.Time - A.Stamp.Time));
				}
			}
		}
		Label.Reset();
	}
};

FFellAuditFlash::FFellAuditFlash(UWorld& World) : Probe(MakeShared<FFellFlashProbe>())
{
	if (auto* Client = World.GetGameViewport()) { Probe->Window = Client->GetWindow().Get(); }
}

void FFellAuditFlash::Begin(const FString& Label)
{
	ENQUEUE_RENDER_COMMAND(StartFellFlash)([Meter = Probe, Label](FRHICommandListImmediate&)
	{
		Meter->Scene = FellFlash::FChannel();
		Meter->Slate = FellFlash::FChannel();
		Meter->Label = Label;
		Meter->Travel = Meter->Turn = 0.;
		Meter->Exposure = 0.f;
		Meter->Start = FPlatformTime::Seconds();
	});
	if (Probe->Window && FSlateApplication::IsInitialized())
	{
		PresentHandle = FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().AddSP(Probe.ToSharedRef(), &FFellFlashProbe::OnPresent);
	}
}

void FFellAuditFlash::Scene(FRDGBuilder& Graph, FSceneView& View)
{
	if (Probe->Label.IsEmpty() || View.bIsSceneCapture || !View.Family || !View.Family->RenderTarget) { return; }
	if (!Probe->Scene.Samples && !Probe->Scene.Pending)
	{
		Probe->Origin = View.ViewLocation;
		Probe->Rotation = View.ViewRotation;
	}
	Probe->Travel = FMath::Max(Probe->Travel, FVector::Distance(Probe->Origin, View.ViewLocation));
	const FRotator Drift = (View.ViewRotation - Probe->Rotation).GetNormalized();
	Probe->Turn = FMath::Max(Probe->Turn, Drift.Euler().GetAbsMax());
	Probe->Exposure = View.GetLastEyeAdaptationExposure();
	auto* Target = View.Family->RenderTarget->GetRenderTargetTexture(Graph);
	Probe->Scene.Capture(Graph, Target, Probe->Stamp());
}

void FFellAuditFlash::End()
{
	if (PresentHandle.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().Remove(PresentHandle);
		PresentHandle.Reset();
	}
	ENQUEUE_RENDER_COMMAND(ReportFellFlash)([Meter = Probe](FRHICommandListImmediate&) { Meter->Finish(); });
}
#endif
