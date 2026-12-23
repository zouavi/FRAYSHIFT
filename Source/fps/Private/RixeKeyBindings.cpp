#include "RixeKeyBindings.h"
#include "RixeRadar.h"
#include "RixePresentation.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "GameplayTagContainer.h"
#include "UserSettings/EnhancedInputUserSettings.h"

#define LOCTEXT_NAMESPACE "RixeKeyBindings"

namespace RixeKeyBindings
{
	static const FName ResetName(TEXT("RixeKeyReset"));

	FText FixedUse(const FKey& Key)
	{
		if (Key == EKeys::M || Key == EKeys::Escape) return LOCTEXT("UseMenu", "Menu");
		if (Key == EKeys::Tab) return LOCTEXT("UseScores", "Tableau des scores");
		if (Key == EKeys::F11) return LOCTEXT("UseFullscreen", "Plein écran");
		if (Key == RixeRadar::PingKey()) return LOCTEXT("UsePing", "Repère d'équipe");
		// Backspace also closes the summary of a death, when no other action of the player does anything.
		return FText::GetEmpty();
	}

	TArray<FConflict> FindConflicts(const TArray<FAction>& Actions)
	{
		TArray<FConflict> Uses;
		for (int32 i = 0; i < Actions.Num(); ++i)
		{
			for (const FKey& Key : Actions[i].Keys)
			{
				if (!Key.IsValid() || Key.IsGamepadKey()) continue;
				FConflict* Use = Uses.FindByPredicate([&Key](const FConflict& Other) { return Other.Key == Key; });
				if (!Use)
				{
					Use = &Uses.AddDefaulted_GetRef();
					Use->Key = Key;
					Use->FixedUse = FixedUse(Key);
				}
				Use->Actions.AddUnique(i);
			}
		}
		Uses.RemoveAll([](const FConflict& Use) { return Use.Actions.Num() < 2 && Use.FixedUse.IsEmpty(); });
		return Uses;
	}

	FText Describe(const TArray<FConflict>& Conflicts, const TArray<FAction>& Actions)
	{
		if (Conflicts.IsEmpty()) return FText::GetEmpty();
		constexpr int32 MaxLines = 3;
		TArray<FText> Lines = { LOCTEXT("Shared", "Même touche pour plusieurs actions :") };
		for (int32 i = 0; i < FMath::Min(Conflicts.Num(), MaxLines); ++i)
		{
			TArray<FText> Names;
			for (const int32 Action : Conflicts[i].Actions) Names.Add(Actions[Action].Label);
			if (!Conflicts[i].FixedUse.IsEmpty()) Names.Add(Conflicts[i].FixedUse);
			Lines.Add(FText::Format(LOCTEXT("OneKey", "{0} : {1}"), Conflicts[i].Key.GetDisplayName(),
				FText::Join(LOCTEXT("Comma", ", "), Names)));
		}
		if (Conflicts.Num() > MaxLines) Lines.Add(LOCTEXT("More", "…"));
		return FText::Join(FText::FromString(TEXT("\n")), Lines);
	}

	UEnhancedInputUserSettings* SettingsOf(const UUserWidget& Widget)
	{
		const ULocalPlayer* Player = Widget.GetOwningLocalPlayer();
		const auto* Input = Player ? Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		return Input ? Input->GetUserSettings() : nullptr;
	}

	bool ResetAction(UEnhancedInputUserSettings& Settings, FName Mapping)
	{
		FMapPlayerKeyArgs Args;
		Args.MappingName = Mapping;
		FGameplayTagContainer Failure;
		Settings.ResetAllPlayerKeysInRow(Args, Failure);
		return Failure.IsEmpty();
	}

	bool IsShown(const UUserWidget& Menu)
	{
		const UWidgetSwitcher* Pages = Menu.WidgetTree ? Cast<UWidgetSwitcher>(Menu.WidgetTree->FindWidget(TEXT("Pages"))) : nullptr;
		const UWidget* Page = Pages ? Pages->GetActiveWidget() : nullptr;
		return Page && Page->GetFName() == TEXT("PageKeys");
	}

