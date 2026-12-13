// Custom loading-screen background (spec 72): file checks and framing, no engine state.
#pragma once

#include "CoreMinimal.h"

namespace RixeLoadingImage
{
	constexpr int64 MaxBytes = 20 * 1024 * 1024;
	constexpr int32 MinSide = 64;
	constexpr int32 MaxSide = 8192;
	/** Longest side kept in memory once decoded. */
	constexpr int32 DisplaySide = 2560;
	constexpr float MaxZoom = 4.f;

	enum class EProblem : uint8 { None, TooBig, Format, Dimensions };

	/** Reads only the header: real format (PNG or JPEG, whatever the file name says) and size. */
	FPS_API EProblem Check(TConstArrayView<uint8> Bytes, FIntPoint& OutSize);

	/** Player-facing reason, empty for None. */
	FPS_API FText Describe(EProblem Problem);

	/**
	 * Part of the image (0..1) that fills the area without stretching.
	 * Zoom 1..MaxZoom; Pan -1..1 moves the visible part inside what is cut off.
	 */
	FPS_API FBox2f CoverUV(FVector2f Image, FVector2f Area, float Zoom, FVector2f Pan);
}
