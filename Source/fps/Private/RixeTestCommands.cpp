// RIXE test-only console commands (not compiled in Shipping). They drive hosting, joining and moderation from
// the command line (-ExecCmds) so a headless host (VM, -nullrhi) and a client can be tested without typing.
//   rixe.test.report [S]      every S s (default 5) logs the map, the local pawn, its place and view and the widgets on screen; a host
//                             also logs every player's pawn and team (checks what survives a match restart).
//   rixe.test.restartonjoin S [S ...]  host: restarts the match S s after each accepted login, the next S for each next login
//                             (negative: no restart). A player then joins just before or during a restart, on purpose
//                             (Tools/packaged_join_restart_test.py).
//   rixe.test.where [S]       every S s (default 0.1) logs, in one line, the clock of the PC, the world time and what this machine
//                             has of each character (network id, team, health, weapon, place; "o": the one of this player) and of each
//                             door (open, how far), movable prop (place) and weapon on the map (shown or taken). Tools/net_convergence_test.py compares the host with the players.
//                             Compiled only with RIXE_TEST_AIM=1: a player could read where every enemy is.
//   rixe.test.fetch [S]       host: every S s (default 3), puts the next living player on the next weapon that lies on the map
//                             and is not taken. The rest is the game's own way of taking it. Only with RIXE_TEST_AIM=1.
//   rixe.test.meet [S]        host: every S s (default 5), puts each living player who sees no enemy in front of a living enemy, so that
//                             rixe.test.aim, which does not walk, has somebody to shoot at. The shots are the player's own. Only with RIXE_TEST_AIM=1.
//   rixe.test.ping KIND [S] [N]  player: asks the server for a team ping of this kind (0 auto, 1 here, 2 enemy, 3 danger, 4 help,
//                             5 regroup, 6 defend), N times (default 1), one every S s (default 1; 0 = all at once). It skips the
//                             limit of the player's own machine, so the server's limit is what is tested.
//   rixe.test.rename N NAME  player: once in a match, asks N times (one per second) to be renamed NAME1, NAME2...
//                             (checks the server's name rules; NAME may contain ':', never ',').
//   rixe.test.chat [delay] /cmd  runs a chat command after delay seconds and logs the note the player would see.
//   rixe.test.connecthost [R] [ADDRESS]  host: reopens the current map as a listen server, creates a connection
//                             code for ADDRESS (default 127.0.0.1) and writes it to rixe_code.txt;
//                             with R > 0, revokes it R s later.
//   rixe.test.connectjoin [S] player: S s after the command, joins with the code of rixe_code.txt and logs the
//                             message the player would see.
//   rixe.test.ui STEP ; STEP ; ...  uses the menus like a player: every step goes through the mouse and keyboard input of Slate, and only
//                             on what is on screen and not covered. A step is tried again for 30 s, then "FAILED" is logged and the rest is left out.
//                             Steps: menu (opens it) | click TARGET | type N TEXT (replaces the text of the Nth text box on screen) | press KEY |
//                             until TEXT (waits up to 90 s for a text that contains TEXT) | prefs (logs the crosshair and the sound choices) |
//                             file PATH (waits up to 90 s for the file, so that a script can look at the game first) | run COMMAND (console).
//                             TARGET: the text of a button (or its beginning and a *), #NAME (widget of the menu) or @ACTION (first key box of that action).
//   rixe.test.lobby host GUNGAME MEMBERS ROUNDS  from the home screen: picks the mode and Depot, creates the private
//                             lobby, writes its code (127.0.0.1) to rixe_code.txt, gets ready and launches once MEMBERS
//                             players are ready. After ROUNDS matches it goes home, then plays the other mode alone.
//   rixe.test.lobby guest     logs each lobby it reaches (mode, members) and gets ready; join with rixe.test.connectjoin.
//   rixe.test.whenplayer NAME /cmd  host: once the remote player NAME has a pawn, runs the chat command, then logs
//                             whether that pawn is gone and how many pawns of its class have no controller.
//   rixe.test.after S COMMAND  runs any console command S s after the local player has a pawn, for example
//                             "rixe.test.after 2 Input.+key RightMouseButton 1" to hold the aim button.
//   rixe.test.whenretry COMMAND  player: after a lost match, runs a console command once, while a new connection is
//                             being tried, for example "rixe.test.whenretry open MAP?listen".
//   rixe.test.fov [DEGREES]  with DEGREES, sets the player's field of view like the menu does and saves it; then logs the value,
//                             the camera's field and what the screen really shows (sideways and in height).
//   rixe.test.display [MODE X Y | keep | revert]  tries a display (MODE: windowed, borderless or fullscreen) like the graphics
//                             screen, or answers its question; then logs the display, the saved settings and whether it waits.
//   rixe.test.sprint [0|1]   with 0 or 1, chooses "hold" or "one press" like the menu does and saves it; then logs the choice,
//                             whether the sprint is held for the player, whether the character sprints, and its speed.
//   rixe.test.model GROUP [N]  presses the menu's button that changes the look of the rifle (0), SMG (1) or pistol (2) N times
//                             (default 1), then logs the models the local player's weapons show.
//   rixe.test.motion [0|1] [S]  with 0 or 1, chooses the normal or the reduced movement of the weapon like the menu does and
//                             saves it; then logs how far the arms, the camera and the hand moved during S s (default 2).
//   rixe.test.colours [PRESET [ALLY ENEMY]]  with PRESET (0 official to 4 custom, ALLY and ENEMY hues in degrees), chooses the
//                             team colours like the menu does and saves them; half a second later logs the choice and every
//                             colour the characters, the overhead bars (shown, then hidden) and the team labels of the HUD
//                             really have.
//   rixe.test.tap KEY [S]    presses KEY once and lets it go S s later (default 0.1). Input.+key presses it again every frame.
//   rixe.test.tap AXIS S V   holds a stick of the gamepad at V (-1 to 1) for S seconds, for example Gamepad_RightX 1 0.9.
//   rixe.test.keys [ACTION KEY|default]  opens the menu on its keys tab; with ACTION, chooses KEY in the first box of that
//                             action, or clicks its "Defaut" button; half a second later logs which actions share a key,
//                             which ones have the button, and the warning.
//   rixe.test.aim [S]        for S s (default 600) after the local player has a pawn, turns to the nearest visible
//                             living enemy and clicks the fire button, so kills come from real shots; every 5 s logs
//                             the server's kill count and the career counters (kills, xp, matches, wins).
//                             Compiled only with RIXE_TEST_AIM=1 (see below): published test builds are Development.
//   rixe.test.hurt NAME S [D] [T]  host: S s after the remote player NAME has a pawn, a living enemy of that player takes
//                             D health (default 10) from it, in T lives (default 1). Compiled only with RIXE_TEST_AIM=1.
//   rixe.test.leavehurt S     player: leaves the match S s after its first loss of health in it.
//   rixe.test.datapage M [PATH [FOLDER]]  once M more matches are in the career, opens "Mes donnees", logs its level text,
//                             saves a screenshot to PATH if given, and closes it. With FOLDER, chooses that folder and
//                             presses the button of the readable export with the mouse, then logs the answer of the page.
#include "CoreMinimal.h"

// Off unless the build asks for it (UnrealBuildTool -ProjectDefine:RIXE_TEST_AIM=1). Never publish such a build:
// anyone could start the aim from the command line.
#ifndef RIXE_TEST_AIM
#define RIXE_TEST_AIM 0
#endif

#if !UE_BUILD_SHIPPING
#include "RixePrivateCodeSubsystem.h"
#include "RixeAudio.h"
#include "RixeCareerStats.h"
#include "RixeCrosshair.h"
#include "RixeDoor.h"
#include "RixeSharedPickups.h"
#include "RixeFieldOfView.h"
#include "RixeFriendsPanel.h"
#include "RixeGraphicsPresets.h"
#include "RixeGunGameDirector.h"
#include "RixeKeyBindings.h"
#include "RixeLobby.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeMatchHistoryPanel.h"
#include "RixeMenuButtons.h"
#include "RixePlayerState.h"
#include "RixeMatchClock.h"
#include "RixeCharacter.h"
#include "RixeReflect.h"
#include "RixeSavePanel.h"
#include "RixeScoreboard.h"
#include "RixeSoundPrefs.h"
#include "RixeSprintToggle.h"
#include "RixeTeamColours.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/InputKeySelector.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "Containers/Ticker.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetDriver.h"
#include "Engine/PackageMapClient.h"
#include "Engine/PendingNetGame.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameModeBase.h"
#include "Layout/WidgetPath.h"
#include "SceneView.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeTest, Log, All);

namespace RixeTest
{
static constexpr double MaxWaitSeconds = 180.0;

static FString CodeFile()
{
	return FPaths::Combine(FPaths::ProjectLogDir(), TEXT("rixe_code.txt"));
}

static void Chat(const TArray<FString>& Args, UWorld* World)
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	double Delay = 0.0;
	TArray<FString> Rest = Args;
	if (Rest.Num() > 0 && Rest[0].IsNumeric())
	{
		Delay = FCString::Atod(*Rest[0]);
		Rest.RemoveAt(0);
	}
	const FString Msg = FString::Join(Rest, TEXT(" "));
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Msg, Delay, Start](float)
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI || FPlatformTime::Seconds() - Start > MaxWaitSeconds + Delay)
		{
			return false;
		}
		if (FPlatformTime::Seconds() - Start < Delay || !GI->GetFirstLocalPlayerController())
		{
			return true;
		}
		FString Note;
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		const bool bHandled = Codes && Codes->HandleChatCommand(Msg, Note);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.chat %s: %s"), *Msg, bHandled ? *Note : TEXT("(not handled)"));
		return false;
	}), 1.0f);
}

/** Runs Step every second for at most MaxWaitSeconds, until it returns true. */
static void Every(UWorld* World, TFunction<bool(UGameInstance*)> Step)
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Start, Step](float)
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI || FPlatformTime::Seconds() - Start > MaxWaitSeconds)
		{
			return false;
		}
		return !Step(GI);
	}), 1.0f);
}

static void After(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 2 || !Args[0].IsNumeric() || !World)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.after SECONDS COMMAND ..."));
		return;
	}
	const double Delay = FCString::Atod(*Args[0]);
	const FString Command = FString::Join(TArrayView<const FString>(Args).RightChop(1), TEXT(" "));
	TWeakObjectPtr<UGameInstance> WeakGI = World->GetGameInstance();
	const double Start = FPlatformTime::Seconds();
	double PawnTime = -1.0;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Command, Delay, Start, PawnTime](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		const double Now = FPlatformTime::Seconds();
		if (!GI || (PawnTime < 0.0 && Now - Start > MaxWaitSeconds))
		{
			return false;
		}
		const APlayerController* PC = GI->GetFirstLocalPlayerController();
		if (PawnTime < 0.0 && PC && PC->GetPawn())
		{
			PawnTime = Now;
		}
		if (PawnTime < 0.0 || Now - PawnTime < Delay)
		{
			return true;
		}
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.after %.1f: %s"), Delay, *Command);
		GEngine->Exec(GI->GetWorld(), *Command);
		return false;
	}), 0.1f);
}

/** Restarts the match like the end of a match does: through RestartMatch of the match rules of the map. */
static void RestartNow(UWorld* World)
{
	for (AActor* Actor : TActorRange<AActor>(World))
	{
		UFunction* Restart = Actor->FindFunction(TEXT("RestartMatch"));
		if (Restart && Restart->ParmsSize == 0)
		{
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.restartonjoin: restart"));
			Actor->ProcessEvent(Restart, nullptr);
			return;
		}
	}
	UE_LOG(LogRixeTest, Error, TEXT("rixe.test.restartonjoin: no match rules"));
}

static void RestartOnJoin(const TArray<FString>& Args, UWorld* World)
{
	TArray<float> Delays;
	for (const FString& Arg : Args)
	{
		Delays.Add(FCString::Atof(*Arg));
	}
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	int32 Logins = 0;
	FGameModeEvents::OnGameModePreLoginEvent().AddLambda([Delays, WeakGI, Logins](AGameModeBase*, const FUniqueNetIdRepl&, FString& Error) mutable
	{
		if (!Error.IsEmpty() || Logins >= Delays.Num())
		{
			return;
		}
		const float Delay = Delays[Logins++];
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.restartonjoin: login %d, restart after %.2f s"), Logins, Delay);
		if (Delay >= 0.f)
		{
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI](float)
			{
				if (UGameInstance* GI = WeakGI.Get(); GI && GI->GetWorld())
				{
					RestartNow(GI->GetWorld());
				}
				return false;
			}), Delay);
		}
	});
}

