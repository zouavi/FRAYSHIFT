// RIXE server moderation, see RixeModeration.h.
#include "RixeModeration.h"

#include "Engine/GameInstance.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeModeration, Log, All);

namespace RixeModeration
{
static const TCHAR* HostOnly = TEXT("Réservé à l'hôte de la partie.");

/** The server's players that came through the network (never the host's own controller, never a bot). */
static TArray<APlayerController*> RemotePlayers(const UWorld* World)
{
	TArray<APlayerController*> Players;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Player = It->Get();
		if (Player && Player->PlayerState && Cast<UNetConnection>(Player->Player))
		{
			Players.Add(Player);
		}
	}
	return Players;
}

static void Remove(APlayerController* Player)
{
	const AGameModeBase* GameMode = Player->GetWorld()->GetAuthGameMode();
	if (!GameMode || !GameMode->GameSession)
	{
		return;
	}
	// Unpossess before the pawn goes, so that its destruction cannot respawn one for a leaving player.
	APawn* Pawn = Player->GetPawn();
	Player->UnPossess();
	GameMode->GameSession->KickPlayer(Player, FText::FromString(TEXT("Exclu par l'hôte.")));
	if (Pawn)
	{
		Pawn->Destroy();
	}
}

static void Command(const TArray<FString>& Args, UWorld* World, const TCHAR* Name)
{
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	URixeModerationSubsystem* Moderation = GI ? GI->GetSubsystem<URixeModerationSubsystem>() : nullptr;
	FString Note;
	if (Moderation && Moderation->HandleChatCommand(FString::Printf(TEXT("%s %s"), Name, *FString::Join(Args, TEXT(" "))), Note))
	{
		UE_LOG(LogRixeModeration, Display, TEXT("%s"), *Note);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GPlayers(TEXT("rixe.players"), TEXT("Server: lists the remote players."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { Command(A, W, TEXT("/joueurs")); }));
static FAutoConsoleCommandWithWorldAndArgs GKick(TEXT("rixe.kick"), TEXT("Server: rixe.kick NAME removes a player."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { Command(A, W, TEXT("/kick")); }));
static FAutoConsoleCommandWithWorldAndArgs GBan(TEXT("rixe.ban"), TEXT("Server: rixe.ban NAME removes a player until the process stops."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { Command(A, W, TEXT("/ban")); }));
static FAutoConsoleCommandWithWorldAndArgs GUnban(TEXT("rixe.unban"), TEXT("Server: forgets every ban."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { Command(A, W, TEXT("/unban")); }));
}

bool URixeModerationSubsystem::HandleChatCommand(const FString& Msg, FString& OutNote)
{
	const FString Line = Msg.TrimStartAndEnd();
	FString Cmd = Line;
	FString Name;
	Line.Split(TEXT(" "), &Cmd, &Name);
	Name.TrimStartAndEndInline();
	Cmd.ToLowerInline();

	if (Cmd == TEXT("/joueurs"))
	{
		OutNote = ListPlayers();
	}
	else if (Cmd == TEXT("/kick") || Cmd == TEXT("/ban"))
	{
		OutNote = Name.IsEmpty() ? FString::Printf(TEXT("Usage : %s NOM (/joueurs pour la liste)"), *Cmd) : Kick(Name, Cmd == TEXT("/ban"));
	}
	else if (Cmd == TEXT("/unban"))
	{
		OutNote = Unban();
	}
	else
	{
		return false;
	}
	return true;
}

FString URixeModerationSubsystem::Kick(const FString& PlayerName, bool bBan)
{
	const UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return RixeModeration::HostOnly;
	}
	for (APlayerController* Player : RixeModeration::RemotePlayers(World))
	{
		const FString Found = Player->PlayerState->GetPlayerName();
		if (!Found.Equals(PlayerName, ESearchCase::IgnoreCase))
		{
			continue;
		}
		if (bBan)
		{
			Ban(Player->GetPlayerNetworkAddress());
		}
		RixeModeration::Remove(Player);
		UE_LOG(LogRixeModeration, Log, TEXT("Removed %s%s."), *Found, bBan ? TEXT(" and banned the address") : TEXT(""));
		return bBan ? FString::Printf(TEXT("%s est exclu et banni jusqu'à l'arrêt du jeu."), *Found)
			: FString::Printf(TEXT("%s est exclu."), *Found);
	}
	return FString::Printf(TEXT("Aucun joueur distant nommé %s (/joueurs pour la liste)."), *PlayerName);
}

FString URixeModerationSubsystem::Unban()
{
	const UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return RixeModeration::HostOnly;
	}
	const int32 Count = BannedAddresses.Num();
	BannedAddresses.Reset();
	UE_LOG(LogRixeModeration, Log, TEXT("Bans cleared (%d)."), Count);
	return FString::Printf(TEXT("Bannissements levés : %d."), Count);
}

FString URixeModerationSubsystem::ListPlayers() const
{
	const UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		return RixeModeration::HostOnly;
	}
	TArray<FString> Names;
	for (const APlayerController* Player : RixeModeration::RemotePlayers(World))
	{
		Names.Add(Player->PlayerState->GetPlayerName());
	}
	return Names.IsEmpty() ? FString(TEXT("Aucun joueur distant.")) : TEXT("Joueurs : ") + FString::Join(Names, TEXT(", "));
}

void URixeModerationSubsystem::HandlePostLogin(APlayerController* Player)
{
	if (!Player || !IsBanned(Player->GetPlayerNetworkAddress()))
	{
		return;
	}
	// Not inside the login itself: the engine is still using the controller.
	Player->GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Player, [Player]
	{
		UE_LOG(LogRixeModeration, Log, TEXT("Removed a player from a banned address."));
		RixeModeration::Remove(Player);
	}));
}

void URixeModerationSubsystem::Ban(const FString& Address)
{
	if (!Address.IsEmpty())
	{
		BannedAddresses.Add(Address);
	}
}

bool URixeModerationSubsystem::IsBanned(const FString& Address) const
{
	return BannedAddresses.Contains(Address);
}
