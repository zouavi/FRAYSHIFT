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
	case 1: return LOCTEXT("G1", "Qualité de l'anticrénelage");
	case 2: return LOCTEXT("G2", "Ombres");
	case 3: return LOCTEXT("G3", "Éclairage global");
	case 4: return LOCTEXT("G4", "Reflets");
	case 5: return LOCTEXT("G5", "Post-traitement");
	case 6: return LOCTEXT("G6", "Textures");
	case 7: return LOCTEXT("G7", "Effets");
	case 8: return LOCTEXT("G8", "Végétation");
	case 9: return LOCTEXT("G9", "Matériaux");
	case 10: return LOCTEXT("G10", "Terrain");
	case FRixeGraphicsRules::RayTracingIndex: return LOCTEXT("G12", "Ray tracing matériel");
	default: return LOCTEXT("G11", "Résolution 3D");
	}
}

FText SRixeGraphicsPanel::GroupHelp(int32 Group)
{
	switch (Group)
	{
	case 0: return LOCTEXT("H0", "Niveau de détail des objets éloignés. Jamais sous Moyen : les adversaires lointains restent affichés.");
	case 1: return LOCTEXT("H1", "Finesse du lissage des bords. La méthode (TSR, TAA, FXAA) se choisit dans le menu Graphismes.");
	case 2: return LOCTEXT("H2", "Ombres des objets et des joueurs. Option parmi les plus coûteuses.");
	case 3: return LOCTEXT("H3", "Lumière qui rebondit sur les surfaces (Lumen). Très coûteux ; Bas le désactive.");
	case 4: return LOCTEXT("H4", "Reflets sur le sol, les vitres et le métal. Lumen à partir d'Élevé.");
	case 5: return LOCTEXT("H5", "Flou de mouvement, éblouissement, profondeur de champ et autres filtres d'image.");
	case 6: return LOCTEXT("H6", "Netteté des surfaces. Utilise surtout la mémoire de la carte graphique.");
	case 7: return LOCTEXT("H7", "Fumées, explosions, traçantes. Jamais sous Moyen : les effets de jeu restent visibles.");
	case 8: return LOCTEXT("H8", "Densité et distance de l'herbe et des plantes.");
	case 9: return LOCTEXT("H9", "Précision des matériaux et de l'éclairage des surfaces.");
	case 10: return LOCTEXT("H10", "Détail du sol extérieur.");
	case FRixeGraphicsRules::RayTracingIndex: return LOCTEXT("H12", "Éclairage et reflets Lumen calculés par les cœurs de ray tracing de la carte graphique : le plus beau et le plus exigeant. Cartes compatibles DXR seulement.");
	default: return LOCTEXT("H11", "Résolution de la scène 3D (l'interface reste nette). Moins = plus d'images par seconde, image plus floue.");
	}
}

FText SRixeGraphicsPanel::PresetHelp(ERixeGraphicsPreset Preset)
{
	switch (Preset)
	{
	case ERixeGraphicsPreset::UltraPerformance: return LOCTEXT("P0", "Fluidité maximale : sans ombres, reflets ni éclairage avancé, résolution 3D 75 %.");
	case ERixeGraphicsPreset::Performance: return LOCTEXT("P1", "Priorité aux images par seconde, effets simples conservés, résolution 3D 75 %.");
	case ERixeGraphicsPreset::Balanced: return LOCTEXT("P2", "Compromis conseillé entre qualité et fluidité. Réglage par défaut.");
	case ERixeGraphicsPreset::High: return LOCTEXT("P3", "Textures, ombres et effets améliorés.");
	case ERixeGraphicsPreset::VeryHigh: return LOCTEXT("P4", "Détails et éclairage poussés.");
	case ERixeGraphicsPreset::Ultra: return LOCTEXT("P5", "Le maximum du jeu : tout en Cinématique, résolution native, ray tracing matériel. Pour les PC les plus puissants.");
	default: return LOCTEXT("P6", "Vos propres réglages, option par option.");
	}
}

