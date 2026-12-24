// Settings of the radar and of the pings.
#include "RixeRadarPanel.h"
#include "RixePresentation.h"
#include "RixeRadar.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeRadar"

namespace
{
	using FRadarRef = TWeakObjectPtr<URixeRadarSubsystem>;

	TSharedRef<SWidget> RadarText(TAttribute<FText> Text, int32 Size = 14)
	{
		return SNew(STextBlock).Text(MoveTemp(Text)).ColorAndOpacity(FLinearColor::White)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	}

	TSharedRef<SWidget> RadarButton(TAttribute<FText> Text, TFunction<void()> Action)
	{
		return SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.OnClicked_Lambda([Action = MoveTemp(Action)]() { Action(); return FReply::Handled(); })
			[RadarText(MoveTemp(Text))];
	}

	TSharedRef<SWidget> RadarCheck(FRadarRef Radar, FText Text, bool URixeRadarPrefs::* Value)
	{
		return SNew(SCheckBox)
			.IsChecked_Lambda([Radar, Value]() { return Radar.IsValid() && Radar->GetPrefs()->*Value ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Radar, Value](ECheckBoxState State)
			{
				if (Radar.IsValid())
				{
					Radar->GetPrefs()->*Value = State == ECheckBoxState::Checked;
					Radar->SavePrefs();
				}
			})
			[SNew(SBox).Padding(FMargin(8.f, 0.f, 0.f, 0.f))[RadarText(MoveTemp(Text))]];
	}

	TSharedRef<SWidget> RadarSlider(FRadarRef Radar, FText Text, float URixeRadarPrefs::* Value, float Min, float Max)
	{
		const auto Save = [Radar]() { if (Radar.IsValid()) Radar->SavePrefs(); };
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(190.f)[RadarText(MoveTemp(Text))]]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(180.f)
				[
					SNew(SSlider).SliderBarColor(RixePresentation::Edge).SliderHandleColor(RixePresentation::Signal)
					.Value_Lambda([Radar, Value, Min, Max]() { return Radar.IsValid() ? (Radar->GetPrefs()->*Value - Min) / (Max - Min) : 0.f; })
					.OnValueChanged_Lambda([Radar, Value, Min, Max](float New) { if (Radar.IsValid()) Radar->GetPrefs()->*Value = FMath::Lerp(Min, Max, New); })
					.OnMouseCaptureEnd_Lambda(Save)
					.OnControllerCaptureEnd_Lambda(Save)
				]
			];
	}

	void RadarFlip(FRadarRef Radar, bool URixeRadarPrefs::* Value)
	{
		if (Radar.IsValid())
		{
			bool& Current = Radar->GetPrefs()->*Value;
			Current = !Current;
			Radar->SavePrefs();
		}
	}
}

void SRixeRadarPanel::Construct(const FArguments& InArgs)
{
	Radar = InArgs._Radar;
	const FRadarRef Ref = Radar;
	const TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
	const auto Line = [&Page](const TSharedRef<SWidget>& Item) { Page->AddSlot().AutoHeight().Padding(0.f, 4.f)[Item]; };

	Line(RixePresentation::Title(LOCTEXT("Title", "Radar et repères")));
	Line(RadarText(LOCTEXT("RadarHeading", "Radar"), 18));
	Line(RadarCheck(Ref, LOCTEXT("ShowRadar", "Afficher le radar (murs, alliés, repères)"), &URixeRadarPrefs::bRadar));
	Line(RadarSlider(Ref, LOCTEXT("Size", "Taille"), &URixeRadarPrefs::Size, URixeRadarPrefs::MinSize, URixeRadarPrefs::MaxSize));
	Line(RadarSlider(Ref, LOCTEXT("Opacity", "Opacité"), &URixeRadarPrefs::Opacity, URixeRadarPrefs::MinOpacity, 1.f));
	Line(RadarButton(TAttribute<FText>::CreateLambda([Ref]()
	{
		return Ref.IsValid() && Ref->GetPrefs()->bWide ? LOCTEXT("Wide", "Portée : 30 m") : LOCTEXT("Near", "Portée : 20 m");
	}), [Ref]() { RadarFlip(Ref, &URixeRadarPrefs::bWide); }));
	Line(RadarButton(TAttribute<FText>::CreateLambda([Ref]()
	{
		return Ref.IsValid() && Ref->GetPrefs()->bRight ? LOCTEXT("Right", "Position : en haut à droite") : LOCTEXT("Left", "Position : en haut à gauche");
	}), [Ref]() { RadarFlip(Ref, &URixeRadarPrefs::bRight); }));

	Line(RadarText(LOCTEXT("PingHeading", "Repères d'équipe"), 18));
	Line(RadarText(LOCTEXT("PingHelp", "Appui court : endroit visé. Appui maintenu : choisir le message.\nManette : croix vers le haut, puis stick droit.")));
	Line(RadarButton(TAttribute<FText>::CreateLambda([]()
	{
		return FText::Format(LOCTEXT("Key", "Touche : {0}"), RixeRadar::PingKey().GetDisplayName());
	}), [Ref]() { if (Ref.IsValid()) Ref->NextPingKey(); }));
	Line(RadarCheck(Ref, LOCTEXT("ShowPings", "Afficher les repères de l'équipe"), &URixeRadarPrefs::bPings));
	Line(RadarCheck(Ref, LOCTEXT("PingSound", "Son à la réception"), &URixeRadarPrefs::bPingSound));
	Line(RadarSlider(Ref, LOCTEXT("MarkerSize", "Taille des repères"), &URixeRadarPrefs::MarkerSize, URixeRadarPrefs::MinMarker, URixeRadarPrefs::MaxMarker));
	Line(RadarCheck(Ref, LOCTEXT("Contrast", "Contraste renforcé (blanc sur noir)"), &URixeRadarPrefs::bContrast));

	Line(SNew(STextBlock).ColorAndOpacity(RixePresentation::Signal).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
		.Text(LOCTEXT("SaveFailed", "Réglages non enregistrés (écriture impossible)."))
		.Visibility_Lambda([Ref]() { return Ref.IsValid() && Ref->HasSaveFailed() ? EVisibility::Visible : EVisibility::Collapsed; }));
	Line(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().Padding(0.f, 8.f, 8.f, 0.f)[RadarButton(LOCTEXT("Reset", "Réinitialiser"), [Ref]() { if (Ref.IsValid()) Ref->ResetPrefs(); })]
		+ SHorizontalBox::Slot().Padding(8.f, 8.f, 0.f, 0.f)[RadarButton(LOCTEXT("Back", "Retour"), [Ref]() { if (Ref.IsValid()) Ref->ClosePanel(); })]);

	ChildSlot
	[
		SNew(SBorder).BorderImage(RixePresentation::Panel()).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(32.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[Page]
		]
	];
}

FReply SRixeRadarPanel::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		if (Radar.IsValid())
		{
			Radar->ClosePanel();
		}
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE
