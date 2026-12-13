// RIXE loading-screen image checks, see RixeLoadingImage.h.
#include "RixeLoadingImage.h"

#define LOCTEXT_NAMESPACE "RixeLoadingImage"

namespace
{
	uint32 RixeBigEndian(const uint8* P, int32 Count)
	{
		uint32 Value = 0;
		for (int32 i = 0; i < Count; ++i)
		{
			Value = (Value << 8) | P[i];
		}
		return Value;
	}

	bool RixePngSize(TConstArrayView<uint8> B, FIntPoint& Out)
	{
		static const uint8 Signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
		if (B.Num() < 24 || FMemory::Memcmp(B.GetData(), Signature, 8) != 0 || FMemory::Memcmp(B.GetData() + 12, "IHDR", 4) != 0)
		{
			return false;
		}
		Out = FIntPoint(int32(RixeBigEndian(B.GetData() + 16, 4)), int32(RixeBigEndian(B.GetData() + 20, 4)));
		return true;
	}

	bool RixeJpegSize(TConstArrayView<uint8> B, FIntPoint& Out)
	{
		if (B.Num() < 4 || B[0] != 0xFF || B[1] != 0xD8)
		{
			return false;
		}
		// Walk the segments up to the first "start of frame", which holds the size.
		for (int32 At = 2; At + 9 < B.Num();)
		{
			if (B[At] != 0xFF)
			{
				return false;
			}
			const uint8 Marker = B[At + 1];
			if (Marker == 0xFF)
			{
				++At;
				continue;
			}
			if (Marker >= 0xC0 && Marker <= 0xCF && Marker != 0xC4 && Marker != 0xC8 && Marker != 0xCC)
			{
				Out = FIntPoint(int32(RixeBigEndian(B.GetData() + At + 7, 2)), int32(RixeBigEndian(B.GetData() + At + 5, 2)));
				return true;
			}
			const int32 Length = int32(RixeBigEndian(B.GetData() + At + 2, 2));
			if (Marker == 0xDA || Length < 2)
			{
				return false;
			}
			At += 2 + Length;
		}
		return false;
	}
}

RixeLoadingImage::EProblem RixeLoadingImage::Check(TConstArrayView<uint8> Bytes, FIntPoint& OutSize)
{
	OutSize = FIntPoint::ZeroValue;
	if (Bytes.Num() > MaxBytes)
	{
		return EProblem::TooBig;
	}
	FIntPoint Size;
	if (!RixePngSize(Bytes, Size) && !RixeJpegSize(Bytes, Size))
	{
		return EProblem::Format;
	}
	if (Size.GetMin() < MinSide || Size.GetMax() > MaxSide)
	{
		return EProblem::Dimensions;
	}
	OutSize = Size;
	return EProblem::None;
}

FText RixeLoadingImage::Describe(EProblem Problem)
{
	switch (Problem)
	{
	case EProblem::TooBig: return LOCTEXT("TooBig", "Image refusée : plus de 20 Mo.");
	case EProblem::Format: return LOCTEXT("Format", "Image refusée : seuls les fichiers PNG et JPEG valides sont acceptés.");
	case EProblem::Dimensions: return LOCTEXT("Dimensions", "Image refusée : chaque côté doit faire entre 64 et 8192 pixels.");
	default: return FText::GetEmpty();
	}
}

FBox2f RixeLoadingImage::CoverUV(FVector2f Image, FVector2f Area, float Zoom, FVector2f Pan)
{
	if (Image.X <= 0.f || Image.Y <= 0.f || Area.X <= 0.f || Area.Y <= 0.f)
	{
		return FBox2f(FVector2f::ZeroVector, FVector2f::UnitVector);
	}
	const float Safe = FMath::IsFinite(Zoom) ? FMath::Clamp(Zoom, 1.f, MaxZoom) : 1.f;
	const float ImageRatio = Image.X / Image.Y;
	const float AreaRatio = Area.X / Area.Y;
	const FVector2f Visible = (ImageRatio > AreaRatio
		? FVector2f(AreaRatio / ImageRatio, 1.f)
		: FVector2f(1.f, ImageRatio / AreaRatio)) / Safe;
	const FVector2f Offset(
		FMath::IsFinite(Pan.X) ? FMath::Clamp(Pan.X, -1.f, 1.f) : 0.f,
		FMath::IsFinite(Pan.Y) ? FMath::Clamp(Pan.Y, -1.f, 1.f) : 0.f);
	const FVector2f Min = (FVector2f::UnitVector - Visible) * 0.5f * (FVector2f::UnitVector + Offset);
	return FBox2f(Min, Min + Visible);
}

#undef LOCTEXT_NAMESPACE