static FAutoConsoleCommandWithWorldAndArgs RestartOnJoinCmd(TEXT("rixe.test.restartonjoin"),
	TEXT("Test only: host: restart the match S s after each accepted login (negative: no restart). Args: S [S ...]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RestartOnJoin));

static void WhenRetry(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 1 || !World)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.whenretry COMMAND ..."));
		return;
	}
	const FString Command = FString::Join(Args, TEXT(" "));
	TWeakObjectPtr<UGameInstance> WeakGI = World->GetGameInstance();
	bool bWasInMatch = false;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Command, bWasInMatch](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI)
		{
			return false;
		}
		const FWorldContext* Context = GI->GetWorldContext();
		UWorld* W = Context ? Context->World() : nullptr;
		const UNetDriver* Driver = W ? W->GetNetDriver() : nullptr;
		bWasInMatch |= Driver && Driver->GetNetMode() == NM_Client;
		if (!W || Driver || !bWasInMatch || !Context->PendingNetGame)
		{
			return true;
		}
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.whenretry: %s"), *Command);
		GEngine->Exec(W, *Command);
		return false;
	}), 0.1f);
}

static void WhenPlayer(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 2 || !World)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.whenplayer NAME /command ..."));
		return;
	}
	const FString Name = Args[0];
	const FString Msg = FString::Join(TArrayView<const FString>(Args).RightChop(1), TEXT(" "));
	TWeakObjectPtr<UGameInstance> WeakGI = World->GetGameInstance();
	TWeakObjectPtr<APawn> Target;
	TWeakObjectPtr<UClass> PawnClass;
	int32 Seen = 0;
	int32 After = -1;	// seconds since the command ran
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Name, Msg, Target, PawnClass, Seen, After, Start](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		UWorld* W = GI ? GI->GetWorld() : nullptr;
		if (!GI || FPlatformTime::Seconds() - Start > 900.0)	// several clients start one after the other
		{
			return false;
		}
		if (!W)
		{
			return true;
		}
		if (After >= 0)
		{
			if (++After < 8)	// past the respawn delay
			{
				return true;
			}
			int32 Loose = 0;
			for (TActorIterator<APawn> It(W); It; ++It)
			{
				Loose += It->GetClass() == PawnClass.Get() && !It->GetController() && !It->IsHidden() ? 1 : 0;
			}
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.whenplayer %s: pawn %s, uncontrolled=%d"), *Name,
				Target.IsValid() ? TEXT("still there") : TEXT("gone"), Loose);
			return false;
		}
		APawn* Pawn = nullptr;
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (PC && !PC->IsLocalController() && PC->PlayerState && PC->PlayerState->GetPlayerName() == Name)
			{
				Pawn = PC->GetPawn();
			}
		}
		if (!Pawn || ++Seen < 4)
		{
			return true;
		}
		Target = Pawn;
		PawnClass = Pawn->GetClass();
		FString Note;
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		const bool bHandled = Codes && Codes->HandleChatCommand(Msg, Note);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.whenplayer %s: %s -> %s"), *Name, *Msg, bHandled ? *Note : TEXT("(not handled)"));
		After = 0;
		return true;
	}), 1.0f);
}

/** The Blueprint team variable of a pawn (0 red, 1 blue), or -1. */
static int32 TeamOf(const APawn* Pawn)
{
	const FByteProperty* Prop = Pawn ? FindFProperty<FByteProperty>(Pawn->GetClass(), TEXT("Team Byte")) : nullptr;
	return Prop ? Prop->GetPropertyValue_InContainer(Pawn) : -1;
}

/** 1 when the mesh plays the animations this weapon asks for ("On Weapon Activated" of BP_ShooterCharacter sets them). */
static bool HasWeaponPose(const USkeletalMeshComponent* Mesh, const AActor* Weapon, const TCHAR* Variable)
{
	const FClassProperty* Wanted = Weapon ? FindFProperty<FClassProperty>(Weapon->GetClass(), Variable) : nullptr;
	const UObject* Class = Wanted ? Wanted->GetObjectPropertyValue_InContainer(Weapon) : nullptr;
	return Class && Mesh && Mesh->GetAnimInstance() && Mesh->GetAnimInstance()->GetClass() == Class;
}

/** What each living player holds and shows: the arms and the ammunition need a weapon that told its pawn (Tools/respawn_weapon_test.py). */
static void ReportHands(UWorld* W)
{
	for (const ACharacter* Pawn : TActorRange<ACharacter>(W))
	{
		const FObjectPropertyBase* Current = FindFProperty<FObjectPropertyBase>(Pawn->GetClass(), TEXT("Current Weapon"));
		const FObjectPropertyBase* View = FindFProperty<FObjectPropertyBase>(Pawn->GetClass(), TEXT("FirstPersonMesh"));
		const FNumericProperty* Health = FindFProperty<FNumericProperty>(Pawn->GetClass(), TEXT("Current HP"));
		if (!Current || !View || !Health || !Pawn->GetPlayerState())
		{
			continue;
		}
		const void* Value = Health->ContainerPtrToValuePtr<void>(Pawn);
		const double HP = Health->IsFloatingPoint() ? Health->GetFloatingPointPropertyValue(Value) : static_cast<double>(Health->GetSignedIntPropertyValue(Value));
		const AActor* Weapon = Cast<AActor>(Current->GetObjectPropertyValue_InContainer(Pawn));
		const USkeletalMeshComponent* Arms = Cast<USkeletalMeshComponent>(View->GetObjectPropertyValue_InContainer(Pawn));
		UE_LOG(LogRixeTest, Log, TEXT("Hands: %s pawn=%u local=%d alive=%d weapon=%s owned=%d shown=%d arms=%d body=%d"),
			*Pawn->GetPlayerState()->GetPlayerName(), Pawn->GetUniqueID(), Pawn->IsLocallyControlled(), HP > 0.0,
			Weapon ? *Weapon->GetClass()->GetName() : TEXT("none"), Weapon && Weapon->GetOwner() == Pawn, Weapon && !Weapon->IsHidden(),
			HasWeaponPose(Arms, Weapon, TEXT("First Person Anim Instance")), HasWeaponPose(Pawn->GetMesh(), Weapon, TEXT("Third Person Anim Instance")));
	}
}

static void ReportOnce(UWorld* W)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W, Widgets, UUserWidget::StaticClass(), true);
	TMap<FString, int32> Counts;
	for (const UUserWidget* Widget : Widgets)
	{
		++Counts.FindOrAdd(Widget->GetClass()->GetName());
	}
	Counts.KeySort(TLess<FString>());
	TArray<FString> Parts;
	for (const TPair<FString, int32>& Pair : Counts)
	{
		Parts.Add(FString::Printf(TEXT("%s=%d"), *Pair.Key, Pair.Value));
	}
	const APlayerController* Local = W->GetGameInstance()->GetFirstLocalPlayerController();
	// Where the player stands and looks: compared with the server's "Spawn:" lines (Tools/match_rules_test.py).
	const FString Place = Local && Local->GetPawn()
		? FString::Printf(TEXT("%.0f,%.0f,%.0f"), Local->GetPawn()->GetActorLocation().X, Local->GetPawn()->GetActorLocation().Y,
			FRotator::NormalizeAxis(Local->GetControlRotation().Yaw))
		: FString(TEXT("none"));
	ReportHands(W);
	if (W->GetNetMode() == NM_Client)
	{
		// A client has one controller, its own: another one is a leftover of a match restart.
		for (const APlayerController* PC : TActorRange<APlayerController>(W))
		{
			int32 Shown = 0;
			for (const UUserWidget* Widget : Widgets)
			{
				Shown += Widget->GetOwningPlayer() == PC ? 1 : 0;
			}
			UE_LOG(LogRixeTest, Log, TEXT("Controller: %s player=%d play=%d pawn=%d widgets=%d"), *PC->GetName(),
				PC->Player != nullptr, PC->HasActorBegunPlay(), PC->GetPawn() != nullptr, Shown);
		}
	}
	const TCHAR* Mode = W->GetNetMode() == NM_Client ? TEXT("client") : (W->GetNetMode() == NM_ListenServer ? TEXT("host") : TEXT("alone"));
	UE_LOG(LogRixeTest, Log, TEXT("Report: world=%u mode=%s map=%s time=%.0f pawn=%s team=%d widgets[%s] at=%s"),
		W->GetUniqueID(), Mode, *W->GetMapName(), W->GetTimeSeconds(),
		Local && Local->GetPawn() ? *Local->GetPawn()->GetClass()->GetName() : TEXT("none"),
		TeamOf(Local ? Local->GetPawn() : nullptr), *FString::Join(Parts, TEXT(" ")), *Place);
	if (W->GetNetMode() == NM_Client)
	{
		return;
	}
	TArray<FString> Players;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (PC)
		{
			Players.Add(FString::Printf(TEXT("%s:%s:team%d"), PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("?"),
				PC->GetPawn() ? TEXT("pawn") : TEXT("nopawn"), TeamOf(PC->GetPawn())));
		}
	}
	UE_LOG(LogRixeTest, Log, TEXT("Report: players=%d [%s]"), Players.Num(), *FString::Join(Players, TEXT(" ")));
}

/** Runs Do(world) every Interval seconds, in each match until the game closes. */
static void Every(UWorld* World, float Interval, void (*Do)(UWorld*))
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Do](float)
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI)
		{
			return false;
		}
		if (UWorld* W = GI->GetWorld())
		{
			Do(W);
		}
		return true;
	}), Interval);
}

static void Report(const TArray<FString>& Args, UWorld* World)
{
	Every(World, Args.Num() > 0 ? FMath::Max(1.f, FCString::Atof(*Args[0])) : 5.f, &ReportOnce);
}

static void ConnectHost(const TArray<FString>& Args, UWorld* World)
{
	const double RevokeAfter = Args.Num() > 0 ? FCString::Atod(*Args[0]) : 0.0;
	const FString Address = Args.Num() > 1 ? Args[1] : FString(TEXT("127.0.0.1"));
	IFileManager::Get().Delete(*CodeFile(), false, false, true);
	int32 Stage = 0;	// 0: open the listen server, 1: create the code, 2: wait before revoking
	double CreatedAt = 0.0;
	Every(World, [RevokeAfter, Address, Stage, CreatedAt](UGameInstance* GI) mutable
	{
		UWorld* W = GI->GetWorld();
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		if (!W || !Codes || !W->HasBegunPlay())
		{
			return false;
		}
		if (Stage == 0)
		{
			GEngine->Exec(W, *FString::Printf(TEXT("open %s?listen"), *W->GetOutermost()->GetName()));
			Stage = 1;
			return false;
		}
		if (Stage == 1)
		{
			if (W->GetNetMode() != NM_ListenServer)
			{
				return false;
			}
			const bool bCreated = Codes->CreateConnectCode(30, URixePrivateCodeSubsystem::DefaultGuestSeats, Address);
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.connecthost: %s"), *Codes->GetLastMessage());
			if (!bCreated)
			{
				return true;
			}
			FFileHelper::SaveStringToFile(Codes->GetConnectCode(), *CodeFile());
			CreatedAt = FPlatformTime::Seconds();
			Stage = 2;
			return RevokeAfter <= 0.0;
		}
		if (FPlatformTime::Seconds() - CreatedAt < RevokeAfter)
		{
			return false;
		}
		Codes->RevokeConnectCode();
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.connecthost: code revoked"));
		return true;
	});
}

static void ConnectJoin(const TArray<FString>& Args, UWorld* World)
{
	const double Delay = Args.Num() > 0 ? FCString::Atod(*Args[0]) : 0.0;
	const double Start = FPlatformTime::Seconds();
	Every(World, [Delay, Start](UGameInstance* GI)
	{
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		FString Code;
		if (!Codes || !GI->GetFirstLocalPlayerController() || FPlatformTime::Seconds() - Start < Delay
			|| !FFileHelper::LoadFileToString(Code, *CodeFile()))
		{
			return false;
		}
		const bool bJoining = Codes->JoinConnectCode(Code);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.connectjoin: %s (%s)"), bJoining ? TEXT("joining") : TEXT("refused"), *Codes->GetLastMessage());
		return true;
	});
}

