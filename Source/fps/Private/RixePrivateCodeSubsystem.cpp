// RIXE phase 3 (private path): connection codes (RixeConnectCode.h). No online service and no account.
#include "RixePrivateCodeSubsystem.h"
#include "RixeGameSession.h"
#include "RixeMenuButtons.h"
#include "RixeModeration.h"
#include "RixeRejoin.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeCommandTexts.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GeneralProjectSettings.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/DateTime.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "TimerManager.h"
#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeCode, Log, All);

namespace RixeCode
{
	constexpr double AttemptWindow = 60.0;
	constexpr int32 MaxAttempts = 5;

	bool ShowNote(const UGameInstance* GI, const FString& Note)
	{
		UClass* HudClass = LoadClass<UObject>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeHUD.WBP_RixeHUD_C"));
		const FStrProperty* Prop = HudClass ? FindFProperty<FStrProperty>(HudClass, TEXT("RixeLocalNote")) : nullptr;
		const UWorld* World = GI ? GI->GetWorld() : nullptr;
		if (!Prop || !World)
		{
			return false;
		}
		TArray<UObject*> Huds;
		GetObjectsOfClass(HudClass, Huds, true, RF_ClassDefaultObject);
		bool bShown = false;
		for (UObject* Hud : Huds)
		{
			if (IsValid(Hud) && Hud->GetWorld() == World)
			{
				Prop->SetPropertyValue_InContainer(Hud, Note);
				bShown = true;
			}
		}
		return bShown;
	}
}

void URixePrivateCodeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().SetTimer(WatchdogHandle, FTimerDelegate::CreateUObject(this, &URixePrivateCodeSubsystem::Watchdog), 5.0f, true);
		// Not a game timer: those stand still while the start page pauses the offline map, where the player comes back.
		NoteHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
		{
			DeliverPendingNote();
			return true;
		}), 1.0f);
	}
	if (GEngine && !IsRunningDedicatedServer())
	{
		NetFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &URixePrivateCodeSubsystem::HandleNetworkFailure);
	}
	GameModeHandle = FGameModeEvents::OnGameModeInitializedEvent().AddUObject(this, &URixePrivateCodeSubsystem::HandleGameModeInitialized);
}

void URixePrivateCodeSubsystem::HandleGameModeInitialized(AGameModeBase* GameMode)
{
	if (!GameMode || GameMode->GetGameInstance() != GetGameInstance() || !GameMode->GameSession)
	{
		return;
	}
	if (GameMode->GameSession->IsA<ARixeGameSession>()) return;
	if (GameMode->GameSession->GetClass() != AGameSession::StaticClass())
	{
		UE_LOG(LogRixeCode, Warning, TEXT("This game mode has its own game session: no connection codes here."));
		return;
	}
	FActorSpawnParameters Params;
	Params.Instigator = GameMode->GetInstigator();
	Params.ObjectFlags |= RF_Transient;
	ARixeGameSession* Session = GameMode->GetWorld()->SpawnActor<ARixeGameSession>(Params);
	if (!Session)
	{
		return;
	}
	Session->InitOptions(GameMode->OptionsString);
	GameMode->GameSession->Destroy();
	GameMode->GameSession = Session;
}

bool URixePrivateCodeSubsystem::CreateConnectCode(int32 ValidMinutes, int32 MaxUses, const FString& Address)
{
	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World || World->GetNetMode() != NM_ListenServer)
	{
		LastMessage = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelHostAMatchFirstToCreateACode561", "Hébergez d'abord une partie pour créer un code.").ToString();
		return false;
	}
	const AGameModeBase* GameMode = World->GetAuthGameMode();
	if (!GameMode || !Cast<ARixeGameSession>(GameMode->GameSession))
	{
		LastMessage = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelCodesAreUnavailableOnThisMap562", "Les codes ne sont pas disponibles sur cette carte.").ToString();
		return false;
	}
	const FString Local = HostAddress();
	FString LocalIp, LocalPort;
	Local.Split(TEXT(":"), &LocalIp, &LocalPort, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	const FString Wanted = Address.TrimStartAndEnd();
	RixeConnect::FInvite Invite;
	if (!RixeConnect::ParseEndpoint(Wanted.IsEmpty() ? Local : Wanted, FCString::Atoi(*LocalPort), Invite.Address, Invite.Port))
	{
		LastMessage = Wanted.IsEmpty() ? NSLOCTEXT("RixePrivateCodeSubsystem", "LabelCannotFindThisPcSAddressEnterItM563", "Adresse de ce PC introuvable : indiquez-la vous-même.").ToString()
			: FString(RixeCommandTexts::Get(TEXT("Invite.BadAddress")));
		return false;
	}
	const int32 Minutes = FMath::Clamp(ValidMinutes, 1, 240);
	const int32 Uses = FMath::Clamp(MaxUses, 1, 15);
	Invite.Expiry = FDateTime::UtcNow().ToUnixTimestamp() + 60 * Minutes;
	Invite.Secret = RixeConnect::RandomBits();
	Invite.Version = RixeConnect::VersionTag(BuildVersion());
	ConnectCode = RixeConnect::Encode(Invite);
	ConnectExpiry = Invite.Expiry;
	ConnectGate.Open(Invite.Secret, Invite.Expiry, Uses);
	LastMessage = FString::Format(*NSLOCTEXT("RixePrivateCodeSubsystem", "LabelCodeValidFor0MinUpTo1Players564", "Code créé : valable {0} min, {1} joueur(s).").ToString(), {FString::FromInt(Minutes), FString::FromInt(Uses)});
	if (RixeConnect::IsLocalOnly(Invite.Address))
	{
		LastMessage += NSLOCTEXT("RixePrivateCodeSubsystem", "LabelLocalAddressOnlyWorksOnTheSameNe565", " Adresse locale : il marche sur le même réseau ou VPN seulement.").ToString();
	}
	UE_LOG(LogRixeCode, Log, TEXT("Connection code created (%d min, %d uses)."), Minutes, Uses);	// never the code
	return true;
}

void URixePrivateCodeSubsystem::RevokeConnectCode()
{
	ConnectGate.Revoke();
	ConnectCode.Reset();
	ConnectExpiry = 0;
	if (URixeRejoinSubsystem* Rejoin = GetGameInstance()->GetSubsystem<URixeRejoinSubsystem>())
	{
		Rejoin->ForgetPlaces();	// absent players no longer hold a place; they can still come back while there is room
	}
	LastMessage = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelCodeRevokedTheMatchStaysPrivateN566", "Code révoqué : plus personne ne peut rejoindre avec. La partie reste privée.").ToString();
}

FString URixePrivateCodeSubsystem::GetConnectCode() const
{
	return FDateTime::UtcNow().ToUnixTimestamp() < ConnectExpiry ? ConnectCode : FString();
}

bool URixePrivateCodeSubsystem::CopyConnectCode() const
{
	const FString Code = GetConnectCode();
	if (Code.IsEmpty())
	{
		return false;
	}
	FPlatformApplicationMisc::ClipboardCopy(*Code);
	return true;
}

FString URixePrivateCodeSubsystem::ApproveConnect(const FString& Options)
{
	// The engine also asks for the host's own player, before it has a controller: never refused.
	const UGameInstance* GI = GetGameInstance();
	if (!GI || !GI->GetFirstLocalPlayerController())
	{
		return FString();
	}
	const FString Refusal = ConnectGate.Admit(Options, FDateTime::UtcNow().ToUnixTimestamp());
	if (!Refusal.IsEmpty())
	{
		UE_LOG(LogRixeCode, Log, TEXT("Connection code refused: %s"), *Refusal);
	}
	return Refusal;
}

/** Login options of a guest: they start at the first '?' (the URL begins with the map path), like the PreLogin options. */
static FString LoginOptions(const UNetConnection& Connection)
{
	int32 First = INDEX_NONE;
	return Connection.RequestURL.FindChar(TEXT('?'), First) ? Connection.RequestURL.Mid(First) : FString();
}

void URixePrivateCodeSubsystem::BindSeat(const APlayerController* Player)
{
	if (const UNetConnection* Connection = Player ? Cast<UNetConnection>(Player->Player) : nullptr)
	{
		ConnectGate.Bind(LoginOptions(*Connection), Connection);
	}
}

FString URixePrivateCodeSubsystem::SeatOf(const APlayerController* Player) const
{
	const UNetConnection* Connection = Player ? Cast<UNetConnection>(Player->Player) : nullptr;
	return Connection ? ConnectGate.SeatOf(LoginOptions(*Connection)) : FString();
}

