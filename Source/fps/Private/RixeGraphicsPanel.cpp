// RIXE graphics screen and its row in the pause menu, see RixeGraphicsPanel.h.
#include "RixeGraphicsPanel.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeGraphicsPanel"

namespace RixeGfxUI
{
	const FLinearColor Grey(0.75f, 0.75f, 0.75f);
	const FLinearColor Warning(1.f, 0.75f, 0.2f);
	const FLinearColor Cyan(0.1f, 0.85f, 1.f);

	static TSharedRef<STextBlock> Line(const FText& Text, const FLinearColor& Color)
	{
		return SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Color).Text(Text);
	}

	static TSharedRef<STextBlock> Heading(const FText& Text)
	{
		return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16)).ColorAndOpacity(FLinearColor::White).Text(Text);
	}

	static TSharedRef<SButton> Button(const FText& Text, TFunction<void()> OnClick, bool bActive = false, bool bEnabled = true)
	{
		return SNew(SButton)
			.IsEnabled(bEnabled)
			.ButtonColorAndOpacity(bActive ? Cyan : FLinearColor::White)
			.Text(Text)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); });
	}
}

FText SRixeGraphicsPanel::GroupName(int32 Group)
{
	switch (Group)
	{
	case 0: return LOCTEXT("G0", "Distance d'affichage");
	case 1: return LOCTEXT("G1", "Anticrénelage");
	case 2: return LOCTEXT("G2", "Ombres");
	case 3: return LOCTEXT("G3", "Éclairage global");
	case 4: return LOCTEXT("G4", "Reflets");
	case 5: return LOCTEXT("G5", "Post-traitement");
	case 6: return LOCTEXT("G6", "Textures");
	case 7: return LOCTEXT("G7", "Effets");
	case 8: return LOCTEXT("G8", "Végétation");
	case 9: return LOCTEXT("G9", "Matériaux");
	case 10: return LOCTEXT("G10", "Terrain");
	default: return LOCTEXT("G11", "Résolution 3D");
	}
}

FText SRixeGraphicsPanel::LevelName(int32 Level)
{
	switch (Level)
	{
	case 0: return LOCTEXT("L0", "Bas");
	case 1: return LOCTEXT("L1", "Moyen");
	case 2: return LOCTEXT("L2", "Élevé");
	case 3: return LOCTEXT("L3", "Épique");
	default: return LOCTEXT("L4", "Cinématique");
	}
}

void SRixeGraphicsPanel::Construct(const FArguments& InArgs)
{
	Graphics = InArgs._Graphics;
	OnClose = InArgs._OnClose;
	if (Graphics.IsValid())
	{
		Draft = Graphics->GetActive().Requested;
	}
	SAssignNew(NameBox, SEditableTextBox).HintText(LOCTEXT("NameHint", "Nom de la configuration"));

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(White)
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(820.f)
			.MaxDesiredHeight(900.f)
			[
				SNew(SBorder)
				.BorderImage(White)
				.BorderBackgroundColor(FLinearColor(0.02f, 0.025f, 0.035f, 0.97f))
				.Padding(24.f)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot()
					[
						SAssignNew(Body, SVerticalBox)
					]
				]
			]
		]
	];
	Refresh();
}

void SRixeGraphicsPanel::Refresh()
{
	if (Body.IsValid())
	{
		Body->ClearChildren();
		Body->AddSlot().AutoHeight()[BuildContent()];
	}
}

