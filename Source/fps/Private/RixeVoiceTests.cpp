// Automation test of the voice chat switch (RixeVoice.h): no push-to-talk key, no row or hint for it, no online session.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeMenuButtons.h"
#include "RixeVoice.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Interfaces/VoiceInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystemUtils.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeVoiceOffTest, "RIXE.VoiceOff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeVoiceOffTest::RunTest(const FString& Parameters)
{
	// The two settings the engine reads.
	bool bCapture = true;
	GConfig->GetBool(TEXT("Voice"), TEXT("bEnabled"), bCapture, GEngineIni);
	TestFalse(TEXT("the voice interface is off"), RixeVoice::IsEnabled());
	TestFalse(TEXT("the voice capture module is off"), bCapture);
	TestFalse(TEXT("the platform has no voice interface"), Online::GetVoiceInterface(nullptr).IsValid());

	// The key: only push-to-talk goes, the other actions keep working.
	const UInputAction* Voice = LoadObject<UInputAction>(nullptr, TEXT("/Game/Rixe/Input/IA_Voice.IA_Voice"));
	const UInputAction* Chat = LoadObject<UInputAction>(nullptr, TEXT("/Game/Rixe/Input/IA_Chat.IA_Chat"));
	if (!TestNotNull(TEXT("the push-to-talk action loads"), Voice) || !TestNotNull(TEXT("the chat action loads"), Chat))
	{
		return false;
	}
	UEnhancedInputComponent* Input = NewObject<UEnhancedInputComponent>();
	Input->BindActionValueLambda(Voice, ETriggerEvent::Started, [](const FInputActionValue&) {});
	Input->BindActionValueLambda(Chat, ETriggerEvent::Started, [](const FInputActionValue&) {});
	Input->BindActionValueLambda(Voice, ETriggerEvent::Completed, [](const FInputActionValue&) {});
	TestEqual(TEXT("both push-to-talk bindings are removed"), RixeVoice::RemoveTalkKey(Input), 2);
	TestTrue(TEXT("the chat binding stays"), Input->GetActionEventBindings().Num() == 1
		&& Input->GetActionEventBindings()[0]->GetAction() == Chat);
	TestEqual(TEXT("nothing left to remove"), RixeVoice::RemoveTalkKey(Input), 0);
	TestEqual(TEXT("no input component: nothing to do"), RixeVoice::RemoveTalkKey(nullptr), 0);

	// The menu's key list: the rows are made here, the menu fills them only in a running game.
	UClass* MenuClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeMenu.WBP_RixeMenu_C"));
	UClass* RowClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeKeyRow.WBP_RixeKeyRow_C"));
	if (!TestNotNull(TEXT("the pause menu loads"), MenuClass) || !TestNotNull(TEXT("the key row loads"), RowClass))
	{
		return false;
	}
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	UUserWidget* Menu = CreateWidget<UUserWidget>(Game, MenuClass);
	UPanelWidget* List = Menu ? Cast<UPanelWidget>(Menu->WidgetTree->FindWidget(TEXT("KeyList"))) : nullptr;
	const FNameProperty* Mapping = FindFProperty<FNameProperty>(RowClass, TEXT("MappingName"));
	if (!TestNotNull(TEXT("the menu still has its key list"), List) || !TestNotNull(TEXT("the rows still name their key"), Mapping))
	{
		return false;
	}
	TestFalse(TEXT("no row yet"), RixeVoice::HideTalkKeyRow(*Menu));
	TArray<UUserWidget*> Rows;
	for (const TCHAR* Key : { TEXT("Chat"), TEXT("Voice") })
	{
		UUserWidget* Row = CreateWidget<UUserWidget>(Game, RowClass);
		Mapping->SetPropertyValue_InContainer(Row, FName(Key));
		List->AddChild(Row);
		Rows.Add(Row);
	}
	TestTrue(TEXT("the push-to-talk row is found"), RixeVoice::HideTalkKeyRow(*Menu));
	TestTrue(TEXT("the push-to-talk row is hidden"), Rows[1]->GetVisibility() == ESlateVisibility::Collapsed);
	TestTrue(TEXT("the chat row stays"), Rows[0]->GetVisibility() != ESlateVisibility::Collapsed);

	// The match HUD's help line.
	UClass* HudClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeHUD.WBP_RixeHUD_C"));
	UUserWidget* Hud = HudClass ? CreateWidget<UUserWidget>(Game, HudClass) : nullptr;
	const UTextBlock* Help = Hud ? Cast<UTextBlock>(Hud->WidgetTree->FindWidget(TEXT("TxtHelp"))) : nullptr;
	if (!TestNotNull(TEXT("the match HUD still has its help line"), Help))
	{
		return false;
	}
	TestTrue(TEXT("the Blueprint names push-to-talk there"), Help->GetText().ToString().Contains(TEXT("parler")));
	TestTrue(TEXT("the help line is found"), RixeVoice::HideTalkKeyHint(*Hud));
	TestFalse(TEXT("push-to-talk is no longer named"), Help->GetText().ToString().Contains(TEXT("parler")));
	TestTrue(TEXT("the other keys are"), Help->GetText().ToString().Contains(TEXT("discuter")));
	TestFalse(TEXT("the menu has no such line"), RixeVoice::HideTalkKeyHint(*Menu));

	URixeMenuButtonsSubsystem* Buttons = NewObject<URixeMenuButtonsSubsystem>(Game);
	Buttons->AddToMenu(Menu);
	const UButton* Reset = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("BtnResetKeys")));
	TestTrue(TEXT("a key reset hides it again"), Reset && Reset->OnClicked.Contains(Buttons, TEXT("HideTalkKey")));

	// The session the Blueprints open for voice: closed at once, so nothing answers on the local network.
	const IOnlineSessionPtr Sessions = Online::GetSessionInterface(nullptr);
	if (!TestTrue(TEXT("the platform has sessions"), Sessions.IsValid())
		|| !TestNull(TEXT("no session before the test"), Sessions->GetNamedSession(NAME_GameSession)))
	{
		return false;
	}
	FOnlineSessionSettings Settings;
	Settings.bIsLANMatch = true;
	Settings.NumPublicConnections = 8;
	RixeVoice::CloseSessions(*Game);
	TestTrue(TEXT("a session can still be created"), Sessions->CreateSession(0, NAME_GameSession, Settings));
	TestNull(TEXT("it is closed as soon as it exists"), Sessions->GetNamedSession(NAME_GameSession));
	Sessions->ClearOnCreateSessionCompleteDelegates(Game);
	return true;
}

#endif
