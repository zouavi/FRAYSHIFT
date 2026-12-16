// RIXE voice chat switch, see RixeVoice.h.
#include "RixeVoice.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "OnlineSubsystemUtils.h"
#include "UObject/UnrealType.h"

bool RixeVoice::IsEnabled()
{
	bool bEnabled = false;
	GConfig->GetBool(TEXT("OnlineSubsystem"), TEXT("bHasVoiceEnabled"), bEnabled, GEngineIni);
	return bEnabled;
}

int32 RixeVoice::RemoveTalkKey(UInputComponent* Input)
{
	UEnhancedInputComponent* Enhanced = Cast<UEnhancedInputComponent>(Input);
	int32 Removed = 0;
	for (int32 i = Enhanced ? Enhanced->GetActionEventBindings().Num() - 1 : INDEX_NONE; i >= 0; --i)
	{
		const UInputAction* Action = Enhanced->GetActionEventBindings()[i]->GetAction();
		if (Action && Action->GetFName() == TEXT("IA_Voice") && Enhanced->RemoveActionEventBinding(i))
		{
			++Removed;
		}
	}
	return Removed;
}

bool RixeVoice::HideTalkKeyRow(const UUserWidget& Menu)
{
	const UPanelWidget* List = Menu.WidgetTree ? Cast<UPanelWidget>(Menu.WidgetTree->FindWidget(TEXT("KeyList"))) : nullptr;
	for (int32 i = List ? List->GetChildrenCount() - 1 : INDEX_NONE; i >= 0; --i)
	{
		UWidget* Row = List->GetChildAt(i);
		const FNameProperty* Mapping = Row ? FindFProperty<FNameProperty>(Row->GetClass(), TEXT("MappingName")) : nullptr;
		if (Mapping && Mapping->GetPropertyValue_InContainer(Row) == TEXT("Voice"))
		{
			Row->SetVisibility(ESlateVisibility::Collapsed);
			return true;
		}
	}
	return false;
}

bool RixeVoice::HideTalkKeyHint(const UUserWidget& Hud)
{
	UTextBlock* Help = Hud.WidgetTree && Hud.GetClass()->GetName() == TEXT("WBP_RixeHUD_C")
		? Cast<UTextBlock>(Hud.WidgetTree->FindWidget(TEXT("TxtHelp"))) : nullptr;
	if (Help)
	{
		Help->SetText(NSLOCTEXT("RixeVoice", "HudHelp", "Entrée : discuter    M : menu"));
	}
	return Help != nullptr;
}

void RixeVoice::CloseSessions(UGameInstance& Game)
{
	if (const IOnlineSessionPtr Sessions = Online::GetSessionInterface(Game.GetWorld()))
	{
		Sessions->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateWeakLambda(&Game,
			[&Game](FName SessionName, bool bCreated)
			{
				const IOnlineSessionPtr Created = Online::GetSessionInterface(Game.GetWorld());
				if (Created && bCreated)
				{
					Created->DestroySession(SessionName);
				}
			}));
	}
}