TSharedRef<SWidget> SRixeGraphicsPanel::BuildContent()
{
	using namespace RixeGfxUI;
	URixeGraphicsSubsystem* G = Graphics.Get();
	if (!G)
	{
		return Line(LOCTEXT("NoSubsystem", "Réglages graphiques indisponibles."), Warning);
	}
	const FRixeGraphicsActive Active = G->GetActive();
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);

	Box->AddSlot().AutoHeight()
	[
		SNew(STextBlock).Text(LOCTEXT("Title", "Graphismes")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 24)).ColorAndOpacity(FLinearColor::White)
	];
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 12.f)
	[
		Line(FText::Format(LOCTEXT("ActiveFmt", "Actif : {0}. Équilibré est le réglage conseillé par défaut. Les préréglages ne changent jamais le gameplay, le réseau ni la visibilité des adversaires, des projectiles et des effets de jeu ; ils ne garantissent pas un nombre d'images par seconde."),
			FText::FromString(Active.DisplayName)), Grey)
	];

	// Six presets, then the separate custom entry.
	TSharedRef<SWrapBox> Presets = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6.f, 6.f));
	for (const FRixeGraphicsPresetInfo& Info : URixeGraphicsSubsystem::GetPresets())
	{
		const ERixeGraphicsPreset P = Info.Preset;
		Presets->AddSlot()[Button(FText::FromString(Info.DisplayName), [this, P]() { ChoosePreset(P); }, Active.Preset == P)];
	}
	Presets->AddSlot()[Button(FText::FromString(FRixeGraphicsRules::DisplayName(ERixeGraphicsPreset::Custom)),
		[this]() { ChoosePreset(ERixeGraphicsPreset::Custom); }, Active.Preset == ERixeGraphicsPreset::Custom)];
	Box->AddSlot().AutoHeight()[Presets];

	// Detailed values: the draft (edited here) and what is really active.
	Box->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 4.f)[Heading(LOCTEXT("Detail", "Réglages détaillés (Personnalisé)"))];
	Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
	[
		Line(LOCTEXT("DetailHelp", "Choisissez un préréglage comme point de départ, ajustez chaque option avec − et +, puis appliquez. Valeur à droite : ce qui est réellement actif."), Grey)
	];
	for (int32 Gr = 0; Gr <= FRixeGraphicsRules::NumGroups; ++Gr)
	{
		const bool bRes = Gr == FRixeGraphicsRules::NumGroups;
		const FText DraftText = bRes ? FText::FromString(FString::Printf(TEXT("%.0f %%"), Draft.ResolutionScale)) : LevelName(FRixeGraphicsRules::GroupLevel(Draft, Gr));
		const FText ActiveText = bRes ? FText::FromString(FString::Printf(TEXT("%.0f %%"), Active.Applied.ResolutionScale)) : LevelName(FRixeGraphicsRules::GroupLevel(Active.Applied, Gr));
		Box->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.38f).VAlign(VAlign_Center)[SNew(STextBlock).Text(GroupName(Gr)).ColorAndOpacity(FLinearColor::White)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Minus", "−"), [this, Gr]() { Step(Gr, -1); })]
			+ SHorizontalBox::Slot().FillWidth(0.22f).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(STextBlock).Text(DraftText).ColorAndOpacity(Cyan)]
			+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Plus", "+"), [this, Gr]() { Step(Gr, +1); })]
			+ SHorizontalBox::Slot().FillWidth(0.4f).Padding(12.f, 0.f, 0.f, 0.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::Format(LOCTEXT("ActiveValue", "actif : {0}"), ActiveText)).ColorAndOpacity(Grey)
			]
		];
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f).HAlign(HAlign_Left)
	[
		Button(LOCTEXT("ApplyDraft", "Appliquer ces réglages"), [this]() { ApplyDraft(); }, false, bDraftDirty)
	];

	// Replacements and support.
	Box->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 4.f)[Heading(LOCTEXT("Replaced", "Options remplacées sur ce PC"))];
	if (Active.Fallbacks.Num() == 0)
	{
		Box->AddSlot().AutoHeight()[Line(LOCTEXT("NoReplacement", "Aucune : toutes les options demandées sont actives."), Grey)];
	}
	for (const FRixeGraphicsFallback& F : Active.Fallbacks)
	{
		const int32 Gr = FRixeGraphicsRules::GroupIndex(F.Option);
		const FText Option = Gr == INDEX_NONE ? FText::FromString(F.Option) : GroupName(Gr);
		Box->AddSlot().AutoHeight()
		[
			Line(FText::Format(LOCTEXT("FallbackFmt", "{0} : {1} → {2} ({3})"), Option, FText::FromString(F.Requested),
				FText::FromString(F.Applied), FText::FromString(F.Reason)), Warning)
		];
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
	[
		Line(FText::Format(LOCTEXT("Support", "Pris en charge : Lumen {0}, ombres virtuelles {1}, ray tracing matériel {2}."),
			Active.Caps.bLumen ? LOCTEXT("Yes", "oui") : LOCTEXT("No", "non"),
			Active.Caps.bVirtualShadowMaps ? LOCTEXT("Yes", "oui") : LOCTEXT("No", "non"),
			Active.Caps.bHardwareRayTracing ? LOCTEXT("Yes", "oui") : LOCTEXT("No", "non")), Grey)
	];

	// Named custom configurations.
	Box->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 4.f)[Heading(LOCTEXT("Saved", "Configurations personnalisées"))];
	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[NameBox.ToSharedRef()]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			Button(LOCTEXT("Save", "Enregistrer les réglages détaillés"), [this]() { SaveDraft(NameBox->GetText().ToString()); })
		]
	];
	const TArray<FRixeGraphicsCustomConfig> Configs = G->GetCustomConfigs();
	if (Configs.Num() == 0)
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 4.f)[Line(LOCTEXT("NoConfig", "Aucune configuration enregistrée."), Grey)];
	}
	for (const FRixeGraphicsCustomConfig& C : Configs)
	{
		const FString Name = C.Name;
		const bool bInUse = Active.CustomName == Name;
		Box->AddSlot().AutoHeight().Padding(0.f, 3.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(bInUse ? Name + TEXT("  (active)") : Name)).ColorAndOpacity(bInUse ? Cyan : FLinearColor::White)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[Button(LOCTEXT("Load", "Appliquer"), [this, Name]() { LoadConfig(Name); }, bInUse)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[Button(LOCTEXT("Rename", "Renommer avec le nom saisi"), [this, Name]() { RenameConfig(Name, NameBox->GetText().ToString()); })]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[Button(LOCTEXT("Delete", "Supprimer"), [this, Name]() { DeleteConfig(Name); })]
		];
	}

	if (!Status.IsEmpty())
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)[Line(FText::FromString(Status), Warning)];
	}
	TSharedRef<SButton> Close = Button(LOCTEXT("Close", "Fermer (Échap)"), [this]() { OnClose.ExecuteIfBound(); });
	CloseButton = Close;
	Box->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f).HAlign(HAlign_Right)[Close];
	return Box;
}

