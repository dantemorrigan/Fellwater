#include "DaleEditing.h"

#include "Async/ParallelFor.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "TextureCompiler.h"

namespace
{
	using FFilter = FImageCore::EResizeImageFilter;

	void ResizeSurface(FImage& Image, int32 Size, FFilter Filter)
	{
		if (Image.SizeX != Size || Image.SizeY != Size)
		{
			FImageCore::ResizeImageInPlace(Image, Size, Size, Filter);
		}
	}

	// Keep the scanned colours and original alpha. Fade the enhancement at tile boundaries.
	bool AddDetail(FImage& Source, const FString& Filename, int32 Weight)
	{
		FImage Detail;
		if (Source.Format != ERawImageFormat::BGRA8 || !FImageUtils::LoadImage(*Filename, Detail)
			|| Detail.SizeX < Source.SizeX || Detail.SizeX != Detail.SizeY) return false;

		Detail.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		const int32 Size = Source.SizeX;
		ResizeSurface(Detail, Size, FFilter::CubicSharp);
		const auto Pixels = Source.AsBGRA8();
		const auto Enhanced = Detail.AsBGRA8();
		ParallelFor(Size, [&](int32 Y)
		{
			const int32 Edge = FMath::Min3(Y, Size - 1 - Y, 16);
			for (int32 X = 0; X < Size; ++X)
			{
				const int32 Index = X + Y * Size;
				FColor& P = Pixels[Index];
				const FColor Q = Enhanced[Index];
				const int32 Blend = Weight * FMath::Min3(Edge, X, Size - 1 - X);
				auto Mix = [Blend](int32 A, int32 B)
				{
					const int32 Diff = FMath::Clamp(B - A, -48, 48);
					return static_cast<uint8>(A + Diff * Blend / 1600);
				};
				P.R = Mix(P.R, Q.R);
				P.G = Mix(P.G, Q.G);
				P.B = Mix(P.B, Q.B);
			}
		});
		return true;
	}
}

bool UDaleEditing::UpscaleSurface(UTexture2D* Texture, int32 OriginalSize, int32 TargetSize,
	const FString& HighResolutionScan, const FString& DetailFile)
{
	if (!Texture || OriginalSize < 1024 || TargetSize <= OriginalSize || TargetSize > 8192
		|| !FMath::IsPowerOfTwo(TargetSize) || Texture->Source.GetNumBlocks() != 1
		|| Texture->Source.GetNumLayers() != 1 || Texture->Source.GetNumSlices() != 1) return false;

	const auto& Source = Texture->Source;
	if (Source.GetSizeX() != Source.GetSizeY()) return false;
	if (Source.GetSizeX() == TargetSize) return true;
	if (Source.GetSizeX() != OriginalSize) return false;

	UTexture* Pending[] = { Texture };
	FTextureCompilingManager::Get().FinishCompilation(Pending);
	const bool Normal = Texture->CompressionSettings == TC_Normalmap;
	const bool Colour = Texture->SRGB && !DetailFile.IsEmpty();
	FImage Image;
	if (HighResolutionScan.IsEmpty())
	{
		if (!Texture->Source.GetMipImage(Image, 0)) return false;
		// No colour transform on channel-packed data, even for legacy assets flagged sRGB.
		const EGammaSpace Gamma = Image.GammaSpace;
		if (!Colour) Image.GammaSpace = EGammaSpace::Linear;
		FFilter Filter = Colour ? FFilter::Lanczos4 : FFilter::CubicSharp;
		if (Texture->AddressX == TA_Wrap) Filter |= FFilter::Flag_WrapX;
		if (Texture->AddressY == TA_Wrap) Filter |= FFilter::Flag_WrapY;
		ResizeSurface(Image, TargetSize, Filter);
		Image.GammaSpace = Gamma;
	}
	else if (!FImageUtils::LoadImage(*HighResolutionScan, Image)
		|| Image.SizeX != TargetSize || Image.SizeY != TargetSize) return false;

	// Trust a high-resolution source photograph more than the model's prediction.
	const int32 Weight = !HighResolutionScan.IsEmpty() ? 22 : (OriginalSize >= 4096 ? 31 : 62);
	if (!DetailFile.IsEmpty() && (!Colour || !AddDetail(Image, DetailFile, Weight))) return false;

	Texture->PreEditChange(nullptr);
	Texture->Source.Init(Image);
	Image = FImage();
	if (Normal) Texture->bNormalizeNormals = true;
	if (Colour) Texture->MipGenSettings = TMGS_Sharpen2;
	Texture->PostEditChange();
	FTextureCompilingManager::Get().FinishCompilation(Pending);
	Texture->MarkPackageDirty();
	return Source.GetSizeX() == TargetSize && Source.GetSizeY() == TargetSize;
}
