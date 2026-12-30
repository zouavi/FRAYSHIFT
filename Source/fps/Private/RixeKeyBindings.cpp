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
#include "InputMappingContext.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "UserSettings/EnhancedInputUserSettings.h"

#define LOCTEXT_NAMESPACE "RixeKeyBindings"

namespace RixeKeyBindings
{
	static const FName ResetName(TEXT("RixeKeyReset"));
	static const TCHAR* const ChangesHeader = TEXT("RIXE-TOUCHES 1");
	static constexpr int32 MaxChanges = 512;	// far more than every box of every action

	void RegisterLocalizedNames()
	{
		// Key and English text of InputCoreTypes.cpp: an entry whose English text differs is ignored by the engine.
		static const TCHAR* const Names[][5] = {
			{ TEXT("SpaceBar"), TEXT("Space Bar"), TEXT("Espace"), TEXT("空格键"), TEXT("スペースキー") },
			{ TEXT("LeftShift"), TEXT("Left Shift"), TEXT("Maj gauche"), TEXT("左 Shift"), TEXT("左Shift") },
			{ TEXT("RightShift"), TEXT("Right Shift"), TEXT("Maj droite"), TEXT("右 Shift"), TEXT("右Shift") },
			{ TEXT("LeftControl"), TEXT("Left Ctrl"), TEXT("Ctrl gauche"), TEXT("左 Ctrl"), TEXT("左Ctrl") },
			{ TEXT("RightControl"), TEXT("Right Ctrl"), TEXT("Ctrl droite"), TEXT("右 Ctrl"), TEXT("右Ctrl") },
			{ TEXT("LeftAlt"), TEXT("Left Alt"), TEXT("Alt gauche"), TEXT("左 Alt"), TEXT("左Alt") },
			{ TEXT("RightAlt"), TEXT("Right Alt"), TEXT("Alt droite"), TEXT("右 Alt"), TEXT("右Alt") },
			{ TEXT("LeftCommand"), TEXT("Left Cmd"), TEXT("Windows gauche"), TEXT("左 Win"), TEXT("左Windows") },
			{ TEXT("RightCommand"), TEXT("Right Cmd"), TEXT("Windows droite"), TEXT("右 Win"), TEXT("右Windows") },
			{ TEXT("LeftMouseButton"), TEXT("Left Mouse Button"), TEXT("Clic gauche"), TEXT("鼠标左键"), TEXT("マウス左ボタン") },
			{ TEXT("RightMouseButton"), TEXT("Right Mouse Button"), TEXT("Clic droit"), TEXT("鼠标右键"), TEXT("マウス右ボタン") },
			{ TEXT("MiddleMouseButton"), TEXT("Middle Mouse Button"), TEXT("Clic molette"), TEXT("鼠标中键"), TEXT("マウス中央ボタン") },
			{ TEXT("ThumbMouseButton"), TEXT("Thumb Mouse Button"), TEXT("Souris 4"), TEXT("鼠标侧键 4"), TEXT("マウスボタン4") },
			{ TEXT("ThumbMouseButton2"), TEXT("Thumb Mouse Button 2"), TEXT("Souris 5"), TEXT("鼠标侧键 5"), TEXT("マウスボタン5") },
			{ TEXT("MouseScrollUp"), TEXT("Mouse Wheel Up"), TEXT("Molette haut"), TEXT("滚轮上"), TEXT("ホイール上") },
			{ TEXT("MouseScrollDown"), TEXT("Mouse Wheel Down"), TEXT("Molette bas"), TEXT("滚轮下"), TEXT("ホイール下") },
			{ TEXT("Enter"), TEXT("Enter"), TEXT("Entrée"), TEXT("回车键"), TEXT("Enter") },
			{ TEXT("CapsLock"), TEXT("Caps Lock"), TEXT("Verr. maj"), TEXT("大写锁定"), TEXT("Caps Lock") },
			{ TEXT("Escape"), TEXT("Escape"), TEXT("Échap"), TEXT("Esc"), TEXT("Esc") },
			{ TEXT("PageUp"), TEXT("Page Up"), TEXT("Page préc."), TEXT("Page Up"), TEXT("Page Up") },
			{ TEXT("PageDown"), TEXT("Page Down"), TEXT("Page suiv."), TEXT("Page Down"), TEXT("Page Down") },
			{ TEXT("End"), TEXT("End"), TEXT("Fin"), TEXT("End"), TEXT("End") },
			{ TEXT("Home"), TEXT("Home"), TEXT("Début"), TEXT("Home"), TEXT("Home") },
			{ TEXT("Left"), TEXT("Left"), TEXT("Flèche gauche"), TEXT("左方向键"), TEXT("左矢印") },
			{ TEXT("Up"), TEXT("Up"), TEXT("Flèche haut"), TEXT("上方向键"), TEXT("上矢印") },
			{ TEXT("Right"), TEXT("Right"), TEXT("Flèche droite"), TEXT("右方向键"), TEXT("右矢印") },
			{ TEXT("Down"), TEXT("Down"), TEXT("Flèche bas"), TEXT("下方向键"), TEXT("下矢印") },
			{ TEXT("Insert"), TEXT("Insert"), TEXT("Inser"), TEXT("Insert"), TEXT("Insert") },
			{ TEXT("BackSpace"), TEXT("Backspace"), TEXT("Retour arrière"), TEXT("退格键"), TEXT("Backspace") },
			{ TEXT("Delete"), TEXT("Delete"), TEXT("Suppr"), TEXT("Delete"), TEXT("Delete") },
			{ TEXT("NumLock"), TEXT("Num Lock"), TEXT("Verr. num"), TEXT("数字锁定"), TEXT("Num Lock") },
			{ TEXT("ScrollLock"), TEXT("Scroll Lock"), TEXT("Arrêt défil"), TEXT("滚动锁定"), TEXT("Scroll Lock") },
			{ TEXT("Semicolon"), TEXT("Semicolon"), TEXT("Point-virgule"), TEXT("分号"), TEXT("セミコロン") },
			{ TEXT("Equals"), TEXT("Equals"), TEXT("Égal"), TEXT("等号"), TEXT("イコール") },
			{ TEXT("Comma"), TEXT("Comma"), TEXT("Virgule"), TEXT("逗号"), TEXT("コンマ") },
			{ TEXT("Hyphen"), TEXT("Hyphen"), TEXT("Tiret"), TEXT("连字符"), TEXT("ハイフン") },
			{ TEXT("Underscore"), TEXT("Underscore"), TEXT("Tiret bas"), TEXT("下划线"), TEXT("アンダースコア") },
			{ TEXT("Period"), TEXT("Period"), TEXT("Point"), TEXT("句号"), TEXT("ピリオド") },
			{ TEXT("Slash"), TEXT("Slash"), TEXT("Barre oblique"), TEXT("斜杠"), TEXT("スラッシュ") },
			{ TEXT("LeftBracket"), TEXT("Left Bracket"), TEXT("Crochet gauche"), TEXT("左方括号"), TEXT("左角括弧") },
			{ TEXT("Backslash"), TEXT("Backslash"), TEXT("Barre inverse"), TEXT("反斜杠"), TEXT("バックスラッシュ") },
			{ TEXT("RightBracket"), TEXT("Right Bracket"), TEXT("Crochet droit"), TEXT("右方括号"), TEXT("右角括弧") },
			{ TEXT("Quote"), TEXT("Quote"), TEXT("Guillemet"), TEXT("引号"), TEXT("引用符") },
			{ TEXT("LeftParantheses"), TEXT("Left Parantheses"), TEXT("Parenthèse gauche"), TEXT("左括号"), TEXT("左丸括弧") },
			{ TEXT("RightParantheses"), TEXT("Right Parantheses"), TEXT("Parenthèse droite"), TEXT("右括号"), TEXT("右丸括弧") },
			{ TEXT("Ampersand"), TEXT("Ampersand"), TEXT("Esperluette"), TEXT("和号"), TEXT("アンパサンド") },
			{ TEXT("Asterix"), TEXT("Asterisk"), TEXT("Astérisque"), TEXT("星号"), TEXT("アスタリスク") },
			{ TEXT("Caret"), TEXT("Caret"), TEXT("Accent circonflexe"), TEXT("插入符号"), TEXT("キャレット") },
			{ TEXT("Exclamation"), TEXT("Exclamation"), TEXT("Point d'exclamation"), TEXT("感叹号"), TEXT("感嘆符") },
			{ TEXT("Colon"), TEXT("Colon"), TEXT("Deux-points"), TEXT("冒号"), TEXT("コロン") },
		};
		TArray<FPolyglotTextData> Texts;
		const auto Add = [&Texts](const TCHAR* Space, const TCHAR* Key, const TCHAR* English, const TCHAR* French, const TCHAR* Chinese, const TCHAR* Japanese)
		{
			FPolyglotTextData& Text = Texts.Emplace_GetRef(ELocalizedTextSourceCategory::Engine, Space, Key, English, TEXT("en"));
			Text.AddLocalizedString(TEXT("fr"), French);
			Text.AddLocalizedString(TEXT("zh-Hans"), Chinese);
			Text.AddLocalizedString(TEXT("zh-CN"), Chinese);
			Text.AddLocalizedString(TEXT("zh-SG"), Chinese);
			Text.AddLocalizedString(TEXT("ja"), Japanese);
		};
		for (const auto& Name : Names) Add(TEXT("InputKeys"), Name[0], Name[1], Name[2], Name[3], Name[4]);
		Add(TEXT("InputKeySelector"), TEXT("DefaultEmptyText"), TEXT("Empty"), TEXT("Aucune"), TEXT("无"), TEXT("なし"));
		FTextLocalizationManager::Get().RegisterPolyglotTextData(Texts, true);
	}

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