void SRixeGraphicsPanel::ChoosePreset(ERixeGraphicsPreset Preset)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		const FRixeGraphicsActive A = Preset == ERixeGraphicsPreset::Custom ? G->ApplyCustomValues(Draft) : G->ApplyPreset(Preset);
		Draft = A.Requested;
		bDraftDirty = false;
		Status = FString::Printf(TEXT("%s appliqué."), *A.DisplayName);
	}
	Refresh();
}

void SRixeGraphicsPanel::Step(int32 Group, int32 Delta)
{
	if (Group == FRixeGraphicsRules::NumGroups)
	{
		Draft.ResolutionScale = FMath::Clamp(Draft.ResolutionScale + 5.f * Delta, FRixeGraphicsRules::MinResolutionScale, FRixeGraphicsRules::MaxResolutionScale);
	}
	else if (Group >= 0 && Group < FRixeGraphicsRules::NumGroups)
	{
		// The tactical floors are the lowest choice offered (Resolve would raise them anyway).
		const int32 Floor = Group == 0 ? FRixeGraphicsRules::MinViewDistance : Group == 7 ? FRixeGraphicsRules::MinEffects : 0;
		const int32 Max = Graphics.IsValid() ? Graphics->GetActive().Caps.MaxLevel : 4;
		int32& L = FRixeGraphicsRules::GroupLevel(Draft, Group);
		L = FMath::Clamp(L + Delta, Floor, FMath::Max(Floor, Max));
	}
	bDraftDirty = true;
	Status.Empty();
	Refresh();
}

void SRixeGraphicsPanel::ApplyDraft()
{
	ChoosePreset(ERixeGraphicsPreset::Custom);
}

void SRixeGraphicsPanel::SaveDraft(const FString& Name)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		FString Error;
		if (G->SaveCustomConfig(Name, Draft, Error))
		{
			FRixeGraphicsActive A;
			G->ApplyCustomConfig(Name, A);
			Draft = A.Requested;
			bDraftDirty = false;
			Status = FString::Printf(TEXT("Configuration « %s » enregistrée et appliquée."), *A.CustomName);
		}
		else
		{
			Status = Error;
		}
	}
	Refresh();
}

