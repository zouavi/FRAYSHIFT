// RIXE "Couleurs d'équipe" screen, see RixeTeamColourPanel.h.
#include "RixeTeamColourPanel.h"

#include "RixeTeamColours.h"

#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeTeamColourPanel"

namespace
{
	TSharedRef<STextBlock> RixeColourText(TAttribute<FText> Text, int32 Size = 14, TAttribute<FSlateColor> Colour = FSlateColor(FLinearColor::White))
	{
		return SNew(STextBlock).Text(Text).ColorAndOpacity(Colour).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	}

	TSharedRef<SButton> RixeColourButton(TAttribute<FText> Text, TFunction<void()> Action)
	{
		return SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center).Text(Text)
			.OnClicked_Lambda([Action = MoveTemp(Action)]() { Action(); return FReply::Handled(); });
	}

	TSharedRef<SWidget> RixeColourBlock(float Width, float Height, TFunction<FLinearColor()> Colour)
	{
		return SNew(SBox).WidthOverride(Width).HeightOverride(Height)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([Colour = MoveTemp(Colour)]() { return FSlateColor(Colour()); })
		];
	}

	/** A player as seen in game: health bar, then head and body in the team colour, with the side written under it. */
	TSharedRef<SWidget> RixeColourFigure(const FText& Side, TFunction<FLinearColor()> Colour, TFunction<FLinearColor()> Bar)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ RixeColourBlock(54.f, 6.f, MoveTemp(Bar)) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 2.f)[ RixeColourBlock(20.f, 20.f, Colour) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ RixeColourBlock(34.f, 58.f, Colour) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 0.f)
			[
				RixeColourText(Side, 11, FSlateColor(FLinearColor::White))
			];
	}
}

