// RIXE Gun Game rules (spec 52, DECISIONS_GUN_GAME_2026-12-15.md): free-for-all weapon ladder.
#include "RixeGunGame.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeGunGame, Log, All);

bool FRixeGunGameMatch::Start(const TArray<FName>& WeaponSequence, bool bAllowBotProgression)
{
	*this = FRixeGunGameMatch();
	if (WeaponSequence.IsEmpty() || WeaponSequence.Contains(NAME_None))
	{
		UE_LOG(LogRixeGunGame, Warning, TEXT("Gun Game not started: the weapon sequence is empty or has an unnamed step."));
		return false;
	}
	Sequence = WeaponSequence;
	bBotsProgress = bAllowBotProgression;
	return true;
}

void FRixeGunGameMatch::Join(const FString& Player)
{
	if (Sequence.Num() > 0 && !Player.IsEmpty())
	{
		Players.FindOrAdd(Player).bConnected = true;
	}
}

void FRixeGunGameMatch::Leave(const FString& Player)
{
	if (FRixeGunGamePlayer* Found = Players.Find(Player))
	{
		Found->bConnected = false;
	}
}

void FRixeGunGameMatch::Rename(const FString& OldName, const FString& NewName)
{
	FRixeGunGamePlayer State;
	if (NewName.IsEmpty() || !Players.RemoveAndCopyValue(OldName, State))
	{
		return;	// not in the match yet: Join will use the new name
	}
	const FRixeGunGamePlayer* Left = Players.Find(NewName);
	if (Left && !Left->bConnected && State.Step == 0 && State.Eliminations == 0)
	{
		State = *Left;
	}
	State.bConnected = true;
	Players.Remove(NewName);	// keys ignore case: added again so that the standings show the name as written now
	Players.Add(NewName, State);
	for (FString& Winner : Winners)
	{
		if (Winner == OldName)
		{
			Winner = NewName;
		}
	}
}

bool FRixeGunGameMatch::ReportDeath(const FString& Victim, const FString& Killer, ERixeGunGameDeath Cause, FName Weapon, uint64 Tick)
{
	// Right after the winning kill, only the rest of the same tick still counts.
	if (Sequence.IsEmpty() || (bOver && IsResultFinal(Tick)))
	{
		return false;
	}
	FRixeGunGamePlayer* VictimState = Players.Find(Victim);
	// Disconnected entries are kept for rejoin, not for scoring or demotion.
	if (!VictimState || !VictimState->bConnected)
	{
		return false;
	}

	if (Cause == ERixeGunGameDeath::Suicide || Killer == Victim)
	{
		// No credit to anyone, even to an enemy who damaged the victim just before.
		VictimState->Step = FMath::Max(VictimState->Step - 1, 0);
		UE_LOG(LogRixeGunGame, Log, TEXT("%s died alone: step %d."), *Victim, VictimState->Step + 1);
		return true;
	}

	FRixeGunGamePlayer* KillerState = Players.Find(Killer);
	if (!KillerState)
	{
		return false;
	}
	++KillerState->Eliminations;

	if (Cause == ERixeGunGameDeath::Melee)
	{
		VictimState->Step = FMath::Max(VictimState->Step - 1, 0);
		UE_LOG(LogRixeGunGame, Log, TEXT("%s killed %s in melee: victim at step %d."), *Killer, *Victim, VictimState->Step + 1);
		return true;
	}

	return AdvanceOnWeapon(*KillerState, Killer, Victim, Weapon, Tick);
}

bool FRixeGunGameMatch::ReportBotElimination(const FString& Killer, FName Weapon, uint64 Tick)
{
	if (!bBotsProgress || Weapon.IsNone() || Sequence.IsEmpty() || (bOver && IsResultFinal(Tick)))
	{
		return false;
	}
	FRixeGunGamePlayer* KillerState = Players.Find(Killer);
	if (!KillerState || !KillerState->bConnected)
	{
		return false;
	}
	++KillerState->Eliminations;
	return AdvanceOnWeapon(*KillerState, Killer, TEXT("bot"), Weapon, Tick);
}

bool FRixeGunGameMatch::AdvanceOnWeapon(FRixeGunGamePlayer& KillerState, const FString& Killer,
	const FString& VictimLabel, FName Weapon, uint64 Tick)
{
	if (!Sequence.IsValidIndex(KillerState.Step) || Weapon != Sequence[KillerState.Step])
	{
		UE_LOG(LogRixeGunGame, Log, TEXT("%s killed %s with %s, not the weapon of step %d: no progress."),
			*Killer, *VictimLabel, *Weapon.ToString(), KillerState.Step + 1);
		return true;
	}
	if (KillerState.Step < Sequence.Num() - 1)
	{
		++KillerState.Step;
		UE_LOG(LogRixeGunGame, Log, TEXT("%s killed %s: step %d of %d."), *Killer, *VictimLabel, KillerState.Step + 1, Sequence.Num());
		return true;
	}
	bOver = true;
	WinningTick = Tick;
	Winners.AddUnique(Killer);
	UE_LOG(LogRixeGunGame, Log, TEXT("%s killed %s with the last weapon: %s."), *Killer, *VictimLabel,
		Winners.Num() > 1 ? TEXT("draw, same tick") : TEXT("match won"));
	return true;
}

void FRixeGunGameMatch::TimeUp()
{
	if (!IsRunning())
	{
		return;
	}
	bOver = true;
	bEndedOnTime = true;
	const FRixeGunGamePlayer* Best = nullptr;
	for (const TPair<FString, FRixeGunGamePlayer>& Entry : Players)
	{
		const FRixeGunGamePlayer& Player = Entry.Value;
		if (!Player.bConnected)
		{
			continue;
		}
		const int32 Lead = !Best ? 1 : (Player.Step != Best->Step ? Player.Step - Best->Step : Player.Eliminations - Best->Eliminations);
		if (Lead > 0)
		{
			Winners.Reset();
			Best = &Player;
		}
		if (Lead >= 0)
		{
			Winners.Add(Entry.Key);
		}
	}
	UE_LOG(LogRixeGunGame, Log, TEXT("Gun Game time up: %s."), Winners.Num() == 1 ? *Winners[0] : TEXT("draw"));
}

FName FRixeGunGameMatch::WeaponAt(const FString& Player, int32 Offset) const
{
	const FRixeGunGamePlayer* Found = Players.Find(Player);
	return Found && Sequence.IsValidIndex(Found->Step + Offset) ? Sequence[Found->Step + Offset] : FName();
}

TArray<FRixeGunGameStanding> FRixeGunGameMatch::GetStandings() const
{
	TArray<FRixeGunGameStanding> Rows;
	Rows.Reserve(Players.Num());
	for (const TPair<FString, FRixeGunGamePlayer>& Entry : Players)
	{
		FRixeGunGameStanding& Row = Rows.AddDefaulted_GetRef();
		Row.Player = Entry.Key;
		Row.Step = Entry.Value.Step + 1;
		Row.Weapon = Sequence.IsValidIndex(Entry.Value.Step) ? Sequence[Entry.Value.Step] : FName();
		Row.Eliminations = Entry.Value.Eliminations;
		Row.bConnected = Entry.Value.bConnected;
	}
	Rows.Sort([this](const FRixeGunGameStanding& A, const FRixeGunGameStanding& B)
	{
		const bool bWinA = Winners.Contains(A.Player);
		const bool bWinB = Winners.Contains(B.Player);
		if (bWinA != bWinB)
		{
			return bWinA;
		}
		if (A.Step != B.Step)
		{
			return A.Step > B.Step;
		}
		if (A.Eliminations != B.Eliminations)
		{
			return A.Eliminations > B.Eliminations;
		}
		const int32 Order = A.Player.Compare(B.Player, ESearchCase::IgnoreCase);
		return Order != 0 ? Order < 0 : A.Player.Compare(B.Player, ESearchCase::CaseSensitive) < 0;
	});
	return Rows;
}