FText SRixeGraphicsPanel::ValueText(const FRixeGraphicsValues& Values, int32 Group)
{
	if (Group == FRixeGraphicsRules::NumGroups)
	{
		return FText::FromString(FString::Printf(TEXT("%.0f %%"), Values.ResolutionScale));
	}
	if (Group == FRixeGraphicsRules::RayTracingIndex)
	{
		return Values.bHardwareRayTracing ? LOCTEXT("On", "Activé") : LOCTEXT("Off", "Désactivé");
	}
	return LevelName(FRixeGraphicsRules::GroupLevel(Values, Group));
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
	else
	{
		Draft = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Balanced);
	}
	SAssignNew(NameBox, SEditableTextBox).HintText(LOCTEXT("NameHint", "Nom (ex. : Tournoi, Portable)"));

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(White)
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Fill)
		.Padding(0.f, 32.f)
		[
			SNew(SBox)
			.WidthOverride(860.f)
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
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	auto Section = [&Box](const FText& Title, const FText& Help)
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 22.f, 0.f, 2.f)[Heading(Title)];
		if (!Help.IsEmpty())
		{
			Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)[Line(Help, Grey)];
		}
	};

	// Title and the active setting, always visible at the top.
	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			SNew(STextBlock).Text(LOCTEXT("Title", "Graphismes")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 24)).ColorAndOpacity(FLinearColor::White)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			Button(LOCTEXT("CloseTop", "Fermer (Échap)"), [this]() { OnClose.ExecuteIfBound(); })
		]
	];
	Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
	[
		SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.05f, 0.2f, 0.25f, 1.f)).Padding(12.f, 8.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).ColorAndOpacity(FLinearColor::White)
				.Text(FText::Format(LOCTEXT("ActiveNow", "Réglage actif : {0}"), FText::FromString(Active.DisplayName)))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
			[
				Line(Active.Fallbacks.Num() == 0
					? LOCTEXT("AllActive", "Toutes les options demandées sont actives sur ce PC.")
					: FText::Format(LOCTEXT("SomeReplaced", "{0} option(s) adaptée(s) à ce PC : détail dans « Personnaliser », partie « Ce PC »."), FText::AsNumber(Active.Fallbacks.Num())),
					Active.Fallbacks.Num() == 0 ? Grey : Warning)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 0.f)
			[
				Line(LOCTEXT("Promise", "Les réglages graphiques ne changent jamais le gameplay ni la visibilité des adversaires, projectiles et effets de jeu. Ils s'appliquent tout de suite et sont enregistrés sur ce PC."), Grey)
			]
		]
	];

	if (bShowBenchmark)
	{
		BuildBenchmark(Box);
		return Box;
	}

	if (!bShowCustom)
	{
		// Default view: only the six presets and the "Personnaliser" entry.
		Section(LOCTEXT("S1", "Préréglages"), LOCTEXT("S1Help", "Cliquez sur un préréglage : il s'applique tout de suite. Ce sont des points de départ, pas une garantie d'images par seconde."));
		for (const FRixeGraphicsPresetInfo& Info : URixeGraphicsSubsystem::GetPresets())
		{
			const ERixeGraphicsPreset P = Info.Preset;
			const bool bOn = Active.Preset == P;
			Box->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SBox).WidthOverride(200.f)[Button(FText::FromString(bOn ? TEXT("\u2713 ") + Info.DisplayName : Info.DisplayName), [this, P]() { ChoosePreset(P); }, bOn)]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12.f, 0.f, 0.f, 0.f).VAlign(VAlign_Center)
				[
					Line(PresetHelp(P), bOn ? Cyan : Grey)
				]
			];
		}

		const bool bCustomActive = Active.Preset == ERixeGraphicsPreset::Custom;
		Box->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(200.f)
				[
					Button(bCustomActive ? LOCTEXT("CustomBtnOn", "\u2713 Personnaliser…") : LOCTEXT("CustomBtn", "Personnaliser…"), [this]() { ShowCustom(true); }, bCustomActive)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12.f, 0.f, 0.f, 0.f).VAlign(VAlign_Center)
			[
				Line(LOCTEXT("CustomBtnHelp", "Toutes les options une par une (ombres, textures, ray tracing…), vos configurations enregistrées et ce que ce PC prend en charge."), bCustomActive ? Cyan : Grey)
			]
		];
		Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(200.f)
				[
					Button(LOCTEXT("BenchBtn", "Tester les performances…"), [this]() { ShowBenchmark(true); })
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12.f, 0.f, 0.f, 0.f).VAlign(VAlign_Center)
			[
				Line(LOCTEXT("BenchBtnHelp", "Mesure les six préréglages sur ce PC (environ 45 s) et en conseille un. Rien n'est changé sans votre accord."), Grey)
			]
		];
		TSharedRef<SButton> CloseP = Button(LOCTEXT("Close", "Fermer (Échap)"), [this]() { OnClose.ExecuteIfBound(); });
		CloseButton = CloseP;
		Box->AddSlot().AutoHeight().Padding(0.f, 20.f, 0.f, 0.f).HAlign(HAlign_Right)[CloseP];
		return Box;
	}

	// Custom view: every option, saved configurations, what this PC supports.
	Box->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f).HAlign(HAlign_Left)
	[
		Button(LOCTEXT("Back", "‹ Retour aux préréglages"), [this]() { ShowCustom(false); })
	];
	// 2. Custom: the options grouped by theme, the player's choice and the active value.
	Section(LOCTEXT("S2", "1. Personnaliser"), LOCTEXT("S2Help", "Les valeurs de départ sont celles du réglage actif (choisissez d'abord un préréglage si besoin). Changez les options avec − et +, puis cliquez sur « Appliquer mes réglages ». La colonne « Actif » montre ce qui est vraiment utilisé. Survolez un nom pour son explication."));
	const bool bCustomOn = Active.Preset == ERixeGraphicsPreset::Custom;
	Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(0.42f)[SNew(STextBlock).Text(LOCTEXT("ColOption", "Option")).ColorAndOpacity(Grey)]
		+ SHorizontalBox::Slot().FillWidth(0.33f).HAlign(HAlign_Center)[SNew(STextBlock).Text(LOCTEXT("ColChoice", "Votre choix")).ColorAndOpacity(Grey)]
		+ SHorizontalBox::Slot().FillWidth(0.25f)[SNew(STextBlock).Text(LOCTEXT("ColActive", "Actif")).ColorAndOpacity(Grey)]
	];
	struct FTheme { FText Name; TArray<int32> Groups; };
	const FTheme Themes[] =
	{
		{ LOCTEXT("T1", "Image"), { FRixeGraphicsRules::NumGroups, 1, 5 } },
		{ LOCTEXT("T2", "Lumière et ombres"), { 2, 3, 4, FRixeGraphicsRules::RayTracingIndex } },
		{ LOCTEXT("T3", "Détails"), { 6, 9, 0, 8, 10 } },
		{ LOCTEXT("T4", "Effets"), { 7 } },
	};
	for (const FTheme& Theme : Themes)
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 2.f)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12)).ColorAndOpacity(Cyan).Text(Theme.Name)
		];
		for (const int32 Gr : Theme.Groups)
		{
			const FText DraftText = ValueText(Draft, Gr);
			const FText ActiveText = ValueText(Active.Applied, Gr);
			const bool bDiffers = !DraftText.EqualTo(ActiveText);
			Box->AddSlot().AutoHeight().Padding(0.f, 1.f)
			[
				SNew(SHorizontalBox)
				.ToolTipText(GroupHelp(Gr))
				+ SHorizontalBox::Slot().FillWidth(0.42f).VAlign(VAlign_Center).Padding(12.f, 0.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text(GroupName(Gr)).ColorAndOpacity(FLinearColor::White)
				]
				+ SHorizontalBox::Slot().FillWidth(0.33f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Minus", "−"), [this, Gr]() { Step(Gr, -1); })]
					+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(STextBlock).Text(DraftText).ColorAndOpacity(bDiffers ? Warning : Cyan)]
					+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("Plus", "+"), [this, Gr]() { Step(Gr, +1); })]
				]
				+ SHorizontalBox::Slot().FillWidth(0.25f).Padding(12.f, 0.f, 0.f, 0.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(ActiveText).ColorAndOpacity(Grey)
				]
			];
		}
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[Button(LOCTEXT("ApplyDraft", "Appliquer mes réglages"), [this]() { ApplyDraft(); }, false, bDraftDirty)]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			Button(LOCTEXT("Undo", "Annuler les changements"), [this]() { CancelDraft(); }, false, bDraftDirty)
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12.f, 0.f, 0.f, 0.f).VAlign(VAlign_Center)
		[
			Line(bDraftDirty ? LOCTEXT("Pending", "Changements pas encore appliqués (en orange).")
				: (bCustomOn ? LOCTEXT("CustomOn", "Réglages personnalisés actifs.") : FText::GetEmpty()), Warning)
		]
	];

	// 3. Saved custom configurations.
	Section(LOCTEXT("S3", "2. Mes configurations"), LOCTEXT("S3Help", "Enregistrez vos réglages personnalisés sous un nom pour les retrouver plus tard (20 au maximum). Pour renommer : tapez le nouveau nom puis « Renommer »."));
	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[NameBox.ToSharedRef()]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			Button(LOCTEXT("Save", "Enregistrer « Votre choix »"), [this]() { SaveDraft(NameBox->GetText().ToString()); })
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
				SNew(STextBlock).Text(FText::FromString(bInUse ? TEXT("\u2713 ") + Name + TEXT("  (actif)") : Name)).ColorAndOpacity(bInUse ? Cyan : FLinearColor::White)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[Button(LOCTEXT("Load", "Appliquer"), [this, Name]() { LoadConfig(Name); }, bInUse)]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[Button(LOCTEXT("Rename", "Renommer"), [this, Name]() { RenameConfig(Name, NameBox->GetText().ToString()); })]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[Button(LOCTEXT("Delete", "Supprimer"), [this, Name]() { DeleteConfig(Name); })]
		];
	}
	if (!Status.IsEmpty())
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)[Line(FText::FromString(Status), Warning)];
	}

	// 4. What this PC supports and what was adapted.
	Section(LOCTEXT("S4", "3. Ce PC"), FText::GetEmpty());
	Box->AddSlot().AutoHeight()
	[
		Line(FText::Format(LOCTEXT("Support", "Pris en charge : éclairage Lumen {0}, ombres virtuelles {1}, ray tracing matériel {2}."),
			Active.Caps.bLumen ? LOCTEXT("Yes", "oui") : LOCTEXT("No", "non"),
			Active.Caps.bVirtualShadowMaps ? LOCTEXT("Yes", "oui") : LOCTEXT("No", "non"),
			Active.Caps.bHardwareRayTracing ? LOCTEXT("Yes", "oui") : LOCTEXT("No", "non")), Grey)
	];
	if (Active.Fallbacks.Num() == 0)
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 2.f)[Line(LOCTEXT("NoReplacement", "Aucune option adaptée : tout ce qui est demandé est actif."), Grey)];
	}
	for (const FRixeGraphicsFallback& F : Active.Fallbacks)
	{
		const int32 Gr = FRixeGraphicsRules::GroupIndex(F.Option);
		const FText Option = Gr == INDEX_NONE ? FText::FromString(F.Option) : GroupName(Gr);
		const bool bLevel = F.Requested.IsNumeric() && F.Applied.IsNumeric();
		const FText Req = bLevel ? LevelName(FCString::Atoi(*F.Requested)) : FText::FromString(F.Requested);
		const FText App = bLevel ? LevelName(FCString::Atoi(*F.Applied)) : FText::FromString(F.Applied);
		Box->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			Line(FText::Format(LOCTEXT("FallbackFmt", "{0} : {1} → {2}. {3}."), Option, Req, App, FText::FromString(F.Reason)), Warning)
		];
	}

	TSharedRef<SButton> Close = Button(LOCTEXT("Close", "Fermer (Échap)"), [this]() { OnClose.ExecuteIfBound(); });
	CloseButton = Close;
	Box->AddSlot().AutoHeight().Padding(0.f, 20.f, 0.f, 0.f).HAlign(HAlign_Right)[Close];
	return Box;
}