static FAutoConsoleCommandWithWorldAndArgs ConnectHostCmd(TEXT("rixe.test.connecthost"),
	TEXT("Test only: host, create a connection code and write it to Saved/Logs/rixe_code.txt. Args: [revoke after s] [address]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ConnectHost));

static FAutoConsoleCommandWithWorldAndArgs ConnectJoinCmd(TEXT("rixe.test.connectjoin"),
	TEXT("Test only: join with the connection code of Saved/Logs/rixe_code.txt. Args: [delay s]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ConnectJoin));

static void Press(URixeMenuButtonsSubsystem* Menu, const TCHAR* Handler)
{
	UFunction* Fn = Menu->FindFunction(Handler);
	if (Fn && Fn->ParmsSize == 0)
	{
		Menu->ProcessEvent(Fn, nullptr);
	}
	else
	{
		UE_LOG(LogRixeTest, Error, TEXT("rixe.test.lobby: no handler %s"), Handler);
	}
}

struct FLobbyRun
{
	bool bHost = false, bGunGame = false, bCreated = false, bCode = false, bLeft = false, bRotate = false;
	int32 Members = 1, Rounds = 1, Launched = 0;
	TWeakObjectPtr<UWorld> Seen, Left;
};

static void LobbyStep(UGameInstance* GI, FLobbyRun& Run)
{
	UWorld* W = GI->GetWorld();
	URixeMenuButtonsSubsystem* Menu = GI->GetSubsystem<URixeMenuButtonsSubsystem>();
	if (!W || !Menu || !W->HasBegunPlay() || !GI->GetFirstLocalPlayerController())
	{
		return;
	}
	if (Run.bHost && !Run.bCreated && W->GetNetMode() == NM_Standalone && W->URL.HasOption(TEXT("RixeHome")))
	{
		Press(Menu, Run.bGunGame ? TEXT("ChooseGunGame") : TEXT("ChooseTeamMatch"));
		Press(Menu, TEXT("ChooseDepot"));
		Run.bCreated = true;
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.lobby: home, creating %s"), *Menu->GetHostUrl());
		Press(Menu, TEXT("CreateLobby"));
		return;
	}
	ARixeLobbyState* Lobby = W->GetGameState<ARixeLobbyState>();
	ARixeLobbyMember* Me = GI->GetFirstLocalPlayerController()->GetPlayerState<ARixeLobbyMember>();
	if (!Lobby || !Me || Lobby->bLaunching)
	{
		return;
	}
	if (Run.Left == W || (Run.bLeft && Run.Launched >= Run.Rounds))
	{
		return;
	}
	if (Run.Seen != W)
	{
		Run.Seen = W;
		if (Run.bHost && Run.bRotate && Run.Launched == 0 && !Lobby->bAutoRotation)
			if (auto* Mode = W->GetAuthGameMode<ARixeLobbyMode>()) Mode->ToggleRotation();
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.lobby: in lobby, gungame %d, map %s"), Lobby->bGunGame ? 1 : 0, *Lobby->MapPackage());
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.playlist: selected %s, gungame %d, rotation %d, revision %d"),
			*Lobby->SelectedMapPackage(), Lobby->bGunGame ? 1 : 0, Lobby->bAutoRotation ? 1 : 0, Lobby->PlaylistRevision);
	}
	if (Run.bHost && !Run.bCode)
	{
		URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
		Run.bCode = Codes && Codes->CreateConnectCode(60, URixePrivateCodeSubsystem::DefaultGuestSeats, TEXT("127.0.0.1"))
			&& FFileHelper::SaveStringToFile(Codes->GetConnectCode(), *CodeFile());
	}
	if (!Me->bLobbyReady)
	{
		Me->ServerSetReady(true, Lobby->PlaylistRevision);
		return;
	}
	ARixeLobbyMode* Mode = Run.bHost ? W->GetAuthGameMode<ARixeLobbyMode>() : nullptr;
	if (Mode && Lobby->PlayerArray.Num() >= Run.Members && Mode->CanLaunch())
	{
		if (Run.Launched >= Run.Rounds)
		{
			// Everyone is back from the last match and ready again: only now is the return proven.
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.lobby: %d matches done, going home"), Run.Launched);
			Run.bLeft = true;
			Run.Left = W;
			Run.bCreated = false;
			Run.bGunGame = !Run.bGunGame;
			Run.Members = 1;
			++Run.Rounds;
			Menu->LeaveMatch();
			return;
		}
		++Run.Launched;
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.lobby: launch %d, gungame %d, %d members"), Run.Launched, Lobby->bGunGame ? 1 : 0, Lobby->PlayerArray.Num());
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.playlist: launch %d map %s gungame %d"), Run.Launched, *Lobby->SelectedMapPackage(), Lobby->bGunGame ? 1 : 0);
		if (!Mode->Launch())
		{
			UE_LOG(LogRixeTest, Error, TEXT("rixe.test.lobby: launch refused"));
		}
	}
}

static void Lobby(const TArray<FString>& Args, UWorld* World)
{
	FLobbyRun Run;
	Run.bHost = (Args.Num() == 4 || (Args.Num() == 5 && Args[4] == TEXT("rotate"))) && Args[0] == TEXT("host");
	if (!World || (!Run.bHost && !(Args.Num() == 1 && Args[0] == TEXT("guest"))))
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.lobby host GUNGAME MEMBERS ROUNDS | guest"));
		return;
	}
	if (Run.bHost)
	{
		Run.bGunGame = FCString::Atoi(*Args[1]) != 0;
		Run.Members = FMath::Max(1, FCString::Atoi(*Args[2]));
		Run.Rounds = FMath::Max(1, FCString::Atoi(*Args[3]));
		Run.bRotate = Args.Num() == 5;
		IFileManager::Get().Delete(*CodeFile(), false, false, true);
	}
	TWeakObjectPtr<UGameInstance> WeakGI = World->GetGameInstance();
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Start, Run](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		if (!GI || FPlatformTime::Seconds() - Start > 1800.0)
		{
			return false;
		}
		LobbyStep(GI, Run);
		return true;
	}), 1.0f);
}

static FAutoConsoleCommandWithWorldAndArgs LobbyCmd(TEXT("rixe.test.lobby"),
	TEXT("Test only: play private lobby matches from the home screen. Args: host GUNGAME MEMBERS ROUNDS | guest"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Lobby));

static FAutoConsoleCommandWithWorldAndArgs ReportCmd(TEXT("rixe.test.report"),
	TEXT("Test only: log the map, local pawn, team and on-screen widgets (host: all players) every S s. Args: [S]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Report));

static void LeaveHurt(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 1 || !Args[0].IsNumeric() || !World)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.leavehurt SECONDS"));
		return;
	}
	const double Delay = FCString::Atod(*Args[0]);
	TWeakObjectPtr<UGameInstance> WeakGI = World->GetGameInstance();
	const double Start = FPlatformTime::Seconds();
	double Best = 0.0;
	double HurtAt = -1.0;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Delay, Start, Best, HurtAt](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		const double Now = FPlatformTime::Seconds();
		if (!GI || Now - Start > MaxWaitSeconds)
		{
			return false;
		}
		UWorld* W = GI->GetWorld();
		const APlayerController* PC = GI->GetFirstLocalPlayerController();
		double Hp = 0.0;
		if (HurtAt < 0.0 && W && W->GetNetMode() == NM_Client && PC && RixeScore::ReadPawnHealth(PC->GetPawn(), Hp))
		{
			Best = FMath::Max(Best, Hp);
			HurtAt = Hp < Best ? Now : HurtAt;
		}
		if (HurtAt < 0.0 || Now - HurtAt < Delay)
		{
			return true;
		}
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.leavehurt: leaving %.1f s after a hit"), Now - HurtAt);
		GEngine->Exec(W, TEXT("disconnect"));
		return false;
	}), 0.1f);
}

static FAutoConsoleCommandWithWorldAndArgs LeaveHurtCmd(TEXT("rixe.test.leavehurt"),
	TEXT("Test only: leave the match S s after the first loss of health. Args: S"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LeaveHurt));

static void Rename(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 2)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.rename N NAME"));
		return;
	}
	const int32 Count = FMath::Clamp(FCString::Atoi(*Args[0]), 1, 100);
	const FString Name = Args[1];
	int32 Sent = 0;
	Every(World, [Count, Name, Sent](UGameInstance* GI) mutable
	{
		const UWorld* W = GI->GetWorld();
		APlayerController* PC = GI->GetFirstLocalPlayerController();
		if (!W || W->GetNetMode() != NM_Client || !PC || !PC->PlayerState || !PC->GetPawn())
		{
			return false;
		}
		++Sent;
		PC->SetName(FString::Printf(TEXT("%s%d"), *Name, Sent));
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.rename: request %d sent"), Sent);
		return Sent >= Count;
	});
}

static void Fov(const TArray<FString>& Args, UWorld* World)
{
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	if (!GI)
	{
		return;
	}
	if (Args.Num() > 0)
	{
		// The same steps as the menu: the value of the game instance, then its own save function.
		UFunction* Save = GI->FindFunction(TEXT("SaveSettings"));
		const bool bSet = Args[0].IsNumeric() && RixeFieldOfView::Write(*GI, FCString::Atod(*Args[0]));
		if (bSet && Save && Save->ParmsSize == 0)
		{
			GI->ProcessEvent(Save, nullptr);
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.fov: %s asked and saved"), *Args[0]);
		}
		else
		{
			UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.fov: %s not saved"), *Args[0]);
		}
	}
	double Value = 0.0;
	RixeFieldOfView::Read(*GI, Value);
	const APlayerController* PC = GI->GetFirstLocalPlayerController();
	const ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
	FSceneViewProjectionData View;
	if (!Player || !Player->ViewportClient || !Player->ViewportClient->Viewport || !PC->PlayerCameraManager
		|| !Player->GetProjectionData(Player->ViewportClient->Viewport, View))
	{
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.fov: value %.2f, no view"), Value);
		return;
	}
	const FIntPoint Size = View.GetConstrainedViewRect().Size();
	UE_LOG(LogRixeTest, Log, TEXT("rixe.test.fov: value %.2f, camera %.2f, sideways %.2f, height %.2f, screen %dx%d"), Value,
		PC->PlayerCameraManager->GetFOVAngle(), FMath::RadiansToDegrees(2.0 * FMath::Atan(1.0 / View.ProjectionMatrix.M[0][0])),
		FMath::RadiansToDegrees(2.0 * FMath::Atan(1.0 / View.ProjectionMatrix.M[1][1])), Size.X, Size.Y);
}

static void Sprint(const TArray<FString>& Args, UWorld* World)
{
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	URixeGraphicsSubsystem* Options = GI ? GI->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
	const URixeSprintToggleSubsystem* Toggle = GI ? GI->GetSubsystem<URixeSprintToggleSubsystem>() : nullptr;
	const APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Options || !Toggle || !Pawn)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.sprint: no player"));
		return;
	}
	if (Args.Num() > 0)
	{
		Options->SetSprintToggle(Args[0] == TEXT("1"));
	}
	const FBoolProperty* Sprinting = RixeReflect::Find<FBoolProperty>(Pawn, TEXT("RixeSprinting"));
	UE_LOG(LogRixeTest, Log, TEXT("rixe.test.sprint: one press %d, held for the player %d, sprinting %d, speed %.0f"),
		Options->IsSprintToggle(), Toggle->IsHolding(), Sprinting && Sprinting->GetPropertyValue_InContainer(Pawn), Pawn->GetVelocity().Size2D());
}

static void Motion(const TArray<FString>& Args, UWorld* World)
{
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	URixeGraphicsSubsystem* Options = GI ? GI->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
	const APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FObjectPropertyBase* Field = Pawn ? RixeReflect::Find<FObjectPropertyBase>(Pawn, TEXT("FirstPersonMesh")) : nullptr;
	const USkeletalMeshComponent* Arms = Field ? Cast<USkeletalMeshComponent>(Field->GetObjectPropertyValue_InContainer(Pawn)) : nullptr;
	const UCameraComponent* Camera = nullptr;
	if (Arms)
	{
		for (const UCameraComponent* Found : TInlineComponentArray<UCameraComponent*>(Pawn))
		{
			Camera = !Camera && Found->IsAttachedTo(Arms) ? Found : Camera;
		}
	}
	if (!Options || !Camera)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.motion: no player"));
		return;
	}
	if (Args.Num() > 0)
	{
		Options->SetMotionReduced(Args[0] == TEXT("1"));
	}
	const double End = FPlatformTime::Seconds() + (Args.Num() > 1 ? FMath::Clamp(FCString::Atod(*Args[1]), 0.1, 60.0) : 2.0);
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakPawn = TWeakObjectPtr<const APawn>(Pawn),
		WeakArms = TWeakObjectPtr<const USkeletalMeshComponent>(Arms), WeakCamera = TWeakObjectPtr<const UCameraComponent>(Camera),
		WeakOptions = TWeakObjectPtr<const URixeGraphicsSubsystem>(Options), End, Old = Args.Num() > 0 ? 2 : 0, Speed = 0.0, ArmsAt = FBox(ForceInit),
		ArmsTurn = FBox(ForceInit), CameraAt = FBox(ForceInit), HandAt = FBox(ForceInit)](float) mutable
	{
		const APawn* Player = WeakPawn.Get();
		const USkeletalMeshComponent* Mesh = WeakArms.Get();
		const UCameraComponent* View = WeakCamera.Get();
		if (!Player || !Mesh || !View || !WeakOptions.IsValid())
		{
			UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.motion: the player left"));
			return false;
		}
		// The arms still hold the pose of the previous choice until the pawn has ticked once with the new one.
		if (Old > 0)
		{
			--Old;
			return true;
		}
		Speed = FMath::Max(Speed, Player->GetVelocity().Size2D());
		const FTransform Actor = Player->GetActorTransform();
		const FRotator Turn = Mesh->GetRelativeRotation().GetNormalized();
		ArmsAt += Mesh->GetRelativeLocation();
		ArmsTurn += FVector(Turn.Pitch, Turn.Yaw, Turn.Roll);
		CameraAt += Actor.InverseTransformPosition(View->GetComponentLocation());
		HandAt += View->GetComponentTransform().InverseTransformPosition(Mesh->GetSocketLocation(TEXT("hand_r")));
		if (FPlatformTime::Seconds() < End)
		{
			return true;
		}
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.motion: reduced %d, speed %.0f, arms %.2f cm %.2f deg, camera %.2f cm, hand in view %.2f cm"),
			WeakOptions->IsMotionReduced(), Speed, ArmsAt.GetSize().Size(), ArmsTurn.GetSize().Size(), CameraAt.GetSize().Size(), HandAt.GetSize().Size());
		return false;
	}));
}

