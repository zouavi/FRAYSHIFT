#include "RixeMenuButtons.h"
#include "Kismet/GameplayStatics.h"
#include "RixeAudio.h"
#include "RixePresentation.h"
#include "RixeTeamColours.h"
#include "RixeCrosshair.h"
#include "RixeLoadingScreenSubsystem.h"
#include "Engine/LocalPlayer.h"

#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixePrivateCodeSubsystem.h"

#define LOCTEXT_NAMESPACE "RixeMenuButtons"

namespace RixeMenuButtons
{
	/** The two maps of PC 1.0, in the order of the buttons. Both are in MapsToCook (DefaultGame.ini). */
	static const FString HostMaps[] = {
		TEXT("/Game/Variant_Shooter/Lvl_ArenaShooter"),
		TEXT("/Game/Rixe/Maps/Lvl_RixeDepot") };

	/** The new widgets look and line up like the "join" row of the menu. */
	static void CopySlot(UHorizontalBoxSlot* To, const UWidget* Like)
	{
		if (const UHorizontalBoxSlot* From = Cast<UHorizontalBoxSlot>(Like->Slot))
		{
			To->SetPadding(From->GetPadding());
			To->SetSize(From->GetSize());
			To->SetHorizontalAlignment(From->GetHorizontalAlignment());
			To->SetVerticalAlignment(From->GetVerticalAlignment());
		}
	}

	static void Append(UVerticalBox* Box, UWidget* Child, const UVerticalBoxSlot* Like)
	{
		UVerticalBoxSlot* To = Box->AddChildToVerticalBox(Child);
		if (Like)
		{
			To->SetPadding(Like->GetPadding());
			To->SetSize(Like->GetSize());
			To->SetHorizontalAlignment(Like->GetHorizontalAlignment());
			To->SetVerticalAlignment(Like->GetVerticalAlignment());
		}
	}

	static UTextBlock* MakeText(UWidgetTree& Tree, const FText& Text, const UTextBlock& Like)
	{
		UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
		Block->SetText(Text);
		Block->SetFont(Like.GetFont());
		Block->SetColorAndOpacity(Like.GetColorAndOpacity());
		return Block;
	}

	static UButton* MakeButton(UWidgetTree& Tree, UHorizontalBox& Row, FName Name, const FText& Text,
		const UButton& Like, const UTextBlock& LikeText)
	{
		UButton* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
		Button->SetStyle(Like.GetStyle());
		Button->SetBackgroundColor(Like.GetBackgroundColor());
		Button->SetColorAndOpacity(Like.GetColorAndOpacity());
		UButtonSlot* Inner = Cast<UButtonSlot>(Button->AddChild(MakeText(Tree, Text, LikeText)));
		if (const UButtonSlot* From = Cast<UButtonSlot>(LikeText.Slot); From && Inner)
		{
			Inner->SetPadding(From->GetPadding());
			Inner->SetHorizontalAlignment(From->GetHorizontalAlignment());
			Inner->SetVerticalAlignment(From->GetVerticalAlignment());
		}
		CopySlot(Row.AddChildToHorizontalBox(Button), &Like);
		return Button;
	}
}

void URixeMenuButtonsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get())
	{
		WidgetAddedHandle = Viewport->OnWidgetAdded.AddUObject(this, &URixeMenuButtonsSubsystem::HandleWidgetAdded);
	}
}

void URixeMenuButtonsSubsystem::Deinitialize()
{
	if (UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get())
	{
		Viewport->OnWidgetAdded.Remove(WidgetAddedHandle);
	}
	Super::Deinitialize();
}

void URixeMenuButtonsSubsystem::HandleWidgetAdded(UWidget* Widget, ULocalPlayer* Player)
{
	// The event is engine wide: with several players in the editor, each game only handles its own menu.
	UUserWidget* Menu = Cast<UUserWidget>(Widget);
	if (Menu && Menu->GetGameInstance() == GetGameInstance())
	{
		AddToMenu(Menu);
		RixePresentation::Apply(*Menu);
	}
}