void SRixeGraphicsPanel::LoadConfig(const FString& Name)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		FRixeGraphicsActive A;
		Status = G->ApplyCustomConfig(Name, A) ? FString::Printf(TEXT("%s appliqué."), *A.DisplayName) : TEXT("Configuration introuvable.");
		Draft = A.Requested;
		bDraftDirty = false;
	}
	Refresh();
}

void SRixeGraphicsPanel::RenameConfig(const FString& OldName, const FString& NewName)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		FString Error;
		Status = G->RenameCustomConfig(OldName, NewName, Error) ? FString::Printf(TEXT("« %s » renommée."), *OldName) : Error;
	}
	Refresh();
}

void SRixeGraphicsPanel::DeleteConfig(const FString& Name)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		Status = G->DeleteCustomConfig(Name) ? FString::Printf(TEXT("« %s » supprimée."), *Name) : TEXT("Configuration introuvable.");
	}
	Refresh();
}

TSharedPtr<SWidget> SRixeGraphicsPanel::GetInitialFocus() const
{
	return CloseButton;
}

FReply SRixeGraphicsPanel::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
}

// ---------------------------------------------------------------------------------------------------------------
// Subsystem side: screen and menu row

void URixeGraphicsSubsystem::OpenGraphicsPanel()
{
	// Next frame: the menu sets the input mode right after the click that got us here. Core ticker: runs while paused.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		ShowGraphicsPanel();
		return false;
	}));
}

void URixeGraphicsSubsystem::ShowGraphicsPanel()
{
	UGameInstance* GI = GetGameInstance();
	UGameViewportClient* Viewport = GI ? GI->GetGameViewportClient() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	if (!Viewport || !PC)
	{
		return;
	}
	CloseGraphicsPanel();
	bCursorBeforePanel = PC->bShowMouseCursor;
	FocusBeforePanel = FSlateApplication::Get().GetUserFocusedWidget(0);
	Panel = SNew(SRixeGraphicsPanel)
		.Graphics(this)
		.OnClose(FSimpleDelegate::CreateUObject(this, &URixeGraphicsSubsystem::CloseGraphicsPanel));
	// Viewport content, not the player layer: that layer is drawn under the menus.
	Viewport->AddViewportWidgetContent(Panel.ToSharedRef(), 500);

	PC->FlushPressedKeys();
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Panel->GetInitialFocus());
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
}

void URixeGraphicsSubsystem::CloseGraphicsPanel()
{
	if (!Panel)
	{
		return;
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameViewportClient* Viewport = GI->GetGameViewportClient())
		{
			Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
		}
		if (APlayerController* PC = GI->GetFirstLocalPlayerController())
		{
			if (bCursorBeforePanel)
			{
				FInputModeGameAndUI Mode;
				Mode.SetWidgetToFocus(FocusBeforePanel.Pin());
				PC->SetInputMode(Mode);
			}
			else
			{
				PC->SetInputMode(FInputModeGameOnly());
			}
			PC->bShowMouseCursor = bCursorBeforePanel;
		}
	}
	Panel.Reset();
}

void URixeGraphicsSubsystem::HandleMenuButton()
{
	OpenGraphicsPanel();
}

void URixeGraphicsSubsystem::RefreshMenuLabel()
{
	if (UTextBlock* Label = MenuLabel.Get())
	{
		Label->SetText(FText::Format(LOCTEXT("MenuButton", "{0}  ›"), FText::FromString(GetActive().DisplayName)));
	}
}