/** Every different colour with how many times it was found, for example "0.05/0.22/0.95 x4"; "none" without any. */
static FString ColourList(const TArray<FLinearColor>& Colours)
{
	TMap<FString, int32> Found;
	for (const FLinearColor& C : Colours)
	{
		++Found.FindOrAdd(FString::Printf(TEXT("%.2f/%.2f/%.2f"), C.R, C.G, C.B));
	}
	Found.KeySort(TLess<FString>());
	TArray<FString> Parts;
	for (const TPair<FString, int32>& Colour : Found)
	{
		Parts.Add(FString::Printf(TEXT("%s x%d"), *Colour.Key, Colour.Value));
	}
	return Parts.IsEmpty() ? TEXT("none") : FString::Join(Parts, TEXT(", "));
}

static void LogColours(UGameInstance& GI, URixeTeamColoursSubsystem& Choice)
{
	UWorld* W = GI.GetWorld();
	const APlayerController* PC = GI.GetFirstLocalPlayerController();
	const ARixePlayerState* PS = PC ? PC->GetPlayerState<ARixePlayerState>() : nullptr;
	if (!W || !PS || PS->RixeTeam < 0)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.colours: no team yet"));
		return;
	}
	// 0 for the side of the player, 1 for the other one. A bar that is not shown keeps the colour of its last use.
	TArray<FLinearColor> Bodies[2], Bars[2], Hidden[2];
	for (TActorIterator<ACharacter> It(W); It; ++It)
	{
		const FByteProperty* Field = RixeReflect::Find<FByteProperty>(*It, TEXT("Team Byte"));
		if (!Field)
		{
			continue;
		}
		const int32 Side = Field->GetPropertyValue_InContainer(*It) == PS->RixeTeam ? 0 : 1;
		for (const UMeshComponent* Mesh : TInlineComponentArray<UMeshComponent*>(*It))
		{
			for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
			{
				const UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(i));
				FLinearColor Tint;
				if (Material && Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Paint Tint")), Tint))
				{
					Bodies[Side].Add(Tint);
				}
			}
		}
		for (const UWidgetComponent* Component : TInlineComponentArray<UWidgetComponent*>(*It))
		{
			const UUserWidget* Widget = Component->GetUserWidgetObject();
			const UProgressBar* Bar = Widget && Widget->WidgetTree && Widget->GetClass()->GetName() == TEXT("WBP_RixeHealthBar_C")
				? Cast<UProgressBar>(Widget->WidgetTree->FindWidget(TEXT("Bar"))) : nullptr;
			if (Bar)
			{
				const ESlateVisibility Shown = Widget->GetVisibility();
				const bool bHidden = Shown == ESlateVisibility::Collapsed || Shown == ESlateVisibility::Hidden;
				(bHidden ? Hidden : Bars)[Side].Add(Bar->GetFillColorAndOpacity());
			}
		}
	}
	TArray<FLinearColor> Labels[3];
	const FName Names[3] = { TEXT("TxtTeam"), TEXT("LblRed"), TEXT("LblBlue") };
	for (TObjectIterator<UUserWidget> It; It; ++It)
	{
		if (It->GetClass()->GetName() != TEXT("WBP_RixeHUD_C") || It->GetWorld() != W || !It->WidgetTree)
		{
			continue;
		}
		for (int32 i = 0; i < 3; ++i)
		{
			if (const UTextBlock* Text = Cast<UTextBlock>(It->WidgetTree->FindWidget(Names[i])))
			{
				Labels[i].Add(Text->GetColorAndOpacity().GetSpecifiedColor());
			}
		}
	}
	const ENetMode Mode = W->GetNetMode();
	RixeColours::FPair Pair;
	UE_LOG(LogRixeTest, Log, TEXT("rixe.test.colours: %s, preset %d, active %d, team %d; ally bodies [%s] bars [%s] hidden [%s]; ")
		TEXT("enemy bodies [%s] bars [%s] hidden [%s]; TxtTeam [%s] LblRed [%s] LblBlue [%s]"), Mode == NM_Client ? TEXT("client") : Mode == NM_Standalone ? TEXT("alone") : TEXT("host"),
		Choice.GetPrefs()->Preset, Choice.GetActivePair(Pair), PS->RixeTeam,
		*ColourList(Bodies[0]), *ColourList(Bars[0]), *ColourList(Hidden[0]),
		*ColourList(Bodies[1]), *ColourList(Bars[1]), *ColourList(Hidden[1]),
		*ColourList(Labels[0]), *ColourList(Labels[1]), *ColourList(Labels[2]));
}

static void Colours(const TArray<FString>& Args, UWorld* World)
{
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	URixeTeamColoursSubsystem* Choice = GI ? GI->GetSubsystem<URixeTeamColoursSubsystem>() : nullptr;
	if (!Choice)
	{
		return;
	}
	if (Args.Num() > 0)
	{
		// The same steps as the menu: the values of the choice, then its own save function.
		URixeColourPrefs* Prefs = Choice->GetPrefs();
		Prefs->Preset = static_cast<uint8>(FMath::Clamp(FCString::Atoi(*Args[0]), 0, 255));
		if (Args.Num() > 2)
		{
			Prefs->AllyHue = FCString::Atof(*Args[1]);
			Prefs->EnemyHue = FCString::Atof(*Args[2]);
		}
		Choice->SavePrefs();
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.colours: %s asked, save %s"), *FString::Join(Args, TEXT(" ")),
			Choice->IsSaveFailed() ? TEXT("failed") : TEXT("done"));
	}
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI = TWeakObjectPtr<UGameInstance>(GI),
		WeakChoice = TWeakObjectPtr<URixeTeamColoursSubsystem>(Choice)](float)
	{
		if (WeakGI.IsValid() && WeakChoice.IsValid())
		{
			LogColours(*WeakGI, *WeakChoice);
		}
		return false;
	}), 0.5f);
}

static void SendKey(APlayerController* PC, const FKey& Key, EInputEvent Event)
{
	if (PC)
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Released ? 0.f : 1.f));
	}
}

static void Tap(const TArray<FString>& Args, UWorld* World)
{
	const FKey Key(Args.Num() > 0 ? *Args[0] : TEXT(""));
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	if (!GI || !Key.IsValid())
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.tap KEY [SECONDS], or for a stick rixe.test.tap AXIS SECONDS VALUE"));
		return;
	}
	if (Key.IsAxis1D() && Args.Num() > 2)
	{
		// A stick sends its position every frame, and the centre when it is released.
		const float Value = FMath::Clamp(FCString::Atof(*Args[2]), -1.f, 1.f);
		const double End = FPlatformTime::Seconds() + FMath::Max(0.05f, FCString::Atof(*Args[1]));
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(GI, [GI, Key, Value, End](float)
		{
			const bool bHeld = FPlatformTime::Seconds() < End;
			if (APlayerController* PC = GI->GetFirstLocalPlayerController())
			{
				PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Axis, bHeld ? Value : 0.f, 1));
			}
			return bHeld;
		}));
		return;
	}
	SendKey(GI->GetFirstLocalPlayerController(), Key, IE_Pressed);
	TWeakObjectPtr<UGameInstance> WeakGI = GI;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Key](float)
	{
		if (UGameInstance* Game = WeakGI.Get())
		{
			SendKey(Game->GetFirstLocalPlayerController(), Key, IE_Released);
		}
		return false;
	}), Args.Num() > 1 ? FMath::Max(0.05f, FCString::Atof(*Args[1])) : 0.1f);
}

static void DisplayAttempt(const TArray<FString>& Args, UWorld* World)
{
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	URixeGraphicsSubsystem* Graphics = GI ? GI->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
	const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	if (!Graphics || !Settings)
	{
		return;
	}
	if (Args.Num() == 1 && Args[0] == TEXT("keep"))
	{
		Graphics->KeepDisplay();
	}
	else if (Args.Num() == 1 && Args[0] == TEXT("revert"))
	{
		Graphics->RevertDisplay();
	}
	else if (Args.Num() > 0)
	{
		FRixeDisplayMode Wanted;
		const bool bTried = FRixeDisplayMode::FromString(FString::Join(Args, TEXT(" ")), Wanted) && Graphics->TryDisplay(Wanted);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.display: %s %s"), *Wanted.ToString(), bTried ? TEXT("tried") : TEXT("not tried"));
	}
	FRixeDisplayMode Saved;
	Saved.Window = Settings->GetFullscreenMode();
	Saved.Size = Settings->GetScreenResolution();
	UE_LOG(LogRixeTest, Log, TEXT("rixe.test.display: screen %s, settings %s, waiting %d"),
		*URixeGraphicsSubsystem::CurrentDisplay().ToString(), *Saved.ToString(), Graphics->IsDisplayWaiting() ? 1 : 0);
}

static FAutoConsoleCommandWithWorldAndArgs DisplayCmd(TEXT("rixe.test.display"),
	TEXT("Test only: tries, keeps or refuses a display like the graphics screen, then logs it."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DisplayAttempt));

