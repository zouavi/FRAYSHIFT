// RIXE graphics screen and its row in the pause menu, see RixeGraphicsPanel.h.
#include "RixeGraphicsPanel.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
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
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeGraphicsPanel"

namespace RixeGfxUI
{
	const FLinearColor Grey(0.55f, 0.58f, 0.62f);
	const FLinearColor Warning(1.f, 0.75f, 0.2f);
	const FLinearColor Cyan = RixePresentation::Signal;
	const FLinearColor Idle(0.042f, 0.08f, 0.12f);
	const FLinearColor DarkText(0.f, 0.02f, 0.03f);

	// Values of the 3D resolution buttons, in percent.
	const int32 Resolutions[] = { 50, 65, 75, 90, 100 };
	// Always on screen, in this order; the others are behind "Plus d'options".
	const int32 Essential[] = { FRixeGraphicsRules::NumGroups, 2, 3, 4, 6, 7 };
	const int32 Others[] = { 1, 5, 0, 8, 9, 10, FRixeGraphicsRules::RayTracingIndex };

	static TSharedRef<STextBlock> Line(const FText& Text, const FLinearColor& Color)
	{
		return SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Color).Text(Text);
	}

	static TSharedRef<STextBlock> Heading(const FText& Text)
	{
		return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).ColorAndOpacity(Cyan).Text(Text);
	}

	/** Flat rounded button; its colour comes from ButtonColorAndOpacity, so one style serves every state. */
	static const FButtonStyle& FlatStyle()
	{
		static const FButtonStyle Style = FButtonStyle()
			.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.8f, 0.8f, 0.8f), 4.f))
			.SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.6f, 1.6f, 1.6f), 4.f, FLinearColor::White, 1.5f))
			.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.6f, 0.6f, 0.6f), 4.f))
			.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.45f, 0.45f, 0.45f, 0.4f), 4.f))
			.SetNormalPadding(FMargin(0.f))
			.SetPressedPadding(FMargin(0.f));
		return Style;
	}

	/** IsOn and IsEnabled are read every frame: a value change repaints without rebuilding (focus is kept). */
	static TSharedRef<SButton> Button(const TAttribute<FText>& Text, TFunction<void()> OnClick,
		TFunction<bool()> IsOn = nullptr, TFunction<bool()> IsEnabled = nullptr, const FMargin& Padding = FMargin(10.f, 7.f))
	{
		return SNew(SButton)
			.ButtonStyle(&FlatStyle())
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Center)
			.ContentPadding(Padding)
			.IsEnabled_Lambda([IsEnabled]() { return !IsEnabled || IsEnabled(); })
			.ButtonColorAndOpacity_Lambda([IsOn]() { return FSlateColor(IsOn && IsOn() ? Cyan : Idle); })
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
				.Justification(ETextJustify::Center)
				.Text(Text)
				.ColorAndOpacity_Lambda([IsOn]() { return FSlateColor(IsOn && IsOn() ? DarkText : FLinearColor::White); })
			];
	}
}

FText SRixeGraphicsPanel::GroupName(int32 Group)
{
	switch (Group)
	{
	case 0: return LOCTEXT("G0", "Distance d'affichage");
	case 1: return LOCTEXT("G1", "Lissage des bords");
	case 2: return LOCTEXT("G2", "Ombres dynamiques");
	case 3: return LOCTEXT("G3", "Éclairage");
	case 4: return LOCTEXT("G4", "Reflets");
	case 5: return LOCTEXT("G5", "Filtres d'image");
	case 6: return LOCTEXT("G6", "Textures");
	case 7: return LOCTEXT("G7", "Effets");
	case 8: return LOCTEXT("G8", "Végétation");
	case 9: return LOCTEXT("G9", "Matériaux et armes");
	case 10: return LOCTEXT("G10", "Terrain");
	case FRixeGraphicsRules::ReconstructionIndex: return LOCTEXT("GReconstruction", "Reconstruction");
	case FRixeGraphicsRules::AnisotropyIndex: return LOCTEXT("GAnisotropy", "Filtrage anisotrope");
	case FRixeGraphicsRules::BloomIndex: return LOCTEXT("GBloom", "Halo lumineux");
	case FRixeGraphicsRules::VignetteIndex: return LOCTEXT("GVignette", "Vignettage");
	case FRixeGraphicsRules::OcclusionIndex: return LOCTEXT("GOcclusion", "Occlusion ambiante");
	case FRixeGraphicsRules::GrainIndex: return LOCTEXT("GGrain", "Grain de film");
	case FRixeGraphicsRules::FringeIndex: return LOCTEXT("GFringe", "Aberration chromatique");
	case FRixeGraphicsRules::BlurIndex: return LOCTEXT("GBlur", "Flou de mouvement");
	case FRixeGraphicsRules::RayTracingIndex: return LOCTEXT("G12", "Ray tracing");
	default: return LOCTEXT("G11", "Résolution 3D");
	}
}

FText SRixeGraphicsPanel::GroupHelp(int32 Group)
{
	switch (Group)
	{
	case 0: return LOCTEXT("H0", "Détail des objets éloignés. Jamais sous Moyen : les adversaires lointains restent affichés.");
	case 1: return LOCTEXT("H1", "Finesse du lissage. En mode Auto, le niveau choisit la méthode : TAA pour Bas et Moyen, TSR au-dessus.");
	case 2: return LOCTEXT("H2", "Ombres des objets et des joueurs. Parmi les options les plus coûteuses.");
	case 3: return LOCTEXT("H3", "Lumière qui rebondit sur les surfaces (Lumen). Très coûteux ; Bas le désactive.");
	case 4: return LOCTEXT("H4", "Reflets sur le sol, les vitres et le métal.");
	case 5: return LOCTEXT("H5", "Qualité des filtres. Le flou et le halo se règlent dans Plus d’options.");
	case 6: return LOCTEXT("H6", "Netteté des surfaces. Utilise surtout la mémoire de la carte graphique.");
	case 7: return LOCTEXT("H7", "Fumées, explosions, traçantes. Jamais sous Moyen : les effets de jeu restent visibles.");
	case 8: return LOCTEXT("H8", "Densité et distance de l'herbe et des plantes.");
	case 9: return LOCTEXT("H9", "Précision des matériaux.");
	case 10: return LOCTEXT("H10", "Détail du sol extérieur.");
	case FRixeGraphicsRules::ReconstructionIndex: return LOCTEXT("HReconstruction", "Auto suit le niveau de lissage. À 100 % la scène est rendue à la résolution native.");
	case FRixeGraphicsRules::AnisotropyIndex: return LOCTEXT("HAnisotropy", "Netteté des textures vues en biais. Auto suit la qualité des textures.");
	case FRixeGraphicsRules::BloomIndex: return LOCTEXT("HBloom", "Intensité autour des sources lumineuses.");
	case FRixeGraphicsRules::VignetteIndex: return LOCTEXT("HVignette", "Assombrissement des bords de l’image.");
	case FRixeGraphicsRules::OcclusionIndex: return LOCTEXT("HOcclusion", "Ombres de contact en espace écran. Sans effet sur l’éclairage indirect Lumen.");
	case FRixeGraphicsRules::GrainIndex: return LOCTEXT("HGrain", "Texture de film sur toute l’image. Absent par défaut.");
	case FRixeGraphicsRules::FringeIndex: return LOCTEXT("HFringe", "Décalage des couleurs aux bords de l’image. Requiert les filtres Élevé ou plus.");
	case FRixeGraphicsRules::BlurIndex: return LOCTEXT("HBlur", "Flou global pendant les déplacements. Affecte aussi l’arme. Désactivé par défaut.");
	case FRixeGraphicsRules::RayTracingIndex: return LOCTEXT("H12", "Éclairage et reflets calculés par ray tracing matériel : le plus beau et le plus exigeant. Cartes DXR seulement.");
	default: return LOCTEXT("H11", "Résolution de la scène 3D (l'interface reste nette). Moins = plus fluide, plus flou.");
	}
}

