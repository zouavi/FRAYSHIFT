#pragma once
#include "CoreMinimal.h"

/** Server-filtered compatible choices, recent history newest first. */
struct FRixePlaylistChoice
{
	FString MapPackage;
	bool bGunGame = false;
	bool operator==(const FRixePlaylistChoice& Other) const
	{
		return MapPackage == Other.MapPackage && bGunGame == Other.bGunGame;
	}
};

namespace RixePlaylist
{
	inline constexpr int32 HistoryLimit = 5;

	/** Avoid the last map if an alternative exists, then least-used pair, then prefer another mode,
	 * then longest since that pair; configured order breaks ties. No randomness or network. */
	inline TOptional<FRixePlaylistChoice> Choose(const TArray<FRixePlaylistChoice>& Eligible, const TArray<FRixePlaylistChoice>& Recent)
	{
		if (Eligible.IsEmpty()) return {};
		const int32 N = FMath::Min(Recent.Num(), HistoryLimit);
		bool bAlternative = false;
		if (N)
			for (const auto& Entry : Eligible)
				bAlternative |= Entry.MapPackage != Recent[0].MapPackage;
		TOptional<FRixePlaylistChoice> Best;
		int32 BestCount = MAX_int32, BestLast = -1;
		bool bBestDifferentMode = false;
		for (const auto& Entry : Eligible)
		{
			if (bAlternative && Entry.MapPackage == Recent[0].MapPackage) continue;
			int32 Count = 0, LastSeen = N;
			for (int32 I = 0; I < N; ++I)
				if (Entry == Recent[I]) { if (!Count) LastSeen = I; ++Count; }
			const bool bDifferentMode = N && Entry.bGunGame != Recent[0].bGunGame;
			if (!Best.IsSet() || Count < BestCount || (Count == BestCount &&
				((bDifferentMode && !bBestDifferentMode) || (bDifferentMode == bBestDifferentMode && LastSeen > BestLast))))
			{
				Best = Entry; BestCount = Count; BestLast = LastSeen; bBestDifferentMode = bDifferentMode;
			}
		}
		return Best;
	}
}