static FAutoConsoleCommandWithWorldAndArgs FovCmd(TEXT("rixe.test.fov"),
	TEXT("Test only: optionally set and save the field of view, then log the value and what the screen shows. Args: [DEGREES]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Fov));

static FAutoConsoleCommandWithWorldAndArgs ColoursCmd(TEXT("rixe.test.colours"),
	TEXT("rixe.test.colours [PRESET [ALLY ENEMY]]: chooses and saves the team colours, then logs the ones on screen. Test only."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Colours));

static FAutoConsoleCommandWithWorldAndArgs TapCmd(TEXT("rixe.test.tap"),
	TEXT("rixe.test.tap KEY [SECONDS]: presses a key once and lets it go. Test only."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Tap));

static FAutoConsoleCommandWithWorldAndArgs SprintCmd(TEXT("rixe.test.sprint"),
	TEXT("rixe.test.sprint [0|1]: hold (0) or one press (1) to sprint, then logs what the character does. Test only."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Sprint));

static void Model(const TArray<FString>& Args, UWorld* World)
{
	UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	URixeMenuButtonsSubsystem* Menu = Game ? Game->GetSubsystem<URixeMenuButtonsSubsystem>() : nullptr;
	const int32 Group = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : -1;
	static const FName Buttons[] = { TEXT("NextRifle"), TEXT("NextCompact"), TEXT("NextSidearm") };
	UFunction* Press = Menu && Group >= 0 && Group < 3 ? Menu->FindFunction(Buttons[Group]) : nullptr;
	const APlayerController* PC = Game ? Game->GetFirstLocalPlayerController() : nullptr;
	if (!Press || !PC || !PC->GetPawn())
	{
		UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.model: GROUP 0, 1 or 2, with a living player"));
		return;
	}
	for (int32 i = Args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 10) : 1; i > 0; --i)
	{
		Menu->ProcessEvent(Press, nullptr);
	}
	TArray<AActor*> Items;
	PC->GetPawn()->GetAttachedActors(Items);
	TArray<FString> Names;
	for (const AActor* Item : Items)
	{
		for (const UStaticMeshComponent* Part : TInlineComponentArray<const UStaticMeshComponent*>(Item))
		{
			if (Part->GetStaticMesh() && Part->IsVisible() && !Part->bHiddenInGame)
			{
				Names.Add(Part->GetStaticMesh()->GetName());
			}
		}
	}
	UE_LOG(LogRixeTest, Log, TEXT("rixe.test.model: %s"), *FString::Join(Names, TEXT(", ")));
}

static FAutoConsoleCommandWithWorldAndArgs ModelCmd(TEXT("rixe.test.model"),
	TEXT("rixe.test.model GROUP [N]: presses the button of the menu that changes the look of the rifle, SMG or pistol. Test only."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Model));

static FAutoConsoleCommandWithWorldAndArgs MotionCmd(TEXT("rixe.test.motion"),
	TEXT("rixe.test.motion [0|1] [SECONDS]: normal (0) or reduced (1) movement of the weapon, then logs how far it moved. Test only."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Motion));

static FAutoConsoleCommandWithWorldAndArgs RenameCmd(TEXT("rixe.test.rename"),
	TEXT("Test only: once in a match, ask N times to be renamed NAME<i>. Args: N NAME"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Rename));

static FAutoConsoleCommandWithWorldAndArgs ChatCmd(TEXT("rixe.test.chat"),
	TEXT("Test only: after an optional delay in s, run a chat command such as /profil and log the result. Args: [delay] /command ..."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Chat));

static FAutoConsoleCommandWithWorldAndArgs AfterCmd(TEXT("rixe.test.after"),
	TEXT("Test only: run a console command S s after the local player has a pawn. Args: S COMMAND ..."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&After));

static FAutoConsoleCommandWithWorldAndArgs WhenRetryCmd(TEXT("rixe.test.whenretry"),
	TEXT("Test only: after a lost match, run a console command while a new connection is being tried. Args: COMMAND ..."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WhenRetry));

static FAutoConsoleCommandWithWorldAndArgs WhenPlayerCmd(TEXT("rixe.test.whenplayer"),
	TEXT("Test only: host, once the remote player NAME has a pawn, run a chat command. Args: NAME /command ..."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WhenPlayer));


static FString CareerLine(UGameInstance* GI)
{
	const URixeLocalProfileSubsystem* P = GI ? GI->GetSubsystem<URixeLocalProfileSubsystem>() : nullptr;
	if (!P)
	{
		return TEXT("career=none");
	}
	return FString::Printf(TEXT("career kills=%lld xp=%lld matches=%lld wins=%lld deaths=%lld")
		TEXT(" gungame kills=%lld matches=%lld wins=%lld deaths=%lld"),
		P->GetCounter(RixeCareerCounters::Kills), P->GetCounter(RixeCareerCounters::Xp),
		P->GetCounter(RixeCareerCounters::MatchesPlayed), P->GetCounter(RixeCareerCounters::Wins),
		P->GetCounter(RixeCareerCounters::Deaths),
		P->GetCounter(RixeCareerCounters::ForGunGame(RixeCareerCounters::Kills)),
		P->GetCounter(RixeCareerCounters::ForGunGame(RixeCareerCounters::MatchesPlayed)),
		P->GetCounter(RixeCareerCounters::ForGunGame(RixeCareerCounters::Wins)),
		P->GetCounter(RixeCareerCounters::ForGunGame(RixeCareerCounters::Deaths)));
}

#if RIXE_TEST_AIM
// Development package only. Exercise real input and attempted lethal damage on disposable pawns.
static void ExerciseWarmup(UWorld* W)
{
	const ARixeGameState* GS = W->GetGameState<ARixeGameState>();
	APlayerController* PC = W->GetFirstPlayerController();
	ARixeCharacter* Own = PC ? Cast<ARixeCharacter>(PC->GetPawn()) : nullptr;
	if (!GS || !PC || !PC->IsLocalController() || !Own || !GEngine) return;
	const double Left = GS->WarmupEnd - GS->GetServerWorldTimeSeconds();
	if (GS->WarmupEnd > 0.0 && Own->bPracticePawn)
	{
		if (Left > 2.0)
		{
			Own->AddMovementInput(Own->GetActorForwardVector(), 1.f);
			if (Own->HasAuthority()) UGameplayStatics::ApplyDamage(Own, 10000.f, PC, Own, nullptr);
		}
		GEngine->Exec(W, Left > 2.0 && (FMath::FloorToInt(Left * 4) % 2) ? TEXT("Input.+key LeftMouseButton") : TEXT("Input.-key LeftMouseButton"));
	}
	int32 Exposed = 0;
	for (ACharacter* Other : TActorRange<ACharacter>(W))
	{
		if (!GS->HasOfficiallyStarted() && !GS->CanObserve(Own, Other) &&
			(!GS->HasAuthority() || !PC->HiddenActors.Contains(Other) || Other->IsNetRelevantFor(PC, Own, Own->GetActorLocation()))) ++Exposed;
	}
	double Hp = 0.0;
	RixeScore::ReadPawnHealth(Own, Hp);
	const FVector At = Own->GetActorLocation();
	const FRixePawnSnapshot S = URixeAudioSubsystem::Snapshot(Own, true);
	UE_LOG(LogRixeTest, Log, TEXT("Practice live=%d pawn=%u temp=%d left=%.2f hp=%.0f ammo=%d xy=%.0f,%.0f exposed=%d %s"),
		GS->HasOfficiallyStarted(), Own->GetUniqueID(), Own->bPracticePawn, Left, Hp, S.Bullets, At.X, At.Y, Exposed, *CareerLine(W->GetGameInstance()));
}

static FAutoConsoleCommandWithWorldAndArgs WarmupCmd(TEXT("rixe.test.warmup"), TEXT("Test only: move, fire and sample pre-match isolation."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W) { Every(W, 0.1f, &ExerciseWarmup); }));

static void WhereOnce(UWorld* W)
{
	const UNetDriver* Driver = W->GetNetDriver();
	const FNetGUIDCache* Ids = Driver ? Driver->GetNetGuidCache().Get() : nullptr;
	if (!Ids)
	{
		return;
	}
	TArray<FString> Parts;
	bool bOwn = false;
	for (const ACharacter* Pawn : TActorRange<ACharacter>(W))
	{
		const FNetworkGUID Id = Ids->GetNetGUID(Pawn);
		if (!Id.IsValid())
		{
			continue;	// no other machine knows this character yet
		}
		double Hp = -1.0;
		RixeScore::ReadPawnHealth(Pawn, Hp);
		const UObject* Weapon = nullptr;
		for (const FName Variable : { FName(TEXT("Current Weapon")), FName(TEXT("Weapon")) })	// a player's, then a bot's
		{
			const FObjectPropertyBase* Held = Weapon ? nullptr : RixeReflect::Find<FObjectPropertyBase>(Pawn, Variable);
			Weapon = Held ? Held->GetObjectPropertyValue_InContainer(Pawn) : Weapon;
		}
		const FVector At = Pawn->GetActorLocation();
		Parts.Add(FString::Printf(TEXT("c%s,%d,%.0f,%s,%.0f,%.0f,%.0f"), *Id.ToString(), TeamOf(Pawn), Hp,
			Weapon ? *Weapon->GetClass()->GetName() : TEXT("none"), At.X, At.Y, At.Z));
		if (Pawn->IsLocallyControlled() && Pawn->IsPlayerControlled())
		{
			Parts.Add(FString::Printf(TEXT("o%s"), *Id.ToString()));
			bOwn = true;
		}
	}
	const APlayerController* Player = W->GetFirstPlayerController();
	if (!bOwn && Player)	// why this player has no character of their own
	{
		const APawn* Pawn = Player->GetPawn();
		Parts.Add(FString::Printf(TEXT("u%s,%s,%d,%d"), *Player->GetStateName().ToString(), Pawn ? *Pawn->GetClass()->GetName() : TEXT("none"),
			int32(Pawn && Pawn->GetPlayerState()), int32(Pawn && Pawn->GetController() == Player)));
	}
	for (const ARixeDoor* Door : TActorRange<ARixeDoor>(W))
	{
		Parts.Add(FString::Printf(TEXT("d%s,%d,%.1f"), *Door->GetName(), int32(Door->RixeIsOpen()), Door->RixeGetOpenAlpha()));
	}
	for (const AStaticMeshActor* Prop : TActorRange<AStaticMeshActor>(W))	// the props of the map that something could move
	{
		const UStaticMeshComponent* Mesh = Prop->GetStaticMeshComponent();
		if (Mesh && Mesh->Mobility == EComponentMobility::Movable && Mesh->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
		{
			const FVector At = Prop->GetActorLocation();
			Parts.Add(FString::Printf(TEXT("p%s,%.0f,%.0f,%.0f"), *Prop->GetName(), At.X, At.Y, At.Z));
		}
	}
	for (const AActor* Actor : TActorRange<AActor>(W))	// the weapons that lie on the map
	{
		if (URixeSharedPickups::IsPickup(Actor))
		{
			Parts.Add(FString::Printf(TEXT("k%s,%d"), *Actor->GetName(), int32(URixeSharedPickups::IsShown(*Actor))));
		}
	}
	UE_LOG(LogRixeTest, Log, TEXT("Where: clock=%.3f time=%.2f %s"), FDateTime::UtcNow().ToUnixTimestampDecimal(),
		W->GetTimeSeconds(), *FString::Join(Parts, TEXT(" ")));
}

static void Where(const TArray<FString>& Args, UWorld* World)
{
	Every(World, Args.Num() > 0 ? FMath::Max(0.03f, FCString::Atof(*Args[0])) : 0.1f, &WhereOnce);
}

static FAutoConsoleCommandWithWorldAndArgs WhereCmd(TEXT("rixe.test.where"),
	TEXT("Test only: log the place and state of every character, door, movable prop and weapon of the map on this machine every S s. Args: [S]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Where));

static void FetchOnce(UWorld* W)
{
	static int32 NextPlayer = 0;
	static int32 NextPickup = 0;
	TArray<APawn*> People;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		double Hp = 0.0;
		if (Pawn && RixeScore::ReadPawnHealth(Pawn, Hp) && Hp > 0.0)
		{
			People.Add(Pawn);
		}
	}
	TArray<AActor*> Shown;
	for (AActor* Actor : TActorRange<AActor>(W))
	{
		if (URixeSharedPickups::IsPickup(Actor) && URixeSharedPickups::IsShown(*Actor))
		{
			Shown.Add(Actor);
		}
	}
	if (W->GetNetMode() == NM_Client || People.IsEmpty() || Shown.IsEmpty())
	{
		return;
	}
	APawn* Pawn = People[NextPlayer++ % People.Num()];
	const AActor* Pickup = Shown[NextPickup++ % Shown.Num()];
	const bool bMoved = Pawn->TeleportTo(Pickup->GetActorLocation() + FVector(0.0, 0.0, 100.0), Pawn->GetActorRotation());
	UE_LOG(LogRixeTest, Log, TEXT("rixe.test.fetch: %s to %s, %s"), *Pawn->GetName(), *Pickup->GetName(), bMoved ? TEXT("there") : TEXT("no room"));
}

static void Fetch(const TArray<FString>& Args, UWorld* World)
{
	Every(World, Args.Num() > 0 ? FMath::Max(0.5f, FCString::Atof(*Args[0])) : 3.f, &FetchOnce);
}

static FAutoConsoleCommandWithWorldAndArgs FetchCmd(TEXT("rixe.test.fetch"),
	TEXT("Test only: host, puts the players on the weapons that lie on the map, one every S s. Args: [S]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Fetch));

static bool PanelOpen(UGameInstance* GI)
{
	const URixeLocalProfileSubsystem* P = GI ? GI->GetSubsystem<URixeLocalProfileSubsystem>() : nullptr;
	return P && P->GetFriendsPanel().IsValid();
}

/** The nearest living enemy player of Own, else the nearest bot (which gives no Gun Game step), or null. bSeen: only one that can be seen from Eye. */
static APawn* NearestEnemy(UWorld* W, const APawn* Own, const FVector& Eye, bool bSeen)
{
	const int32 OwnTeam = TeamOf(Own);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RixeTestAim), false, Own);
	APawn* Best = nullptr;
	double BestDist = TNumericLimits<double>::Max();
	bool bBestIsPlayer = false;
	for (APawn* P : TActorRange<APawn>(W))
	{
		if (P == Own || P->IsHidden() || P->GetTearOff())
		{
			continue;
		}
		const int32 Team = TeamOf(P);
		if (Team < 0 || (OwnTeam >= 0 && Team == OwnTeam))
		{
			continue;
		}
		double Hp = 0.0;
		if (RixeScore::ReadPawnHealth(P, Hp) && Hp <= 0.0)
		{
			continue;
		}
		const FVector Target = P->GetActorLocation();
		const double Dist = FVector::DistSquared(Eye, Target);
		const bool bPlayer = P->GetPlayerState() && !P->GetPlayerState()->IsABot();
		if (bPlayer != bBestIsPlayer ? bBestIsPlayer : Dist >= BestDist)
		{
			continue;
		}
		FHitResult Hit;
		if (bSeen && W->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility, Params) && Hit.GetActor() != P)
		{
			continue;
		}
		Best = P;
		BestDist = Dist;
		bBestIsPlayer = bPlayer;
	}
	return Best;
}

/** The living enemy to shoot, seen by the local camera, or null. */
static APawn* VisibleEnemy(UWorld* W, APlayerController* PC, FVector& OutEye)
{
	const APawn* Own = PC->GetPawn();
	if (!Own || !PC->PlayerCameraManager)
	{
		return nullptr;
	}
	OutEye = PC->PlayerCameraManager->GetCameraLocation();
	return NearestEnemy(W, Own, OutEye, true);
}

static void MeetOnce(UWorld* W)
{
	if (ARixeGameState::InPrematch(W)) return;
	if (W->GetNetMode() == NM_Client)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		double Hp = 0.0;
		if (!Pawn || !RixeScore::ReadPawnHealth(Pawn, Hp) || Hp <= 0.0 || NearestEnemy(W, Pawn, Pawn->GetPawnViewLocation(), true))
		{
			continue;
		}
		const APawn* Enemy = NearestEnemy(W, Pawn, Pawn->GetActorLocation(), false);
		if (!Enemy)
		{
			continue;
		}
		const FVector Goal = Enemy->GetActorLocation();
		const float HalfHeight = Pawn->GetDefaultHalfHeight();
		FCollisionQueryParams Params(SCENE_QUERY_STAT(RixeTestMeet), false, Pawn);
		Params.AddIgnoredActor(Enemy);
		bool bMoved = false;
		for (int32 Turn = 0; Turn < 12 && !bMoved; ++Turn)
		{
			const FVector Spot = Goal + FRotator(0.0, Turn * 30.0, 0.0).RotateVector(FVector(500.0, 0.0, 0.0));
			FHitResult Floor;
			// A place with a floor on about the same level and nothing between the two characters.
			if (W->LineTraceTestByChannel(Goal, Spot, ECC_Visibility, Params) ||
				!W->LineTraceSingleByChannel(Floor, Spot, Spot - FVector(0.0, 0.0, 300.0), ECC_Visibility, Params))
			{
				continue;
			}
			const FVector Feet = Floor.ImpactPoint + FVector(0.0, 0.0, HalfHeight + 5.0);
			bMoved = Pawn->TeleportTo(Feet, (Goal - Feet).Rotation());
		}
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.meet: %s to %s, %s"), *Pawn->GetName(), *Enemy->GetName(), bMoved ? TEXT("there") : TEXT("no room"));
	}
}

static void Meet(const TArray<FString>& Args, UWorld* World)
{
	Every(World, Args.Num() > 0 ? FMath::Max(1.f, FCString::Atof(*Args[0])) : 5.f, &MeetOnce);
}

static FAutoConsoleCommandWithWorldAndArgs MeetCmd(TEXT("rixe.test.meet"),
	TEXT("Test only: host, puts the players who see no enemy in front of one, every S s. Args: [S]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Meet));

static void Aim(const TArray<FString>& Args, UWorld* World)
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	const double Duration = Args.Num() > 0 ? FMath::Max(1.0, FCString::Atod(*Args[0])) : 600.0;
	const double Start = FPlatformTime::Seconds();
	double Began = -1.0;
	double LastLog = 0.0;
	bool bDown = false;
	int32 Clicks = 0;
	FString Held;
	// Enhanced Input's own forced-key commands (Input.+key / Input.-key): its C++ entry points are private.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
		[WeakGI, Duration, Start, Began, LastLog, bDown, Clicks, Held](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		const double Now = FPlatformTime::Seconds();
		// The forced key lives on the local player, which outlives a map change: release it in the current world.
		auto Release = [&bDown, GI]()
		{
			UWorld* Current = GI ? GI->GetWorld() : nullptr;
			if (bDown && Current && GEngine)
			{
				GEngine->Exec(Current, TEXT("Input.-key LeftMouseButton"));
			}
			bDown = false;
		};
		if (!GI || (Began >= 0.0 ? Now - Began > Duration : Now - Start > MaxWaitSeconds))
		{
			Release();
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.aim: done, %d clicks, %s"), Clicks, *CareerLine(GI));
			return false;
		}
		APlayerController* PC = GI->GetFirstLocalPlayerController();
		UWorld* W = GI->GetWorld();
		if (!PC || !W || !PC->GetPawn() || ARixeGameState::InPrematch(W))
		{
			Release();
			return true;
		}
		if (Began < 0.0)
		{
			Began = Now;
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.aim: started for %.0f s"), Duration);
		}
		// The weapon in hand on this machine: a client proves here that the server's weapon reached it.
		const FObjectPropertyBase* HeldProp = RixeReflect::Find<FObjectPropertyBase>(PC->GetPawn(), TEXT("Current Weapon"));
		const UObject* Weapon = HeldProp ? HeldProp->GetObjectPropertyValue_InContainer(PC->GetPawn()) : nullptr;
		const FString NowHeld = Weapon ? FRixeGunGameNames::WeaponFromClassName(Weapon->GetClass()->GetName()).ToString() : FString(TEXT("nothing"));
		if (NowHeld != Held)
		{
			Held = NowHeld;
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.aim: holds %s"), *Held);
		}
		FVector Eye = FVector::ZeroVector;
		APawn* Target = PanelOpen(GI) ? nullptr : VisibleEnemy(W, PC, Eye);
		if (Target)
		{
			PC->SetControlRotation((Target->GetActorLocation() - Eye).Rotation());
		}
		// Press and release in turn: a semi-automatic weapon fires once per press.
		if (bDown || !Target || !GEngine)
		{
			Release();
		}
		else
		{
			GEngine->Exec(W, TEXT("Input.+key LeftMouseButton"));
			bDown = true;
			++Clicks;
		}
		// Not while the career is written: reading it would stop the game until the disk has finished, which a player never sees.
		const URixeLocalProfileSubsystem* Profile = GI->GetSubsystem<URixeLocalProfileSubsystem>();
		if (Now - LastLog >= 5.0 && !(Profile && Profile->IsCareerWriteRunning()))
		{
			LastLog = Now;
			const ARixePlayerState* PS = PC->GetPlayerState<ARixePlayerState>();
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.aim: target=%s clicks=%d server kills=%d %s"),
				Target ? *Target->GetName() : TEXT("none"), Clicks, PS ? PS->RixeKills : -1, *CareerLine(GI));
		}
		return true;
	}), 0.05f);
}

static FAutoConsoleCommandWithWorldAndArgs AimCmd(TEXT("rixe.test.aim"),
	TEXT("Test only: for S s, turn to the nearest visible enemy player (else bot) and fire, logging kills and career counters. Args: [S]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Aim));

static void Hurt(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 2 || !World)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("Usage: rixe.test.hurt NAME SECONDS [DAMAGE] [TIMES]"));
		return;
	}
	const FString Name = Args[0];
	const double Delay = FCString::Atod(*Args[1]);
	const float Damage = Args.Num() > 2 ? FCString::Atof(*Args[2]) : 10.f;
	int32 Times = Args.Num() > 3 ? FCString::Atoi(*Args[3]) : 1;
	TWeakObjectPtr<UGameInstance> WeakGI = World->GetGameInstance();
	TWeakObjectPtr<APawn> LastHit;
	double SeenAt = -1.0;
	const double Start = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Name, Delay, Damage, Times, LastHit, SeenAt, Start](float) mutable
	{
		const double Now = FPlatformTime::Seconds();
		UGameInstance* GI = WeakGI.Get();
		UWorld* W = GI ? GI->GetWorld() : nullptr;
		if (!GI || Now - Start > 900.0)
		{
			return false;
		}
		if (!W)
		{
			return true;
		}
		APawn* Target = nullptr;
		for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (PC && !PC->IsLocalController() && PC->PlayerState && PC->PlayerState->GetPlayerName() == Name)
			{
				Target = PC->GetPawn();
			}
		}
		if (ARixeGameState::InPrematch(W) || !Target || Target == LastHit)	// not back yet from the last hit
		{
			SeenAt = -1.0;
			return true;
		}
		SeenAt = SeenAt < 0.0 ? Now : SeenAt;
		if (Now - SeenAt < Delay)
		{
			return true;
		}
		const int32 Team = TeamOf(Target);
		for (APawn* Enemy : TActorRange<APawn>(W))
		{
			const int32 EnemyTeam = TeamOf(Enemy);
			if (Team < 0 || EnemyTeam < 0 || EnemyTeam == Team || !Enemy->GetController() || !Enemy->GetPlayerState() || Enemy->IsHidden())
			{
				continue;
			}
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.hurt %s: %.0f from %s (team %d)"), *Name, Damage,
				*Enemy->GetPlayerState()->GetPlayerName(), EnemyTeam);
			UGameplayStatics::ApplyDamage(Target, Damage, Enemy->GetController(), Enemy, nullptr);
			LastHit = Target;
			return --Times > 0;
		}
		return true;	// no living enemy yet
	}), 0.25f);
}

static FAutoConsoleCommandWithWorldAndArgs HurtCmd(TEXT("rixe.test.hurt"),
	TEXT("Test only: host, an enemy hits the remote player NAME once per life. Args: NAME SECONDS [DAMAGE] [TIMES]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Hurt));
#endif // RIXE_TEST_AIM

/** The button under Root that shows Label, or null. */
static TSharedPtr<SWidget> SlateButton(const TSharedRef<SWidget>& Root, const FString& Label, TSharedPtr<SWidget> Around = nullptr)
{
	if (Root->GetType() == TEXT("SButton"))
	{
		Around = Root;
	}
	else if (Root->GetType() == TEXT("STextBlock") && StaticCastSharedRef<STextBlock>(Root)->GetText().ToString() == Label)
	{
		return Around;
	}
	FChildren* Children = Root->GetChildren();
	for (int32 i = 0; i < Children->Num(); ++i)
	{
		if (const TSharedPtr<SWidget> Found = SlateButton(Children->GetChildAt(i), Label, Around))
		{
			return Found;
		}
	}
	return nullptr;
}

/** True when the middle of the widget is on screen and not covered by something else: what the mouse of a player would touch. */
static bool IsReachable(const TSharedRef<SWidget>& Widget, FVector2D& OutCentre)
{
	FSlateApplication& Slate = FSlateApplication::Get();
	OutCentre = FVector2D(Widget->GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5)));
	const FWidgetPath Under = Slate.LocateWindowUnderMouse(OutCentre, Slate.GetInteractiveTopLevelWindows());
	return Under.IsValid() && Under.ContainsWidget(&Widget.Get());
}

/** Moves the mouse on the point and clicks. Pressed is called between the press and the release. */
static void ClickAt(const FVector2D& Point, TFunctionRef<void()> Pressed)
{
	FSlateApplication& Slate = FSlateApplication::Get();
	const auto Event = [&Point](const TSet<FKey>& Held, const FKey& Key)
	{
		return FPointerEvent(FSlateApplication::CursorPointerIndex, Point, Point, Held, Key, 0.f, FModifierKeysState());
	};
	// Several games run on one desktop in a test. In the ones that are not the active program, Slate refuses the capture of the
	// mouse, and a button does nothing without it.
	const bool bBefore = Slate.GetHandleDeviceInputWhenApplicationNotActive();
	Slate.SetHandleDeviceInputWhenApplicationNotActive(true);
	Slate.ProcessMouseMoveEvent(Event({}, FKey()));
	Slate.ProcessMouseButtonDownEvent(nullptr, Event({ EKeys::LeftMouseButton }, EKeys::LeftMouseButton));
	Pressed();
	Slate.ProcessMouseButtonUpEvent(Event({}, EKeys::LeftMouseButton));
	Slate.SetHandleDeviceInputWhenApplicationNotActive(bBefore);
}

/** Clicks the button that shows Label, through the input path of the engine. False when a player could not do it. */
static bool ClickSlateButton(const TSharedRef<SWidget>& Root, const FString& Label)
{
	const TSharedPtr<SWidget> Button = SlateButton(Root, Label);
	if (!Button.IsValid())
	{
		UE_LOG(LogRixeTest, Warning, TEXT("click: no button \"%s\""), *Label);
		return false;
	}
	FVector2D Centre;
	if (!IsReachable(Button.ToSharedRef(), Centre))
	{
		UE_LOG(LogRixeTest, Warning, TEXT("click: \"%s\" is outside the window or covered"), *Label);
		return false;
	}
	bool bPressed = false;
	ClickAt(Centre, [&bPressed, &Button]() { bPressed = Button->HasMouseCapture(); });
	return bPressed;
}