FText SRixeGraphicsPanel::PresetHelp(ERixeGraphicsPreset Preset)
{
	switch (Preset)
	{
	case ERixeGraphicsPreset::UltraPerformance: return LOCTEXT("P0", "Fluidité maximale : sans ombres, reflets ni éclairage avancé, résolution 75 %.");
	case ERixeGraphicsPreset::Performance: return LOCTEXT("P1", "Priorité à la fluidité, effets simples conservés, résolution 75 %.");
	case ERixeGraphicsPreset::Balanced: return LOCTEXT("P2", "Conseillé · Image à 75 %, textures filtrées et contours renforcés.");
	case ERixeGraphicsPreset::High: return LOCTEXT("P3", "Textures, ombres et effets améliorés.");
	case ERixeGraphicsPreset::VeryHigh: return LOCTEXT("P4", "Détails et éclairage poussés.");
	case ERixeGraphicsPreset::Ultra: return LOCTEXT("P5", "Rendu cinématique à 100 %, ray tracing si compatible.");
	default: return LOCTEXT("P6", "Vos propres réglages.");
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
	Choice = Shown = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Balanced);
	SAssignNew(NameBox, SEditableTextBox).HintText(LOCTEXT("NameHint", "Nom (ex. : Tournoi, Portable)"));
	Sync();
	OpenedPreset = Preset;
	OpenedName = CustomName;
	OpenedChoice = Choice;
	OpenedInterfaceSize = InterfaceSize();
	bOpenedMotionReduced = IsMotionReduced();
	if (const URixeGraphicsSubsystem* G = Graphics.Get())
	{
		OpenedFrameRateLimit = G->GetFrameRateLimit();
		bOpenedVSync = G->IsVSyncEnabled();
		OpenedMenuLimit = G->GetMenuFrameRateLimit();
	}
	bOpenedFrameGeneration = URixeGraphicsSubsystem::FrameGenerationEnabled();
	OpenedUpscaler = URixeGraphicsSubsystem::CurrentUpscaler();
	OpenedReflex = URixeGraphicsSubsystem::CurrentReflex();

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(White)
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(0.f, 16.f)
		[
			SNew(SBox)
			.WidthOverride(1040.f)
			[
				SNew(SBorder)
				.BorderImage(RixePresentation::Panel())
				.Padding(24.f, 18.f)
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

void SRixeGraphicsPanel::Sync()
{
	if (const URixeGraphicsSubsystem* G = Graphics.Get())
	{
		const FRixeGraphicsActive Active = G->GetActive();
		Preset = Active.Preset;
		CustomName = Active.CustomName;
		Choice = Active.Requested;
		Shown = Active.Applied;
	}
	else
	{
		Shown = Choice;
	}
	UpdateWarnings();
}

void SRixeGraphicsPanel::UpdateWarnings()
{
	using namespace RixeGfxUI;
	if (!Warnings.IsValid())
	{
		return;
	}
	Warnings->ClearChildren();
	const URixeGraphicsSubsystem* G = Graphics.Get();
	if (!G)
	{
		return;
	}
	// Spec 30.1: every option this PC replaces is said out loud; the buttons show what is really used.
	for (const FRixeGraphicsFallback& F : G->GetActive().Fallbacks)
	{
		const int32 Group = FRixeGraphicsRules::GroupIndex(F.Option);
		const FText Option = Group == INDEX_NONE ? FText::FromString(F.Option) : GroupName(Group);
		const bool bLevel = Group != FRixeGraphicsRules::NumGroups && F.Requested.IsNumeric() && F.Applied.IsNumeric();
		const FText Requested = bLevel ? LevelName(FCString::Atoi(*F.Requested)) : FText::FromString(F.Requested);
		const FText Applied = bLevel ? LevelName(FCString::Atoi(*F.Applied)) : FText::FromString(F.Applied);
		Warnings->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			Line(FText::Format(LOCTEXT("FallbackFmt", "Adapté à ce PC, {0} : {1} remplacé par {2} ({3})."), Option, Requested, Applied, FText::FromString(F.Reason)), Warning)
		];
	}
}

int32 SRixeGraphicsPanel::MaxLevel() const
{
	const URixeGraphicsSubsystem* G = Graphics.Get();
	return G ? G->GetActive().Caps.MaxLevel : 4;
}

void SRixeGraphicsPanel::Refresh()
{
	using namespace RixeGfxUI;
	if (!Body.IsValid())
	{
		return;
	}
	// The rebuild drops the clicked button: keep the focus on the screen, or Escape stops closing it.
	const bool bHadFocus = HasFocusedDescendants();
	Body->ClearChildren();
	Warnings.Reset();
	Sync();
	if (Graphics.IsValid() && Graphics->IsDisplayWaiting())
	{
		BuildDisplayQuestion();
		return;
	}

	TSharedRef<SButton> Close = Button(LOCTEXT("Close", "Fermer (Échap)"), [this]() { OnClose.ExecuteIfBound(); });
	CloseButton = Close;
	if (bHadFocus)
	{
		FSlateApplication::Get().SetKeyboardFocus(Close);
	}
	Body->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			RixePresentation::Title(LOCTEXT("Title", "Graphismes"))
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			Close
		]
	];

	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Body->AddSlot().AutoHeight()[Box];
	if (bShowBenchmark && Graphics.IsValid())
	{
		BuildBenchmark(Box);
	}
	else
	{
		BuildMain(Box);
	}
}