bool URixeMenuButtonsSubsystem::AddToMenu(UUserWidget* Menu)
{
	if (!Menu || !Menu->WidgetTree || Menu->GetClass()->GetName() != TEXT("WBP_RixeMenu_C"))
	{
		return false;
	}
	UWidgetTree& Tree = *Menu->WidgetTree;
	UVerticalBox* Page = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PagePlay")));
	const UWidget* JoinRow = Tree.FindWidget(TEXT("RowJoin"));
	const UTextBlock* JoinLabel = Cast<UTextBlock>(Tree.FindWidget(TEXT("RowJoin_Lbl")));
	const UButton* JoinButton = Cast<UButton>(Tree.FindWidget(TEXT("BtnJoin")));
	const UTextBlock* JoinText = Cast<UTextBlock>(Tree.FindWidget(TEXT("BtnJoin_Txt")));
	if (!Page || !JoinRow || !JoinLabel || !JoinButton || !JoinText || Tree.FindWidget(TEXT("RixeRowSocial")))
	{
		return false;
	}

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowSocial"));
	UTextBlock* Label = RixeMenuButtons::MakeText(Tree, LOCTEXT("RowLabel", "Entre amis"), *JoinLabel);
	Label->SetMinDesiredWidth(JoinLabel->GetMinDesiredWidth());
	RixeMenuButtons::CopySlot(Row->AddChildToHorizontalBox(Label), JoinLabel);
	UButton* Friends = RixeMenuButtons::MakeButton(Tree, *Row, TEXT("RixeBtnFriends"), LOCTEXT("Friends", "Amis"),
		*JoinButton, *JoinText);
	Friends->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenFriends);
	UButton* Private = RixeMenuButtons::MakeButton(Tree, *Row, TEXT("RixeBtnPrivate"), LOCTEXT("Private", "Partie privée"),
		*JoinButton, *JoinText);
	Private->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenPrivateMatch);

	// The row goes at the end of the multiplayer section, before the training one. A vertical box cannot insert into a
	// live menu: take off what follows, append the row, put the rest back.
	const int32 At = Page->GetChildIndex(Tree.FindWidget(TEXT("HdrRange")));
	TArray<TPair<UWidget*, const UVerticalBoxSlot*>> After;
	while (At != INDEX_NONE && At < Page->GetChildrenCount())
	{
		UWidget* Child = Page->GetChildAt(At);
		After.Emplace(Child, Cast<UVerticalBoxSlot>(Child->Slot));
		Page->RemoveChildAt(At);
	}
	RixeMenuButtons::Append(Page, Row, Cast<UVerticalBoxSlot>(JoinRow->Slot));
	for (const TPair<UWidget*, const UVerticalBoxSlot*>& Entry : After)
	{
		RixeMenuButtons::Append(Page, Entry.Key, Entry.Value);
	}
	// The map choice sits just above the host button.
	UWidget* HostRow = Tree.FindWidget(TEXT("BtnHost"));
	while (HostRow && HostRow->GetParent() && HostRow->GetParent() != Page)
	{
		HostRow = HostRow->GetParent();
	}
	const int32 HostAt = HostRow ? Page->GetChildIndex(HostRow) : INDEX_NONE;
	if (HostAt != INDEX_NONE)
	{
		UHorizontalBox* MapRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowMap"));
		UTextBlock* MapLabel = RixeMenuButtons::MakeText(Tree, LOCTEXT("MapLabel", "Carte"), *JoinLabel);
		MapLabel->SetMinDesiredWidth(JoinLabel->GetMinDesiredWidth());
		RixeMenuButtons::CopySlot(MapRow->AddChildToHorizontalBox(MapLabel), JoinLabel);
		MapButtons[0] = RixeMenuButtons::MakeButton(Tree, *MapRow, TEXT("RixeBtnMapArena"), LOCTEXT("Arena", "Arène"),
			*JoinButton, *JoinText);
		MapButtons[0]->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ChooseArena);
		MapButtons[1] = RixeMenuButtons::MakeButton(Tree, *MapRow, TEXT("RixeBtnMapDepot"), LOCTEXT("Depot", "Dépôt"),
			*JoinButton, *JoinText);
		MapButtons[1]->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ChooseDepot);
		ShowChosenMap();

		TArray<TPair<UWidget*, const UVerticalBoxSlot*>> Below;
		while (HostAt < Page->GetChildrenCount())
		{
			UWidget* Child = Page->GetChildAt(HostAt);
			Below.Emplace(Child, Cast<UVerticalBoxSlot>(Child->Slot));
			Page->RemoveChildAt(HostAt);
		}
		RixeMenuButtons::Append(Page, MapRow, Cast<UVerticalBoxSlot>(JoinRow->Slot));
		for (const TPair<UWidget*, const UVerticalBoxSlot*>& Entry : Below)
		{
			RixeMenuButtons::Append(Page, Entry.Key, Entry.Value);
		}
	}
	// The sound screen (spec 77 and 76) sits under the volume slider of the Audio tab.
	UWidget* VolumeRow = Tree.FindWidget(TEXT("SldVol"));
	while (VolumeRow && VolumeRow->GetParent() && !VolumeRow->GetParent()->IsA<UVerticalBox>())
	{
		VolumeRow = VolumeRow->GetParent();
	}
	if (UVerticalBox* AudioPage = VolumeRow ? Cast<UVerticalBox>(VolumeRow->GetParent()) : nullptr)
	{
		UHorizontalBox* SoundRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowSounds"));
		UButton* Sounds = RixeMenuButtons::MakeButton(Tree, *SoundRow, TEXT("RixeBtnSounds"), LOCTEXT("Sounds", "Sons et indicateur"),
			*JoinButton, *JoinText);
		Sounds->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenSounds);
		RixeMenuButtons::Append(AudioPage, SoundRow, Cast<UVerticalBoxSlot>(VolumeRow->Slot));
	}
	// The crosshair (spec 21) and loading-screen (spec 72) screens sit at the end of the Graphics tab.
	if (UVerticalBox* GraphicsPage = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PageGfx"))))
	{
		UHorizontalBox* CrosshairRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowCrosshair"));
		UButton* Crosshair = RixeMenuButtons::MakeButton(Tree, *CrosshairRow, TEXT("RixeBtnCrosshair"),
			LOCTEXT("Crosshair", "Réticule"), *JoinButton, *JoinText);
		Crosshair->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenCrosshair);
		UButton* Loading = RixeMenuButtons::MakeButton(Tree, *CrosshairRow, TEXT("RixeBtnLoading"),
			LOCTEXT("LoadingScreen", "Écran de chargement"), *JoinButton, *JoinText);
		Loading->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenLoadingScreen);
		RixeMenuButtons::Append(GraphicsPage, CrosshairRow, Cast<UVerticalBoxSlot>(JoinRow->Slot));
	}
	// The team colour screen (spec 88) sits at the end of the graphics page.
	if (UVerticalBox* GraphicsPage = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PageGfx"))))
	{
		UHorizontalBox* ColourRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowColours"));
		UButton* Colours = RixeMenuButtons::MakeButton(Tree, *ColourRow, TEXT("RixeBtnColours"),
			LOCTEXT("Colours", "Couleurs d'équipe"), *JoinButton, *JoinText);
		Colours->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenColours);
		RixeMenuButtons::Append(GraphicsPage, ColourRow, Cast<UVerticalBoxSlot>(JoinRow->Slot));
	}
	return true;
}