	UEnhancedInputUserSettings* SettingsOf(const ULocalPlayer* Player)
	{
		const auto* Input = Player ? Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		return Input ? Input->GetUserSettings() : nullptr;
	}

	UEnhancedInputUserSettings* SettingsOf(const UUserWidget& Widget)
	{
		return SettingsOf(Widget.GetOwningLocalPlayer());
	}

	bool RegisterContexts(UEnhancedInputUserSettings& Settings)
	{
		bool bAll = true;
		for (const TCHAR* Path : { TEXT("/Game/Input/IMC_Default.IMC_Default"), TEXT("/Game/Variant_Shooter/Input/IMC_Weapons.IMC_Weapons"),
			TEXT("/Game/Rixe/Input/IMC_Rixe.IMC_Rixe") })
		{
			const UInputMappingContext* Context = LoadObject<UInputMappingContext>(nullptr, Path);
			bAll &= Context != nullptr;
			if (Context) Settings.RegisterInputMappingContext(Context);	// false when it already was: not a failure
		}
		return bAll;
	}

	void ResetAll(UEnhancedInputUserSettings& Settings)
	{
		// First: a changed key of an action that is not known yet would be "reset" to no key at all.
		RegisterContexts(Settings);
		if (const UEnhancedPlayerMappableKeyProfile* Profile = Settings.GetActiveKeyProfile())
		{
			FGameplayTagContainer Failure;
			Settings.ResetKeyProfileIdToDefault(Profile->GetProfileIdString(), Failure);
		}
	}