void SRixeGraphicsPanel::BuildMain(const TSharedRef<SVerticalBox>& Box)
{
	using namespace RixeGfxUI;

	// 1. The six presets, side by side, from the smoothest to the best looking.
	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 6.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[Heading(LOCTEXT("Presets", "PRÉRÉGLAGE  /  RÉSOLUTION 3D"))]
		+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text(LOCTEXT("Scale", "FLUIDITÉ    →    DÉTAILS")).ColorAndOpacity(Grey)]
	];
	TSharedRef<SHorizontalBox> Tiles = SNew(SHorizontalBox);
	for (int32 I = 0; I < static_cast<int32>(ERixeGraphicsPreset::Custom); ++I)
	{
		const ERixeGraphicsPreset P = static_cast<ERixeGraphicsPreset>(I);
		Tiles->AddSlot().FillWidth(1.f).Padding(2.f, 0.f)
		[
			SNew(SBox).HeightOverride(68.f).ToolTipText(PresetHelp(P))
			[
				Button(FText::Format(LOCTEXT("Tile", "{0}\n{1} %"), RixePresetText(P),
					FText::AsNumber(FRixeGraphicsRules::PresetValues(P).ResolutionScale)), [this, P]() { ChoosePreset(P); }, [this, P]() { return Preset == P; }, nullptr, FMargin(4.f))
			]
		];
	}
	Box->AddSlot().AutoHeight().Padding(-2.f, 0.f)[Tiles];
	Box->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
	[
		SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Grey)
		.Text_Lambda([this]() { return PresetHelp(Preset); })
	];
	Box->AddSlot().AutoHeight()[SAssignNew(Warnings, SVerticalBox)];
	UpdateWarnings();

	// 2. Personnalise: the same page, one click per option.
	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).ColorAndOpacity(Cyan)
		.Text_Lambda([this]()
		{
			if (Preset != ERixeGraphicsPreset::Custom)
			{
				return LOCTEXT("Custom", "PERSONNALISÉ");
			}
			return CustomName.IsEmpty() ? LOCTEXT("CustomOn", "PERSONNALISÉ (actif)")
				: FText::Format(LOCTEXT("CustomNamed", "PERSONNALISÉ (actif : {0})"), FText::FromString(CustomName));
		})
	];
	for (const int32 Group : Essential)
	{
		AddOptionRow(Box, Group);
	}
	if (bShowAll)
	{
		for (const int32 Group : Others)
		{
			AddOptionRow(Box, Group);
		}
		for (int32 Group = FRixeGraphicsRules::ReconstructionIndex; Group < FRixeGraphicsRules::OptionCount; ++Group)
		{
			AddOptionRow(Box, Group);
		}
		Box->AddSlot().AutoHeight().Padding(0, 6)[Line(LOCTEXT("Native", "100 % = résolution native. Auto suit les groupes de qualité. Le flou de l’arme ne peut pas être séparé du monde."), FLinearColor::White)];
		Box->AddSlot().AutoHeight()[Line(LOCTEXT("FixedControls", "Écran et fréquence gérés par Windows. Profondeur de champ sans mise au point dédiée. Volumétriques et particules liés aux groupes pour préserver la visibilité tactique."), FLinearColor::White)];
		Box->AddSlot().AutoHeight()[Line(LOCTEXT("GpuOptionsHint", "Seules les options GPU disponibles sur cette configuration sont affichées. DLSS reste indisponible dans cette version."), FLinearColor::White)];
	}

	Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Button(bShowAll ? LOCTEXT("Less", "Moins d'options") : LOCTEXT("More", "Plus d'options"), [this]() { ShowAllOptions(!bShowAll); })
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			Button(bShowSaved ? LOCTEXT("HideSaved", "Masquer mes configurations") : LOCTEXT("Saved", "Mes configurations"), [this]() { ShowSaved(!bShowSaved); })
		]
	];
	if (bShowSaved)
	{
		BuildSaved(Box);
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
	[
		SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Warning)
		.Text_Lambda([this]() { return FText::FromString(Status); })
		.Visibility_Lambda([this]() { return Status.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
	];
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
	[
		SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Warning)
		.Text(NSLOCTEXT("RixeGraphicsPanel", "LabelGraphicsSettingsCouldNotBeSaved182", "Réglages graphiques non enregistrés (écriture impossible)."))
		.Visibility_Lambda([this]() { return Graphics.IsValid() && Graphics->IsSaveFailed() ? EVisibility::Visible : EVisibility::Collapsed; })
	];

	// 3. Window mode and size.
	BuildDisplay(Box);
	BuildFramePacing(Box);
	BuildInterfaceSize(Box);
	const bool bFSR = Graphics.IsValid() && URixeGraphicsSubsystem::SupportsUpscaler(ERixeUpscaler::FSR);
	const bool bXeSS = Graphics.IsValid() && URixeGraphicsSubsystem::SupportsUpscaler(ERixeUpscaler::XeSS);
	if (bFSR || bXeSS)
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)
		[Heading(LOCTEXT("UpscaleTitle", "Mise à l’échelle · Le mode Qualité remplace le % du préréglage"))];
		TSharedRef<SHorizontalBox> Modes = SNew(SHorizontalBox);
		auto AddProvider = [this, Modes](ERixeUpscaler Mode, FText Label)
		{
			Modes->AddSlot().FillWidth(1.f).Padding(2.f)
			[
				Button(Label, [this, Mode]() { if (Graphics.IsValid()) Graphics->SetUpscaler(Mode); },
					[Mode]() { return URixeGraphicsSubsystem::CurrentUpscaler() == Mode; })
			];
		};
		AddProvider(ERixeUpscaler::Unreal, LOCTEXT("UpscaleDefault", "Unreal"));
		if (bFSR) AddProvider(ERixeUpscaler::FSR, LOCTEXT("UpscaleFSR", "AMD FSR · Qualité"));
		if (bXeSS) AddProvider(ERixeUpscaler::XeSS, LOCTEXT("UpscaleXeSS", "Intel XeSS · Qualité"));
		Box->AddSlot().AutoHeight()[Modes];
	}
	if (Graphics.IsValid() && (URixeGraphicsSubsystem::HasFrameGeneration() || URixeGraphicsSubsystem::FrameGenerationEnabled()))
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)
		[Heading(LOCTEXT("FrameGenTitle", "AMD FSR · Génération d’images"))];
		Box->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
			[Button(LOCTEXT("FrameGenOff", "OFF"), [this]() { if (Graphics.IsValid()) Graphics->SetFrameGeneration(false); },
				[]() { return !URixeGraphicsSubsystem::FrameGenerationEnabled(); })]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)
			[Button(LOCTEXT("FrameGenOn", "ON"), [this]() { if (Graphics.IsValid()) Graphics->SetFrameGeneration(true); },
				[]() { return URixeGraphicsSubsystem::FrameGenerationEnabled(); })]
		];
		Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true)
			.Text(LOCTEXT("FrameGenHint", "Les images intermédiaires ne rendent pas les commandes plus réactives. La latence peut augmenter."))];
	}
	if (Graphics.IsValid() && URixeGraphicsSubsystem::HasReflex())
	{
		Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)
		[Heading(LOCTEXT("ReflexTitle", "NVIDIA Reflex · Réduction de la latence"))];
		TSharedRef<SHorizontalBox> Modes = SNew(SHorizontalBox);
		auto AddMode = [this, Modes](ERixeReflex Mode, FText Label)
		{
			Modes->AddSlot().FillWidth(1.f).Padding(2.f)
			[
				Button(Label, [this, Mode]() { if (Graphics.IsValid()) Graphics->SetReflex(Mode); },
					[Mode]() { return URixeGraphicsSubsystem::CurrentReflex() == Mode; })
			];
		};
		AddMode(ERixeReflex::Off, LOCTEXT("ReflexOff", "OFF"));
		AddMode(ERixeReflex::On, LOCTEXT("ReflexOn", "ON"));
		AddMode(ERixeReflex::Boost, LOCTEXT("ReflexBoost", "ON + Boost"));
		Box->AddSlot().AutoHeight()[Modes];
		Box->AddSlot().AutoHeight()[SNew(STextBlock).AutoWrapText(true)
			.Text(LOCTEXT("ReflexHint", "Boost peut augmenter la consommation et la chauffe du GPU."))];
	}
	BuildMotion(Box);

	// 4. Footer.
	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Button(LOCTEXT("BenchBtn", "Tester mon PC (45 s)"), [this]() { ShowBenchmark(true); })
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			Button(LOCTEXT("Undo", "Annuler mes changements"), [this]() { Undo(); }, nullptr, [this]() { return CanUndo(); })
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right).VAlign(VAlign_Center)
		[
			SNew(STextBlock).ColorAndOpacity(Grey).Text(LOCTEXT("Promise", "Appliqué tout de suite. Sans effet sur le gameplay."))
		]
	];
}

TArray<FIntPoint> SRixeGraphicsPanel::DisplaySizes(EWindowMode::Type Window)
{
	TArray<FIntPoint> All;
	if (Window == EWindowMode::Fullscreen)
	{
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(All);
	}
	else if (Window == EWindowMode::Windowed)
	{
		UKismetSystemLibrary::GetConvenientWindowedResolutions(All);
	}
	// The menus need about this much room; a smaller list is kept only when the screen offers nothing else.
	TArray<FIntPoint> Usable = All.FilterByPredicate([](const FIntPoint& Size) { return Size.X >= 1024 && Size.Y >= 720; });
	TArray<FIntPoint>& Sizes = Usable.IsEmpty() ? All : Usable;
	Sizes.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	return Sizes;
}

FRixeDisplayMode SRixeGraphicsPanel::PickedDisplay() const
{
	return DisplayPick.Get(URixeGraphicsSubsystem::CurrentDisplay());
}

void SRixeGraphicsPanel::PickWindow(EWindowMode::Type Window)
{
	const FRixeDisplayMode Current = URixeGraphicsSubsystem::CurrentDisplay();
	if (Window == Current.Window)
	{
		DisplayPick.Reset();
		return;
	}
	FRixeDisplayMode Pick;
	Pick.Window = Window;
	const TArray<FIntPoint> Sizes = DisplaySizes(Window);
	const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	Pick.Size = Settings ? Settings->GetDesktopResolution() : Current.Size;
	if (!Sizes.IsEmpty() && !Sizes.Contains(Pick.Size))
	{
		Pick.Size = Sizes.Last();
	}
	DisplayPick = Pick;
}