void URixePrivateCodeSubsystem::BeginPrivateLobby()
{
	RevokeConnectCode();
	ConnectGate.BeginPrivateLobby();
	bRotationEnabled = false;
	PlaylistHistory.Reset();
}

void URixePrivateCodeSubsystem::RecordPlaylist(const FRixePlaylistChoice& Played)
{
	if (Played.MapPackage.IsEmpty()) return;
	PlaylistHistory.Insert(Played, 0);
	if (PlaylistHistory.Num() > RixePlaylist::HistoryLimit)
		PlaylistHistory.SetNum(RixePlaylist::HistoryLimit);
}

const UNetConnection* URixePrivateCodeSubsystem::ConnectionOf(const FString& Seat) const
{
	return Cast<UNetConnection>(ConnectGate.ConnectionOf(Seat));
}

void URixePrivateCodeSubsystem::RefuseSeat(const APlayerController* Player)
{
	ConnectGate.Refuse(Player ? Cast<UNetConnection>(Player->Player) : nullptr);
}

bool URixePrivateCodeSubsystem::AllowJoinAttempt()
{
	const double Now = FPlatformTime::Seconds();
	JoinAttempts.RemoveAll([Now](double T) { return Now - T > RixeCode::AttemptWindow; });
	if (JoinAttempts.Num() >= RixeCode::MaxAttempts)
	{
		return false;
	}
	JoinAttempts.Add(Now);
	return true;
}

bool URixePrivateCodeSubsystem::JoinConnectCode(const FString& Code)
{
	if (!AllowJoinAttempt())
	{
		LastMessage = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelTooManyAttemptsWaitAMinute567", "Trop d'essais de code : attendez une minute.").ToString();
		return false;
	}
	RixeConnect::FInvite Invite;
	const FString Problem = RixeConnect::CheckForJoin(Code, BuildVersion(), FDateTime::UtcNow().ToUnixTimestamp(), Invite);
	if (!Problem.IsEmpty())
	{
		LastMessage = Problem;
		OnJoinResult.Broadcast(false, LastMessage);
		return false;
	}
	RixeConnect::FInvite Own;
	if (RixeConnect::Decode(GetConnectCode(), Own) == RixeConnect::EDecode::Ok && Own.Secret == Invite.Secret)
	{
		LastMessage = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelYourOwnCodeSendItToFriends568", "C'est votre propre code : envoyez-le à vos amis.").ToString();
		OnJoinResult.Broadcast(false, LastMessage);
		return false;
	}
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	if (!PC)
	{
		LastMessage = NSLOCTEXT("RixeConnection", "Unavailable", "Impossible de rejoindre pour le moment.").ToString();
		OnJoinResult.Broadcast(false, LastMessage);
		return false;
	}
	if (JoinSeat.IsEmpty() || JoinSecret != Invite.Secret)
	{
		JoinSecret = Invite.Secret;
		JoinSeat = RixeConnect::Hex(RixeConnect::RandomBits());
	}
	if (URixeRejoinSubsystem* Rejoin = GetGameInstance()->GetSubsystem<URixeRejoinSubsystem>())
	{
		Rejoin->StopRetrying();
	}
	LastMessage = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelConnectingToHost569", "Connexion à l'hôte...").ToString();
	UE_LOG(LogRixeCode, Log, TEXT("Joining with a connection code."));
	OnJoinResult.Broadcast(true, LastMessage);
	// A temporary alias for this match, never the permanent local id (URixeLocalPlayer keeps the PC name out).
	PC->ClientTravel(RixeConnect::TravelURL(Invite, URixeLocalProfileSubsystem::MakeMatchAlias(), JoinSeat), TRAVEL_Absolute);
	return true;
}

