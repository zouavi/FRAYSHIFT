// RIXE "Signaler un bug" page, see RixeBugReportPanel.h.
#include "RixeBugReportPanel.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeSaveFile.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeBugReportPanel"

namespace
{
	TSharedRef<SButton> RixeBugButton(const FText& Text, TFunction<void()> Action)
	{
		return SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center).Text(Text)
			.OnClicked_Lambda([Action = MoveTemp(Action)]() { Action(); return FReply::Handled(); });
	}

	TSharedRef<SCheckBox> RixeBugConsent(const FText& Text, TFunction<bool()> Value, TFunction<void(bool)> Set)
	{
		return SNew(SCheckBox)
			.IsChecked_Lambda([Value = MoveTemp(Value)]() { return Value() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Set = MoveTemp(Set)](ECheckBoxState State) { Set(State == ECheckBoxState::Checked); })
			[
				SNew(STextBlock).Text(Text).AutoWrapText(true).ColorAndOpacity(FLinearColor::White)
			];
	}

	TSharedRef<SEditableTextBox> RixeBugLine(const FText& Hint)
	{
		return SNew(SEditableTextBox).HintText(Hint).ClearKeyboardFocusOnCommit(false);
	}
}

void SRixeBugReportPanel::Construct(const FArguments& InArgs)
{
	Profile = InArgs._Profile;
	OnBack = InArgs._OnBack;

	const TSharedRef<SWrapBox> Kinds = SNew(SWrapBox).UseAllottedSize(true);
	const FText CategoryLabels[] = {
		NSLOCTEXT("RixeBugCategories", "Crash", "Crash"),
		NSLOCTEXT("RixeBugCategories", "Visual", "Visuel"),
		NSLOCTEXT("RixeBugCategories", "Audio", "Audio"),
		NSLOCTEXT("RixeBugCategories", "Input", "Commandes"),
		NSLOCTEXT("RixeBugCategories", "Network", "Réseau"),
		NSLOCTEXT("RixeBugCategories", "UI", "Interface"),
		NSLOCTEXT("RixeBugCategories", "Gameplay", "Gameplay")
	};
	check(UE_ARRAY_COUNT(CategoryLabels) == RixeBugReport::Categories().Num());
	for (int32 i = 0; i < UE_ARRAY_COUNT(CategoryLabels); ++i)
	{
		Kinds->AddSlot().Padding(0.f, 0.f, 4.f, 4.f)
		[
			SNew(SButton).ButtonStyle(&RixePresentation::Button())
			.ButtonColorAndOpacity_Lambda([this, i]() { return Category == i ? FLinearColor(1.f, 0.6f, 0.1f) : FLinearColor::White; })
			.Text(CategoryLabels[i])
			.OnClicked_Lambda([this, i]() { SetCategory(i); return FReply::Handled(); })
		];
	}

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			RixePresentation::Title(LOCTEXT("Title", "Signaler un bug"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 8.f)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
			.Text(LOCTEXT("Note", "Le jeu n'envoie rien : il écrit un fichier sur ce PC. Relisez-le puis envoyez-le vous-même, par exemple dans un ticket sur github.com/zouavi/FRAYSHIFT/issues (lisible par tous). Vous pouvez y joindre une capture d'écran."))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			Kinds
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(72.f)
			[
				SAssignNew(DescriptionBox, SMultiLineEditableTextBox).AutoWrapText(true)
				.HintText(LOCTEXT("Description", "Décrivez le problème (obligatoire)"))
				.OnTextChanged_Lambda([this](const FText&) { Changed(); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			SAssignNew(StepsBox, SEditableTextBox).ClearKeyboardFocusOnCommit(false)
			.HintText(LOCTEXT("Steps", "Étapes pour reproduire (facultatif)"))
			.OnTextChanged_Lambda([this](const FText&) { Changed(); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SAssignNew(ExpectedBox, SEditableTextBox).ClearKeyboardFocusOnCommit(false)
				.HintText(LOCTEXT("Expected", "Résultat attendu (facultatif)"))
				.OnTextChanged_Lambda([this](const FText&) { Changed(); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f, 0.f, 0.f)
			[
				SAssignNew(ObservedBox, SEditableTextBox).ClearKeyboardFocusOnCommit(false)
				.HintText(LOCTEXT("Observed", "Résultat observé (facultatif)"))
				.OnTextChanged_Lambda([this](const FText&) { Changed(); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			RixeBugConsent(LOCTEXT("Context", "Ajouter la version du jeu, la plateforme et la carte"),
				[this]() { return bContextAllowed; }, [this](bool b) { SetConsent(b, bTechnicalAllowed); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			RixeBugConsent(LOCTEXT("Technical", "Ajouter le rapport technique : matériel, connexion, erreurs du journal (sans adresses)"),
				[this]() { return bTechnicalAllowed; }, [this](bool b) { SetConsent(bContextAllowed, b); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				RixeBugButton(LOCTEXT("Preview", "Aperçu"), [this]() { Preview(); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f, 0.f, 0.f)
			[
				RixeBugButton(LOCTEXT("SaveReport", "Enregistrer"), [this]() { Save(); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f, 0.f, 0.f)
			[
				RixeBugButton(LOCTEXT("New", "Nouveau"), [this]() { NewReport(); })
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f, 0.f, 0.f)
			[
				RixeBugButton(LOCTEXT("Open", "Ouvrir le dossier"), [this]()
				{
					const FString Dir = FPaths::ConvertRelativePathToFull(RixeBugReport::Folder(SavedRoot()));
					IFileManager::Get().MakeDirectory(*Dir, true);
					FPlatformProcess::ExploreFolder(*Dir);
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(1.f, 0.75f, 0.2f)).Text_Lambda([this]() { return FText::FromString(Status); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(130.f)
			[
				SAssignNew(Lower, SWidgetSwitcher)
				+ SWidgetSwitcher::Slot()
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot()
					[
						SAssignNew(List, SVerticalBox)
					]
				]
				+ SWidgetSwitcher::Slot()
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot()
					[
						SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor::White).Text_Lambda([this]() { return FText::FromString(PreviewText); })
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f).HAlign(HAlign_Right)
		[
			RixeBugButton(LOCTEXT("Back", "Retour"), [this]() { OnBack.ExecuteIfBound(); })
		]
	];
	Refresh();
}

FString SRixeBugReportPanel::SavedRoot() const
{
	const URixeLocalProfileSubsystem* P = Profile.Get();
	return P ? P->SavedRoot() : FPaths::ProjectSavedDir();
}

TArray<FString> SRixeBugReportPanel::KnownNames() const
{
	TArray<FString> Names = { FPlatformProcess::UserName(), FPlatformProcess::ComputerName() };
	if (const URixeLocalProfileSubsystem* P = Profile.Get())
	{
		Names.Add(P->GetPseudonym());
		for (const TPair<FString, FString>& Friend : P->GetFriendEntries())
		{
			Names.Add(Friend.Key);
		}
		const UWorld* World = P->GetGameInstance()->GetWorld();
		if (World && World->GetGameState())
		{
			for (const APlayerState* Player : World->GetGameState()->PlayerArray)
			{
				if (Player)
				{
					Names.Add(Player->GetPlayerName());
				}
			}
		}
	}
	return Names;
}

void SRixeBugReportPanel::Changed()
{
	bPreviewShown = false;
	if (Lower)
	{
		Lower->SetActiveWidgetIndex(0);
	}
}

TSharedPtr<SWidget> SRixeBugReportPanel::GetInitialFocus() const
{
	return DescriptionBox;
}

void SRixeBugReportPanel::SetCategory(int32 Index)
{
	Category = Index;
	Changed();
}

void SRixeBugReportPanel::SetDescription(const FString& Text)
{
	DescriptionBox->SetText(FText::FromString(Text));
	Changed();
}

void SRixeBugReportPanel::SetConsent(bool bContext, bool bTechnical)
{
	bContextAllowed = bContext;
	bTechnicalAllowed = bTechnical;
	ContextCache.Empty();
	TechnicalCache.Empty();
	Changed();
}

RixeBugReport::FDraft SRixeBugReportPanel::MakeDraft()
{
	RixeBugReport::FDraft Draft;
	Draft.Category = Category;
	Draft.Description = DescriptionBox->GetText().ToString();
	Draft.Steps = StepsBox->GetText().ToString();
	Draft.Expected = ExpectedBox->GetText().ToString();
	Draft.Observed = ObservedBox->GetText().ToString();
	Draft.bContext = bContextAllowed;
	Draft.bTechnical = bTechnicalAllowed;

	const URixeLocalProfileSubsystem* P = Profile.Get();
	const UWorld* World = P ? P->GetGameInstance()->GetWorld() : nullptr;
	if (bContextAllowed && ContextCache.IsEmpty())
	{
		ContextCache = RixeBugReport::ContextText(World);
	}
	if (bTechnicalAllowed && TechnicalCache.IsEmpty())
	{
		TechnicalCache = RixeBugReport::TechnicalText(World, SavedRoot(), KnownNames());
	}
	return Draft;
}

FString SRixeBugReportPanel::Preview()
{
	const RixeBugReport::FDraft Draft = MakeDraft();
	PreviewText = RixeBugReport::Compose(Draft, CurrentId.IsEmpty() ? NSLOCTEXT("RixeBugReportPanel", "LabelNew758", "(nouveau)").ToString() : CurrentId, ContextCache, TechnicalCache, KnownNames());
	bPreviewShown = true;
	Lower->SetActiveWidgetIndex(1);
	Status = NSLOCTEXT("RixeBugReportPanel", "LabelPreviewOfTheExactFileContents119", "Aperçu : voici exactement ce que contiendra le fichier.").ToString();
	return PreviewText;
}

bool SRixeBugReportPanel::Save()
{
	if (bTechnicalAllowed && !bPreviewShown && !DescriptionBox->GetText().ToString().TrimStartAndEnd().IsEmpty())
	{
		Preview();
		Status = NSLOCTEXT("RixeBugReportPanel", "LabelReviewTheTechnicalReportBelowThe120", "Relisez le rapport technique ci-dessous, puis cliquez de nouveau sur « Enregistrer ».").ToString();
		return false;
	}
	const RixeBugReport::FDraft Draft = MakeDraft();
	const bool bCompleting = !CurrentId.IsEmpty();
	FString Id = CurrentId;
	const RixeBugReport::ESave Result = RixeBugReport::Save(SavedRoot(), Draft, ContextCache, TechnicalCache, KnownNames(), Id);
	switch (Result)
	{
	case RixeBugReport::ESave::Saved:
		CurrentId = Id;
		Status = FString::Format(*NSLOCTEXT("RixeBugReportPanel", "LabelReport01LocallyNothingWasSentSen121", "Rapport {0} {1} sur ce PC. Rien n'est envoyé : envoyez le fichier vous-même.").ToString(), {
			Id, FString(bCompleting ? *NSLOCTEXT("RixeBugReportPanel", "LabelUpdated122", "complété").ToString() : *NSLOCTEXT("RixeBugReportPanel", "LabelSaved123", "enregistré").ToString())});
		break;
	case RixeBugReport::ESave::Duplicate:
		CurrentId = Id;
		Status = FString::Format(*NSLOCTEXT("RixeBugReportPanel", "LabelAlreadySavedAsReport0124", "Déjà enregistré : rapport {0}.").ToString(), {Id});
		break;
	case RixeBugReport::ESave::Empty:
		Status = NSLOCTEXT("RixeBugReportPanel", "LabelDescribeTheIssueFirst125", "Décrivez d'abord le problème.").ToString();
		break;
	case RixeBugReport::ESave::Full:
		Status = FString::Format(*NSLOCTEXT("RixeBugReportPanel", "LabelYouHave0LocalReportsDeleteOneFir126", "Déjà {0} rapports sur ce PC : supprimez-en un d'abord.").ToString(), {FString::FromInt(RixeBugReport::MaxReports)});
		break;
	case RixeBugReport::ESave::TooLarge:
		Status = NSLOCTEXT("RixeBugReportPanel", "LabelReportTooLongToUpdateCreateANewO127", "Ce rapport est trop long pour être complété : faites un nouveau rapport.").ToString();
		break;
	default:
		Status = NSLOCTEXT("RixeBugReportPanel", "LabelWriteFailedCheckFreeSpaceAndPerm128", "Échec : le fichier n'a pas pu être écrit (disque plein ou protégé ?). Rien n'est enregistré.").ToString();
		break;
	}
	Refresh();
	return Result == RixeBugReport::ESave::Saved;
}

void SRixeBugReportPanel::NewReport()
{
	CurrentId.Empty();
	for (const TSharedPtr<SEditableTextBox>& Box : { StepsBox, ExpectedBox, ObservedBox })
	{
		Box->SetText(FText::GetEmpty());
	}
	DescriptionBox->SetText(FText::GetEmpty());
	ContextCache.Empty();
	TechnicalCache.Empty();
	Status = NSLOCTEXT("RixeBugReportPanel", "LabelNewReport129", "Nouveau rapport.").ToString();
	Changed();
}

void SRixeBugReportPanel::Complete(const FString& Id)
{
	NewReport();
	CurrentId = Id;
	Status = FString::Format(*NSLOCTEXT("RixeBugReportPanel", "LabelUpdateReport0ThenSelectSave130", "Complément du rapport {0} : écrivez puis « Enregistrer ».").ToString(), {Id});
}

bool SRixeBugReportPanel::Remove(FString Id)
{
	const bool bRemoved = RixeBugReport::Delete(SavedRoot(), Id);
	Status = bRemoved ? FString::Format(*NSLOCTEXT("RixeBugReportPanel", "LabelReport0Deleted131", "Rapport {0} supprimé.").ToString(), {Id})
		: FString::Format(*NSLOCTEXT("RixeBugReportPanel", "LabelCannotDeleteReport0132", "Le rapport {0} n'a pas pu être supprimé.").ToString(), {Id});
	if (bRemoved && CurrentId == Id)
	{
		CurrentId.Empty();
	}
	Refresh();
	return bRemoved;
}

void SRixeBugReportPanel::Refresh()
{
	Changed();
	List->ClearChildren();
	ReportCount = 0;
	for (const FString& Id : RixeBugReport::List(SavedRoot()))
	{
		const FString File = RixeBugReport::PathOf(SavedRoot(), Id);
		const FString Label = FString::Format(*NSLOCTEXT("RixeBugReportPanel", "LabelReport01757", "Rapport {0} - {1}").ToString(), {Id, IFileManager::Get().GetTimeStamp(*File).ToString(TEXT("%d/%m/%Y"))});
		List->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(FLinearColor::White)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
			[
				RixeBugButton(LOCTEXT("Complete", "Compléter"), [this, Id]() { Complete(Id); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)
			[
				RixeBugButton(LOCTEXT("Copy", "Copier"), [this, Id, File]()
				{
					FString Text;
					bool bTooLarge = false;
					const bool bRead = RixeSaveFile::ReadText(File, RixeBugReport::MaxFileBytes, Text, bTooLarge);
					if (bRead)
					{
						FPlatformApplicationMisc::ClipboardCopy(*Text);
					}
					Status = bRead ? FString::Format(*NSLOCTEXT("RixeBugReportPanel", "LabelReport0Copied133", "Rapport {0} copié.").ToString(), {Id}) : NSLOCTEXT("RixeBugReportPanel", "LabelCannotReadFile134", "Lecture impossible.").ToString();
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f, 12.f, 0.f)
			[
				RixeBugButton(LOCTEXT("Delete", "Supprimer"), [this, Id]() { Remove(Id); })
			]
		];
		++ReportCount;
	}
	if (ReportCount == 0)
	{
		List->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("None", "Aucun rapport sur ce PC.")).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
		];
	}
}

#undef LOCTEXT_NAMESPACE