void SRixeGraphicsPanel::StepSize(int32 Step)
{
	FRixeDisplayMode Pick = PickedDisplay();
	const TArray<FIntPoint> Sizes = DisplaySizes(Pick.Window);
	// The next one in that direction, also from a size that is not in the list (a window dragged by its border).
	auto Before = [](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; };
	const int32 Next = Step > 0
		? Sizes.IndexOfByPredicate([&](const FIntPoint& Size) { return Before(Pick.Size, Size); })
		: Sizes.FindLastByPredicate([&](const FIntPoint& Size) { return Before(Size, Pick.Size); });
	if (Sizes.IsValidIndex(Next))
	{
		Pick.Size = Sizes[Next];
		DisplayPick = Pick;
	}
}

int32 SRixeGraphicsPanel::InterfaceSize() const
{
	return Graphics.IsValid() ? Graphics->GetInterfaceSize() : FRixeGraphicsRules::NormalInterfaceSize;
}

void SRixeGraphicsPanel::SetInterfaceSize(int32 Percent)
{
	if (Graphics.IsValid())
	{
		Graphics->SetInterfaceSize(Percent);
	}
}

void SRixeGraphicsPanel::BuildInterfaceSize(const TSharedRef<SVerticalBox>& Box)
{
	using namespace RixeGfxUI;
	using FRules = FRixeGraphicsRules;
	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)[Heading(LOCTEXT("InterfaceTitle", "Taille des menus et du HUD"))];
	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Button(FText::FromString(TEXT("−")), [this]() { SetInterfaceSize(InterfaceSize() - FRules::InterfaceSizeStep); },
				nullptr, [this]() { return Graphics.IsValid() && InterfaceSize() > FRules::MinInterfaceSize; })
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
		[
			SNew(SBox).MinDesiredWidth(110.f).HAlign(HAlign_Center)
			[
				SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("%d %%"), InterfaceSize())); })
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Button(FText::FromString(TEXT("+")), [this]() { SetInterfaceSize(InterfaceSize() + FRules::InterfaceSizeStep); },
				nullptr, [this]() { return Graphics.IsValid() && InterfaceSize() < FRules::MaxInterfaceSize; })
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f, 0.f, 0.f)
		[
			Button(LOCTEXT("InterfaceNormal", "100 % (conseillé)"), [this]() { SetInterfaceSize(FRules::NormalInterfaceSize); },
				[this]() { return InterfaceSize() == FRules::NormalInterfaceSize; })
		]
	];
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
	[
		SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Grey)
		.Text(LOCTEXT("InterfaceLobby", "Le salon remplit toujours l’écran : ce réglage ne le change pas."))
	];
}

void SRixeGraphicsPanel::BuildFramePacing(const TSharedRef<SVerticalBox>& Box)
{
	using namespace RixeGfxUI;
	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)[Heading(LOCTEXT("FramePacingTitle", "Limite d'images par seconde"))];
	TSharedRef<SHorizontalBox> Limits = SNew(SHorizontalBox);
	for (int32 Limit : { 0, 30, 60, 90, 120, 144, 165, 240, 360 })
	{
		Limits->AddSlot().FillWidth(1.f).Padding(2.f, 0.f)
		[
			Button(Limit == 0 ? LOCTEXT("FramePacingUnlimited", "Illimitée") : FText::AsNumber(Limit),
				[this, Limit]() { if (URixeGraphicsSubsystem* G = Graphics.Get()) { G->SetFramePacing(Limit, G->IsVSyncEnabled()); } },
				[this, Limit]() { return Graphics.IsValid() && Graphics->GetFrameRateLimit() == Limit; },
				[this]() { return Graphics.IsValid(); })
		];
	}
	Box->AddSlot().AutoHeight()[Limits];
	Box->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 4.f)[Heading(LOCTEXT("MenuFPS", "Menu principal et pause • limite supplémentaire"))];
	TSharedRef<SHorizontalBox> MenuLimits = SNew(SHorizontalBox);
	for (int32 Limit : {0, 30, 60, 90, 120, 144})
	{
		MenuLimits->AddSlot().FillWidth(1.f).Padding(2.f, 0.f)
		[
			Button(Limit ? FText::AsNumber(Limit) : LOCTEXT("MatchGame", "Comme en jeu"),
				[this, Limit]() { if (auto* G = Graphics.Get()) { G->SetMenuFrameRateLimit(Limit); } },
				[this, Limit]() { return Graphics.IsValid() && Graphics->GetMenuFrameRateLimit() == Limit; })
		];
	}
	Box->AddSlot().AutoHeight()[MenuLimits];
	Box->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 4.f)[Heading(LOCTEXT("VSyncTitle", "Synchronisation verticale (VSync)"))];
	TSharedRef<SHorizontalBox> Sync = SNew(SHorizontalBox);
	for (bool bEnabled : { false, true })
	{
		Sync->AddSlot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
		[
			Button(bEnabled ? LOCTEXT("VSyncOn", "Activée") : LOCTEXT("VSyncOff", "Désactivée"),
				[this, bEnabled]() { if (URixeGraphicsSubsystem* G = Graphics.Get()) { G->SetFramePacing(G->GetFrameRateLimit(), bEnabled); } },
				[this, bEnabled]() { return Graphics.IsValid() && Graphics->IsVSyncEnabled() == bEnabled; },
				[this]() { return Graphics.IsValid(); })
		];
	}
	Box->AddSlot().AutoHeight()[Sync];
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
	[
		SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Grey)
		.Text_Lambda([this]()
		{
			const URixeGraphicsSubsystem* G = Graphics.Get();
			if (!G) { return FText::GetEmpty(); }
			const int32 Limit = G->GetActiveFrameRateLimit();
			return FText::Format(LOCTEXT("FramePacingActive", "Limite moteur : {0} • VSync : {1}. Le préréglage visuel reste inchangé. La VSync peut augmenter la latence."),
				Limit <= 0 ? LOCTEXT("FramePacingNoLimit", "illimitée") : FText::AsNumber(Limit),
				G->IsVSyncActive() ? LOCTEXT("VSyncActive", "active") : LOCTEXT("VSyncInactive", "inactive"));
		})
	];
}

bool SRixeGraphicsPanel::IsMotionReduced() const
{
	return Graphics.IsValid() && Graphics->IsMotionReduced();
}

void SRixeGraphicsPanel::SetMotionReduced(bool bReduced)
{
	if (Graphics.IsValid() && bReduced != IsMotionReduced())
	{
		Graphics->SetMotionReduced(bReduced);
	}
}

void SRixeGraphicsPanel::BuildMotion(const TSharedRef<SVerticalBox>& Box)
{
	using namespace RixeGfxUI;
	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)[Heading(LOCTEXT("MotionTitle", "Mouvement de l'arme et cadre des dégâts"))];
	Box->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
		[
			Button(LOCTEXT("MotionNormal", "Normal"), [this]() { SetMotionReduced(false); }, [this]() { return !IsMotionReduced(); })
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Button(LOCTEXT("MotionReduced", "Réduit"), [this]() { SetMotionReduced(true); }, [this]() { return IsMotionReduced(); })
		]
	];
}

bool SRixeGraphicsPanel::IsNewDisplay() const
{
	const FRixeDisplayMode Current = URixeGraphicsSubsystem::CurrentDisplay();
	const FRixeDisplayMode Pick = PickedDisplay();
	return Pick.Window != Current.Window || (Pick.Window != EWindowMode::WindowedFullscreen && Pick.Size != Current.Size);
}

