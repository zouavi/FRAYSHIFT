// RIXE match history page, see RixeMatchHistoryPanel.h.
#include "RixeMatchHistoryPanel.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixePresentation.h"

#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Text.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeMatchHistoryPanel"

namespace RixeMatchHistoryText
{
	static FString Plural(int64 Count, const TCHAR* One, const TCHAR* Many)
	{
		return FString::Printf(TEXT("%lld %s"), Count, Count > 1 ? Many : One);
	}

	static const TCHAR* Side(int32 Side)
	{
		return Side == 0 ? TEXT("équipe rouge") : TEXT("équipe bleue");
	}

	static FString Results(const FRixeMatchTotals& Total)
	{
		FString Out = Plural(Total.Matches, TEXT("partie"), TEXT("parties")) + TEXT(" : ")
			+ Plural(Total.Wins, TEXT("victoire"), TEXT("victoires")) + TEXT(", ") + Plural(Total.Losses, TEXT("défaite"), TEXT("défaites"));
		if (Total.Draws > 0)
		{
			Out += TEXT(", ") + Plural(Total.Draws, TEXT("nul"), TEXT("nuls"));
		}
		if (Total.Matches >= FRixeMatchTotals::MinMatchesForRate)
		{
			Out += FString::Printf(TEXT(" (%d %% de victoires)"), FMath::RoundToInt32(100.0 * Total.Wins / Total.Matches));
		}
		return Out;
	}

