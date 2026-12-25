// RIXE match history page, opened from "Mes données": the player's own finished matches and what they add up to per map,
// mode and side, always with the number of matches (spec 36.4 and 46.3). Read from the local profile, nothing is sent.
#pragma once

#include "CoreMinimal.h"
#include "RixeMatchHistory.h"
#include "RixeStatsExport.h"
#include "Widgets/SCompoundWidget.h"

class URixeLocalProfileSubsystem;

class FPS_API SRixeMatchHistoryPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeMatchHistoryPanel) : _Profile(nullptr) {}
		SLATE_ARGUMENT(URixeLocalProfileSubsystem*, Profile)
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void NextDays();
	void NextModes();
	void NextBots();
	/** Future matches are kept or not; the rows already there stay. */
	bool SwitchHistory();
	/** The first call only arms the button, the second deletes the rows. True when they are gone. */
	bool Erase();
	/** Reads the history again and disarms the delete button. Call each time the page is shown. */
	void Refresh();

	const FString& GetTotalsText() const { return TotalsText; }
	const FString& GetMatchesText() const { return MatchesText; }
	const FString& GetStatus() const { return Status; }

	/** Text of the totals per map and side of these matches. No rate below FRixeMatchTotals::MinMatchesForRate matches. */
	static FString DescribeTotals(const TArray<FRixeMatchRecord>& Matches);
	/** The newest matches first, at most MaxShown. */
	static FString DescribeMatches(const TArray<FRixeMatchRecord>& Matches);
	/** Day/month/year and time, in the player's time zone unless another one is given. */
	static FString DateLabel(const FDateTime& Utc, const FString& TimeZone = FString());
	static constexpr int32 MaxShown = 50;

private:
	void Rebuild();

	TWeakObjectPtr<URixeLocalProfileSubsystem> Profile;
	FRixeMatchFilter Filter;
	RixeStatsExport::EModes Modes = RixeStatsExport::EModes::All;
	FString TotalsText;
	FString MatchesText;
	FString Status;
	uint32 SeenRevision = 0;
	bool bOn = true;
	bool bEraseArmed = false;
	FSimpleDelegate OnBack;
};