void SRixeGraphicsPanel::BuildDisplay(const TSharedRef<SVerticalBox>& Box)
{
	using namespace RixeGfxUI;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	auto AddMode = [&](const FText& Name, EWindowMode::Type Window)
	{
		Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
		[
			Button(Name, [this, Window]() { PickWindow(Window); }, [this, Window]() { return PickedDisplay().Window == Window; })
		];
	};
	AddMode(LOCTEXT("ModeWindow", "Fenêtré"), EWindowMode::Windowed);
	AddMode(LOCTEXT("ModeBorderless", "Plein écran sans bordure"), EWindowMode::WindowedFullscreen);
	AddMode(LOCTEXT("ModeFull", "Plein écran"), EWindowMode::Fullscreen);

	auto HasSizes = [this]() { return PickedDisplay().Window != EWindowMode::WindowedFullscreen; };
	Row->AddSlot().AutoWidth().Padding(12.f, 0.f, 0.f, 0.f)
	[
		Button(FText::FromString(TEXT("−")), [this]() { StepSize(-1); }, nullptr, HasSizes)
	];
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
	[
		SNew(SBox).MinDesiredWidth(110.f).HAlign(HAlign_Center)
		[
			SNew(STextBlock).Text_Lambda([this]()
			{
				const FRixeDisplayMode Pick = PickedDisplay();
				return FText::FromString(FString::Printf(TEXT("%d × %d"), Pick.Size.X, Pick.Size.Y));
			})
		]
	];
	Row->AddSlot().AutoWidth()
	[
		Button(FText::FromString(TEXT("+")), [this]() { StepSize(1); }, nullptr, HasSizes)
	];
	Row->AddSlot().FillWidth(1.f).HAlign(HAlign_Right)
	[
		Button(LOCTEXT("TryDisplay", "Essayer"), [this]()
		{
			if (Graphics.IsValid() && !Graphics->TryDisplay(PickedDisplay()))
			{
				Status = NSLOCTEXT("RixeGraphicsPanel", "LabelDisplayUnchangedCouldNotBackUpPr183", "Affichage non changé : l'ancien réglage n'a pas pu être mis de côté.").ToString();
			}
		}, nullptr, [this]() { return IsNewDisplay(); })
	];

	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)[Heading(LOCTEXT("DisplayTitle", "Affichage"))];
	Box->AddSlot().AutoHeight()[Row];
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
	[
		Line(FText::Format(LOCTEXT("DisplayHelp", "Essai de {0} secondes : sans réponse, l'ancien affichage revient tout seul."),
			FText::AsNumber(FMath::RoundToInt32(FRixeDisplayChange::AnswerSeconds))), Grey)
	];
}

void SRixeGraphicsPanel::BuildDisplayQuestion()
{
	using namespace RixeGfxUI;
	Body->AddSlot().AutoHeight()[RixePresentation::Title(LOCTEXT("KeepTitle", "Garder cet affichage ?"))];
	Body->AddSlot().AutoHeight().Padding(0.f, 12.f)
	[
		SNew(STextBlock).AutoWrapText(true).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16)).ColorAndOpacity(Warning)
		.Text_Lambda([this]()
		{
			return FText::Format(LOCTEXT("KeepCountdown", "Retour à l'ancien affichage dans {0} s"),
				FText::AsNumber(Graphics.IsValid() ? Graphics->DisplaySecondsLeft() : 0));
		})
	];
	// The focus is on the safe answer: a key pressed in front of a black screen gives the old display back.
	TSharedRef<SButton> Back = Button(LOCTEXT("DisplayBack", "Revenir (Échap)"), [this]()
	{
		if (Graphics.IsValid())
		{
			Graphics->RevertDisplay();
		}
	});
	CloseButton = Back;
	Body->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[Back]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			Button(LOCTEXT("DisplayKeep", "Conserver"), [this]()
			{
				if (Graphics.IsValid())
				{
					Graphics->KeepDisplay();
				}
			})
		]
	];
	FSlateApplication::Get().SetKeyboardFocus(Back);
}

void SRixeGraphicsPanel::DisplayChanged()
{
	DisplayPick.Reset();
	Status.Reset();
	const bool bAsked = Graphics.IsValid() && Graphics->IsDisplayWaiting();
	Refresh();
	if (!bAsked && CloseButton.IsValid())
	{
		FSlateApplication::Get().SetKeyboardFocus(CloseButton);
	}
}

void SRixeGraphicsPanel::AddOptionRow(const TSharedRef<SVerticalBox>& Box, int32 Group)
{
	using namespace RixeGfxUI;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(200.f).ToolTipText(GroupHelp(Group))
			[
				SNew(STextBlock).Text(GroupName(Group)).ColorAndOpacity(FLinearColor::White)
			]
		];
	auto Add = [&Row](const TSharedRef<SWidget>& Widget)
	{
		Row->AddSlot().FillWidth(1.f).Padding(2.f, 0.f)[Widget];
	};

	if (Group == FRixeGraphicsRules::NumGroups)
	{
		for (const int32 Percent : Resolutions)
		{
			Add(Button(FText::Format(LOCTEXT("Percent", "{0} %"), FText::AsNumber(Percent)), [this, Group, Percent]() { SetValue(Group, Percent); },
				[this, Percent]() { return URixeGraphicsSubsystem::CurrentUpscaler() == ERixeUpscaler::Unreal && FMath::IsNearlyEqual(Shown.ResolutionScale, static_cast<float>(Percent), 0.5f); },
				[]() { return URixeGraphicsSubsystem::CurrentUpscaler() == ERixeUpscaler::Unreal; }));
		}
	}
	else if (Group >= FRixeGraphicsRules::ReconstructionIndex && Group < FRixeGraphicsRules::OptionCount)
	{
		TArray<FText> Labels;
		switch (Group)
		{
		case FRixeGraphicsRules::ReconstructionIndex: Labels = {LOCTEXT("Reconstruction0", "Auto"), LOCTEXT("Reconstruction1", "TAA"), LOCTEXT("Reconstruction2", "TSR")}; break;
		case FRixeGraphicsRules::AnisotropyIndex: Labels = {LOCTEXT("Anisotropy0", "Auto"), LOCTEXT("Anisotropy1", "2×"), LOCTEXT("Anisotropy2", "4×"), LOCTEXT("Anisotropy3", "8×"), LOCTEXT("Anisotropy4", "16×")}; break;
		case FRixeGraphicsRules::BloomIndex: Labels = {LOCTEXT("Bloom0", "Auto"), LOCTEXT("Bloom1", "Sans"), LOCTEXT("Bloom2", "Léger"), LOCTEXT("Bloom3", "Normal")}; break;
		case FRixeGraphicsRules::VignetteIndex: Labels = {LOCTEXT("Vignette0", "Auto"), LOCTEXT("Vignette1", "Sans"), LOCTEXT("Vignette2", "Léger"), LOCTEXT("Vignette3", "Normal")}; break;
		case FRixeGraphicsRules::OcclusionIndex: Labels = {LOCTEXT("Occlusion0", "Auto"), LOCTEXT("Occlusion1", "Sans")}; break;
		case FRixeGraphicsRules::GrainIndex: Labels = {LOCTEXT("Grain0", "Sans"), LOCTEXT("Grain1", "Léger"), LOCTEXT("Grain2", "Modéré")}; break;
		case FRixeGraphicsRules::FringeIndex: Labels = {LOCTEXT("Fringe0", "Sans"), LOCTEXT("Fringe1", "Légère"), LOCTEXT("Fringe2", "Modérée")}; break;
		case FRixeGraphicsRules::BlurIndex: Labels = {LOCTEXT("Blur0", "Sans"), LOCTEXT("Blur1", "Léger"), LOCTEXT("Blur2", "Modéré")}; break;
		}
		check(Labels.Num() == FRixeGraphicsRules::MaxImageChoice(Group) + 1);
		for (int32 I = 0; I < Labels.Num(); ++I)
		{
			Add(Button(Labels[I], [this, Group, I]() { SetValue(Group, I); },
				[this, Group, I]() { return FRixeGraphicsRules::ImageChoice(Shown, Group) == I; },
				[this, Group, I]() { return Group != FRixeGraphicsRules::FringeIndex || !I || Shown.PostProcess >= 2; }));
		}
	}
	else if (Group == FRixeGraphicsRules::RayTracingIndex)
	{
		const bool bSupported = !Graphics.IsValid() || Graphics->GetActive().Caps.bHardwareRayTracing;
		Add(Button(LOCTEXT("Off", "Désactivé"), [this, Group]() { SetValue(Group, 0); }, [this]() { return !Shown.bHardwareRayTracing; }));
		Add(Button(bSupported ? LOCTEXT("On", "Activé") : LOCTEXT("NoRT", "Non pris en charge"), [this, Group]() { SetValue(Group, 1); },
			[this]() { return Shown.bHardwareRayTracing; }, [bSupported]() { return bSupported; }));
		Row->AddSlot().FillWidth(3.f).Padding(2.f, 0.f)[SNew(SBox)];
	}
	else
	{
		// The tactical floors are the lowest choice offered (Resolve would raise them anyway).
		const int32 Floor = Group == 0 ? FRixeGraphicsRules::MinViewDistance : Group == 7 ? FRixeGraphicsRules::MinEffects : 0;
		const FText ShadowLevels[] = { LOCTEXT("ShadowOff", "Désactivées"), LOCTEXT("ShadowLow", "Basses"),
			LOCTEXT("ShadowMedium", "Moyennes"), LOCTEXT("ShadowHigh", "Élevées"), LOCTEXT("ShadowCine", "Cinématiques") };
		const int32 Max = MaxLevel();
		for (int32 Level = 0; Level <= 4; ++Level)
		{
			const bool bOffered = Level >= Floor && Level <= FMath::Max(Floor, Max);
			Add(Button(Group == 2 ? ShadowLevels[Level] : LevelName(Level), [this, Group, Level]() { SetValue(Group, Level); },
				[this, Group, Level]() { return FRixeGraphicsRules::GroupLevel(Shown, Group) == Level; }, [bOffered]() { return bOffered; }));
		}
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 2.f)[Row];
}