static void DataPage(const TArray<FString>& Args, UWorld* World)
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	const int64 More = Args.Num() > 0 ? FMath::Max<int64>(0, FCString::Atoi64(*Args[0])) : 0;
	const FString ShotPath = Args.Num() > 1 ? Args[1] : FString();
	const FString ExportFolder = Args.Num() > 2 ? Args[2] : FString();
	const URixeLocalProfileSubsystem* P0 = WeakGI.IsValid() ? WeakGI->GetSubsystem<URixeLocalProfileSubsystem>() : nullptr;
	const int64 Goal = (P0 ? P0->GetCounter(RixeCareerCounters::MatchesPlayed) : 0) + More;
	const double Start = FPlatformTime::Seconds();
	double OpenedAt = -1.0;
	bool bExported = false;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Goal, ShotPath, ExportFolder, Start, OpenedAt, bExported](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		URixeLocalProfileSubsystem* P = GI ? GI->GetSubsystem<URixeLocalProfileSubsystem>() : nullptr;
		if (!P || FPlatformTime::Seconds() - Start > 1800.0)
		{
			UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.datapage: gave up"));
			return false;
		}
		if (OpenedAt >= 0.0)
		{
			const TSharedPtr<SRixeFriendsPanel> Open = P->GetFriendsPanel();
			const TSharedPtr<SRixeSavePanel> Shown = Open.IsValid() ? Open->GetDataPage() : nullptr;
			// The page has been laid out by now, so its buttons have a place on the screen.
			if (!ExportFolder.IsEmpty() && Shown.IsValid() && !bExported && FPlatformTime::Seconds() - OpenedAt >= 1.5)
			{
				bExported = true;
				const bool bFolder = Shown->ChooseFolder(ExportFolder);
				UE_LOG(LogRixeTest, Log, TEXT("rixe.test.datapage: export folder=%d clicked=%d"), bFolder, bFolder && ClickSlateButton(Shown.ToSharedRef(), NSLOCTEXT("RixeSavePanel", "Export", "Exporter (CSV et JSON)").ToString()));
			}
			// The files are written in the background: the answer is there when the page no longer says that it works.
			const double Elapsed = FPlatformTime::Seconds() - OpenedAt;
			if (Elapsed < 4.0 || (bExported && Shown.IsValid() && Elapsed < 60.0 && Shown->GetStatus() == TEXT("Export en cours...")))
			{
				return true;
			}
			if (bExported && Shown.IsValid())
			{
				UE_LOG(LogRixeTest, Log, TEXT("rixe.test.datapage: export says: %s"), *Shown->GetStatus());
			}
			P->CloseFriendsPanel();
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.datapage: closed"));
			return false;
		}
		if (P->GetCounter(RixeCareerCounters::MatchesPlayed) < Goal || !GI->GetFirstLocalPlayerController())
		{
			return true;
		}
		P->OpenFriendsPanel();
		const TSharedPtr<SRixeFriendsPanel> Panel = P->GetFriendsPanel();
		const TSharedPtr<SRixeSavePanel> Page = Panel.IsValid() ? Panel->GetDataPage() : nullptr;
		if (!Page.IsValid())
		{
			UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.datapage: no data page"));
			return false;
		}
		Panel->ShowDataPage(true);
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.datapage: %s | %s"), *Page->StatsText().Replace(TEXT("\n"), TEXT(" | ")), *CareerLine(GI));
		if (!ShotPath.IsEmpty() && GEngine)
		{
			GEngine->Exec(GI->GetWorld(), *FString::Printf(TEXT("rixe.gfx.Shot %s 1"), *ShotPath));
		}
		OpenedAt = FPlatformTime::Seconds();
		return true;
	}), 0.5f);
}

/** Once the history holds More further matches: opens it by a click, logs both texts, and takes an optional screenshot. */
static void MatchesPage(const TArray<FString>& Args, UWorld* World)
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	URixeLocalProfileSubsystem* P0 = WeakGI.IsValid() ? WeakGI->GetSubsystem<URixeLocalProfileSubsystem>() : nullptr;
	const int32 Goal = (P0 ? P0->GetMatches().Num() : 0) + (Args.Num() > 0 ? FMath::Max(0, FCString::Atoi(*Args[0])) : 0);
	const FString ShotPath = Args.Num() > 1 ? Args[1] : FString();
	const double Start = FPlatformTime::Seconds();
	int32 Step = 0;
	double Next = 0.0;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Goal, ShotPath, Start, Step, Next](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		URixeLocalProfileSubsystem* P = GI ? GI->GetSubsystem<URixeLocalProfileSubsystem>() : nullptr;
		const double Now = FPlatformTime::Seconds();
		if (!P || Now - Start > 1800.0)
		{
			UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.matches: gave up"));
			return false;
		}
		if (Now < Next)
		{
			return true;
		}
		if (Step == 0)
		{
			if (P->GetMatches().Num() < Goal || !GI->GetFirstLocalPlayerController())
			{
				return true;
			}
			P->OpenFriendsPanel();
			if (P->GetFriendsPanel().IsValid())
			{
				P->GetFriendsPanel()->ShowDataPage(true);
			}
			Step = 1;
			Next = Now + 1.5;
			return true;
		}
		const TSharedPtr<SRixeFriendsPanel> Panel = P->GetFriendsPanel();
		const TSharedPtr<SRixeSavePanel> Page = Panel.IsValid() ? Panel->GetDataPage() : nullptr;
		if (!Page.IsValid())
		{
			UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.matches: no data page"));
			return false;
		}
		if (Step == 1)
		{
			const bool bClicked = ClickSlateButton(Page.ToSharedRef(), NSLOCTEXT("RixeSavePanel", "History", "Historique des parties").ToString());
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.matches: clicked=%d shown=%d"), bClicked, Page->IsHistoryShown());
			if (const TSharedPtr<SRixeMatchHistoryPanel> History = Page->GetHistoryPage())
			{
				UE_LOG(LogRixeTest, Log, TEXT("rixe.test.matches: totals: %s"), *History->GetTotalsText().Replace(TEXT("\n"), TEXT(" | ")));
				UE_LOG(LogRixeTest, Log, TEXT("rixe.test.matches: list: %s"), *History->GetMatchesText().Replace(TEXT("\n"), TEXT(" | ")));
			}
			if (!ShotPath.IsEmpty() && GEngine)
			{
				GEngine->Exec(GI->GetWorld(), *FString::Printf(TEXT("rixe.gfx.Shot %s 1"), *ShotPath));
			}
			Step = 2;
			Next = Now + 4.0;
			return true;
		}
		P->CloseFriendsPanel();
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.matches: closed"));
		return false;
	}), 0.5f);
}

static FAutoConsoleCommandWithWorldAndArgs MatchesPageCmd(TEXT("rixe.test.matches"),
	TEXT("Test only: once M more matches are in the history, open it by a click and log its texts, optional screenshot. Args: M [PATH]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MatchesPage));

/** The menu on screen, or null. */
static UUserWidget* ShownMenu(const UWorld* World)
{
	for (TObjectIterator<UUserWidget> It; It; ++It)
	{
		if (It->GetWorld() == World && It->IsInViewport() && It->WidgetTree && It->WidgetTree->FindWidget(TEXT("PageKeys")))
		{
			return *It;
		}
	}
	return nullptr;
}

/** Name of the action (mapping) and row of every line of the keys tab. */
static TArray<TPair<FString, UUserWidget*>> KeyRows(const UUserWidget& Menu)
{
	TArray<TPair<FString, UUserWidget*>> Rows;
	const UPanelWidget* List = Cast<UPanelWidget>(Menu.WidgetTree->FindWidget(TEXT("KeyList")));
	for (UWidget* Child : List ? List->GetAllChildren() : TArray<UWidget*>())
	{
		UUserWidget* Row = Cast<UUserWidget>(Child);
		if (const FNameProperty* Name = Row ? FindFProperty<FNameProperty>(Row->GetClass(), TEXT("MappingName")) : nullptr)
		{
			Rows.Emplace(Name->GetPropertyValue_InContainer(Row).ToString(), Row);
		}
	}
	return Rows;
}

static void Keys(const TArray<FString>& Args, UWorld* World)
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	UUserWidget* Menu = ShownMenu(World);
	UFunction* Open = PC && !Menu ? PC->FindFunction(TEXT("OpenRixeMenu")) : nullptr;
	if (Open && Open->NumParms == 0)
	{
		PC->ProcessEvent(Open, nullptr);
		Menu = ShownMenu(World);
	}
	UButton* Tab = Menu ? Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("TabKeys"))) : nullptr;
	if (!Tab)
	{
		UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.keys: no menu"));
		return;
	}
	if (!RixeKeyBindings::IsShown(*Menu))
	{
		Tab->OnClicked.Broadcast();
	}
	if (Args.Num() > 1)
	{
		bool bDone = false;
		for (const auto& [Action, Row] : KeyRows(*Menu))
		{
			if (Action != Args[0])
			{
				continue;
			}
			if (Args[1] == TEXT("default"))
			{
				const UButton* Reset = Cast<UButton>(Row->WidgetTree->FindWidget(TEXT("RixeKeyReset")));
				bDone = Reset && Reset->GetVisibility() == ESlateVisibility::Visible;
				if (bDone)
				{
					Reset->OnClicked.Broadcast();
				}
			}
			else if (UInputKeySelector* Box = Cast<UInputKeySelector>(Row->GetWidgetFromName(TEXT("Key1"))))
			{
				Box->OnKeySelected.Broadcast(FInputChord(FKey(*Args[1])));
				bDone = true;
			}
		}
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.keys: %s %s %s"), *Args[0], *Args[1], bDone ? TEXT("done") : TEXT("not done"));
	}
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakMenu = TWeakObjectPtr<UUserWidget>(Menu), Named = Args.Num() > 1 ? Args[0] : FString()](float)
	{
		const UUserWidget* Shown = WeakMenu.Get();
		if (!Shown)
		{
			return false;
		}
		TArray<FString> Shared, Changed;
		FString InBox;
		for (const auto& [Action, Row] : KeyRows(*Shown))
		{
			const UTextBlock* Name = Cast<UTextBlock>(Row->GetWidgetFromName(TEXT("Lbl")));
			const UWidget* Reset = Row->WidgetTree->FindWidget(TEXT("RixeKeyReset"));
			if (Name && Name->GetColorAndOpacity() == FSlateColor(RixeKeyBindings::Warning))
			{
				Shared.Add(Action);
			}
			if (Reset && Reset->GetVisibility() == ESlateVisibility::Visible)
			{
				Changed.Add(Action);
			}
			const UInputKeySelector* Box = Action == Named ? Cast<UInputKeySelector>(Row->GetWidgetFromName(TEXT("Key1"))) : nullptr;
			if (Box)
			{
				InBox = Box->GetSelectedKey().Key.ToString();
			}
		}
		const UTextBlock* Note = Cast<UTextBlock>(Shown->WidgetTree->FindWidget(TEXT("RixeKeyConflicts")));
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.keys: shown %d, shared [%s], changed [%s], box [%s], note [%s]"), RixeKeyBindings::IsShown(*Shown),
			*FString::Join(Shared, TEXT(" ")), *FString::Join(Changed, TEXT(" ")), *InBox,
			Note && Note->IsVisible() ? *Note->GetText().ToString().Replace(TEXT("\n"), TEXT(" | ")) : TEXT(""));
		return false;
	}), 0.5f);
}

static FAutoConsoleCommandWithWorldAndArgs KeysCmd(TEXT("rixe.test.keys"),
	TEXT("rixe.test.keys [ACTION KEY|default]: opens the keys tab, chooses a key or resets one action, then logs the warnings. Test only."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Keys));