void SRixeGraphicsPanel::ShowCustom(bool bShow)
{
	bShowCustom = bShow;
	if (Graphics.IsValid() && !bDraftDirty)
	{
		Draft = Graphics->GetActive().Requested;
	}
	Status.Empty();
	Refresh();
}

void SRixeGraphicsPanel::ShowBenchmark(bool bShow)
{
	if (!bShow && Graphics.IsValid())
	{
		Graphics->CancelBenchmark();
	}
	bShowBenchmark = bShow;
	Status.Empty();
	Refresh();
}

void SRixeGraphicsPanel::StartBenchmark()
{
	if (Graphics.IsValid() && Graphics->StartBenchmark())
	{
		Refresh();
	}
}

void SRixeGraphicsPanel::SetBenchmarkTarget(float Fps)
{
	BenchTarget = Fps;
	Refresh();
}

void SRixeGraphicsPanel::BuildBenchmark(const TSharedRef<SVerticalBox>& Box)
{
	using namespace RixeGfxUI;
	URixeGraphicsSubsystem* G = Graphics.Get();
	const bool bRunning = G->IsBenchmarkRunning();
	Box->AddSlot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f).HAlign(HAlign_Left)
	[
		Button(LOCTEXT("BenchBack", "‹ Retour aux préréglages"), [this]() { ShowBenchmark(false); })
	];
	Box->AddSlot().AutoHeight().Padding(0.f, 22.f, 0.f, 2.f)[Heading(LOCTEXT("BenchTitle", "Tester les performances"))];
	Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
	[
		Line(LOCTEXT("BenchHelp", "Le test applique chaque préréglage environ 7 secondes sur la vue actuelle, caméra immobile, limite d'images et synchro verticale coupées le temps de la mesure. À la fin, votre réglage est rétabli : rien n'est changé sans votre accord. Lancez-le de préférence hors partie (Stand de tir), sans toucher à rien."), Grey)
	];

	if (bRunning)
	{
		TWeakObjectPtr<URixeGraphicsSubsystem> Weak = G;
		Box->AddSlot().AutoHeight().Padding(0.f, 6.f)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 14)).ColorAndOpacity(Cyan)
			.Text_Lambda([Weak]()
			{
				ERixeGraphicsPreset P = ERixeGraphicsPreset::Balanced;
				float Done = 0.f;
				if (!Weak.IsValid() || !Weak->GetBenchmarkProgress(P, Done))
				{
					return LOCTEXT("BenchEnding", "Fin du test…");
				}
				return FText::Format(LOCTEXT("BenchRunning", "Mesure en cours : {0} ({1}/6), {2} % — ne touchez à rien."),
					FText::FromString(FRixeGraphicsRules::DisplayName(P)), FText::AsNumber(static_cast<int32>(P) + 1), FText::AsNumber(FMath::RoundToInt(Done * 100.f)));
			})
		];
		Box->AddSlot().AutoHeight().Padding(0.f, 6.f).HAlign(HAlign_Left)
		[
			Button(LOCTEXT("BenchCancel", "Annuler le test"), [this]() { if (Graphics.IsValid()) { Graphics->CancelBenchmark(); } Refresh(); })
		];
		return;
	}

	const FRixeBenchmarkReport Last = G->GetLastBenchmark();
	const FRixeBenchmarkReport Prev = G->GetPreviousBenchmark();
	Box->AddSlot().AutoHeight().Padding(0.f, 6.f).HAlign(HAlign_Left)
	[
		Button(Last.IsValid() ? LOCTEXT("BenchAgain", "Relancer le test") : LOCTEXT("BenchStart", "Lancer le test (environ 45 s)"), [this]() { StartBenchmark(); })
	];
	if (!Last.IsValid())
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 6.f)[Line(LOCTEXT("BenchNone", "Aucun test enregistré sur ce PC."), Grey)];
		return;
	}

	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 2.f)[Heading(LOCTEXT("BenchResults", "Résultats"))];
	Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
	[
		Line(FText::Format(LOCTEXT("BenchMeta", "Test du {0}, carte {1}, {2} × {3}, {4} s mesurées par préréglage. Images réellement calculées. Mesure courte sur une vue fixe : ce n'est pas une garantie en partie réelle."),
			FText::FromString(Last.When.ToString(TEXT("%d/%m/%Y %H:%M"))), FText::FromString(Last.Scene), FText::FromString(FString::FromInt(Last.ResX)), FText::FromString(FString::FromInt(Last.ResY)),
			FText::AsNumber(FMath::RoundToInt(Last.SecondsPerPreset))), Grey)
	];
	const bool bCompare = Prev.IsValid();
	auto Row = [&Box](const FText& A, const FText& B, const FText& C, const FText& D, const FText& E, const FLinearColor& Color)
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 1.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.30f)[SNew(STextBlock).Text(A).ColorAndOpacity(Color)]
			+ SHorizontalBox::Slot().FillWidth(0.16f)[SNew(STextBlock).Text(B).ColorAndOpacity(Color)]
			+ SHorizontalBox::Slot().FillWidth(0.16f)[SNew(STextBlock).Text(C).ColorAndOpacity(Color)]
			+ SHorizontalBox::Slot().FillWidth(0.18f)[SNew(STextBlock).Text(D).ColorAndOpacity(Color)]
			+ SHorizontalBox::Slot().FillWidth(0.20f)[SNew(STextBlock).Text(E).ColorAndOpacity(Color)]
		];
	};
	Row(LOCTEXT("ColPreset", "Préréglage"), LOCTEXT("ColAvg", "Images/s moy."), LOCTEXT("ColLow", "1 % bas"), LOCTEXT("ColWorst", "Pire image"),
		bCompare ? LOCTEXT("ColPrev", "Avant (écart)") : FText::GetEmpty(), Grey);
	const ERixeGraphicsPreset Rec = FRixeGraphicsRules::RecommendPreset(Last, BenchTarget);
	FNumberFormattingOptions OneDecimal;
	OneDecimal.SetMaximumFractionalDigits(1).SetMinimumFractionalDigits(1);
	for (const FRixeBenchmarkResult& R : Last.Results)
	{
		const FRixeBenchmarkResult* P = Prev.Find(R.Preset);
		FText PrevText = FText::GetEmpty();
		if (bCompare && P)
		{
			PrevText = FText::Format(LOCTEXT("PrevFmt", "{0} ({1}{2} %)"), FText::AsNumber(FMath::RoundToInt(P->AvgFps)),
				FText::FromString(R.AvgFps >= P->AvgFps ? TEXT("+") : TEXT("")),
				FText::AsNumber(P->AvgFps > 0.f ? FMath::RoundToInt((R.AvgFps - P->AvgFps) * 100.f / P->AvgFps) : 0));
		}
		Row(FText::FromString(FRixeGraphicsRules::DisplayName(R.Preset)), FText::AsNumber(FMath::RoundToInt(R.AvgFps)), FText::AsNumber(FMath::RoundToInt(R.Low1Fps)),
			FText::Format(LOCTEXT("MsFmt", "{0} ms"), FText::AsNumber(R.WorstFrameMs, &OneDecimal)), PrevText, R.Preset == Rec ? Cyan : FLinearColor::White);
	}

	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 2.f)[Heading(LOCTEXT("BenchAdvice", "Conseil"))];
	TSharedRef<SHorizontalBox> Targets = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)[SNew(STextBlock).Text(LOCTEXT("Target", "Objectif d'images par seconde :")).ColorAndOpacity(Grey)];
	for (const float T : { 60.f, 90.f, 120.f, 144.f, 240.f })
	{
		Targets->AddSlot().AutoWidth().Padding(2.f, 0.f)
		[
			Button(FText::AsNumber(FMath::RoundToInt(T)), [this, T]() { SetBenchmarkTarget(T); }, FMath::IsNearlyEqual(T, BenchTarget))
		];
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 2.f)[Targets];
	const FRixeBenchmarkResult* RecResult = Last.Find(Rec);
	const bool bMet = RecResult && RecResult->AvgFps >= BenchTarget && RecResult->Low1Fps >= BenchTarget * FRixeGraphicsRules::RecommendLowRatio;
	Box->AddSlot().AutoHeight().Padding(0.f, 6.f)
	[
		Line(bMet
			? FText::Format(LOCTEXT("RecYes", "Préréglage conseillé pour {0} images/s : {1} (le plus beau dont la moyenne atteint {0} et le 1 % bas au moins {2})."),
				FText::AsNumber(FMath::RoundToInt(BenchTarget)), FText::FromString(FRixeGraphicsRules::DisplayName(Rec)), FText::AsNumber(FMath::RoundToInt(BenchTarget * FRixeGraphicsRules::RecommendLowRatio)))
			: FText::Format(LOCTEXT("RecNo", "Aucun préréglage n'atteint {0} images/s sur cette vue : {1} est le plus fluide. Essayez un objectif plus bas ou une résolution d'écran plus faible."),
				FText::AsNumber(FMath::RoundToInt(BenchTarget)), FText::FromString(FRixeGraphicsRules::DisplayName(Rec))),
			bMet ? Cyan : Warning)
	];
	const bool bAlready = G->GetActive().Preset == Rec;
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f).HAlign(HAlign_Left)
	[
		Button(bAlready ? FText::Format(LOCTEXT("RecActive", "{0} est déjà actif"), FText::FromString(FRixeGraphicsRules::DisplayName(Rec)))
			: FText::Format(LOCTEXT("RecApply", "Appliquer {0}"), FText::FromString(FRixeGraphicsRules::DisplayName(Rec))),
			[this, Rec]() { ChoosePreset(Rec); }, false, !bAlready)
	];
	if (!Status.IsEmpty())
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 4.f)[Line(FText::FromString(Status), Cyan)];
	}
}