void SRixeGraphicsPanel::BuildSaved(const TSharedRef<SVerticalBox>& Box)
{
	using namespace RixeGfxUI;
	Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 2.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[NameBox.ToSharedRef()]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			Button(LOCTEXT("Save", "Enregistrer les réglages actuels"), [this]() { SaveCurrent(NameBox->GetText().ToString()); })
		]
	];
	const URixeGraphicsSubsystem* G = Graphics.Get();
	const TArray<FRixeGraphicsCustomConfig> Configs = G ? G->GetCustomConfigs() : TArray<FRixeGraphicsCustomConfig>();
	if (Configs.Num() == 0)
	{
		Box->AddSlot().AutoHeight()[Line(LOCTEXT("NoConfig", "Aucune configuration : tapez un nom puis « Enregistrer » (20 au maximum)."), Grey)];
		return;
	}
	for (const FRixeGraphicsCustomConfig& C : Configs)
	{
		const FString Name = C.Name;
		Box->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				Button(FText::FromString(Name), [this, Name]() { LoadConfig(Name); }, [this, Name]() { return CustomName == Name; })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
			[
				SNew(SBox).ToolTipText(LOCTEXT("RenameHelp", "Tapez le nouveau nom dans le champ, puis cliquez ici."))
				[
					Button(LOCTEXT("Rename", "Renommer"), [this, Name]() { RenameConfig(Name, NameBox->GetText().ToString()); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f, 0.f, 0.f)
			[
				Button(LOCTEXT("Delete", "Supprimer"), [this, Name]() { DeleteConfig(Name); })
			]
		];
	}
}

void SRixeGraphicsPanel::ShowAllOptions(bool bShow)
{
	bShowAll = bShow;
	Status.Empty();
	Refresh();
}

void SRixeGraphicsPanel::ShowSaved(bool bShow)
{
	bShowSaved = bShow;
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
	Box->AddSlot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f).HAlign(HAlign_Left)
	[
		Button(LOCTEXT("BenchBack", "‹ Retour aux réglages"), [this]() { ShowBenchmark(false); })
	];
	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)[Heading(LOCTEXT("BenchTitle", "TESTER MON PC"))];
	Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
	[
		Line(LOCTEXT("BenchHelp", "Essaie les six préréglages sur la vue actuelle (environ 45 s), puis en conseille un. Votre réglage est rétabli à la fin. Ne touchez à rien pendant le test ; le stand de tir est idéal."), Grey)
	];

	if (G->IsBenchmarkRunning())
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
				return FText::Format(LOCTEXT("BenchRunning", "Mesure : {0} ({1}/6), {2} %"),
					RixePresetText(P), FText::AsNumber(static_cast<int32>(P) + 1), FText::AsNumber(FMath::RoundToInt(Done * 100.f)));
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
		Button(Last.IsValid() ? LOCTEXT("BenchAgain", "Relancer le test") : LOCTEXT("BenchStart", "Lancer le test"), [this]() { StartBenchmark(); })
	];
	if (!Last.IsValid())
	{
		return;
	}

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
	Box->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)[SNew(SBox)];
	Row(LOCTEXT("ColPreset", "Préréglage"), LOCTEXT("ColAvg", "Images/s"), LOCTEXT("ColLow", "1 % bas"), LOCTEXT("ColWorst", "Pire image"),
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
		Row(RixePresetText(R.Preset), FText::AsNumber(FMath::RoundToInt(R.AvgFps)), FText::AsNumber(FMath::RoundToInt(R.Low1Fps)),
			FText::Format(LOCTEXT("MsFmt", "{0} ms"), FText::AsNumber(R.WorstFrameMs, &OneDecimal)), PrevText, R.Preset == Rec ? Cyan : FLinearColor::White);
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
	[
		Line(FText::Format(LOCTEXT("BenchMeta", "Test du {0}, carte {1}, {2} × {3}, {4} s par préréglage, images réellement calculées. Vue fixe : pas une garantie en partie."),
			FText::FromString(Last.When.ToString(TEXT("%d/%m/%Y %H:%M"))), FText::FromString(Last.Scene), FText::FromString(FString::FromInt(Last.ResX)), FText::FromString(FString::FromInt(Last.ResY)),
			FText::AsNumber(FMath::RoundToInt(Last.SecondsPerPreset))), Grey)
	];

	Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)[Heading(LOCTEXT("BenchAdvice", "CONSEIL"))];
	TSharedRef<SHorizontalBox> Targets = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)[SNew(STextBlock).Text(LOCTEXT("Target", "Images par seconde voulues :")).ColorAndOpacity(Grey)];
	for (const float T : { 60.f, 90.f, 120.f, 144.f, 240.f })
	{
		Targets->AddSlot().AutoWidth().Padding(2.f, 0.f)
		[
			Button(FText::AsNumber(FMath::RoundToInt(T)), [this, T]() { SetBenchmarkTarget(T); }, [this, T]() { return FMath::IsNearlyEqual(T, BenchTarget); })
		];
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 2.f)[Targets];
	const FRixeBenchmarkResult* RecResult = Last.Find(Rec);
	const bool bMet = RecResult && RecResult->AvgFps >= BenchTarget && RecResult->Low1Fps >= BenchTarget * FRixeGraphicsRules::RecommendLowRatio;
	Box->AddSlot().AutoHeight().Padding(0.f, 6.f)
	[
		Line(bMet
			? FText::Format(LOCTEXT("RecYes", "Conseillé pour {0} images/s : {1}."),
				FText::AsNumber(FMath::RoundToInt(BenchTarget)), RixePresetText(Rec))
			: FText::Format(LOCTEXT("RecNo", "Aucun préréglage n'atteint {0} images/s ici : {1} est le plus fluide."),
				FText::AsNumber(FMath::RoundToInt(BenchTarget)), RixePresetText(Rec)),
			bMet ? Cyan : Warning)
	];
	const bool bAlready = Preset == Rec;
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f).HAlign(HAlign_Left)
	[
		Button(bAlready ? FText::Format(LOCTEXT("RecActive", "{0} est déjà actif"), RixePresetText(Rec))
			: FText::Format(LOCTEXT("RecApply", "Appliquer {0}"), RixePresetText(Rec)),
			[this, Rec]() { ChoosePreset(Rec); }, nullptr, [bAlready]() { return !bAlready; })
	];
}

