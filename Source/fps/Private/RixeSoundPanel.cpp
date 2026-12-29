// RIXE "Sons" screen, see RixeSoundPanel.h.
#include "RixeSoundPanel.h"

#include "RixeAudio.h"
#include "RixeAudioOutput.h"
#include "RixeSoundPrefs.h"

#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeSoundPanel"

namespace
{
	TSharedRef<STextBlock> RixeSoundText(TAttribute<FText> Text, int32 Size = 14)
	{
		return SNew(STextBlock).Text(Text).ColorAndOpacity(FLinearColor::White).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	}

	TSharedRef<SButton> RixeSoundButton(TAttribute<FText> Text, TFunction<void()> Action)
	{
		return SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center).Text(Text)
			.OnClicked_Lambda([Action = MoveTemp(Action)]() { Action(); return FReply::Handled(); });
	}

	TSharedRef<SCheckBox> RixeSoundCheck(const FText& Label, TFunction<bool()> Get, TFunction<void(bool)> Set)
	{
		return SNew(SCheckBox)
			.IsChecked_Lambda([Get = MoveTemp(Get)]() { return Get() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Set = MoveTemp(Set)](ECheckBoxState State) { Set(State == ECheckBoxState::Checked); })
			[ RixeSoundText(Label) ];
	}

	/** A slider over [Min, Max]; saved when released, not on every move. */
	TSharedRef<SWidget> RixeSoundSlider(float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<void()> Commit)
	{
		TFunction<void()> Released = Commit;
		return SNew(SBox).WidthOverride(180.f)
		[
			SNew(SSlider).SliderBarColor(RixePresentation::Edge).SliderHandleColor(RixePresentation::Signal)
			.Value_Lambda([Get = MoveTemp(Get), Min, Max]() { return (Get() - Min) / (Max - Min); })
			.OnValueChanged_Lambda([Set = MoveTemp(Set), Min, Max](float V) { Set(Min + V * (Max - Min)); })
			.OnMouseCaptureEnd_Lambda([Released = MoveTemp(Released)]() { Released(); })
			.OnControllerCaptureEnd_Lambda([Commit = MoveTemp(Commit)]() { Commit(); })
		];
	}
}

