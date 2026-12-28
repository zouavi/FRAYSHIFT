// RIXE server moderation, see RixeModeration.h.
#include "RixeModeration.h"
#include "RixePlayerState.h"
#include "RixePrivateCodeSubsystem.h"
#include "RixeRejoin.h"
#include "RixeSaveFile.h"

#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeModeration, Log, All);

namespace RixeModeration
{
static FString HostOnly() { return NSLOCTEXT("RixeModeration", "LabelHostOnly497", "Réservé à l'hôte de la partie.").ToString(); }
/** The log is cut here; the previous one is kept once. */
static constexpr int64 MaxLogBytes = 256 * 1024;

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

static APlayerController* FindRemotePlayer(const UWorld* World, const FString& Name)
{
	for (APlayerController* Player : RemotePlayers(World))
	{
		if (Player->PlayerState->GetPlayerName().Equals(Name, ESearchCase::IgnoreCase))
		{
			return Player;
		}
	}
	return nullptr;
}

static void Remove(APlayerController* Player)
{
	const AGameModeBase* GameMode = Player->GetWorld()->GetAuthGameMode();
	if (!GameMode || !GameMode->GameSession)
	{
		return;
	}
	// The seat of a guest of a private game is refused from now on (kick, moderator kick and ban all end here).
	if (UGameInstance* GI = Player->GetGameInstance())
	{
		if (URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>())
		{
			Codes->RefuseSeat(Player);
		}
	}
	// Unpossess before the pawn goes, so that its destruction cannot respawn one for a leaving player.
	APawn* Pawn = Player->GetPawn();
	Player->UnPossess();
	GameMode->GameSession->KickPlayer(Player, NSLOCTEXT("RixeModeration", "LabelKickedByHost498", "Exclu par l'hôte."));
	if (Pawn)
	{
		Pawn->Destroy();
	}
}

static URixeModerationSubsystem* Find(const UWorld* World)
{
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<URixeModerationSubsystem>() : nullptr;
}

static void Command(const TArray<FString>& Args, UWorld* World, const TCHAR* Name)
{
	URixeModerationSubsystem* Moderation = Find(World);
	FString Note;
	if (Moderation && Moderation->HandleChatCommand(FString::Printf(TEXT("%s %s"), Name, *FString::Join(Args, TEXT(" "))), Note, TEXT("console")))
	{
		UE_LOG(LogRixeModeration, Display, TEXT("%s"), *Note);
	}
}

#define RIXE_ADMIN_COMMAND(Var, ConsoleName, Chat, Help) \
	static FAutoConsoleCommandWithWorldAndArgs Var(TEXT(ConsoleName), TEXT(Help), \
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { Command(A, W, TEXT(Chat)); }))

RIXE_ADMIN_COMMAND(GPlayers, "rixe.players", "/joueurs", "Server: lists the remote players.");
RIXE_ADMIN_COMMAND(GKick, "rixe.kick", "/kick", "Server: rixe.kick NAME removes a player.");
RIXE_ADMIN_COMMAND(GBan, "rixe.ban", "/ban", "Server: rixe.ban NAME [Nj|toujours] removes and bans a player.");
RIXE_ADMIN_COMMAND(GBans, "rixe.bans", "/bans", "Server: lists the bans.");
RIXE_ADMIN_COMMAND(GUnban, "rixe.unban", "/unban", "Server: rixe.unban [NAME] lifts one ban, or every ban.");
RIXE_ADMIN_COMMAND(GMod, "rixe.mod", "/modo", "Server: rixe.mod NAME lets a player use /kick.");
RIXE_ADMIN_COMMAND(GUnmod, "rixe.unmod", "/demodo", "Server: takes that right back.");
#undef RIXE_ADMIN_COMMAND

#if !UE_BUILD_SHIPPING
// Test only (Tools/net_moderation_test.py): on a client, types /kick NAME once the host has made this player a
// moderator and NAME is in the game.
static FAutoConsoleCommandWithWorldAndArgs GTestModKick(TEXT("rixe.test.modkick"), TEXT("rixe.test.modkick NAME"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() < 1 || !World)
		{
			return;
		}
		TWeakObjectPtr<UGameInstance> WeakGI = World->GetGameInstance();
		const FString Target = Args[0];
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakGI, Target](float)
		{
			UGameInstance* GI = WeakGI.Get();
			const UWorld* W = GI ? GI->GetWorld() : nullptr;
			if (!GI)
			{
				return false;
			}
			const APlayerController* Local = GI->GetFirstLocalPlayerController();
			const ARixePlayerState* Mine = Local ? Local->GetPlayerState<ARixePlayerState>() : nullptr;
			if (!W || !W->GetGameState() || !Mine || !Mine->bRixeModerator)
			{
				return true;
			}
			const bool bThere = W->GetGameState()->PlayerArray.ContainsByPredicate(
				[&Target](const APlayerState* PS) { return PS && PS->GetPlayerName() == Target; });
			if (!bThere)
			{
				return true;
			}
			FString Note;
			const bool bHandled = Find(W)->HandleChatCommand(TEXT("/kick ") + Target, Note);
			UE_LOG(LogRixeModeration, Log, TEXT("rixe.test.modkick %s: %s"), *Target, bHandled ? *Note : TEXT("(not handled)"));
			return false;
		}), 1.0f);
	}));
#endif
}

bool URixeModerationSubsystem::ParseBanDuration(const FString& Text, int32& OutDays)
{
	const FString Value = Text.TrimStartAndEnd().ToLower();
	if (Value.IsEmpty())
	{
		OutDays = UntilStop;
		return true;
	}
	if (Value == TEXT("toujours"))
	{
		OutDays = NoEnd;
		return true;
	}
	const FString Number = Value.LeftChop(1);
	if (!Value.EndsWith(TEXT("j")) || Number.IsEmpty() || Number.Len() > 4)
	{
		return false;
	}
	for (const TCHAR Char : Number)
	{
		if (!FChar::IsDigit(Char))
		{
			return false;
		}
	}
	OutDays = FCString::Atoi(*Number);
	return OutDays >= 1 && OutDays <= MaxDays;
}

bool URixeModerationSubsystem::HandleChatCommand(const FString& Msg, FString& OutNote, const FString& Actor)
{
	const FString Line = Msg.TrimStartAndEnd();
	FString Cmd = Line;
	FString Args;
	Line.Split(TEXT(" "), &Cmd, &Args);
	Args.TrimStartAndEndInline();
	Cmd.ToLowerInline();

	const bool bNeedsName = Cmd == TEXT("/kick") || Cmd == TEXT("/ban") || Cmd == TEXT("/modo") || Cmd == TEXT("/demodo");
	if (!bNeedsName && Cmd != TEXT("/joueurs") && Cmd != TEXT("/bans") && Cmd != TEXT("/unban"))
	{
		return false;
	}

	// A player name may hold spaces: only a duration at the end of /ban is not part of it.
	FString Name = Args;
	int32 Days = UntilStop;
	int32 Space = INDEX_NONE;
	if (Cmd == TEXT("/ban") && Args.FindLastChar(TEXT(' '), Space) && ParseBanDuration(Args.Mid(Space + 1), Days))
	{
		Name = Args.Left(Space).TrimEnd();
	}
	if (bNeedsName && Name.IsEmpty())
	{
		OutNote = FString::Format(*NSLOCTEXT("RixeModeration", "LabelUsage0NameJoueursToListPlayers511", "Usage : {0} NOM (/joueurs pour la liste)").ToString(), {Cmd});
		return true;
	}

	const UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		// Not the server. A moderator may ask it to remove someone; it checks the right itself.
		OutNote = RixeModeration::HostOnly();
		const APlayerController* Local = World ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
		ARixePlayerState* Mine = Local ? Local->GetPlayerState<ARixePlayerState>() : nullptr;
		if (Cmd == TEXT("/kick") && !Args.IsEmpty() && Mine && Mine->bRixeModerator)
		{
			Mine->ServerRixeModeratorKick(Args.Left(64));
			OutNote = NSLOCTEXT("RixeModeration", "LabelKickRequestSentToServer512", "Demande d'exclusion envoyée au serveur.").ToString();
		}
		return true;
	}

	if (Cmd == TEXT("/joueurs"))
	{
		OutNote = ListPlayers();
	}
	else if (Cmd == TEXT("/bans"))
	{
		OutNote = DescribeBans();
	}
	else if (Cmd == TEXT("/kick"))
	{
		OutNote = Kick(Name, false, UntilStop, Actor);
	}
	else if (Cmd == TEXT("/ban"))
	{
		OutNote = Kick(Name, true, Days, Actor);
	}
	else if (Cmd == TEXT("/modo") || Cmd == TEXT("/demodo"))
	{
		OutNote = SetModerator(Name, Cmd == TEXT("/modo"), Actor);
	}
	else
	{
		const int32 Count = LiftBans(Args);
		Trace(Actor, TEXT("unban"), Args.IsEmpty() ? FString(TEXT("*")) : Args);
		OutNote = FString::Format(*NSLOCTEXT("RixeModeration", "LabelBansLifted0514", "Bannissements levés : {0}.").ToString(), {FString::FromInt(Count)});
	}
	return true;
}

bool URixeModerationSubsystem::RemoveAbsent(const FString& PlayerName, bool bBan, int32 Days, FString& OutName)
{
	URixeRejoinSubsystem* Rejoin = GetGameInstance()->GetSubsystem<URixeRejoinSubsystem>();
	URixePrivateCodeSubsystem* Codes = GetGameInstance()->GetSubsystem<URixePrivateCodeSubsystem>();
	FString Seat;
	FRixeRejoinRecord Record;
	if (!Rejoin || !Codes || !Rejoin->RemoveAbsent(PlayerName, Seat, Record))
	{
		return false;
	}
	Codes->RefuseAbsentSeat(Seat);
	if (bBan)
	{
		Ban(Record.Address, Record.Name, Days);
	}
	OutName = Record.Name;
	return true;
}

FString URixeModerationSubsystem::Kick(const FString& PlayerName, bool bBan, int32 Days, const FString& Actor)
{
	const UWorld* World = GetGameInstance()->GetWorld();
	APlayerController* Player = RixeModeration::FindRemotePlayer(World, PlayerName);
	FString Found;
	if (Player)
	{
		Found = Player->PlayerState->GetPlayerName();
		if (bBan)
		{
			Ban(Player->GetPlayerNetworkAddress(), Found, Days);
		}
		RixeModeration::Remove(Player);
	}
	else if (!RemoveAbsent(PlayerName, bBan, Days, Found))
	{
		return FString::Format(*NSLOCTEXT("RixeModeration", "LabelNoRemotePlayerNamed0UseJoueursTo515", "Aucun joueur distant nommé {0} (/joueurs pour la liste).").ToString(), {PlayerName});
	}
	const FString Action = !bBan ? FString(TEXT("kick"))
		: Days == UntilStop ? FString(TEXT("ban")) : Days == NoEnd ? FString(TEXT("ban toujours")) : FString::Printf(TEXT("ban %dj"), Days);
	Trace(Actor, *Action, Found);
	UE_LOG(LogRixeModeration, Log, TEXT("Removed %s%s."), *Found, bBan ? TEXT(" and banned the address") : TEXT(""));
	if (!bBan)
	{
		return FString::Format(*NSLOCTEXT("RixeModeration", "Label0WasKicked520", "{0} est exclu.").ToString(), {Found});
	}
	if (Days == UntilStop)
	{
		return FString::Format(*NSLOCTEXT("RixeModeration", "Label0WasKickedAndBannedUntilTheGameC521", "{0} est exclu et banni jusqu'à l'arrêt du jeu.").ToString(), {Found});
	}
	return Days == NoEnd ? FString::Format(*NSLOCTEXT("RixeModeration", "Label0WasKickedAndPermanentlyBanned522", "{0} est exclu et banni sans limite de durée.").ToString(), {Found})
		: FString::Format(*NSLOCTEXT("RixeModeration", "Label0WasKickedAndBannedFor1Days523", "{0} est exclu et banni pour {1} jour(s).").ToString(), {Found, FString::FromInt(Days)});
}