static FAutoConsoleCommandWithWorldAndArgs DataPageCmd(TEXT("rixe.test.datapage"),
	TEXT("Test only: once M more matches are in the career, open Mes donnees, log its level text, optional screenshot and readable export by a click. Args: M [PATH [FOLDER]]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DataPage));

/** Calls Visit for each widget that is shown, from the front window to the back; Button is the nearest button around it. Stops when Visit says true. */
static bool VisitShown(const TSharedRef<SWidget>& Widget, const TSharedPtr<SWidget>& Around, TFunctionRef<bool(const TSharedRef<SWidget>&, const TSharedPtr<SWidget>&)> Visit)
{
	if (!Widget->GetVisibility().IsVisible())
	{
		return false;
	}
	const TSharedPtr<SWidget> Button = Widget->GetType() == TEXT("SButton") ? TSharedPtr<SWidget>(Widget) : Around;
	if (Visit(Widget, Button))
	{
		return true;
	}
	if (Widget->GetType() == TEXT("SWidgetSwitcher"))
	{
		const TSharedPtr<SWidget> Page = StaticCastSharedRef<SWidgetSwitcher>(Widget)->GetActiveWidget();
		return Page.IsValid() && VisitShown(Page.ToSharedRef(), Button, Visit);
	}
	FChildren* Children = Widget->GetChildren();
	for (int32 i = 0; i < Children->Num(); ++i)
	{
		if (VisitShown(Children->GetChildAt(i), Button, Visit))
		{
			return true;
		}
	}
	return false;
}

static bool VisitWindows(TFunctionRef<bool(const TSharedRef<SWidget>&, const TSharedPtr<SWidget>&)> Visit)
{
	const TArray<TSharedRef<SWindow>> Windows = FSlateApplication::Get().GetInteractiveTopLevelWindows();
	for (int32 i = Windows.Num() - 1; i >= 0; --i)
	{
		if (VisitShown(Windows[i], nullptr, Visit))
		{
			return true;
		}
	}
	return false;
}

/** Clicks what the step names. When it is out of sight in a scrolled list, scrolls to it: the next try clicks it. */
static bool UiClick(const UWorld* World, const FString& Target)
{
	TArray<TSharedPtr<SWidget>> Found;
	const UUserWidget* Menu = ShownMenu(World);
	if (Target.StartsWith(TEXT("#")))
	{
		const UWidget* Named = Menu ? Menu->WidgetTree->FindWidget(FName(*Target.Mid(1))) : nullptr;
		Found.Add(Named ? Named->GetCachedWidget() : nullptr);
	}
	else if (Target.StartsWith(TEXT("@")))
	{
		for (const auto& [Action, Row] : Menu ? KeyRows(*Menu) : TArray<TPair<FString, UUserWidget*>>())
		{
			const UWidget* Box = Action == Target.Mid(1) ? Row->GetWidgetFromName(TEXT("Key1")) : nullptr;
			Found.Add(Box ? Box->GetCachedWidget() : nullptr);
		}
	}
	else
	{
		FString Start = Target;
		const bool bStart = Start.RemoveFromEnd(TEXT("*"));
		VisitWindows([&Found, &Start, bStart](const TSharedRef<SWidget>& Widget, const TSharedPtr<SWidget>& Button)
		{
			if (Button.IsValid() && Widget->GetType() == TEXT("STextBlock"))
			{
				const FString Label = StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString();
				if (Label == Start || (bStart && Label.StartsWith(Start)))
				{
					Found.Add(Button);
				}
			}
			return false;
		});
	}
	Found.RemoveAll([](const TSharedPtr<SWidget>& Widget) { return !Widget.IsValid(); });
	for (const TSharedPtr<SWidget>& Widget : Found)
	{
		FVector2D Centre;
		if (IsReachable(Widget.ToSharedRef(), Centre))
		{
			bool bPressed = false;
			ClickAt(Centre, [&bPressed, &Widget]() { bPressed = Widget->HasMouseCapture() || Widget->HasAnyUserFocusOrFocusedDescendants() || FSlateApplication::Get().HasAnyMouseCaptor(); });
			return bPressed;
		}
	}
	for (const TSharedPtr<SWidget>& Widget : Found)
	{
		for (TSharedPtr<SWidget> Up = Widget->GetParentWidget(); Up.IsValid(); Up = Up->GetParentWidget())
		{
			if (Up->GetType() == TEXT("SScrollBox"))
			{
				StaticCastSharedPtr<SScrollBox>(Up)->ScrollDescendantIntoView(Widget, false);
				break;
			}
		}
	}
	return false;
}

static void UiKey(const FKey& Key)
{
	const uint32* KeyCode = nullptr;
	const uint32* CharCode = nullptr;
	FInputKeyManager::Get().GetCodesFromKey(Key, KeyCode, CharCode);
	const FKeyEvent Event(Key, FModifierKeysState(), 0, false, CharCode ? *CharCode : 0, KeyCode ? *KeyCode : 0);
	FSlateApplication::Get().ProcessKeyDownEvent(Event);
	FSlateApplication::Get().ProcessKeyUpEvent(Event);
}

/** Clicks the text box, erases what it has and types the text, one character after the other. */
static bool UiType(int32 Nth, const FString& Text)
{
	TSharedPtr<SEditableText> Box;
	FVector2D Point = FVector2D::ZeroVector;
	VisitWindows([&Box, &Point, &Nth](const TSharedRef<SWidget>& Widget, const TSharedPtr<SWidget>&)
	{
		FVector2D Centre;
		if (Widget->GetType() == TEXT("SEditableText") && IsReachable(Widget, Centre) && --Nth == 0)
		{
			Box = StaticCastSharedRef<SEditableText>(Widget);
			Point = Centre;
		}
		return Box.IsValid();
	});
	if (!Box.IsValid())
	{
		return false;
	}
	ClickAt(Point, []() {});
	if (!Box->HasAnyUserFocus().IsSet())
	{
		return false;
	}
	FSlateApplication& Slate = FSlateApplication::Get();
	const auto Char = [&Slate](TCHAR C) { Slate.ProcessKeyCharEvent(FCharacterEvent(C, FModifierKeysState(), 0, false)); };
	UiKey(EKeys::End);
	for (int32 i = Box->GetText().ToString().Len(); i > 0; --i)
	{
		Char(TCHAR(8));
	}
	for (const TCHAR C : Text)
	{
		Char(C);
	}
	return Box->GetText().ToString() == Text;
}

static void UiPrefs(UWorld* World)
{
	const APlayerController* PC = World->GetFirstPlayerController();
	const ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
	const URixeCrosshairSubsystem* Crosshair = Player ? Player->GetSubsystem<URixeCrosshairSubsystem>() : nullptr;
	URixeAudioSubsystem* Audio = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<URixeAudioSubsystem>() : nullptr;
	FString Style, Sounds;
	if (Crosshair)
	{
		FRixeCrosshairStyle::StaticStruct()->ExportText(Style, &Crosshair->GetStyle(), nullptr, nullptr, PPF_None, nullptr);
	}
	if (const URixeSoundPrefs* Prefs = Audio ? Audio->GetPrefs() : nullptr)
	{
		for (TFieldIterator<FProperty> It(URixeSoundPrefs::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
		{
			Sounds += It->GetName() + TEXT("=");
			It->ExportText_InContainer(0, Sounds, Prefs, nullptr, nullptr, PPF_None);
			Sounds += TEXT(" ");
		}
	}
	UE_LOG(LogRixeTest, Log, TEXT("rixe.test.ui: crosshair %s"), *Style);
	UE_LOG(LogRixeTest, Log, TEXT("rixe.test.ui: sounds %s"), *Sounds.TrimEnd());
}

/** One try of a step. */
static bool UiStep(UWorld* World, const FString& Step)
{
	FString Verb, Rest;
	if (!Step.Split(TEXT(" "), &Verb, &Rest))
	{
		Verb = Step;
	}
	if (Verb == TEXT("menu"))
	{
		APlayerController* PC = World->GetFirstPlayerController();
		UFunction* Open = PC && !ShownMenu(World) ? PC->FindFunction(TEXT("OpenRixeMenu")) : nullptr;
		if (Open && Open->NumParms == 0)
		{
			PC->ProcessEvent(Open, nullptr);
		}
		return ShownMenu(World) != nullptr;
	}
	if (Verb == TEXT("click"))
	{
		return UiClick(World, Rest);
	}
	if (Verb == TEXT("type"))
	{
		FString Nth, Text;
		return Rest.Split(TEXT(" "), &Nth, &Text) && UiType(FCString::Atoi(*Nth), Text);
	}
	if (Verb == TEXT("press"))
	{
		const FKey Key(*Rest);
		if (Key.IsValid())
		{
			UiKey(Key);
		}
		return Key.IsValid();
	}
	if (Verb == TEXT("until"))
	{
		return VisitWindows([&Rest](const TSharedRef<SWidget>& Widget, const TSharedPtr<SWidget>&)
		{
			const FString Text = Widget->GetType() == TEXT("STextBlock") ? StaticCastSharedRef<STextBlock>(Widget)->GetText().ToString() : FString();
			const bool bFound = Text.Contains(Rest, ESearchCase::CaseSensitive);
			if (bFound)
			{
				UE_LOG(LogRixeTest, Log, TEXT("rixe.test.ui: reads: %s"), *Text.Replace(TEXT("\n"), TEXT(" | ")));
			}
			return bFound;
		});
	}
	if (Verb == TEXT("prefs"))
	{
		UiPrefs(World);
		return true;
	}
	if (Verb == TEXT("file"))
	{
		return FPaths::FileExists(Rest);
	}
	if (Verb == TEXT("run"))
	{
		return GEngine && GEngine->Exec(World, *Rest);
	}
	return false;
}

static void Ui(const TArray<FString>& Args, UWorld* World)
{
	TArray<FString> Steps;
	FString::Join(Args, TEXT(" ")).ParseIntoArray(Steps, TEXT(" ; "));
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	double Since = -1.0;
	int32 At = 0;
	// Two steps are at least 0.3 s apart: the page that a click opens needs a frame to have a place on the screen.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Steps, Since, At](float) mutable
	{
		UWorld* Now = WeakGI.IsValid() ? WeakGI->GetWorld() : nullptr;
		if (!WeakGI.IsValid() || At >= Steps.Num())
		{
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.ui: finished"));
			return false;
		}
		const double Clock = FPlatformTime::Seconds();
		Since = Since < 0.0 ? Clock : Since;
		const FString& Step = Steps[At];
		const bool bDone = Now && UiStep(Now, Step);
		const double Limit = At == 0 || Step.StartsWith(TEXT("until ")) || Step.StartsWith(TEXT("file ")) ? 90.0 : 30.0;
		if (!bDone && Clock - Since < Limit)
		{
			return true;
		}
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.ui: %s -> %s"), *Step, bDone ? TEXT("done") : TEXT("FAILED"));
		++At;
		Since = -1.0;
		return bDone;
	}), 0.3f);
}

static FAutoConsoleCommandWithWorldAndArgs UiCmd(TEXT("rixe.test.ui"),
	TEXT("Test only: uses the menus with the mouse and the keyboard, one step after the other. Args: STEP ; STEP ; ... (menu | click TARGET | type N TEXT | press KEY | until TEXT | file PATH | run COMMAND | prefs)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Ui));

static void LobbyBug(const TArray<FString>& Args, UWorld* World)
{
	TWeakObjectPtr<UGameInstance> WeakGI = World ? World->GetGameInstance() : nullptr;
	const FString ShotPath = Args.Num() > 0 ? Args[0] : FString();
	const double Start = FPlatformTime::Seconds();
	bool bOpened = false;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, ShotPath, Start, bOpened](float) mutable
	{
		UGameInstance* GI = WeakGI.Get();
		const URixeLocalProfileSubsystem* P = GI ? GI->GetSubsystem<URixeLocalProfileSubsystem>() : nullptr;
		UWorld* W = GI ? GI->GetWorld() : nullptr;
		if (!P || FPlatformTime::Seconds() - Start > 600.0)
		{
			UE_LOG(LogRixeTest, Warning, TEXT("rixe.test.lobbybug: gave up"));
			return false;
		}
		if (bOpened)
		{
			if (P->GetFriendsPanel())
			{
				return true;	// until the match starts, or the player closes it
			}
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.lobbybug: closed"));
			return false;
		}
		for (ARixeLobbyView* Lobby : TActorRange<ARixeLobbyView>(W))
		{
			Lobby->OpenBugReport();
			const TSharedPtr<SRixeFriendsPanel> Panel = P->GetFriendsPanel();
			bOpened = Panel && Panel->IsBugPageShown();
			UE_LOG(LogRixeTest, Log, TEXT("rixe.test.lobbybug: %s"), bOpened ? TEXT("open") : TEXT("not open"));
			if (bOpened && !ShotPath.IsEmpty() && GEngine)
			{
				GEngine->Exec(W, *FString::Printf(TEXT("rixe.gfx.Shot %s 1"), *ShotPath));
			}
			return bOpened;
		}
		return true;
	}), 0.5f);
}

static void SendTestPing(const TArray<FString>& Args, UWorld* World)
{
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	if (!Game || Args.IsEmpty())
	{
		return;
	}
	const ERixePing Kind = static_cast<ERixePing>(FMath::Clamp(FCString::Atoi(*Args[0]), 0, static_cast<int32>(ERixePing::Count) - 1));
	const float Every = Args.IsValidIndex(1) ? FMath::Max(FCString::Atof(*Args[1]), 0.f) : 1.f;
	const int32 Times = Args.IsValidIndex(2) ? FMath::Clamp(FCString::Atoi(*Args[2]), 1, 1000) : 1;
	const auto Ask = [Kind](const UGameInstance* From)
	{
		const APlayerController* PC = From ? From->GetFirstLocalPlayerController() : nullptr;
		ARixePlayerState* State = PC ? PC->GetPlayerState<ARixePlayerState>() : nullptr;
		if (State)
		{
			State->ServerRixePing(Kind);
		}
		UE_LOG(LogRixeTest, Log, TEXT("rixe.test.ping: %d %s"), static_cast<int32>(Kind), State ? TEXT("asked") : TEXT("no player"));
	};
	if (Every <= 0.f)
	{
		for (int32 i = 0; i < Times; ++i)
		{
			Ask(Game);
		}
		return;
	}
	Ask(Game);
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak = TWeakObjectPtr<const UGameInstance>(Game), Ask, Left = Times - 1](float) mutable
	{
		if (Left-- <= 0 || !Weak.IsValid())
		{
			return false;
		}
		Ask(Weak.Get());
		return true;
	}), Every);
}

static FAutoConsoleCommandWithWorldAndArgs PingCmd(TEXT("rixe.test.ping"),
	TEXT("Test only: ask the server for a team ping. Args: KIND [SECONDS] [TIMES]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SendTestPing));

static FAutoConsoleCommandWithWorldAndArgs LobbyBugCmd(TEXT("rixe.test.lobbybug"),
	TEXT("Test only: in the next lobby, open the bug report from the lobby button, log when it closes, optional screenshot. Args: [PATH]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LobbyBug));
}
#endif