void SRixeGraphicsPanel::CancelDraft()
{
	if (Graphics.IsValid())
	{
		Draft = Graphics->GetActive().Requested;
	}
	bDraftDirty = false;
	Status.Empty();
	Refresh();
}

void SRixeGraphicsPanel::ChoosePreset(ERixeGraphicsPreset Preset)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		const FRixeGraphicsActive A = Preset == ERixeGraphicsPreset::Custom ? G->ApplyCustomValues(Draft) : G->ApplyPreset(Preset);
		Draft = A.Requested;
		bDraftDirty = false;
		Status.Empty();
	}
	Refresh();
}

void SRixeGraphicsPanel::Step(int32 Group, int32 Delta)
{
	if (Group == FRixeGraphicsRules::RayTracingIndex)
	{
		Draft.bHardwareRayTracing = Delta > 0;
	}
	else if (Group == FRixeGraphicsRules::NumGroups)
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
	bDraftDirty = !Graphics.IsValid() || Draft != Graphics->GetActive().Requested;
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
		Status = G->RenameCustomConfig(OldName, NewName, Error) ? FString::Printf(TEXT("« %s » renommée en « %s »."), *OldName, *NewName.TrimStartAndEnd()) : Error;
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
	CancelBenchmark();	// closing the screen ends a run and puts the player's choice back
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
		Label->SetText(FText::Format(LOCTEXT("MenuButton", "{0}  ›  modifier"), FText::FromString(GetActive().DisplayName)));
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
	Label->SetText(LOCTEXT("MenuRow", "Qualité graphique"));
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