const FString& URixeMenuButtonsSubsystem::GetHostMap() const
{
	return RixeMenuButtons::HostMaps[HostMapIndex];
}

FName URixeMenuButtonsSubsystem::HostMapName(const UObject* WorldContext)
{
	const UGameInstance* Game = UGameplayStatics::GetGameInstance(WorldContext);
	const URixeMenuButtonsSubsystem* Menu = Game ? Game->GetSubsystem<URixeMenuButtonsSubsystem>() : nullptr;
	return FName(*(Menu ? Menu->GetHostMap() : RixeMenuButtons::HostMaps[0]));
}

void URixeMenuButtonsSubsystem::ChooseArena()
{
	ChooseMap(0);
}

void URixeMenuButtonsSubsystem::ChooseDepot()
{
	ChooseMap(1);
}

void URixeMenuButtonsSubsystem::ChooseMap(int32 Index)
{
	HostMapIndex = Index;
	ShowChosenMap();
}

void URixeMenuButtonsSubsystem::ShowChosenMap()
{
	for (int32 i = 0; i < UE_ARRAY_COUNT(MapButtons); ++i)
	{
		if (UButton* Button = MapButtons[i].Get())
		{
			// The other map is dimmed.
			Button->SetRenderOpacity(i == HostMapIndex ? 1.f : 0.45f);
		}
	}
}

void URixeMenuButtonsSubsystem::OpenSounds()
{
	if (URixeAudioSubsystem* Audio = GetGameInstance()->GetSubsystem<URixeAudioSubsystem>())
	{
		Audio->OpenSoundPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenCrosshair()
{
	const ULocalPlayer* Player = GetGameInstance()->GetFirstGamePlayer();
	if (URixeCrosshairSubsystem* Sub = Player ? Player->GetSubsystem<URixeCrosshairSubsystem>() : nullptr)
	{
		Sub->OpenPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenLoadingScreen()
{
	if (URixeLoadingScreenSubsystem* Loading = GetGameInstance()->GetSubsystem<URixeLoadingScreenSubsystem>())
	{
		Loading->OpenPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenColours()
{
	if (URixeTeamColoursSubsystem* Colours = GetGameInstance()->GetSubsystem<URixeTeamColoursSubsystem>())
	{
		Colours->OpenPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenFriends()
{
	if (URixeLocalProfileSubsystem* Profile = GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>())
	{
		Profile->OpenFriendsPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenPrivateMatch()
{
	if (URixePrivateCodeSubsystem* Codes = GetGameInstance()->GetSubsystem<URixePrivateCodeSubsystem>())
	{
		Codes->OpenConnectPanel(FString());
	}
}

#undef LOCTEXT_NAMESPACE