	/** Between the name and the two boxes, so that the boxes stay under their headings. */
	static URixeKeyResetButton* AddReset(const UUserWidget& Menu, UUserWidget& KeyRow, FName Mapping, const UTextBlock& Name)
	{
		auto* Line = Cast<UHorizontalBox>(Name.GetParent());
		const auto* Like = Cast<UButton>(Menu.WidgetTree->FindWidget(TEXT("BtnJoin")));	// never tinted
		if (!Line || !Like) return nullptr;
		auto* Reset = KeyRow.WidgetTree->ConstructWidget<URixeKeyResetButton>(URixeKeyResetButton::StaticClass(), ResetName);
		Reset->KeyRow = &KeyRow;
		Reset->Mapping = Mapping;
		Reset->NormalColour = Name.GetColorAndOpacity();
		Reset->SetStyle(Like->GetStyle());
		Reset->SetBackgroundColor(Like->GetBackgroundColor());
		Reset->SetToolTipText(LOCTEXT("ResetTip", "Remettre les touches par défaut de cette action"));
		Reset->OnClicked.AddDynamic(Reset, &URixeKeyResetButton::ResetKeys);
		Reset->SetVisibility(ESlateVisibility::Hidden);
		auto* Text = KeyRow.WidgetTree->ConstructWidget<UTextBlock>();
		FSlateFontInfo Font = Name.GetFont();
		Font.Size = FMath::Max(8.f, Font.Size * 0.8f);
		Text->SetFont(Font);
		Text->SetText(LOCTEXT("Reset", "Défaut"));
		if (auto* Inner = Cast<UButtonSlot>(Reset->AddChild(Text)))
		{
			Inner->SetPadding(FMargin(8.f, 4.f));
			Inner->SetHorizontalAlignment(HAlign_Center);
			Inner->SetVerticalAlignment(VAlign_Center);
		}
		// A box cannot insert into a live row: takes off what follows the name and puts it back after the button.
		TArray<TPair<UWidget*, const UHorizontalBoxSlot*>> Boxes;
		for (const int32 At = Line->GetChildIndex(&Name) + 1; At < Line->GetChildrenCount();)
		{
			UWidget* Box = Line->GetChildAt(At);
			Boxes.Emplace(Box, Cast<UHorizontalBoxSlot>(Box->Slot));
			Line->RemoveChildAt(At);
		}
		Line->AddChildToHorizontalBox(Reset)->SetVerticalAlignment(VAlign_Center);
		for (const auto& [Box, From] : Boxes)
		{
			UHorizontalBoxSlot* To = Line->AddChildToHorizontalBox(Box);
			if (!From) continue;
			To->SetPadding(From->GetPadding());
			To->SetSize(From->GetSize());
			To->SetHorizontalAlignment(From->GetHorizontalAlignment());
			To->SetVerticalAlignment(From->GetVerticalAlignment());
		}
		return Reset;
	}

	void Refresh(UUserWidget& Menu, const UEnhancedInputUserSettings& Settings)
	{
		const UPanelWidget* List = Menu.WidgetTree ? Cast<UPanelWidget>(Menu.WidgetTree->FindWidget(TEXT("KeyList"))) : nullptr;
		const UEnhancedPlayerMappableKeyProfile* Profile = Settings.GetActiveKeyProfile();
		if (!List || !Profile) return;

		TArray<FAction> Actions;
		TArray<UTextBlock*> Names;
		TArray<URixeKeyResetButton*> Resets;
		for (UWidget* Child : List->GetAllChildren())
		{
			auto* KeyRow = Cast<UUserWidget>(Child);
			const FNameProperty* Property = KeyRow ? FindFProperty<FNameProperty>(KeyRow->GetClass(), TEXT("MappingName")) : nullptr;
			auto* Name = Property ? Cast<UTextBlock>(KeyRow->GetWidgetFromName(TEXT("Lbl"))) : nullptr;
			// A hidden row is an action the game does not use (push-to-talk while voice chat is off).
			if (!Name || KeyRow->GetVisibility() == ESlateVisibility::Collapsed) continue;
			const FName Mapping = Property->GetPropertyValue_InContainer(KeyRow);
			const FKeyMappingRow* Keys = Profile->GetPlayerMappingRows().Find(Mapping);
			if (!Keys) continue;
			auto* Reset = Cast<URixeKeyResetButton>(KeyRow->WidgetTree->FindWidget(ResetName));
			if (!Reset) Reset = AddReset(Menu, *KeyRow, Mapping, *Name);
			if (!Reset) continue;

			FAction& Action = Actions.AddDefaulted_GetRef();
			Action.Label = Name->GetText();
			bool bChanged = false;
			for (const FPlayerKeyMapping& Key : Keys->Mappings)
			{
				Action.Keys.Add(Key.GetCurrentKey());
				bChanged |= Key.IsCustomized();
			}
			Names.Add(Name);
			Resets.Add(Reset);
			const ESlateVisibility Wanted = bChanged ? ESlateVisibility::Visible : ESlateVisibility::Hidden;
			if (Reset->GetVisibility() != Wanted) Reset->SetVisibility(Wanted);
		}

		const TArray<FConflict> Conflicts = FindConflicts(Actions);
		for (int32 i = 0; i < Actions.Num(); ++i)
		{
			const bool bShared = Conflicts.ContainsByPredicate([i](const FConflict& Conflict) { return Conflict.Actions.Contains(i); });
			const FSlateColor Wanted = bShared ? FSlateColor(Warning) : Resets[i]->NormalColour;
			if (Names[i]->GetColorAndOpacity() != Wanted) Names[i]->SetColorAndOpacity(Wanted);
		}
		if (auto* Note = Cast<UTextBlock>(Menu.WidgetTree->FindWidget(TEXT("RixeKeyConflicts"))))
		{
			const FText Text = Describe(Conflicts, Actions);
			if (!Note->GetText().EqualTo(Text))
			{
				Note->SetText(Text);
				Note->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
			}
		}
	}
}

void URixeKeyResetButton::ResetKeys()
{
	UUserWidget* Row = KeyRow.Get();
	UEnhancedInputUserSettings* Settings = Row ? RixeKeyBindings::SettingsOf(*Row) : nullptr;
	if (!Settings || !RixeKeyBindings::ResetAction(*Settings, Mapping)) return;
	Settings->SaveSettings();
	// The Blueprint row reads its two boxes again.
	UFunction* Read = Row->FindFunction(TEXT("RefreshKeys"));
	if (Read && Read->NumParms == 0) Row->ProcessEvent(Read, nullptr);
}

#undef LOCTEXT_NAMESPACE