FString URixeModerationSubsystem::SetModerator(const FString& PlayerName, bool bModerator, const FString& Actor)
{
	const UWorld* World = GetGameInstance()->GetWorld();
	APlayerController* Player = RixeModeration::FindRemotePlayer(World, PlayerName);
	ARixePlayerState* State = Player ? Player->GetPlayerState<ARixePlayerState>() : nullptr;
	if (!State)
	{
		return FString::Format(*NSLOCTEXT("RixeModeration", "LabelNoRemotePlayerNamed0UseJoueursTo515", "Aucun joueur distant nommé {0} (/joueurs pour la liste).").ToString(), {PlayerName});
	}
	if (bModerator)
	{
		Moderators.Add(Cast<UNetConnection>(Player->Player));
	}
	else
	{
		Moderators.Remove(Cast<UNetConnection>(Player->Player));
	}
	State->bRixeModerator = bModerator;
	State->ForceNetUpdate();
	Trace(Actor, bModerator ? TEXT("modo") : TEXT("demodo"), State->GetPlayerName());
	return State->GetPlayerName() + (bModerator ? NSLOCTEXT("RixeModeration", "LabelCanUseKick526", " peut utiliser /kick.").ToString() : NSLOCTEXT("RixeModeration", "LabelIsNoLongerAModerator527", " n'est plus modérateur.").ToString());
}

bool URixeModerationSubsystem::IsModerator(const APlayerController* Player) const
{
	UNetConnection* Connection = Player ? Cast<UNetConnection>(Player->Player) : nullptr;
	return Connection && Moderators.Contains(Connection);
}

void URixeModerationSubsystem::HandleModeratorKick(APlayerController* Moderator, const FString& TargetName)
{
	const UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !World->GetAuthGameMode() || !IsModerator(Moderator) || !Moderator->PlayerState)
	{
		UE_LOG(LogRixeModeration, Log, TEXT("Refused a kick request from a player who is not a moderator."));
		return;
	}
	const FString Actor = Moderator->PlayerState->GetPlayerName();
	// A moderator cannot remove another one (or themselves); the host is never in the remote players.
	const APlayerController* Target = RixeModeration::FindRemotePlayer(World, TargetName);
	if (!Target)
	{
		return;	// only the host removes a player who is away
	}
	if (IsModerator(Target))
	{
		Trace(Actor, TEXT("kick refused (moderator)"), TargetName);
		return;
	}
	Kick(TargetName, false, UntilStop, Actor);
}

