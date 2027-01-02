// RIXE "Mes données" page, see RixeSavePanel.h.
#include "RixeSavePanel.h"
#include "RixeCareerStats.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeMatchHistoryPanel.h"

#include "Async/Async.h"
#include "Styling/CoreStyle.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeSavePanel"

namespace
{
	// The chat notes of the subsystem name /profil commands; this screen has a field for the folder.
	FString RixeSaveNoFolder() { return NSLOCTEXT("RixeSavePanel", "LabelChooseTheBackupFolderAboveFirst613", "Choisissez d'abord le dossier de sauvegarde ci-dessus.").ToString(); }

	TSharedRef<STextBlock> RixeSaveNote(const FText& Text)
	{
		return SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f)).Text(Text);
	}

	TSharedRef<SButton> RixeSaveButton(const FText& Text, TFunction<void()> Action)
	{
		return SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center).Text(Text)
			.OnClicked_Lambda([Action = MoveTemp(Action)]() { Action(); return FReply::Handled(); });
	}
}

void SRixeSavePanel::Construct(const FArguments& InArgs)
{
	Profile = InArgs._Profile;
	OnBack = InArgs._OnBack;
	OnDataChanged = InArgs._OnDataChanged;

	ChildSlot
	[
		SAssignNew(Pages, SWidgetSwitcher)
		+ SWidgetSwitcher::Slot()
		[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			RixePresentation::Title(LOCTEXT("Title", "Mes données"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor::White).Text_Lambda([this]() { return FText::FromString(StatsText()); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
		[
			RixeSaveButton(LOCTEXT("History", "Historique des parties"), [this]() { ShowHistory(true); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 4.f)
		[
			RixeSaveNote(LOCTEXT("Folder", "Dossier de sauvegarde (chemin complet d'un dossier existant, à vous) :"))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SAssignNew(FolderBox, SEditableTextBox).HintText(LOCTEXT("FolderHint", "D:\\Sauvegardes")).ClearKeyboardFocusOnCommit(false)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
			[
				RixeSaveButton(LOCTEXT("Choose", "Choisir"), [this]() { ChooseFolder(FolderBox->GetText().ToString()); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 4.f)
		[
			RixeSaveNote(LOCTEXT("Passphrase", "Mot de passe de la sauvegarde (8 caractères au moins, sans espace). Sans lui, elle est illisible et rien ne permet de le retrouver."))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SAssignNew(PassphraseBox, SEditableTextBox).IsPassword(true).ClearKeyboardFocusOnCommit(false)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
			[
				RixeSaveButton(LOCTEXT("Backup", "Sauvegarder"), [this]() { Backup(PassphraseBox->GetText().ToString()); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
			[
				RixeSaveButton(LOCTEXT("Restore", "Restaurer la dernière"), [this]() { RestoreLatest(PassphraseBox->GetText().ToString()); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 4.f)
		[
			RixeSaveNote(LOCTEXT("ExportNote", "Exporter mes statistiques dans ce dossier, pour un tableur ou un script : fichiers CSV et JSON lisibles par tous, sans vos amis ni votre identifiant."))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.OnClicked_Lambda([this]() { NextExportModes(); return FReply::Handled(); })
				[
					SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(RixeStatsExport::ModesLabel(ExportModes)); })
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f, 0.f, 0.f)
			[
				SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.OnClicked_Lambda([this]() { NextExportDays(); return FReply::Handled(); })
				[
					SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(RixeStatsExport::DaysLabel(ExportDays)); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
			[
				RixeSaveButton(LOCTEXT("Export", "Exporter (CSV et JSON)"), [this]() { ExportStats(); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 4.f)
		[
			RixeSaveNote(LOCTEXT("EraseNote", "Effacer : identifiant, pseudonyme, amis, serveurs, progression, historique des parties, blocages, réglages et journaux de ce PC. Vos sauvegardes externes ne sont pas supprimées."))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SButton).ButtonStyle(&RixePresentation::Button())
			.HAlign(HAlign_Center)
			.OnClicked_Lambda([this]() { Erase(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text_Lambda([this]()
				{
					return bEraseArmed ? LOCTEXT("EraseConfirm", "Confirmer : effacer définitivement") : LOCTEXT("Erase", "Effacer toutes mes données");
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(1.f, 0.75f, 0.2f)).Text_Lambda([this]() { return FText::FromString(Status); })
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
		[
			RixeSaveButton(LOCTEXT("Back", "Retour"), [this]() { bEraseArmed = false; OnBack.ExecuteIfBound(); })
		]
		]
		+ SWidgetSwitcher::Slot()
		[
			SAssignNew(HistoryPage, SRixeMatchHistoryPanel)
			.Profile(Profile.Get())
			.OnBack(FSimpleDelegate::CreateLambda([this]() { ShowHistory(false); }))
		]
	];
	Refresh();
}

void SRixeSavePanel::Refresh()
{
	bEraseArmed = false;
	Status.Empty();
	Pages->SetActiveWidgetIndex(0);
	if (const URixeLocalProfileSubsystem* P = Profile.Get())
	{
		FolderBox->SetText(FText::FromString(P->GetBackupFolder()));
	}
}

bool SRixeSavePanel::ChooseFolder(const FString& Folder)
{
	bEraseArmed = false;
	URixeLocalProfileSubsystem* P = Profile.Get();
	if (!P || !P->SetBackupFolder(Folder, Status))
	{
		return false;
	}
	FolderBox->SetText(FText::FromString(P->GetBackupFolder()));
	return true;
}

bool SRixeSavePanel::Backup(const FString& Passphrase)
{
	bEraseArmed = false;
	URixeLocalProfileSubsystem* P = Profile.Get();
	if (P && P->GetBackupFolder().IsEmpty())
	{
		Status = RixeSaveNoFolder();
		return false;
	}
	return P && P->BackupInBackground(Passphrase, Status, [Page = TWeakPtr<SRixeSavePanel>(SharedThis(this))](bool bOk, const FString& Note)
	{
		if (const TSharedPtr<SRixeSavePanel> Self = Page.Pin())
		{
			Self->ShowResult(bOk, Note);
		}
	});
}

bool SRixeSavePanel::RestoreLatest(const FString& Passphrase)
{
	bEraseArmed = false;
	URixeLocalProfileSubsystem* P = Profile.Get();
	if (P && P->GetBackupFolder().IsEmpty())
	{
		Status = RixeSaveNoFolder();
		return false;
	}
	return P && P->RestoreInBackground(Passphrase, FString(), Status, [Page = TWeakPtr<SRixeSavePanel>(SharedThis(this))](bool bOk, const FString& Note)
	{
		if (const TSharedPtr<SRixeSavePanel> Self = Page.Pin())
		{
			Self->ShowResult(bOk, Note);
			if (bOk)
			{
				Self->OnDataChanged.ExecuteIfBound();
			}
		}
	});
}

void SRixeSavePanel::NextExportModes()
{
	bEraseArmed = false;
	ExportModes = static_cast<RixeStatsExport::EModes>((static_cast<int32>(ExportModes) + 1) % static_cast<int32>(RixeStatsExport::EModes::Count));
}

void SRixeSavePanel::NextExportDays()
{
	bEraseArmed = false;
	ExportDays = RixeStatsExport::NextDays(ExportDays);
}

void SRixeSavePanel::ShowHistory(bool bShow)
{
	bEraseArmed = false;
	if (bShow)
	{
		HistoryPage->Refresh();
	}
	Pages->SetActiveWidgetIndex(bShow ? 1 : 0);
}

bool SRixeSavePanel::IsHistoryShown() const
{
	return Pages.IsValid() && Pages->GetActiveWidgetIndex() == 1;
}

bool SRixeSavePanel::ExportStats()
{
	bEraseArmed = false;
	const URixeLocalProfileSubsystem* P = Profile.Get();
	if (!P)
	{
		return false;
	}
	if (P->GetBackupFolder().IsEmpty())
	{
		Status = RixeSaveNoFolder();
		return false;
	}
	if (ExportResult.IsValid())
	{
		Status = NSLOCTEXT("RixeSavePanel", "LabelExportAlreadyInProgress614", "Un export est déjà en cours.").ToString();
		return false;
	}
	Status = NSLOCTEXT("RixeSavePanel", "LabelExporting615", "Export en cours...").ToString();
	// The folder can be a slow or absent drive: the menu must not wait for it.
	ExportResult = Async(EAsyncExecution::ThreadPool, [Folder = P->GetBackupFolder(), Snapshot = RixeStatsExport::Take(*P, ExportModes, ExportDays)]()
	{
		FString Note;
		const bool bOk = RixeStatsExport::Write(Folder, Snapshot, Note);
		return TPair<bool, FString>(bOk, Note);
	}, [Page = TWeakPtr<SRixeSavePanel>(SharedThis(this))]()
	{
		AsyncTask(ENamedThreads::GameThread, [Page]()
		{
			if (const TSharedPtr<SRixeSavePanel> Self = Page.Pin())
			{
				Self->FinishExport();
			}
		});
	});
	return true;
}

bool SRixeSavePanel::FinishExport()
{
	if (!ExportResult.IsValid())
	{
		return false;
	}
	const TPair<bool, FString> Result = ExportResult.Consume();
	Status = Result.Value;
	return Result.Key;
}

void SRixeSavePanel::ShowResult(bool bOk, const FString& Note)
{
	Status = Note;
	if (bOk)
	{
		PassphraseBox->SetText(FText::GetEmpty());
	}
}

bool SRixeSavePanel::Erase()
{
	URixeLocalProfileSubsystem* P = Profile.Get();
	if (!P)
	{
		return false;
	}
	if (!bEraseArmed)
	{
		bEraseArmed = true;
		Status = NSLOCTEXT("RixeSavePanel", "LabelClickAgainToPermanentlyEraseEver616", "Cliquez une deuxième fois pour tout effacer. C'est définitif.").ToString();
		return false;
	}
	bEraseArmed = false;
	bool bComplete;
	Status = P->TryResetAllGameData(bComplete);
	FolderBox->SetText(FText::FromString(P->GetBackupFolder()));
	PassphraseBox->SetText(FText::GetEmpty());
	OnDataChanged.ExecuteIfBound();
	return bComplete;
}

FString SRixeSavePanel::StatsText() const
{
	const URixeLocalProfileSubsystem* P = Profile.Get();
	if (!P)
	{
		return FString();
	}
	const int64 Xp = P->GetCounter(RixeCareerCounters::Xp);
	FString Text = FString::Format(*NSLOCTEXT("RixeSavePanel", "LabelLevel01Xp2ToNextLevelLocalStatsU617", "Niveau {0} : {1} XP, encore {2} pour le suivant.\nStatistiques de ce PC (non vérifiées) : parties {3}, victoires {4}, défaites {5}, nuls {6}, éliminations {7}, morts {8}.\nJeu d'armes (sans XP) : parties {9}, victoires {10}, éliminations {11}, morts {12}.").ToString(), {
			LexToString(RixeCareerCounters::Level(Xp)),
			LexToString(Xp),
			LexToString(RixeCareerCounters::XpPerLevel - Xp % RixeCareerCounters::XpPerLevel),
			LexToString(P->GetCounter(RixeCareerCounters::MatchesPlayed)),
			LexToString(P->GetCounter(RixeCareerCounters::Wins)),
			LexToString(P->GetCounter(RixeCareerCounters::Losses)),
			LexToString(P->GetCounter(RixeCareerCounters::Draws)),
			LexToString(P->GetCounter(RixeCareerCounters::Kills)),
			LexToString(P->GetCounter(RixeCareerCounters::Deaths)),
			LexToString(P->GetCounter(RixeCareerCounters::ForGunGame(RixeCareerCounters::MatchesPlayed))),
			LexToString(P->GetCounter(RixeCareerCounters::ForGunGame(RixeCareerCounters::Wins))),
			LexToString(P->GetCounter(RixeCareerCounters::ForGunGame(RixeCareerCounters::Kills))),
			LexToString(P->GetCounter(RixeCareerCounters::ForGunGame(RixeCareerCounters::Deaths)))});
	// Counted since a later version than the rest: a career without them says nothing instead of a false zero.
	const TArray<FString> Known = P->GetCounterNames();
	if (Known.Contains(RixeCareerCounters::Assists) || Known.Contains(RixeCareerCounters::Contribution))
	{
		Text += FString::Format(*NSLOCTEXT("RixeSavePanel", "LabelSinceTrackingBegan0Assists1Contr620", "\nDepuis que ces nombres sont comptés : assistances {0}, contribution {1}.").ToString(), {
			LexToString(P->GetCounter(RixeCareerCounters::Assists)),
			LexToString(P->GetCounter(RixeCareerCounters::Contribution))});
	}
	return Text;
}

#undef LOCTEXT_NAMESPACE