void URixePrivateCodeSubsystem::HandleNetworkFailure(UWorld* /*World*/, UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Error)
{
	UGameInstance* GI = GetGameInstance();
	if (!GI || !NetDriver || NetDriver->IsServer())
	{
		return;	// hosts are not told anything here
	}
	// Only drivers of this game instance (several PIE clients share GEngine).
	bool bOurs = false;
	for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
	{
		if (Ctx.OwningGameInstance == GI && ((Ctx.World() && Ctx.World()->GetNetDriver() == NetDriver)
			|| (Ctx.PendingNetGame && Ctx.PendingNetGame->GetNetDriver() == NetDriver)))
		{
			bOurs = true;
			break;
		}
	}
	if (!bOurs)
	{
		return;
	}
	const bool bConnecting = NetDriver->NetDriverName == NAME_PendingNetDriver;
	FString Note;
	if (Error.Contains(RixeConnect::RefusedRevoked))
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelCodeRevokedOrReplacedAskTheHostF570", "Code refusé : l'hôte l'a révoqué ou remplacé. Demandez-lui un nouveau code.").ToString();
	}
	else if (Error.Contains(RixeConnect::RefusedExpired))
	{
		Note = NSLOCTEXT("RixeConnection", "Expired", "Code expiré : demandez un nouveau code à l'hôte.").ToString();
	}
	else if (Error.Contains(RixeConnect::RefusedFull))
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelCodeHasReachedItsPlayerLimit571", "Ce code a déjà servi au nombre maximum de joueurs.").ToString();
	}
	else if (Error.Contains(RixeConnect::RefusedKicked))
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelTheHostRemovedYouFromThisMatch572", "L'hôte vous a exclu de cette partie.").ToString();
	}
	else if (Error.Contains(RixeConnect::RefusedInUse))
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelAConnectedPlayerIsUsingThisCodeT573", "Ce code est déjà utilisé par un joueur connecté. Réessayez dans un instant.").ToString();
	}
	else if (Error.Contains(RixeConnect::RefusedPrivate))
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelPrivateMatchAskTheHostForACodeTh574", "Partie privée : demandez un code à l'hôte, l'adresse seule ne suffit pas.").ToString();
	}
	else if (Error.Contains(TEXT("Server full"), ESearchCase::IgnoreCase))
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelMatchFull576", "Partie complète : il n'y a plus de place.").ToString();
	}
	else if (Type == ENetworkFailure::OutdatedClient || Type == ENetworkFailure::OutdatedServer)
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelVersionMismatchWithHostUpdateThe577", "Version du jeu différente de celle de l'hôte : mettez le jeu à jour.").ToString();
	}
	else if (bConnecting && Type == ENetworkFailure::ConnectionTimeout)
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelHostNotRespondingTheyMayHaveLeft578", "L'hôte ne répond pas : il a peut-être quitté, ou son pare-feu bloque la connexion.").ToString();
	}
	else if (bConnecting)
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelCannotConnectToHost579", "Connexion à l'hôte impossible.").ToString();
	}
	else if (Error.Contains(TEXT("Host closed the connection"), ESearchCase::IgnoreCase))
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelTheHostLeftTheMatch581", "L'hôte a quitté la partie.").ToString();
	}
	else
	{
		Note = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelLostConnectionToHost582", "Connexion à l'hôte perdue.").ToString();
	}
	URixeRejoinSubsystem* Rejoin = GI->GetSubsystem<URixeRejoinSubsystem>();
	const bool bGaveUp = Rejoin && Rejoin->HandleFailure(Type, Error, bConnecting, Note);
	if (Note.IsEmpty())
	{
		return;	// another attempt to come back follows
	}
	// A more precise cause (e.g. "Server full" before the drop that follows it) is kept.
	if (bGaveUp || PendingNote.IsEmpty() || FPlatformTime::Seconds() - PendingNoteSince > 5.0)
	{
		PendingNote = Note;
		PendingNoteSince = FPlatformTime::Seconds();
	}
}

void URixePrivateCodeSubsystem::DeliverPendingNote()
{
	if (PendingNote.IsEmpty())
	{
		return;
	}
	const UGameInstance* GI = GetGameInstance();
	const UWorld* World = GI ? GI->GetWorld() : nullptr;
	const double Age = FPlatformTime::Seconds() - PendingNoteSince;
	// 4 s: a quick rejoin (match restart, immediate retry) shows nothing. Asked first: in the frame of the loss the
	// world still counts as a client's, and the note would be dropped below as if the player were back in a match.
	if (Age < 4.0)
	{
		return;
	}
	if (!World || Age > 120.0 || URixeRejoinSubsystem::ModeOf(World) != NM_Standalone)
	{
		if (World && URixeRejoinSubsystem::ModeOf(World) != NM_Standalone)
		{
			UE_LOG(LogRixeCode, Log, TEXT("Network error not shown: back in a match."));
		}
		PendingNote.Reset();	// reconnected (match restart, retry) or too old: nothing to explain
		return;
	}
	for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
	{
		if (Ctx.OwningGameInstance == GI && Ctx.PendingNetGame)
		{
			return;	// connecting again (code join): wait for the outcome
		}
	}
	URixeMenuButtonsSubsystem* Menu = GI->GetSubsystem<URixeMenuButtonsSubsystem>();
	if (Menu && Menu->IsHomeComing())
	{
		return;
	}
	// The start page covers the HUD: the note goes on the page while it is open.
	if ((Menu && Menu->IsMenuVisible() && Menu->ShowHomeNotice(PendingNote)) || RixeCode::ShowNote(GI, PendingNote))
	{
		UE_LOG(LogRixeCode, Log, TEXT("Network error shown to the player: %s"), *PendingNote);
		PendingNote.Reset();
	}
}

void URixePrivateCodeSubsystem::ForgetNote()
{
	PendingNote.Reset();
	if (URixeMenuButtonsSubsystem* Menu = GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeMenuButtonsSubsystem>() : nullptr)
	{
		Menu->ShowHomeNotice(FString());
	}
}

void URixePrivateCodeSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(WatchdogHandle);
	}
	FTSTicker::GetCoreTicker().RemoveTicker(NoteHandle);
	if (GEngine && NetFailureHandle.IsValid())
	{
		GEngine->OnNetworkFailure().Remove(NetFailureHandle);
		NetFailureHandle.Reset();
	}
	if (GameModeHandle.IsValid())
	{
		FGameModeEvents::OnGameModeInitializedEvent().Remove(GameModeHandle);
		GameModeHandle.Reset();
	}
	CloseConnectPanel();
	Super::Deinitialize();
}

void URixePrivateCodeSubsystem::Watchdog()
{
	// A code only lives while this PC hosts.
	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World || World->GetNetMode() != NM_ListenServer)
	{
		ConnectGate.Reset();
		ConnectCode.Reset();
		ConnectExpiry = 0;
		if (URixeRejoinSubsystem* Rejoin = GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeRejoinSubsystem>() : nullptr)
		{
			Rejoin->ForgetPlaces();
		}
	}
}

bool URixePrivateCodeSubsystem::LooksLikeCode(const FString& Text)
{
	return RixeConnect::LooksLikeConnectCode(Text);
}

FString URixePrivateCodeSubsystem::BuildVersion()
{
	const UGeneralProjectSettings* S = GetDefault<UGeneralProjectSettings>();
	return S && !S->ProjectVersion.IsEmpty() ? S->ProjectVersion : TEXT("dev");
}

FString URixePrivateCodeSubsystem::HostAddress() const
{
	// Port actually bound by the listen server's net driver (falls back to the world URL port, then 7777).
	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	int32 Port = World ? World->URL.Port : 0;
	if (UNetDriver* Driver = World ? World->GetNetDriver() : nullptr)
	{
		FString Bound = Driver->LowLevelGetNetworkNumber();
		FString Left, Right;
		if (Bound.Split(TEXT(":"), &Left, &Right, ESearchCase::IgnoreCase, ESearchDir::FromEnd) && FCString::Atoi(*Right) > 0)
		{
			Port = FCString::Atoi(*Right);
		}
	}
	bool bCanBind = false;
	TSharedRef<FInternetAddr> Addr = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalHostAddr(*GLog, bCanBind);
	return FString::Printf(TEXT("%s:%d"), *Addr->ToString(false), Port > 0 ? Port : 7777);
}

void URixePrivateCodeSubsystem::JoinWithCode(const FString& Code, const FString& /*PlayerName*/)
{
	if (!RixeConnect::LooksLikeConnectCode(Code))
	{
		LastMessage = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelInvalidJoinCodeItMustStartWithRi583", "Code invalide : un code de connexion commence par RIXE-.").ToString();
		OnJoinResult.Broadcast(false, LastMessage);
		return;
	}
	// The screen says the host will see the player's IP address before anything is sent.
	LastMessage = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelConfirmInTheWindowTheHostWillSee584", "Confirmez dans la fenêtre : l'hôte verra votre adresse IP.").ToString();
	OpenConnectPanel(Code.TrimStartAndEnd());
}

bool URixePrivateCodeSubsystem::HandleChatCommand(const FString& Msg, FString& OutNote)
{
	TArray<FString> Parts;
	Msg.TrimStartAndEnd().ParseIntoArrayWS(Parts);
	if (Parts.Num() == 0)
	{
		return false;
	}
	const FString Cmd = Parts[0].ToLower();
	if (Cmd == TEXT("/code"))
	{
		const FString Sub = Parts.Num() > 1 ? Parts[1].ToLower() : FString();
		if (Sub == TEXT("off"))
		{
			RevokeConnectCode();
			OutNote = LastMessage;
		}
		else if (Sub == TEXT("menu"))
		{
			OpenConnectPanel(FString());
			OutNote = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelPrivateMatchOpenEscToClose585", "Écran Partie privée ouvert (Échap pour fermer).").ToString();
		}
		else if (Sub == TEXT("show") || Sub == TEXT("copy"))
		{
			// Local only: the code is never sent to other players.
			if (GetConnectCode().IsEmpty())
			{
				OutNote = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelNoActiveCodeUseCodeMinutesToCrea586", "Aucun code actif. /code [minutes] pour en créer un.").ToString();
			}
			else if (Sub == TEXT("copy"))
			{
				CopyConnectCode();
				OutNote = NSLOCTEXT("RixePrivateCodeSubsystem", "LabelCodeCopiedToClipboard587", "Code copié dans le presse-papiers.").ToString();
			}
			else
			{
				OutNote = FString::Format(*NSLOCTEXT("RixePrivateCodeSubsystem", "LabelMatchCode01MinLeft588", "Code de partie : {0} (encore {1} min).").ToString(), {
			GetConnectCode(),
			FString::FromInt((int32)((ConnectExpiry - FDateTime::UtcNow().ToUnixTimestamp() + 59) / 60))});
			}
		}
		else
		{
			const bool bAddress = Sub == TEXT("ip");
			const int32 Minutes = !bAddress && Parts.Num() > 1 ? FCString::Atoi(*Parts[1]) : 60;
			const bool bCreated = CreateConnectCode(Minutes > 0 ? Minutes : 60, DefaultGuestSeats,
				bAddress && Parts.Num() > 2 ? Parts[2] : FString());
			OutNote = LastMessage;
			if (bCreated && CopyConnectCode())
			{
				OutNote += NSLOCTEXT("RixePrivateCodeSubsystem", "LabelCopiedSendToYourFriendsYouWillSe589", " Copié : envoyez-le à vos amis. Vous verrez leur adresse IP et le code contient la vôtre.").ToString();
			}
		}
		return true;
	}
	if (Cmd == TEXT("/join"))
	{
		if (Parts.Num() < 2)
		{
			OutNote = RixeCommandTexts::Get(TEXT("Join.Usage"));
			return true;
		}
		if (Parts.Num() == 2 && Parts[1].Equals(TEXT("stop"), ESearchCase::IgnoreCase))
		{
			URixeRejoinSubsystem* Rejoin = GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeRejoinSubsystem>() : nullptr;
			OutNote = Rejoin && Rejoin->StopRetrying(true) ? NSLOCTEXT("RixePrivateCodeSubsystem", "LabelAutomaticReconnectStopped591", "Reconnexion automatique arrêtée.").ToString() : NSLOCTEXT("RixePrivateCodeSubsystem", "LabelNoReconnectInProgress592", "Aucune reconnexion en cours.").ToString();
			return true;
		}
		JoinWithCode(FString::Join(TArrayView<const FString>(Parts).RightChop(1), TEXT("")), FString());
		OutNote = LastMessage;
		return true;
	}
	if (URixeModerationSubsystem* Moderation = GetGameInstance()->GetSubsystem<URixeModerationSubsystem>(); Moderation && Moderation->HandleChatCommand(Msg, OutNote))
	{
		return true;	// host and community server moderation
	}
	if (URixeLocalProfileSubsystem* Profile = GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>(); Profile && Profile->HandleChatCommand(Msg, OutNote))
	{
		return true;	// /profil: local zero-data profile and friends list
	}
	return false;
}