	static TSharedRef<SButton> Button(const TAttribute<FText>& Text, TFunction<void()> Action)
	{
		return SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.OnClicked_Lambda([Action = MoveTemp(Action)]() { Action(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(Text)
			];
	}
}

void SRixeMatchHistoryPanel::Construct(const FArguments& InArgs)
{
	using namespace RixeMatchHistoryText;
	Profile = InArgs._Profile;
	OnBack = InArgs._OnBack;
	Rebuild();

	const FLinearColor Grey(0.75f, 0.75f, 0.75f);
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			RixePresentation::Title(LOCTEXT("Title", "Historique des parties"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Grey)
			.Text(LOCTEXT("Note", "Vos 500 dernières parties terminées au plus, gardées seulement sur ce PC. Une partie quittée avant la fin n'y est pas."))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				Button(TAttribute<FText>::CreateLambda([this]() { return FText::FromString(RixeStatsExport::DaysLabel(Filter.Days)); }), [this]() { NextDays(); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.2f).Padding(8.f, 0.f)
			[
				Button(TAttribute<FText>::CreateLambda([this]() { return FText::FromString(RixeStatsExport::ModesLabel(Modes)); }), [this]() { NextModes(); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				Button(TAttribute<FText>::CreateLambda([this]()
				{
					return Filter.Bots == FRixeMatchFilter::EBots::Without ? LOCTEXT("BotsWithout", "Sans bots")
						: Filter.Bots == FRixeMatchFilter::EBots::With ? LOCTEXT("BotsWith", "Avec des bots") : LOCTEXT("BotsAll", "Avec ou sans bots");
				}), [this]() { NextBots(); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).MaxDesiredHeight(360.f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor::White).Text_Lambda([this]()
					{
						// A match can end, or be restored, while the page is open.
						const URixeLocalProfileSubsystem* const P = Profile.Get();
						if (P && P->GetMatchesRevision() != SeenRevision)
						{
							Rebuild();
						}
						return FText::FromString(TotalsText);
					})
				]
				+ SScrollBox::Slot().Padding(0.f, 12.f, 0.f, 0.f)
				[
					SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Grey).Text_Lambda([this]() { return FText::FromString(MatchesText); })
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				Button(TAttribute<FText>::CreateLambda([this]() { return bOn ? LOCTEXT("On", "Historique : activé") : LOCTEXT("Off", "Historique : désactivé"); }), [this]() { SwitchHistory(); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f, 0.f, 0.f)
			[
				Button(TAttribute<FText>::CreateLambda([this]() { return bEraseArmed ? LOCTEXT("EraseConfirm", "Confirmer l'effacement") : LOCTEXT("Erase", "Effacer l'historique"); }), [this]() { Erase(); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(1.f, 0.75f, 0.2f)).Text_Lambda([this]() { return FText::FromString(Status); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
		[
			Button(LOCTEXT("Back", "Retour à mes données"), [this]() { bEraseArmed = false; OnBack.ExecuteIfBound(); })
		]
	];
}

void SRixeMatchHistoryPanel::Rebuild()
{
	const URixeLocalProfileSubsystem* const P = Profile.Get();
	if (!P)
	{
		return;
	}
	const TArray<FRixeMatchRecord> All = P->GetMatches();	// also waits for a write in progress, so the revision below is its own
	SeenRevision = P->GetMatchesRevision();
	bOn = P->IsMatchHistoryOn();
	const TArray<FRixeMatchRecord> Shown = FRixeMatchHistory::Select(All, Filter, FDateTime::UtcNow());
	TotalsText = Shown.Num() > 0 ? DescribeTotals(Shown) : All.Num() > 0 ? FString(TEXT("Aucune partie avec ces filtres.")) : FString(TEXT("Aucune partie enregistrée pour l'instant."));
	MatchesText = DescribeMatches(Shown);
}

void SRixeMatchHistoryPanel::Refresh()
{
	bEraseArmed = false;
	Status.Reset();
	Rebuild();
}

void SRixeMatchHistoryPanel::NextDays()
{
	bEraseArmed = false;
	Filter.Days = RixeStatsExport::NextDays(Filter.Days);
	Rebuild();
}

void SRixeMatchHistoryPanel::NextModes()
{
	bEraseArmed = false;
	Modes = static_cast<RixeStatsExport::EModes>((static_cast<int32>(Modes) + 1) % static_cast<int32>(RixeStatsExport::EModes::Count));
	Filter.Mode = RixeStatsExport::Filter(Modes, 0).Mode;
	Rebuild();
}

void SRixeMatchHistoryPanel::NextBots()
{
	bEraseArmed = false;
	Filter.Bots = static_cast<FRixeMatchFilter::EBots>((static_cast<int32>(Filter.Bots) + 1) % 3);
	Rebuild();
}

bool SRixeMatchHistoryPanel::SwitchHistory()
{
	bEraseArmed = false;
	URixeLocalProfileSubsystem* const P = Profile.Get();
	const bool bDone = P && P->SetMatchHistoryOn(!P->IsMatchHistoryOn(), Status);
	Rebuild();
	return bDone;
}

bool SRixeMatchHistoryPanel::Erase()
{
	URixeLocalProfileSubsystem* const P = Profile.Get();
	if (!P)
	{
		return false;
	}
	if (!bEraseArmed)
	{
		bEraseArmed = true;
		Status = TEXT("Cliquez une deuxième fois pour effacer l'historique. C'est définitif.");
		return false;
	}
	bEraseArmed = false;
	const bool bDone = P->EraseMatchHistory(Status);
	Rebuild();
	return bDone;
}

FString SRixeMatchHistoryPanel::DescribeTotals(const TArray<FRixeMatchRecord>& Matches)
{
	using namespace RixeMatchHistoryText;
	TArray<FString> Lines;
	const TArray<FRixeMatchTotals> Sides = FRixeMatchHistory::Totals(Matches, true);
	bool bSmall = false;
	bool bVersions = false;
	for (const FRixeMatchTotals& Total : FRixeMatchHistory::Totals(Matches, false))
	{
		bSmall |= Total.Matches < FRixeMatchTotals::MinMatchesForRate;
		bVersions |= Total.Versions > 1;
		Lines.Add(FString::Printf(TEXT("%s, %s — %s"), *FRixeMatchHistory::MapLabel(Total.Map), Total.bGunGame ? TEXT("jeu d'armes") : TEXT("match à mort par équipe"), *Results(Total)));
		FString Numbers = TEXT("    ") + Plural(Total.Kills, TEXT("élimination"), TEXT("éliminations")) + TEXT(", ") + Plural(Total.Deaths, TEXT("mort"), TEXT("morts"));
		if (!Total.bGunGame)
		{
			Numbers += TEXT(", ") + Plural(Total.Assists, TEXT("assistance"), TEXT("assistances"))
				+ FString::Printf(TEXT(", contribution %lld (%lld par partie)"), Total.Contribution, Total.Contribution / FMath::Max(Total.Matches, 1));
		}
		Lines.Add(Numbers);
		for (const FRixeMatchTotals& Part : Sides)
		{
			if (Part.Side >= 0 && Part.Map == Total.Map && Part.bGunGame == Total.bGunGame)
			{
				Lines.Add(FString::Printf(TEXT("    %s — %s"), Side(Part.Side), *Results(Part)));
			}
		}
	}
	if (bSmall)
	{
		Lines.Add(FString::Printf(TEXT("Moins de %d parties : pas de pourcentage, ce serait trompeur."), FRixeMatchTotals::MinMatchesForRate));
	}
	if (bVersions)
	{
		Lines.Add(TEXT("Ces parties viennent de plusieurs versions du jeu : les cartes ont pu changer entre-temps."));
	}
	return FString::Join(Lines, TEXT("\n"));
}

FString SRixeMatchHistoryPanel::DateLabel(const FDateTime& Utc, const FString& TimeZone)
{
	// The engine puts the fields of a pattern in the order of the language and adds its own words between them
	// ("à" in French, the month first in English): each field is asked for alone, in the invariant culture.
	const FCulturePtr Culture = FInternationalization::Get().GetInvariantCulture();
	auto Field = [&](const TCHAR* Pattern) { return FText::AsDateTime(Utc, Pattern, TimeZone, Culture).ToString(); };
	return FString::Printf(TEXT("%02d/%02d/%04d %s"), FCString::Atoi(*Field(TEXT("%d"))), FCString::Atoi(*Field(TEXT("%m"))),
		FCString::Atoi(*Field(TEXT("%Y"))), *Field(TEXT("%H:%M")));
}

FString SRixeMatchHistoryPanel::DescribeMatches(const TArray<FRixeMatchRecord>& Matches)
{
	using namespace RixeMatchHistoryText;
	TArray<FString> Lines;
	for (int32 i = Matches.Num() - 1; i >= 0 && Lines.Num() < MaxShown; --i)
	{
		const FRixeMatchRecord& Match = Matches[i];
		FString Line = FString::Printf(TEXT("%s · %s · %s"), *DateLabel(Match.EndedUtc),
			*FRixeMatchHistory::MapLabel(Match.Map), Match.bGunGame ? TEXT("jeu d'armes") : Match.Side >= 0 ? Side(Match.Side) : TEXT("équipe"));
		Line += Match.Result == TEXT('w') ? TEXT(" · victoire") : Match.Result == TEXT('l') ? TEXT(" · défaite") : TEXT(" · nul");
		Line += FString::Printf(TEXT(" · %s, %s"), *Plural(Match.Kills, TEXT("élimination"), TEXT("éliminations")), *Plural(Match.Deaths, TEXT("mort"), TEXT("morts")));
		if (!Match.bGunGame)
		{
			Line += TEXT(", ") + Plural(Match.Assists, TEXT("assistance"), TEXT("assistances")) + FString::Printf(TEXT(", contribution %d"), FMath::Max(Match.Contribution, 0));
		}
		Line += FString::Printf(TEXT(" · %d min · %s"), FMath::DivideAndRoundNearest(Match.Seconds, 60), *Plural(Match.Humans, TEXT("joueur"), TEXT("joueurs")));
		if (Match.Bots > 0)
		{
			Line += TEXT(", ") + Plural(Match.Bots, TEXT("bot"), TEXT("bots"));
		}
		Lines.Add(Line);
	}
	return FString::Join(Lines, TEXT("\n"));
}

#undef LOCTEXT_NAMESPACE