void SRixeGraphicsPanel::ChoosePreset(ERixeGraphicsPreset InPreset)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		if (InPreset == ERixeGraphicsPreset::Custom)
		{
			G->ApplyCustomValues(Choice);
		}
		else
		{
			G->ApplyPreset(InPreset);
		}
	}
	else
	{
		Preset = InPreset;
		if (InPreset != ERixeGraphicsPreset::Custom)
		{
			Choice = FRixeGraphicsRules::PresetValues(InPreset);
		}
	}
	Status.Empty();
	Sync();
	if (bShowBenchmark)
	{
		Refresh();	// the "apply the advice" button names the active preset
	}
}

void SRixeGraphicsPanel::SetValue(int32 Group, int32 Value)
{
	FRixeGraphicsValues New = Choice;
	if (Group >= FRixeGraphicsRules::ReconstructionIndex && Group < FRixeGraphicsRules::OptionCount)
	{
		FRixeGraphicsRules::ImageChoice(New, Group) = FMath::Clamp(Value, 0, FRixeGraphicsRules::MaxImageChoice(Group));
	}
	else if (Group == FRixeGraphicsRules::RayTracingIndex)
	{
		New.bHardwareRayTracing = Value > 0;
	}
	else if (Group == FRixeGraphicsRules::NumGroups)
	{
		New.ResolutionScale = FMath::Clamp(static_cast<float>(Value), FRixeGraphicsRules::MinResolutionScale, FRixeGraphicsRules::MaxResolutionScale);
	}
	else if (Group >= 0 && Group < FRixeGraphicsRules::NumGroups)
	{
		const int32 Floor = Group == 0 ? FRixeGraphicsRules::MinViewDistance : Group == 7 ? FRixeGraphicsRules::MinEffects : 0;
		FRixeGraphicsRules::GroupLevel(New, Group) = FMath::Clamp(Value, Floor, FMath::Max(Floor, MaxLevel()));
	}
	if (New == Choice)
	{
		return;
	}
	// Values that are exactly a preset's are that preset again.
	for (int32 I = 0; I < static_cast<int32>(ERixeGraphicsPreset::Custom); ++I)
	{
		const ERixeGraphicsPreset P = static_cast<ERixeGraphicsPreset>(I);
		if (New == FRixeGraphicsRules::PresetValues(P))
		{
			ChoosePreset(P);
			return;
		}
	}
	Choice = New;
	ChoosePreset(ERixeGraphicsPreset::Custom);
}

bool SRixeGraphicsPanel::CanUndo() const
{
	return Preset != OpenedPreset || CustomName != OpenedName || Choice != OpenedChoice || InterfaceSize() != OpenedInterfaceSize
		|| IsMotionReduced() != bOpenedMotionReduced
		|| (Graphics.IsValid() && (Graphics->GetMenuFrameRateLimit() != OpenedMenuLimit || Graphics->GetFrameRateLimit() != OpenedFrameRateLimit || Graphics->IsVSyncEnabled() != bOpenedVSync))
		|| URixeGraphicsSubsystem::FrameGenerationEnabled() != bOpenedFrameGeneration
		|| URixeGraphicsSubsystem::CurrentUpscaler() != OpenedUpscaler
		|| URixeGraphicsSubsystem::CurrentReflex() != OpenedReflex;
}

void SRixeGraphicsPanel::Undo()
{
	SetInterfaceSize(OpenedInterfaceSize);
	SetMotionReduced(bOpenedMotionReduced);
	if (Graphics.IsValid() && URixeGraphicsSubsystem::FrameGenerationEnabled() != bOpenedFrameGeneration)
	{
		Graphics->SetFrameGeneration(bOpenedFrameGeneration);
	}
	if (Graphics.IsValid() && URixeGraphicsSubsystem::CurrentUpscaler() != OpenedUpscaler)
	{
		Graphics->SetUpscaler(OpenedUpscaler);
	}
	if (Graphics.IsValid() && URixeGraphicsSubsystem::CurrentReflex() != OpenedReflex)
	{
		Graphics->SetReflex(OpenedReflex);
	}
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		if (G->GetMenuFrameRateLimit() != OpenedMenuLimit) { G->SetMenuFrameRateLimit(OpenedMenuLimit); }
		if (G->GetFrameRateLimit() != OpenedFrameRateLimit || G->IsVSyncEnabled() != bOpenedVSync)
		{
			G->SetFramePacing(OpenedFrameRateLimit, bOpenedVSync);
		}
		if (OpenedPreset != ERixeGraphicsPreset::Custom)
		{
			G->ApplyPreset(OpenedPreset);
		}
		else
		{
			// The named configuration may have been renamed, overwritten or deleted since: then its values.
			const bool bSame = G->GetCustomConfigs().ContainsByPredicate([this](const FRixeGraphicsCustomConfig& C)
			{
				return C.Name == OpenedName && C.Values == OpenedChoice;
			});
			FRixeGraphicsActive Active;
			if (!bSame || !G->ApplyCustomConfig(OpenedName, Active))
			{
				G->ApplyCustomValues(OpenedChoice);
			}
		}
	}
	else
	{
		Preset = OpenedPreset;
		CustomName = OpenedName;
		Choice = OpenedChoice;
	}
	Status.Empty();
	Sync();
}

void SRixeGraphicsPanel::SaveCurrent(const FString& Name)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		FString Error;
		if (G->SaveCustomConfig(Name, Choice, Error))
		{
			FRixeGraphicsActive A;
			G->ApplyCustomConfig(Name, A);
			Status = FString::Format(*NSLOCTEXT("RixeGraphicsPanel", "LabelSaved0184", "Configuration « {0} » enregistrée.").ToString(), {A.CustomName});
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
		Status = G->ApplyCustomConfig(Name, A) ? FString() : NSLOCTEXT("RixeGraphicsPanel", "LabelConfigurationNotFound185", "Configuration introuvable.").ToString();
	}
	Sync();
}

void SRixeGraphicsPanel::RenameConfig(const FString& OldName, const FString& NewName)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		FString Error;
		Status = G->RenameCustomConfig(OldName, NewName, Error) ? FString::Format(*NSLOCTEXT("RixeGraphicsPanel", "LabelRenamed0To1186", "« {0} » renommée en « {1} ».").ToString(), {OldName, NewName.TrimStartAndEnd()}) : Error;
	}
	Refresh();
}

void SRixeGraphicsPanel::DeleteConfig(const FString& Name)
{
	if (URixeGraphicsSubsystem* G = Graphics.Get())
	{
		Status = G->DeleteCustomConfig(Name) ? FString::Format(*NSLOCTEXT("RixeGraphicsPanel", "LabelDeleted0187", "« {0} » supprimée.").ToString(), {Name})
			: FString(G->IsSaveFailed() ? NSLOCTEXT("RixeGraphicsPanel", "LabelCannotDeleteConfigurationWriteFa188", "Configuration non supprimée (écriture impossible).").ToString() : NSLOCTEXT("RixeGraphicsPanel", "LabelConfigurationNotFound185", "Configuration introuvable.").ToString());
	}
	Refresh();
}

TSharedPtr<SWidget> SRixeGraphicsPanel::GetInitialFocus() const
{
	return CloseButton;
}

FReply SRixeGraphicsPanel::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		if (Graphics.IsValid() && Graphics->IsDisplayWaiting())
		{
			Graphics->RevertDisplay();
			return FReply::Handled();
		}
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

void URixeGraphicsSubsystem::RefreshPanel()
{
	if (Panel)
	{
		Panel->DisplayChanged();
	}
}