void SRixeTeamColourPanel::Construct(const FArguments& InArgs)
{
	Colours = InArgs._Colours;
	if (!Colours.IsValid())
	{
		return;
	}
	const TWeakObjectPtr<URixeTeamColoursSubsystem> C = Colours;
	// The preferences object can be replaced (reset, restore): always read the current one.
	auto Prefs = [C]() -> URixeColourPrefs* { return C.IsValid() ? C->GetPrefs() : GetMutableDefault<URixeColourPrefs>(); };
	auto Save = [C]() { if (C.IsValid()) { C->SavePrefs(); } };
	auto Ally = [Prefs]() { return RixeColours::PairOf(*Prefs()).Ally; };
	auto Enemy = [Prefs]() { return RixeColours::PairOf(*Prefs()).Enemy; };
	// The official choice keeps red and blue on the players, with green and red health bars.
	auto Bars = [Prefs]()
	{
		return Prefs()->GetPreset() == ERixeColourPreset::Official ? RixeColours::MarkerPair() : RixeColours::PairOf(*Prefs());
	};
	auto AllyBar = [Bars]() { return Bars().Ally; };
	auto EnemyBar = [Bars]() { return Bars().Enemy; };

	TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
	auto Line = [&Page](const TSharedRef<SWidget>& Widget) { Page->AddSlot().AutoHeight().Padding(0.f, 4.f)[ Widget ]; };

	Line(RixePresentation::Title(LOCTEXT("Title", "Couleurs d'équipe")));
	Line(RixeColourText(LOCTEXT("Scope", "Visibles sur ce PC seulement."), 11));

	const FText Names[] = { LOCTEXT("Official", "Officielles (rouge / bleu)"), LOCTEXT("Deutan", "Deutéranopie"), LOCTEXT("Protan", "Protanopie"),
		LOCTEXT("Tritan", "Tritanopie"), LOCTEXT("Custom", "Personnalisées") };
	for (uint8 i = 0; i < static_cast<uint8>(ERixeColourPreset::Count); ++i)
	{
		const FText Name = Names[i];
		Line(SNew(SBox).WidthOverride(320.f)
		[
			RixeColourButton(TAttribute<FText>::CreateLambda([Prefs, Name, i]()
				{ return Prefs()->Preset == i ? FText::Format(LOCTEXT("Chosen", "> {0} <"), Name) : Name; }),
				[Prefs, Save, i]() { Prefs()->Preset = i; Save(); })
		]);
	}

	auto Hue = [&Line, Prefs, Save](const FText& Label, float URixeColourPrefs::* Value)
	{
		Line(SNew(SHorizontalBox)
			.IsEnabled_Lambda([Prefs]() { return Prefs()->GetPreset() == ERixeColourPreset::Custom; })
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(140.f)[ RixeColourText(Label) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(260.f)
				[
					SNew(SSlider).SliderBarColor(RixePresentation::Edge).SliderHandleColor(RixePresentation::Signal)
					.StepSize(1.f / 72.f)	// keyboard and controller: 5 degrees
					.Value_Lambda([Prefs, Value]() { return Prefs()->*Value / 359.f; })
					.OnValueChanged_Lambda([Prefs, Value](float V) { Prefs()->*Value = V * 359.f; })
					.OnMouseCaptureEnd_Lambda([Save]() { Save(); })
					.OnControllerCaptureEnd_Lambda([Save]() { Save(); })
				]
			]);
	};
	Hue(LOCTEXT("AllyHue", "Teinte alliée"), &URixeColourPrefs::AllyHue);
	Hue(LOCTEXT("EnemyHue", "Teinte ennemie"), &URixeColourPrefs::EnemyHue);

	// In-situation preview: both sides over a dark, a middle and a light background.
	TSharedRef<SHorizontalBox> Preview = SNew(SHorizontalBox);
	for (const float Grey : { 0.02f, 0.18f, 0.5f })
	{
		Preview->AddSlot().AutoWidth()
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(Grey, Grey, Grey))
			.Padding(16.f, 12.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(6.f, 0.f)[ RixeColourFigure(LOCTEXT("AllySide", "ALLIÉ"), Ally, AllyBar) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(6.f, 0.f)[ RixeColourFigure(LOCTEXT("EnemySide", "ENNEMI"), Enemy, EnemyBar) ]
			]
		];
	}
	Line(Preview);

	Line(RixeColourText(TAttribute<FText>::CreateLambda([Prefs]()
		{
			const URixeColourPrefs* P = Prefs();
			if (P->GetPreset() != ERixeColourPreset::Custom)
			{
				return FText::GetEmpty();
			}
			switch (RixeColours::Check(RixeColours::PairOf(*P)))
			{
			case RixeColours::EVerdict::Refused: return LOCTEXT("Refused", "Refusé : contraste insuffisant. Les couleurs officielles restent en jeu.");
			case RixeColours::EVerdict::Warning: return LOCTEXT("Warning", "Attention : peu lisible avec certains daltonismes.");
			default: return LOCTEXT("Ok", "Contraste suffisant.");
			}
		}), 14, FSlateColor(FLinearColor(1.f, 0.85f, 0.4f))));

	Line(RixeColourText(TAttribute<FText>::CreateLambda([C]()
		{
			return C.IsValid() && C->IsSaveFailed() ? LOCTEXT("NotSaved", "Réglages non enregistrés (écriture impossible).") : FText::GetEmpty();
		})));

	Line(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ RixeColourButton(LOCTEXT("Reset", "Réinitialiser"), [C]() { if (C.IsValid()) { C->ResetPrefs(); } }) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ RixeColourButton(LOCTEXT("Back", "Retour"), [C]() { if (C.IsValid()) { C->ClosePanel(); } }) ]);

	ChildSlot
	[
		SNew(SBorder).BorderImage(RixePresentation::Panel())
		.HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(32.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[ Page ]
		]
	];
}

FReply SRixeTeamColourPanel::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		if (Colours.IsValid())
		{
			Colours->ClosePanel();
		}
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE
