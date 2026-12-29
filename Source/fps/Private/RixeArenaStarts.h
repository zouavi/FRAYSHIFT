// Extra destinations for the server's adaptive choice, never Blueprint creation points.
#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"

namespace RixeSpawn
{
	struct FStart
	{
		FName Name;
		FVector Location;
		FRotator Rotation;
	};

	inline void AppendArenaStarts(TArray<FStart>& Starts, const FString& Map, int32 Team, bool bFreeForAll)
	{
		if (UWorld::RemovePIEPrefix(Map) != TEXT("Lvl_ArenaShooter"))
		{
			return;
		}
		// Floor + 100 cm clears the 96 cm half-height of both capsules. Face the walkable exit.
		Starts.Reserve(Starts.Num() + (bFreeForAll ? 8 : 4));
		if (bFreeForAll || Team == 0)
		{
			Starts.Add({ TEXT("ArenaRedWest"), FVector(-1200, -1500, 100), FRotator(0, 45, 0) });
			Starts.Add({ TEXT("ArenaRedRecess"), FVector(-400, -1500, 100), FRotator(0, 135, 0) });
			Starts.Add({ TEXT("ArenaRedRamp"), FVector(500, -1500, 100), FRotator(0, 45, 0) });
			Starts.Add({ TEXT("ArenaRedPassage"), FVector(-900, -200, 100), FRotator(0, -75, 0) });
		}
		if (bFreeForAll || Team == 1)
		{
			Starts.Add({ TEXT("ArenaBlueWest"), FVector(-1100, 1100, 100), FRotator(0, -90, 0) });
			Starts.Add({ TEXT("ArenaBlueEast"), FVector(1100, 1100, 100), FRotator(0, -90, 0) });
			Starts.Add({ TEXT("ArenaBluePassage"), FVector(-1000, 300, 100), FRotator(0, 15, 0) });
			Starts.Add({ TEXT("ArenaBlueCorner"), FVector(1100, 300, 100), FRotator(0, 165, 0) });
		}
	}
}