FString URixeModerationSubsystem::ListPlayers() const
{
	const UWorld* World = GetGameInstance()->GetWorld();
	TArray<FString> Names;
	for (const APlayerController* Player : RixeModeration::RemotePlayers(World))
	{
		Names.Add(Player->PlayerState->GetPlayerName() + (IsModerator(Player) ? NSLOCTEXT("RixeModeration", "LabelMod529", " (modo)").ToString() : TEXT("")));
	}
	return Names.IsEmpty() ? NSLOCTEXT("RixeModeration", "LabelNoRemotePlayers530", "Aucun joueur distant.").ToString() : NSLOCTEXT("RixeModeration", "LabelPlayers531", "Joueurs : ").ToString() + FString::Join(Names, TEXT(", "));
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

FString URixeModerationSubsystem::DataDir() const
{
	if (!DataDirOverride.IsEmpty())
	{
		return DataDirOverride;
	}
#if !UE_BUILD_SHIPPING
	FString FromCommandLine;
	if (FParse::Value(FCommandLine::Get(), TEXT("RixeAdminDir="), FromCommandLine))
	{
		return FromCommandLine;
	}
#endif
	// Inside the local profile folder, so the player's data reset removes these files too.
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeLocal"));
}

bool URixeModerationSubsystem::LoadStoredBans(TArray<FStoredBan>& Bans) const
{
	Bans.Reset();
	const FString Path = FPaths::Combine(DataDir(), TEXT("ServerBans.txt"));
	FString Text;
	bool bTooLarge = false;
	if (!RixeSaveFile::ReadText(Path, MaxBanFileBytes, Text, bTooLarge))
	{
		if (!IFileManager::Get().FileExists(*Path))
		{
			return true;
		}
		UE_LOG(LogRixeModeration, Warning, TEXT("The ban list %s; its bans do not apply and it is left as it is."),
			bTooLarge ? TEXT("is too large") : TEXT("cannot be read"));
		return false;
	}
	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines);
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	for (const FString& Line : Lines)
	{
		TArray<FString> Fields;
		if (Line.ParseIntoArray(Fields, TEXT("\t"), false) != 4 || Fields[1].IsEmpty())
		{
			continue;
		}
		const int64 Expiry = FCString::Atoi64(*Fields[3]);
		if (Expiry == 0 || Expiry > Now)
		{
			Bans.Add({ Fields[0], Fields[1], Fields[2], Expiry });
		}
	}
	return true;
}

bool URixeModerationSubsystem::SaveStoredBans(const TArray<FStoredBan>& Bans) const
{
	const FString Path = FPaths::Combine(DataDir(), TEXT("ServerBans.txt"));
	if (Bans.IsEmpty())
	{
		return !IFileManager::Get().FileExists(*Path) || IFileManager::Get().Delete(*Path, false, true, true);
	}
	FString Text;
	for (const FStoredBan& Ban : Bans)
	{
		Text += FString::Printf(TEXT("%s\t%s\t%s\t%lld\n"), *Ban.Salt, *Ban.Digest, *Ban.Name, Ban.Expiry);
	}
	return FTCHARToUTF8(*Text).Length() <= MaxBanFileBytes && RixeSaveFile::WriteText(Path, Text);
}

void URixeModerationSubsystem::Ban(const FString& Address, const FString& Name, int32 Days)
{
	if (Address.IsEmpty())
	{
		return;
	}
	// The player chose this name: it must not break the line that holds the ban.
	const FString Stored = Name.Replace(TEXT("\r"), TEXT(" ")).Replace(TEXT("\n"), TEXT(" ")).Replace(TEXT("\t"), TEXT(" "));
	if (Days == UntilStop)
	{
		SessionBans.Add(Address, Name);
		return;
	}
	TArray<FStoredBan> Bans;
	const bool bRead = LoadStoredBans(Bans);
	Bans.RemoveAll([&Address](const FStoredBan& B) { return B.Matches(Address); });
	const FString Salt = FGuid::NewGuid().ToString();
	Bans.Add({ Salt, AddressDigest(Salt, Address), Stored,
		Days == NoEnd ? 0 : FDateTime::UtcNow().ToUnixTimestamp() + static_cast<int64>(Days) * 86400 });
	if (!bRead || !SaveStoredBans(Bans))
	{
		// Still refused until the process stops.
		SessionBans.Add(Address, Name);
		UE_LOG(LogRixeModeration, Warning, TEXT("Could not write the ban list; this ban ends when the game stops."));
	}
}

bool URixeModerationSubsystem::IsBanned(const FString& Address) const
{
	if (Address.IsEmpty() || SessionBans.Contains(Address))
	{
		return !Address.IsEmpty();
	}
	TArray<FStoredBan> Bans;
	LoadStoredBans(Bans);
	return Bans.ContainsByPredicate([&Address](const FStoredBan& B) { return B.Matches(Address); });
}

int32 URixeModerationSubsystem::LiftBans(const FString& Name)
{
	auto Matches = [&Name](const FString& Banned) { return Name.IsEmpty() || Banned.Equals(Name, ESearchCase::IgnoreCase); };
	int32 Freed = 0;
	for (auto It = SessionBans.CreateIterator(); It; ++It)
	{
		if (Matches(It.Value()))
		{
			++Freed;
			It.RemoveCurrent();
		}
	}
	TArray<FStoredBan> Bans;
	if (!LoadStoredBans(Bans))
	{
		return Freed;
	}
	const int32 FromDisk = Bans.RemoveAll([&Matches](const FStoredBan& B) { return Matches(B.Name); });
	// Also rewrites the file without the expired entries.
	if (SaveStoredBans(Bans))
	{
		Freed += FromDisk;
	}
	return Freed;
}

FString URixeModerationSubsystem::AddressDigest(const FString& Salt, const FString& Address)
{
	const FTCHARToUTF8 Key(*Salt);
	const FTCHARToUTF8 Data(*Address);
	uint8 Hash[FSHA1::DigestSize];
	FSHA1::HMACBuffer(Key.Get(), Key.Length(), Data.Get(), Data.Length(), Hash);
	return BytesToHex(Hash, FSHA1::DigestSize);
}

bool URixeModerationSubsystem::FStoredBan::Matches(const FString& Address) const
{
	return AddressDigest(Salt, Address) == Digest;
}

FString URixeModerationSubsystem::DescribeBans() const
{
	TArray<FString> Entries;	// names and ends only
	for (const TPair<FString, FString>& Ban : SessionBans)
	{
		Entries.Add(Ban.Value + NSLOCTEXT("RixeModeration", "LabelUntilShutdown535", " (jusqu'à l'arrêt)").ToString());
	}
	TArray<FStoredBan> Bans;
	if (!LoadStoredBans(Bans))
	{
		Entries.Add(NSLOCTEXT("RixeModeration", "LabelUnreadableListServerbansTxt536", "liste enregistrée illisible (ServerBans.txt)").ToString());
	}
	for (const FStoredBan& Ban : Bans)
	{
		Entries.Add(Ban.Name + (Ban.Expiry == 0 ? NSLOCTEXT("RixeModeration", "LabelPermanent537", " (sans fin)").ToString()
			: NSLOCTEXT("RixeModeration", "LabelUntil538", " (jusqu'au ").ToString() + FDateTime::FromUnixTimestamp(Ban.Expiry).ToString(TEXT("%Y-%m-%d")) + TEXT(")")));
	}
	return Entries.IsEmpty() ? NSLOCTEXT("RixeModeration", "LabelNoBans539", "Aucun bannissement.").ToString() : NSLOCTEXT("RixeModeration", "LabelBans540", "Bannissements : ").ToString() + FString::Join(Entries, TEXT(", "));
}

void URixeModerationSubsystem::Trace(const FString& Actor, const TCHAR* Action, const FString& Target) const
{
	const FString Path = FPaths::Combine(DataDir(), TEXT("ServerAdmin.log"));
	if (IFileManager::Get().FileSize(*Path) > RixeModeration::MaxLogBytes)
	{
		IFileManager::Get().Move(*(Path + TEXT(".old")), *Path, true, true);
	}
	// One line per action: what a player typed cannot start a second one.
	auto Clean = [](FString Text) { return Text.Left(64).Replace(TEXT("\r"), TEXT(" ")).Replace(TEXT("\n"), TEXT(" ")).Replace(TEXT("\t"), TEXT(" ")); };
	const FString Line = FString::Printf(TEXT("%s\t%s\t%s\t%s\n"), *FDateTime::UtcNow().ToIso8601(), *Clean(Actor), Action, *Clean(Target));
	if (!FFileHelper::SaveStringToFile(Line, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append))
	{
		UE_LOG(LogRixeModeration, Warning, TEXT("Could not write the admin log."));
	}
}