void URixeGraphicsSubsystem::CloseGraphicsPanel()
{
	RevertDisplay();	// closing the screen is not a yes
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
		const FText Name = State.CustomName.IsEmpty() ? RixePresetText(State.Preset)
			: FText::Format(LOCTEXT("NamedPreset", "{0} : {1}"), RixePresetText(ERixeGraphicsPreset::Custom), FText::AsCultureInvariant(State.CustomName));
		Label->SetText(FText::Format(LOCTEXT("MenuButton", "{0}  ›  modifier"), Name));
	}
}

void URixeGraphicsSubsystem::QuickFps60() { SetFramePacing(60, IsVSyncEnabled()); }
void URixeGraphicsSubsystem::QuickFps120() { SetFramePacing(120, IsVSyncEnabled()); }
void URixeGraphicsSubsystem::QuickFps144() { SetFramePacing(144, IsVSyncEnabled()); }
void URixeGraphicsSubsystem::QuickFpsUnlimited() { SetFramePacing(0, IsVSyncEnabled()); }
void URixeGraphicsSubsystem::QuickVSyncOn() { SetFramePacing(GetFrameRateLimit(), true); }
void URixeGraphicsSubsystem::QuickVSyncOff() { SetFramePacing(GetFrameRateLimit(), false); }

void URixeGraphicsSubsystem::BindQuickFramePacing(UUserWidget& Menu)
{
	// The legacy Blueprint handlers called ApplySettings directly, bypassing the saved graphics state
	// and the menu cap. Keep the six existing controls, but route their clicks to the same API as Slate.
	UWidgetTree& Tree = *Menu.WidgetTree;
	UButton* Fps60 = Cast<UButton>(Tree.FindWidget(TEXT("BtnFps60")));
	UButton* Fps120 = Cast<UButton>(Tree.FindWidget(TEXT("BtnFps120")));
	UButton* Fps144 = Cast<UButton>(Tree.FindWidget(TEXT("BtnFps144")));
	UButton* Fps0 = Cast<UButton>(Tree.FindWidget(TEXT("BtnFps0")));
	UButton* VsOn = Cast<UButton>(Tree.FindWidget(TEXT("BtnVsOn")));
	UButton* VsOff = Cast<UButton>(Tree.FindWidget(TEXT("BtnVsOff")));
	if (!Fps60 || !Fps120 || !Fps144 || !Fps0 || !VsOn || !VsOff)
	{
		// If the known layout ever changes, do not leave a partially hooked legacy bypass.
		for (const TCHAR* Name : { TEXT("RowFps"), TEXT("RowVsync") })
		{
			if (UWidget* Row = Tree.FindWidget(Name)) { Row->SetVisibility(ESlateVisibility::Collapsed); }
		}
		return;
	}
	for (UButton* Button : { Fps60, Fps120, Fps144, Fps0, VsOn, VsOff }) { Button->OnClicked.Clear(); }
	Fps60->OnClicked.AddDynamic(this, &URixeGraphicsSubsystem::QuickFps60);
	Fps120->OnClicked.AddDynamic(this, &URixeGraphicsSubsystem::QuickFps120);
	Fps144->OnClicked.AddDynamic(this, &URixeGraphicsSubsystem::QuickFps144);
	Fps0->OnClicked.AddDynamic(this, &URixeGraphicsSubsystem::QuickFpsUnlimited);
	VsOn->OnClicked.AddDynamic(this, &URixeGraphicsSubsystem::QuickVSyncOn);
	VsOff->OnClicked.AddDynamic(this, &URixeGraphicsSubsystem::QuickVSyncOff);
}

void URixeGraphicsSubsystem::RefreshQuickFramePacing()
{
	// Refresh the real, displayed Blueprint only (not the standalone widget test fixture).
	// Its existing RefreshOptions routine draws the selected controls from GameUserSettings.
	if (UUserWidget* Menu = FrameLimitedMenu.Get())
	{
		if (UFunction* Refresh = Menu->FindFunction(TEXT("RefreshOptions")); Refresh && Refresh->NumParms == 0)
		{
			Menu->ProcessEvent(Refresh, nullptr);
		}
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
	BindQuickFramePacing(*Menu);

	// The prototype 4-level row is replaced (DECISIONS_SETTINGS_LICENSE section 3): hidden, the new row takes its place.
	OldRow->SetVisibility(ESlateVisibility::Collapsed);
	// So does the method row: the anti-aliasing level sets the method (SyncAntiAliasingMethod), a choice here did not hold.
	if (UWidget* OldMethodRow = Tree.FindWidget(TEXT("RowAA")))
	{
		OldMethodRow->SetVisibility(ESlateVisibility::Collapsed);
	}
	// And the window mode row, which saved a new mode without asking (spec 30.8): the graphics screen has it.
	if (UWidget* OldWindowRow = Tree.FindWidget(TEXT("RowWindow")))
	{
		OldWindowRow->SetVisibility(ESlateVisibility::Collapsed);
	}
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
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	// Test only: shows WBP_RixeMenu on its graphics page (as the pause menu would) and logs the preset row, or opens
	// the graphics screen directly.
	FAutoConsoleCommandWithWorldAndArgs GfxMenuTestCmd(
		TEXT("rixe.gfx.MenuTest"),
		TEXT("rixe.gfx.MenuTest [panel [all] [saved] | click [check]] : test only, shows the menu on its graphics page (or the graphics screen)"),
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
				// The screen opens on a later frame: unfold the sections once it exists.
				const bool bAll = Args.Contains(TEXT("all"));
				const bool bSaved = Args.Contains(TEXT("saved"));
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(G, [G, bAll, bSaved](float)
				{
					if (const TSharedPtr<SRixeGraphicsPanel> Screen = G->GetPanel())
					{
						Screen->ShowAllOptions(bAll);
						Screen->ShowSaved(bSaved);
					}
					return false;
				}), 1.f);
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
			if (Args.Contains(TEXT("click")))
			{
				if (UButton* Button = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnGraphics"))))
				{
					Button->OnClicked.Broadcast();
					const bool bCheck = Args.Contains(TEXT("check"));
					FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(G, [G, bCheck, Menu = TWeakObjectPtr<UUserWidget>(Menu)](float)
					{
						const auto Screen = G->GetPanel();
						if (!Screen) { UE_LOG(LogTemp, Error, TEXT("RIXE graphics button failed")); return false; }
						Screen->ShowAllOptions(true);
						if (bCheck && FParse::Param(FCommandLine::Get(), TEXT("RixeGraphicsSmoke"))
							&& G->GetCustomConfigs().IsEmpty())
						{
							// Development smoke test. Use an isolated profile, as for the preset sweep.
							Screen->ChoosePreset(ERixeGraphicsPreset::Ultra);
							Screen->SetValue(2, 0);
							Screen->SetValue(FRixeGraphicsRules::ReconstructionIndex, 1);
							Screen->SetValue(FRixeGraphicsRules::AnisotropyIndex, 1);
							Screen->SetValue(FRixeGraphicsRules::BloomIndex, 1);
							Screen->SetValue(FRixeGraphicsRules::OcclusionIndex, 1);
							Screen->SetValue(FRixeGraphicsRules::BlurIndex, 1);
							Screen->SaveCurrent(TEXT("GraphicsSmoke"));
							Screen->ChoosePreset(ERixeGraphicsPreset::Ultra);
							Screen->LoadConfig(TEXT("GraphicsSmoke"));
							G->SetMenuFrameRateLimit(30);
							UE_LOG(LogTemp, Display, TEXT("RIXE menu active limit=%d"), G->GetActiveFrameRateLimit());
							FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(G,
								[G, WeakMenu = Menu](float)
								{
									G->CloseGraphicsPanel();
									if (WeakMenu.IsValid()) { WeakMenu->RemoveFromParent(); }
									UE_LOG(LogTemp, Display, TEXT("RIXE menu return limit=%d"), G->GetActiveFrameRateLimit());
									return false;
								}), 6.f);
						}
						return false;
					}), 1.f);
				}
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