bool URixeGraphicsSubsystem::AddToMenu(UUserWidget* Menu)
{
	if (!Menu || !Menu->WidgetTree || Menu->GetClass()->GetName() != TEXT("WBP_RixeMenu_C"))
	{
		return false;
	}
	UWidgetTree& Tree = *Menu->WidgetTree;
	UVerticalBox* Page = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PageGfx")));
	UHorizontalBox* OldRow = Cast<UHorizontalBox>(Tree.FindWidget(TEXT("RowQuality")));
	const UTextBlock* OldLabel = Cast<UTextBlock>(Tree.FindWidget(TEXT("RowQuality_Lbl")));
	if (!Page || !OldRow || !OldLabel || Tree.FindWidget(TEXT("RixeRowPreset")))
	{
		return false;
	}
	// Style source: the first button of the prototype row and its text.
	const UButton* LikeButton = nullptr;
	for (UWidget* Child : OldRow->GetAllChildren())
	{
		if (const UButton* B = Cast<UButton>(Child))
		{
			LikeButton = B;
			break;
		}
	}
	const UTextBlock* LikeText = LikeButton ? Cast<UTextBlock>(LikeButton->GetContent()) : nullptr;
	if (!LikeButton || !LikeText)
	{
		return false;
	}

	auto CopyRowSlot = [](UHorizontalBoxSlot* To, const UWidget* Like)
	{
		if (const UHorizontalBoxSlot* From = Cast<UHorizontalBoxSlot>(Like->Slot))
		{
			To->SetPadding(From->GetPadding());
			To->SetSize(From->GetSize());
			To->SetHorizontalAlignment(From->GetHorizontalAlignment());
			To->SetVerticalAlignment(From->GetVerticalAlignment());
		}
	};
	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowPreset"));
	UTextBlock* Label = Tree.ConstructWidget<UTextBlock>();
	Label->SetText(LOCTEXT("MenuRow", "Préréglage"));
	Label->SetFont(OldLabel->GetFont());
	Label->SetColorAndOpacity(OldLabel->GetColorAndOpacity());
	Label->SetMinDesiredWidth(OldLabel->GetMinDesiredWidth());
	CopyRowSlot(Row->AddChildToHorizontalBox(Label), OldLabel);

	UButton* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), TEXT("RixeBtnGraphics"));
	Button->SetStyle(LikeButton->GetStyle());
	Button->SetBackgroundColor(LikeButton->GetBackgroundColor());
	Button->SetColorAndOpacity(LikeButton->GetColorAndOpacity());
	UTextBlock* ButtonText = Tree.ConstructWidget<UTextBlock>();
	ButtonText->SetFont(LikeText->GetFont());
	ButtonText->SetColorAndOpacity(LikeText->GetColorAndOpacity());
	UButtonSlot* Inner = Cast<UButtonSlot>(Button->AddChild(ButtonText));
	if (const UButtonSlot* From = Cast<UButtonSlot>(LikeText->Slot); From && Inner)
	{
		Inner->SetPadding(From->GetPadding());
		Inner->SetHorizontalAlignment(From->GetHorizontalAlignment());
		Inner->SetVerticalAlignment(From->GetVerticalAlignment());
	}
	CopyRowSlot(Row->AddChildToHorizontalBox(Button), LikeButton);
	Button->OnClicked.AddDynamic(this, &URixeGraphicsSubsystem::HandleMenuButton);
	MenuLabel = ButtonText;
	RefreshMenuLabel();

	// The prototype 4-level row is replaced (DECISIONS_SETTINGS_LICENSE section 3): hidden, the new row takes its place.
	OldRow->SetVisibility(ESlateVisibility::Collapsed);
	const int32 At = Page->GetChildIndex(OldRow) + 1;
	struct FSaved { UWidget* Widget; FMargin Padding; FSlateChildSize Size; EHorizontalAlignment H; EVerticalAlignment V; };
	TArray<FSaved> Saved;
	auto Save = [](UWidget* W) -> FSaved
	{
		const UVerticalBoxSlot* S = Cast<UVerticalBoxSlot>(W->Slot);
		return S ? FSaved{ W, S->GetPadding(), S->GetSize(), S->GetHorizontalAlignment(), S->GetVerticalAlignment() }
			: FSaved{ W, FMargin(), FSlateChildSize(), HAlign_Fill, VAlign_Fill };
	};
	auto Restore = [Page](const FSaved& S)
	{
		UVerticalBoxSlot* To = Page->AddChildToVerticalBox(S.Widget);
		To->SetPadding(S.Padding);
		To->SetSize(S.Size);
		To->SetHorizontalAlignment(S.H);
		To->SetVerticalAlignment(S.V);
	};
	// A live vertical box cannot insert: take off what follows, append the row, put the rest back.
	while (At > 0 && At < Page->GetChildrenCount())
	{
		Saved.Add(Save(Page->GetChildAt(At)));
		Page->RemoveChildAt(At);
	}
	FSaved RowSaved = Save(OldRow);
	RowSaved.Widget = Row;
	Restore(RowSaved);
	for (const FSaved& S : Saved)
	{
		Restore(S);
	}
	return true;
}