	FString WriteChanges(UEnhancedInputUserSettings& Settings)
	{
		RegisterContexts(Settings);
		TArray<FString> Lines;
		if (const UEnhancedPlayerMappableKeyProfile* Profile = Settings.GetActiveKeyProfile())
		{
			for (const auto& [Action, Row] : Profile->GetPlayerMappingRows())
			{
				for (const FPlayerKeyMapping& Mapping : Row.Mappings)
				{
					if (Mapping.IsCustomized())
					{
						Lines.Add(FString::Printf(TEXT("%s\t%d\t%s"), *Action.ToString(), static_cast<int32>(Mapping.GetSlot()), *Mapping.GetCurrentKey().ToString()));
					}
				}
			}
		}
		Lines.Sort();
		// The header alone says that the player has changed nothing: an import then gives every default key back.
		Lines.Insert(ChangesHeader, 0);
		return FString::Join(Lines, TEXT("\n"));
	}

	int32 ReadChanges(UEnhancedInputUserSettings& Settings, const FString& Text)
	{
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		if (Lines.IsEmpty() || Lines[0] != ChangesHeader || Lines.Num() > 1 + MaxChanges || !Settings.GetActiveKeyProfile())
		{
			return INDEX_NONE;
		}
		ResetAll(Settings);
		int32 Ignored = 0;
		for (int32 i = 1; i < Lines.Num(); ++i)
		{
			TArray<FString> Parts;
			Lines[i].ParseIntoArray(Parts, TEXT("\t"), false);
			// Names are looked up, never added: the text may come from anywhere.
			const FName Action = Parts.Num() == 3 ? FName(*Parts[0], FNAME_Find) : FName();
			const FKey Key = Parts.Num() == 3 ? FKey(FName(*Parts[2], FNAME_Find)) : FKey();
			const bool bBox = Parts.Num() == 3 && Parts[1].Len() == 1 && Parts[1][0] >= TEXT('0') && Parts[1][0] < TEXT('0') + static_cast<int32>(EPlayerMappableKeySlot::Unspecified);
			if (Action.IsNone() || !bBox || (!Key.IsValid() && Parts[2] != EKeys::Invalid.ToString())
				|| !Settings.GetActiveKeyProfile()->GetPlayerMappingRows().Contains(Action))
			{
				++Ignored;
				continue;
			}
			FMapPlayerKeyArgs Args;
			Args.MappingName = Action;
			Args.Slot = static_cast<EPlayerMappableKeySlot>(Parts[1][0] - TEXT('0'));
			Args.NewKey = Key;
			FGameplayTagContainer Failure;
			Settings.MapPlayerKey(Args, Failure);
			Ignored += Failure.IsEmpty() ? 0 : 1;
		}
		return Ignored;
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