void SRixeSoundPanel::Construct(const FArguments& InArgs)
{
	Audio = InArgs._Audio;
	if (!Audio.IsValid())
	{
		return;
	}
	const TWeakObjectPtr<URixeAudioSubsystem> A = Audio;
	// The preferences object can be replaced (reset, restore): always read the current one.
	auto Prefs = [A]() -> URixeSoundPrefs* { return A.IsValid() ? A->GetPrefs() : GetMutableDefault<URixeSoundPrefs>(); };
	auto Save = [A]() { if (A.IsValid()) { A->SavePrefs(); } };

	TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
	auto Line = [&Page](const TSharedRef<SWidget>& Widget) { Page->AddSlot().AutoHeight().Padding(0.f, 4.f)[ Widget ]; };

	Line(RixePresentation::Title(LOCTEXT("Title", "Sons")));
	const FText Names[] = { LOCTEXT("Body", "Touche"), LOCTEXT("Head", "Touche à la tête"), LOCTEXT("Elim", "Élimination"), LOCTEXT("Damage", "Dégâts subis") };
	for (int32 i = 0; i < static_cast<int32>(ERixeSoundCategory::Count); ++i)
	{
		const ERixeSoundCategory Category = static_cast<ERixeSoundCategory>(i);
		auto Preview = [A, Prefs, Category]()
		{
			if (A.IsValid())
			{
				const FRixeSoundChoice& C = Prefs()->Choice(Category);
				A->Preview(URixeSoundPrefs::Variant(Category, C.Choice), C.Volume);
			}
		};
		Line(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().VAlign(VAlign_Center).AutoWidth()
			[
				SNew(SBox).WidthOverride(190.f)
				[
					RixeSoundCheck(Names[i], [Prefs, Category]() { return Prefs()->Choice(Category).bEnabled; },
						[Prefs, Save, Category](bool b) { Prefs()->Choice(Category).bEnabled = b; Save(); })
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)
			[
				RixeSoundButton(TAttribute<FText>::CreateLambda([Prefs, Category]()
					{ return FText::Format(LOCTEXT("Choice", "Son {0}"), Prefs()->Choice(Category).Choice + 1); }),
					[Prefs, Save, Preview, Category]()
					{
						FRixeSoundChoice& C = Prefs()->Choice(Category);
						C.Choice = (C.Choice + 1) % URixeSoundPrefs::NumChoices;
						Save();
						Preview();
					})
			]
			+ SHorizontalBox::Slot().VAlign(VAlign_Center).AutoWidth().Padding(8.f, 0.f)
			[
				RixeSoundSlider(0.f, 1.f, [Prefs, Category]() { return Prefs()->Choice(Category).Volume; },
					[Prefs, Category](float V) { Prefs()->Choice(Category).Volume = V; }, [Save, Preview]() { Save(); Preview(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)
			[
				RixeSoundButton(LOCTEXT("Listen", "Écouter"), Preview)
			]);
	}

	Line(RixeSoundText(LOCTEXT("Volumes", "Volumes par type de son"), 18));
	const FText Groups[] = { LOCTEXT("VolWeapons", "Armes"), LOCTEXT("VolSteps", "Pas et mouvements"), LOCTEXT("VolExplosions", "Explosions"),
		LOCTEXT("VolInterface", "Interface et touches"), LOCTEXT("VolMessages", "Messages") };
	const ERixeSound Samples[] = { ERixeSound::ShotAR, ERixeSound::Footstep, ERixeSound::Explosion, ERixeSound::UiClick, ERixeSound::ChatMessage };
	static_assert(UE_ARRAY_COUNT(Groups) == static_cast<int32>(ERixeVolumeGroup::Count) && UE_ARRAY_COUNT(Samples) == UE_ARRAY_COUNT(Groups),
		"One name and one sample per volume group");
	for (int32 i = 0; i < static_cast<int32>(ERixeVolumeGroup::Count); ++i)
	{
		const ERixeVolumeGroup Group = static_cast<ERixeVolumeGroup>(i);
		const ERixeSound Sample = Samples[i];
		auto Listen = [A, Sample]() { if (A.IsValid()) { A->Preview(Sample, 1.f); } };
		Line(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().VAlign(VAlign_Center).AutoWidth()[ SNew(SBox).WidthOverride(190.f)[ RixeSoundText(Groups[i]) ] ]
			+ SHorizontalBox::Slot().VAlign(VAlign_Center).AutoWidth()
			[
				RixeSoundSlider(0.f, 1.f, [Prefs, Group]() { return Prefs()->GroupVolume(Group); },
					[Prefs, Group](float V) { Prefs()->GroupVolume(Group) = V; }, [Save, Listen]() { Save(); Listen(); })
			]
			+ SHorizontalBox::Slot().VAlign(VAlign_Center).AutoWidth().Padding(8.f, 0.f)
			[
				SNew(SBox).WidthOverride(60.f)
				[
					RixeSoundText(TAttribute<FText>::CreateLambda([Prefs, Group]() { return FText::AsPercent(Prefs()->GroupVolume(Group)); }))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth()[ RixeSoundButton(LOCTEXT("Listen", "Écouter"), Listen) ]);
	}

	Line(RixeSoundText(LOCTEXT("OutputTitle", "Vérifier le casque ou les haut-parleurs"), 18));
	Line(RixeSoundButton(TAttribute<FText>::CreateLambda([A]() { return FText::FromString(A.IsValid() ? A->GetOutput()->GetDeviceLabel() : FString()); }),
		[A]() { if (A.IsValid()) { A->GetOutput()->NextDevice(); } }));
	auto Test = [A](ERixeOutputSide Side) { return [A, Side]() { if (A.IsValid()) { A->GetOutput()->PlayTest(Side); } }; };
	Line(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ RixeSoundButton(LOCTEXT("TestLeft", "Tester à gauche"), Test(ERixeOutputSide::Left)) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ RixeSoundButton(LOCTEXT("TestRight", "Tester à droite"), Test(ERixeOutputSide::Right)) ]
		+ SHorizontalBox::Slot().AutoWidth()[ RixeSoundButton(LOCTEXT("TestBoth", "Tester les deux"), Test(ERixeOutputSide::Both)) ]);
	Line(SNew(SBox).WidthOverride(620.f)
	[
		SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor::White).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
		.Text_Lambda([A]() { return FText::FromString(A.IsValid() ? A->GetOutput()->GetStatus() : FString()); })
	]);

	Line(RixeSoundText(LOCTEXT("Indicator", "Indicateur visuel des sons (accessibilité)"), 18));
	Line(RixeSoundCheck(LOCTEXT("IndicatorOn", "Activer"), [Prefs]() { return Prefs()->bIndicator; },
		[Prefs, Save](bool b) { Prefs()->bIndicator = b; Save(); }));

	auto Setting = [&Line, Save](const FText& Label, float Min, float Max, TFunction<float()> Get, TFunction<void(float)> Set)
	{
		Line(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(190.f)[ RixeSoundText(Label) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ RixeSoundSlider(Min, Max, MoveTemp(Get), MoveTemp(Set), Save) ]);
	};
	Setting(LOCTEXT("Opacity", "Opacité"), 0.2f, 1.f, [Prefs]() { return Prefs()->Opacity; }, [Prefs](float V) { Prefs()->Opacity = V; });
	Setting(LOCTEXT("Size", "Taille"), 0.5f, 2.f, [Prefs]() { return Prefs()->Size; }, [Prefs](float V) { Prefs()->Size = V; });
	Setting(LOCTEXT("Radius", "Distance du centre"), 0.08f, 0.45f, [Prefs]() { return Prefs()->Radius; }, [Prefs](float V) { Prefs()->Radius = V; });

	const FText Kinds[] = { LOCTEXT("Steps", "Pas (zigzag)"), LOCTEXT("Shots", "Tirs (triangle)"), LOCTEXT("Reloads", "Rechargements (carré)"),
		LOCTEXT("Explosions", "Explosions (étoile)"), LOCTEXT("Interactions", "Portes et objets (losange)") };
	for (int32 i = 0; i < static_cast<int32>(ERixeIndicatorCategory::Count); ++i)
	{
		const uint8 Bit = static_cast<uint8>(1 << i);
		Line(RixeSoundCheck(Kinds[i], [Prefs, Bit]() { return (Prefs()->Categories & Bit) != 0; },
			[Prefs, Save, Bit](bool b) { uint8& C = Prefs()->Categories; C = b ? (C | Bit) : (C & ~Bit); Save(); }));
	}

	Line(RixeSoundText(TAttribute<FText>::CreateLambda([A]()
		{
			return A.IsValid() && A->IsSaveFailed() ? LOCTEXT("NotSaved", "Réglages non enregistrés (écriture impossible).") : FText::GetEmpty();
		})));

	Line(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ RixeSoundButton(LOCTEXT("Reset", "Réinitialiser"), [A]() { if (A.IsValid()) { A->ResetPrefs(); } }) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ RixeSoundButton(LOCTEXT("Back", "Retour"), [A]() { if (A.IsValid()) { A->CloseSoundPanel(); } }) ]);

	ChildSlot
	[
		SNew(SBorder).BorderImage(RixePresentation::Panel())
		.HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(32.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[ Page ]
		]
	];
}

FReply SRixeSoundPanel::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		if (Audio.IsValid())
		{
			Audio->CloseSoundPanel();
		}
		return FReply::Handled();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE
