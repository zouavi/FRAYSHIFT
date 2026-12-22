// RIXE end-of-match distinctions: counting, choice and texts (no world, no network).
#include "RixeDistinctions.h"

int32 FRixeMatchKeys::Give(const FString& Seat)
{
	if (Seat.IsEmpty())
	{
		return ++Last;
	}
	int32& Key = BySeat.FindOrAdd(Seat);
	if (Key == 0)
	{
		Key = ++Last;
	}
	return Key;
}

void FRixeDistinctionBook::CountKill(int32 Killer, int32 KillerTeam, int32 Victim, TConstArrayView<int32> Helpers)
{
	if (Victim == 0)
	{
		return;
	}
	TArray<int32, TInlineAllocator<4>> CountedHelpers;
	for (const int32 Helper : Helpers)
	{
		if (Helper == 0 || Helper == Victim || Helper == Killer)
		{
			continue;
		}
		FPlayer& Player = Players.FindOrAdd(Helper);
		int32& OnVictim = Player.AssistsOn.FindOrAdd(Victim);
		if (OnVictim < FRixeDistinctionRule::MaxAssistsPerOpponent)
		{
			++OnVictim;
			++Player.Assists;
			CountedHelpers.Add(Helper);
		}
	}
	if (Killer == 0 || Killer == Victim)
	{
		return;
	}
	FPlayer& Player = Players.FindOrAdd(Killer);
	int32& OnVictim = Player.KillsOn.FindOrAdd(Victim);
	if (OnVictim >= FRixeDistinctionRule::MaxKillsPerOpponent)
	{
		return;
	}
	++OnVictim;
	++Player.Kills;
	++Player.Series;
	Player.SeriesOn.Add(Victim);
	if (Player.SeriesOn.Num() >= FRixeDistinctionRule::MinSeriesOpponents)
	{
		Player.BestSeries = FMath::Max(Player.BestSeries, Player.Series);
	}
	if (KillerTeam == 0 || KillerTeam == 1)
	{
		FTeam& Team = Teams[KillerTeam];
		++Team.Kills;
		Team.Assisted += CountedHelpers.IsEmpty() ? 0 : 1;
		Team.Helpers.Append(CountedHelpers);
	}
}

void FRixeDistinctionBook::CountDeath(int32 Player)
{
	if (Player != 0)
	{
		++Players.FindOrAdd(Player).Deaths;
		EndSeries(Player);
	}
}

void FRixeDistinctionBook::EndSeries(int32 Player)
{
	if (FPlayer* Found = Players.Find(Player))
	{
		Found->Series = 0;
		Found->SeriesOn.Reset();
	}
}

TArray<FRixeDistinction> FRixeDistinctionRule::Pick(const FRixeDistinctionBook& Book, const TArray<FCandidate>& Candidates, bool bGunGame)
{
	using FPlayer = FRixeDistinctionBook::FPlayer;
	TArray<FRixeDistinction> Out;
	TSet<int32> Served;
	const auto Give = [&](ERixeDistinction Kind, int32 Min, TFunctionRef<int32(const FPlayer&)> Value, TFunctionRef<int32(const FPlayer&)> Other)
	{
		const FCandidate* Best = nullptr;
		const FPlayer* BestPlayer = nullptr;
		for (const FCandidate& Candidate : Candidates)
		{
			const FPlayer* Player = Candidate.Key != 0 && !Served.Contains(Candidate.Key) ? Book.Players.Find(Candidate.Key) : nullptr;
			if (!Player || Value(*Player) < Min)
			{
				continue;
			}
			// Equal values: fewer deaths, then the other statistic, then whoever was known first.
			const auto Rank = [&](const FPlayer& P, int32 Key) { return MakeTuple(-Value(P), P.Deaths, -Other(P), Key); };
			if (!Best || Rank(*Player, Candidate.Key) < Rank(*BestPlayer, Best->Key))
			{
				Best = &Candidate;
				BestPlayer = Player;
			}
		}
		if (Best)
		{
			Served.Add(Best->Key);
			FRixeDistinction& Given = Out.AddDefaulted_GetRef();
			Given.Kind = Kind;
			Given.Player = Best->Name;
			Given.Value = Value(*BestPlayer);
		}
	};
	const auto Kills = [](const FPlayer& P) { return P.Kills; };
	const auto Assists = [](const FPlayer& P) { return P.Assists; };
	const auto Series = [](const FPlayer& P) { return P.BestSeries; };
	const auto Opponents = [](const FPlayer& P) { return P.KillsOn.Num(); };

	// The best scorer comes last, so that the match does not go to one player.
	if (bGunGame)
	{
		Give(ERixeDistinction::CoolHead, MinSeries, Series, Kills);
		Give(ERixeDistinction::Varied, MinOpponents, Opponents, Kills);
		Give(ERixeDistinction::Attack, MinKills, Kills, Opponents);
		return Out;
	}
	Give(ERixeDistinction::Support, MinAssists, Assists, Kills);
	Give(ERixeDistinction::CoolHead, MinSeries, Series, Kills);
	Give(ERixeDistinction::Attack, MinKills, Kills, Assists);

	const auto Qualifies = [&](int32 T)
	{
		const FRixeDistinctionBook::FTeam& Team = Book.Teams[T];
		return Team.Kills >= MinTeamKills && Team.Assisted >= MinTeamAssisted && Team.Helpers.Num() >= MinTeamHelpers;
	};
	// Greater than 0: team A made a larger share together, or the same share of more eliminations.
	const auto Compare = [&](int32 A, int32 B)
	{
		const int32 Share = Book.Teams[A].Assisted * Book.Teams[B].Kills - Book.Teams[B].Assisted * Book.Teams[A].Kills;
		return Share != 0 ? Share : Book.Teams[A].Assisted - Book.Teams[B].Assisted;
	};
	for (int32 T = 0; T < 2; ++T)
	{
		if (Qualifies(T) && (!Qualifies(1 - T) || Compare(T, 1 - T) >= 0))
		{
			FRixeDistinction& Given = Out.AddDefaulted_GetRef();
			Given.Kind = ERixeDistinction::TeamSpirit;
			Given.Team = T;
			Given.Value = Book.Teams[T].Assisted;
			Given.Total = Book.Teams[T].Kills;
		}
	}
	return Out;
}

bool FRixeDistinctionRule::Rename(TArray<FRixeDistinction>& Distinctions, const FString& OldName, const FString& NewName)
{
	bool bChanged = false;
	for (FRixeDistinction& D : Distinctions)
	{
		if (!D.Player.IsEmpty() && D.Player == OldName)
		{
			D.Player = NewName;
			bChanged = true;
		}
	}
	return bChanged;
}

TArray<FString> FRixeDistinctionRule::Lines(const TArray<FRixeDistinction>& Distinctions)
{
	TArray<FString> Out;
	for (const FRixeDistinction& D : Distinctions)
	{
		switch (D.Kind)
		{
		case ERixeDistinction::Support:
			Out.Add(FString::Printf(TEXT("MEILLEUR SOUTIEN : %s, %d assistances retenues"), *D.Player, D.Value));
			break;
		case ERixeDistinction::CoolHead:
			Out.Add(FString::Printf(TEXT("SANG-FROID : %s, %d éliminations retenues sans mourir"), *D.Player, D.Value));
			break;
		case ERixeDistinction::Attack:
			Out.Add(FString::Printf(TEXT("MEILLEURE ATTAQUE : %s, %d éliminations retenues"), *D.Player, D.Value));
			break;
		case ERixeDistinction::Varied:
			Out.Add(FString::Printf(TEXT("ADVERSAIRES VARIÉS : %s, %d adversaires différents éliminés"), *D.Player, D.Value));
			break;
		case ERixeDistinction::TeamSpirit:
			Out.Add(FString::Printf(TEXT("ESPRIT D'ÉQUIPE : équipe %s, %d éliminations faites à plusieurs sur %d retenues"),
				D.Team == 0 ? TEXT("rouge") : TEXT("bleue"), D.Value, D.Total));
			break;
		}
	}
	if (!Out.IsEmpty())
	{
		Out.Insert(TEXT("DISTINCTIONS"), 0);
		Out.Add(TEXT("Calculées par l'hôte de la partie, une par joueur au plus, sans bonus."));
	}
	return Out;
}

TArray<FString> FRixeDistinctionRule::CriteriaLines(bool bGunGame)
{
	if (bGunGame)
	{
		return {
			FString::Printf(TEXT("Distinctions : au plus %d éliminations retenues contre un même adversaire ; ni robots, ni vainqueur."), MaxKillsPerOpponent),
			FString::Printf(TEXT("Minimum : %d éliminations, %d adversaires différents, ou %d éliminations sans mourir contre %d adversaires."),
				MinKills, MinOpponents, MinSeries, MinSeriesOpponents) };
	}
	return {
		FString::Printf(TEXT("Distinctions : au plus %d éliminations et %d assistances retenues contre un même adversaire ; robots exclus."),
			MaxKillsPerOpponent, MaxAssistsPerOpponent),
		FString::Printf(TEXT("Minimum : %d éliminations, %d assistances, ou %d éliminations sans mourir contre %d adversaires."),
			MinKills, MinAssists, MinSeries, MinSeriesOpponents),
		FString::Printf(TEXT("Équipe : %d éliminations, dont %d avec l'aide de %d joueurs différents."), MinTeamKills, MinTeamAssisted, MinTeamHelpers) };
}