#if !UE_BUILD_SHIPPING
#include "Components/WidgetSwitcher.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// Test only: shows WBP_RixeMenu on its graphics page (as the pause menu would) and logs the preset row, or opens
	// the graphics screen directly.
	FAutoConsoleCommandWithWorldAndArgs GfxMenuTestCmd(
		TEXT("rixe.gfx.MenuTest"),
		TEXT("rixe.gfx.MenuTest [panel] : test only, shows the menu on its graphics page (or the graphics screen)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
			URixeGraphicsSubsystem* G = GI ? GI->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
			if (!G)
			{
				return;
			}
			if (Args.Contains(TEXT("panel")))
			{
				G->OpenGraphicsPanel();
				UE_LOG(LogTemp, Display, TEXT("RIXE gfx menu test: graphics screen opened"));
				return;
			}
			UClass* MenuClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeMenu.WBP_RixeMenu_C"));
			APlayerController* PC = GI->GetFirstLocalPlayerController();
			UUserWidget* Menu = MenuClass && PC ? CreateWidget<UUserWidget>(PC, MenuClass) : nullptr;
			if (!Menu)
			{
				UE_LOG(LogTemp, Warning, TEXT("RIXE gfx menu test: menu not created"));
				return;
			}
			Menu->AddToViewport(10);
			if (UWidgetSwitcher* Pages = Cast<UWidgetSwitcher>(Menu->WidgetTree->FindWidget(TEXT("Pages"))))
			{
				Pages->SetActiveWidget(Menu->WidgetTree->FindWidget(TEXT("PageGfx")));
			}
			const UWidget* Old = Menu->WidgetTree->FindWidget(TEXT("RowQuality"));
			const UTextBlock* Btn = nullptr;
			if (const UButton* B = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnGraphics"))))
			{
				Btn = Cast<UTextBlock>(B->GetContent());
			}
			UE_LOG(LogTemp, Display, TEXT("RIXE gfx menu test: preset row %s, button '%s', prototype quality row %s"),
				Menu->WidgetTree->FindWidget(TEXT("RixeRowPreset")) ? TEXT("present") : TEXT("MISSING"),
				Btn ? *Btn->GetText().ToString() : TEXT("-"),
				Old ? (Old->GetVisibility() == ESlateVisibility::Collapsed ? TEXT("hidden") : TEXT("VISIBLE")) : TEXT("absent"));
		}));

	// Test only: after D seconds, writes a screenshot with the interface to PATH, then quits if asked.
	FAutoConsoleCommandWithWorldAndArgs GfxShotCmd(
		TEXT("rixe.gfx.Shot"),
		TEXT("rixe.gfx.Shot PATH [seconds=3] [quit] : test only, screenshot with the interface"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 1)
			{
				return;
			}
			const FString Path = Args[0];
			const float Delay = Args.Num() > 1 ? FMath::Max(0.5f, FCString::Atof(*Args[1])) : 3.f;
			const bool bQuit = Args.Contains(TEXT("quit"));
			TWeakObjectPtr<UWorld> WeakWorld = World;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Path, WeakWorld](float)
			{
				FScreenshotRequest::RequestScreenshot(Path, true, false);
				UE_LOG(LogTemp, Display, TEXT("RIXE gfx shot requested: %s"), *Path);
				return false;
			}), Delay);
			if (bQuit)
			{
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld](float)
				{
					if (GEngine)
					{
						GEngine->Exec(WeakWorld.Get(), TEXT("quit"));
					}
					return false;
				}), Delay + 3.f);
			}
		}));
}
#endif

#undef LOCTEXT_NAMESPACE
