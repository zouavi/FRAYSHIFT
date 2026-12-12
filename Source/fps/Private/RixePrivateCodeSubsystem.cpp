// RIXE phase 3 (private path): connection codes (RixeConnectCode.h) and the legacy EOS lobby codes.
#include "RixePrivateCodeSubsystem.h"
#include "RixeGameSession.h"
#include "RixeModeration.h"
#include "RixeEpicAccountSubsystem.h"
#include "RixeInviteSubsystem.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixePartySubsystem.h"
#include "RixeMatchmakingSubsystem.h"
#include "RixeOnlineSubsystem.h"
#include "RixeSafetySubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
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
#include "Misc/Guid.h"
#include "Misc/SecureHash.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "IOnlineSubsystemEOS.h"
#include "IEOSSDKManager.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "TimerManager.h"
#include "UObject/UObjectHash.h"
#include "UObject/UnrealType.h"

#include "eos_sdk.h"
#include "eos_lobby.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeCode, Log, All);

namespace RixeCode
{
	static const TCHAR* Alphabet = TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");	// 32 symbols, no I/O/0/1
	constexpr int32 CodeLength = 8;
	constexpr double AttemptWindow = 60.0;
	constexpr int32 MaxAttempts = 5;
	static const char* BucketId = "rixe-private:1";
	static const TCHAR* LobbyIdPrefix = TEXT("rixe1-");
	static const TCHAR* LobbyIdSalt = TEXT("RIXE private code v1:");
	static const char* KeyExpiry = "RIXEEXP";
	static const char* KeyVersion = "RIXEVER";
	static const char* KeyAddress = "RIXEADDR";

	using FWeak = TWeakObjectPtr<URixePrivateCodeSubsystem>;

	/** Create context: keeps what is needed to destroy the lobby even if the subsystem is gone. */
	struct FCreateCtx
	{
		FWeak Weak;
		EOS_HLobby Lobby = nullptr;
		EOS_ProductUserId User = nullptr;
	};

	static FString LobbyIdString(EOS_LobbyId Id)
	{
		return Id ? FString(UTF8_TO_TCHAR(Id)) : FString();
	}

	static void EOS_CALL OnDestroyed(const EOS_Lobby_DestroyLobbyCallbackInfo* D)
	{
		if (EOS_EResult_IsOperationComplete(D->ResultCode))
		{
			UE_LOG(LogRixeCode, Log, TEXT("Private lobby destroyed: %s"), UTF8_TO_TCHAR(EOS_EResult_ToString(D->ResultCode)));
		}
	}

	static void EOS_CALL OnLeft(const EOS_Lobby_LeaveLobbyCallbackInfo* D)
	{
		if (EOS_EResult_IsOperationComplete(D->ResultCode))
		{
			UE_LOG(LogRixeCode, Log, TEXT("Left private lobby: %s"), UTF8_TO_TCHAR(EOS_EResult_ToString(D->ResultCode)));
		}
	}

	static void DestroyRaw(EOS_HLobby Lobby, EOS_ProductUserId User, EOS_LobbyId LobbyId)
	{
		if (!Lobby || !User || !LobbyId)
		{
			return;
		}
		EOS_Lobby_DestroyLobbyOptions Opt = {};
		Opt.ApiVersion = EOS_LOBBY_DESTROYLOBBY_API_LATEST;
		Opt.LocalUserId = User;
		Opt.LobbyId = LobbyId;
		EOS_Lobby_DestroyLobby(Lobby, &Opt, nullptr, &OnDestroyed);
	}

	static void EOS_CALL OnCreated(const EOS_Lobby_CreateLobbyCallbackInfo* D)
	{
		if (!EOS_EResult_IsOperationComplete(D->ResultCode)) { return; }
		FCreateCtx* Ctx = static_cast<FCreateCtx*>(D->ClientData);
		if (URixePrivateCodeSubsystem* S = Ctx->Weak.Get())
		{
			S->HandleCreated((int32)D->ResultCode, LobbyIdString(D->LobbyId));
		}
		else if (D->ResultCode == EOS_EResult::EOS_Success)
		{
			DestroyRaw(Ctx->Lobby, Ctx->User, D->LobbyId);	// nobody left to own it
		}
		delete Ctx;
	}

	static void EOS_CALL OnUpdated(const EOS_Lobby_UpdateLobbyCallbackInfo* D)
	{
		if (!EOS_EResult_IsOperationComplete(D->ResultCode)) { return; }
		FWeak* W = static_cast<FWeak*>(D->ClientData);
		if (URixePrivateCodeSubsystem* S = W->Get()) { S->HandleUpdated((int32)D->ResultCode); }
		delete W;
	}

	static void EOS_CALL OnJoined(const EOS_Lobby_JoinLobbyByIdCallbackInfo* D)
	{
		if (!EOS_EResult_IsOperationComplete(D->ResultCode)) { return; }
		FWeak* W = static_cast<FWeak*>(D->ClientData);
		if (URixePrivateCodeSubsystem* S = W->Get()) { S->HandleJoined((int32)D->ResultCode, LobbyIdString(D->LobbyId)); }
		delete W;
	}

	static FString UserIdString(EOS_ProductUserId Id)
	{
		char Buffer[EOS_PRODUCTUSERID_MAX_LENGTH + 1] = {};
		int32_t Len = sizeof(Buffer);
		return Id && EOS_ProductUserId_ToString(Id, Buffer, &Len) == EOS_EResult::EOS_Success ? FString(UTF8_TO_TCHAR(Buffer)) : FString();
	}

	static void EOS_CALL OnMemberStatus(const EOS_Lobby_LobbyMemberStatusReceivedCallbackInfo* D)
	{
		FWeak* W = static_cast<FWeak*>(D->ClientData);
		if (URixePrivateCodeSubsystem* S = W ? W->Get() : nullptr)
		{
			S->HandleMemberStatus(LobbyIdString(D->LobbyId), UserIdString(D->TargetUserId), (int32)D->CurrentStatus);
		}
	}

	static void EOS_CALL OnKicked(const EOS_Lobby_KickMemberCallbackInfo* D)
	{
		if (EOS_EResult_IsOperationComplete(D->ResultCode))
		{
			UE_LOG(LogRixeCode, Log, TEXT("Removed a blocked player from the private lobby: %s"), UTF8_TO_TCHAR(EOS_EResult_ToString(D->ResultCode)));
		}
	}

	/** Display form of a normalized code: two groups of four ("ABCD-EFGH"), easier to read aloud and to copy.
	 *  NormalizeCode accepts the dash, so the grouped form can be typed or pasted back as is. */
	static FString Grouped(const FString& Code)
	{
		return Code.Len() == 8 ? Code.Left(4) + TEXT("-") + Code.Right(4) : Code;
	}

	/** Shows an asynchronous result in this game instance's chat box (WBP_RixeHUD.RixeLocalNote, shown as "> note").
	 *  Returns false when no chat box exists yet in the current world. */
	static bool ShowNote(const UGameInstance* GI, const FString& Note)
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

	static FString ResultText(int32 Code)
	{
		return UTF8_TO_TCHAR(EOS_EResult_ToString(static_cast<EOS_EResult>(Code)));
	}

	static bool AddAttribute(EOS_HLobbyModification Mod, const char* Key, const FTCHARToUTF8* Str, int64 Int)
	{
		EOS_Lobby_AttributeData Data = {};
		Data.ApiVersion = EOS_LOBBY_ATTRIBUTEDATA_API_LATEST;
		Data.Key = Key;
		if (Str)
		{
			Data.Value.AsUtf8 = Str->Get();
			Data.ValueType = EOS_EAttributeType::EOS_AT_STRING;
		}
		else
		{
			Data.Value.AsInt64 = Int;
			Data.ValueType = EOS_EAttributeType::EOS_AT_INT64;
		}
		EOS_LobbyModification_AddAttributeOptions Opt = {};
		Opt.ApiVersion = EOS_LOBBYMODIFICATION_ADDATTRIBUTE_API_LATEST;
		Opt.Attribute = &Data;
		// PUBLIC lobby attributes are readable by members. The lobby is not advertised or searchable by code,
		// so in practice only players who know the code (and joined) can read them.
		Opt.Visibility = EOS_ELobbyAttributeVisibility::EOS_LAT_PUBLIC;
		return EOS_LobbyModification_AddAttribute(Mod, &Opt) == EOS_EResult::EOS_Success;
	}

	static bool ReadAttribute(EOS_HLobbyDetails Details, const char* Key, FString& OutStr, int64& OutInt)
	{
		EOS_LobbyDetails_CopyAttributeByKeyOptions Opt = {};
		Opt.ApiVersion = EOS_LOBBYDETAILS_COPYATTRIBUTEBYKEY_API_LATEST;
		Opt.AttrKey = Key;
		EOS_Lobby_Attribute* Attr = nullptr;
		if (EOS_LobbyDetails_CopyAttributeByKey(Details, &Opt, &Attr) != EOS_EResult::EOS_Success || !Attr)
		{
			return false;
		}
		bool bOk = false;
		if (Attr->Data && Attr->Data->ValueType == EOS_EAttributeType::EOS_AT_STRING && Attr->Data->Value.AsUtf8)
		{
			OutStr = UTF8_TO_TCHAR(Attr->Data->Value.AsUtf8);
			bOk = true;
		}
		else if (Attr->Data && Attr->Data->ValueType == EOS_EAttributeType::EOS_AT_INT64)
		{
			OutInt = Attr->Data->Value.AsInt64;
			bOk = true;
		}
		EOS_Lobby_Attribute_Release(Attr);
		return bOk;
	}
}

void URixePrivateCodeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().SetTimer(WatchdogHandle, FTimerDelegate::CreateUObject(this, &URixePrivateCodeSubsystem::Watchdog), 5.0f, true);
		GI->GetTimerManager().SetTimer(NoteHandle, FTimerDelegate::CreateUObject(this, &URixePrivateCodeSubsystem::DeliverPendingNote), 1.0f, true);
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
		LastMessage = TEXT("Hébergez d'abord une partie pour créer un code.");
		return false;
	}
	const AGameModeBase* GameMode = World->GetAuthGameMode();
	if (!GameMode || !Cast<ARixeGameSession>(GameMode->GameSession))
	{
		LastMessage = TEXT("Les codes ne sont pas disponibles sur cette carte.");
		return false;
	}
	const FString Local = HostAddress();
	if (Local.StartsWith(TEXT("[")))
	{
		LastMessage = TEXT("Cette partie passe par EOS P2P : relancez avec rixe.net.EOSP2P=0 pour un code de connexion.");
		return false;
	}
	FString LocalIp, LocalPort;
	Local.Split(TEXT(":"), &LocalIp, &LocalPort, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	const FString Wanted = Address.TrimStartAndEnd();
	RixeConnect::FInvite Invite;
	if (!RixeConnect::ParseEndpoint(Wanted.IsEmpty() ? Local : Wanted, FCString::Atoi(*LocalPort), Invite.Address, Invite.Port))
	{
		LastMessage = Wanted.IsEmpty() ? TEXT("Adresse de ce PC introuvable : indiquez-la vous-même.")
			: TEXT("Adresse invalide : attendu par exemple 203.0.113.5 ou 203.0.113.5:7777.");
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
	LastMessage = FString::Printf(TEXT("Code créé : valable %d min, %d joueur(s)."), Minutes, Uses);
	if (RixeConnect::IsLocalOnly(Invite.Address))
	{
		LastMessage += TEXT(" Adresse locale : il marche sur le même réseau ou VPN seulement.");
	}
	UE_LOG(LogRixeCode, Log, TEXT("Connection code created (%d min, %d uses)."), Minutes, Uses);	// never the code
	return true;
}

void URixePrivateCodeSubsystem::RevokeConnectCode()
{
	ConnectGate.Revoke();
	ConnectCode.Reset();
	ConnectExpiry = 0;
	LastMessage = TEXT("Code révoqué : plus personne ne peut rejoindre avec.");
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
	const FString Refusal = ConnectGate.Admit(Options, FDateTime::UtcNow().ToUnixTimestamp());
	if (!Refusal.IsEmpty())
	{
		UE_LOG(LogRixeCode, Log, TEXT("Connection code refused: %s"), *Refusal);
	}
	return Refusal;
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
	if (bJoinBusy || bCreateBusy)
	{
		LastMessage = TEXT("Opération déjà en cours.");
		return false;
	}
	if (!AllowJoinAttempt())
	{
		LastMessage = TEXT("Trop d'essais de code : attendez une minute.");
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
		LastMessage = TEXT("C'est votre propre code : envoyez-le à vos amis.");
		OnJoinResult.Broadcast(false, LastMessage);
		return false;
	}
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	if (!PC)
	{
		LastMessage = TEXT("Impossible de rejoindre pour le moment.");
		OnJoinResult.Broadcast(false, LastMessage);
		return false;
	}
	if (JoinSeat.IsEmpty() || JoinSecret != Invite.Secret)
	{
		JoinSecret = Invite.Secret;
		JoinSeat = RixeConnect::Hex(RixeConnect::RandomBits());
	}
	LeaveJoinedLobby();
	LastMessage = TEXT("Connexion à l'hôte...");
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
		Note = TEXT("Code refusé : l'hôte l'a révoqué ou remplacé. Demandez-lui un nouveau code.");
	}
	else if (Error.Contains(RixeConnect::RefusedExpired))
	{
		Note = TEXT("Code expiré : demandez un nouveau code à l'hôte.");
	}
	else if (Error.Contains(RixeConnect::RefusedFull))
	{
		Note = TEXT("Ce code a déjà servi au nombre maximum de joueurs.");
	}
	else if (Error.Contains(TEXT("Server full"), ESearchCase::IgnoreCase))
	{
		Note = TEXT("Partie complete : 12 joueurs maximum (6 contre 6).");
	}
	else if (Type == ENetworkFailure::OutdatedClient || Type == ENetworkFailure::OutdatedServer)
	{
		Note = TEXT("Version du jeu differente de celle de l'hote : mets le jeu a jour.");
	}
	else if (bConnecting && Type == ENetworkFailure::ConnectionTimeout)
	{
		Note = TEXT("L'hote ne repond pas : il a peut-etre quitte, ou son pare-feu bloque la connexion.");
	}
	else if (bConnecting)
	{
		Note = TEXT("Connexion a l'hote impossible.");
	}
	else if (Error.Contains(TEXT("Host closed the connection"), ESearchCase::IgnoreCase))
	{
		Note = TEXT("L'hote a quitte la partie.");
	}
	else
	{
		Note = TEXT("Connexion a l'hote perdue.");
	}
	// A more precise cause (e.g. "Server full" before the drop that follows it) is kept.
	if (PendingNote.IsEmpty() || FPlatformTime::Seconds() - PendingNoteSince > 5.0)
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
	if (!World || Age > 120.0 || World->GetNetMode() == NM_Client || World->GetNetMode() == NM_ListenServer)
	{
		if (World && World->GetNetMode() != NM_Standalone)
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
			return;	// connecting again (EOS P2P retry, code join): wait for the outcome
		}
	}
	// 4 s: the EOS P2P client retries 3 s after a failed reconnect (SUIVI 68); a quick rejoin shows nothing.
	if (Age >= 4.0 && RixeCode::ShowNote(GI, PendingNote))
	{
		UE_LOG(LogRixeCode, Log, TEXT("Network error shown to the player: %s"), *PendingNote);
		PendingNote.Reset();
	}
}

void URixePrivateCodeSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(WatchdogHandle);
		GI->GetTimerManager().ClearTimer(ConfirmHandle);
		GI->GetTimerManager().ClearTimer(NoteHandle);
	}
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
	UnregisterMemberNotify();
	if (bCreateBusy)
	{
		bRevokeRequested = true;	// OnCreated destroys the lobby once it exists (weak pointer is null by then)
	}
	RevokeCode();
	LeaveJoinedLobby();
	Super::Deinitialize();
}

void URixePrivateCodeSubsystem::Watchdog()
{
	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const bool bStillHosting = World && World->GetNetMode() == NM_ListenServer;
	if (!bStillHosting)
	{
		ConnectGate.Reset();
		ConnectCode.Reset();
		ConnectExpiry = 0;
	}
	if (CurrentLobbyId.IsEmpty() || bCreateBusy)	// expiry is set only once the creation finishes
	{
		return;
	}
	if (!bStillHosting || FDateTime::UtcNow().ToUnixTimestamp() >= CurrentExpiry)
	{
		UE_LOG(LogRixeCode, Log, TEXT("Private code revoked (%s)."), bStillHosting ? TEXT("expired") : TEXT("no longer hosting"));
		RevokeCode();
	}
}

FString URixePrivateCodeSubsystem::MakeCode()
{
	// Two version-4 GUIDs (OS cryptographic generator): take only fully random bits (Data1 and the top of Data2).
	FString Code;
	const FGuid G1 = FGuid::NewGuid();
	const FGuid G2 = FGuid::NewGuid();
	uint64 Bits = (uint64(G1.A) << 16) ^ uint64(G1.B >> 16) ^ (uint64(G2.A) << 8);
	for (int32 i = 0; i < RixeCode::CodeLength; ++i)
	{
		Code.AppendChar(RixeCode::Alphabet[Bits & 31u]);
		Bits >>= 5;
	}
	return Code;
}

FString URixePrivateCodeSubsystem::NormalizeCode(const FString& In)
{
	// Upper-case and drop spaces/dashes. Any other symbol (including O, I, 0, 1, never used in codes)
	// makes the code invalid instead of being silently dropped or guessed.
	FString Out;
	for (const TCHAR C : In.ToUpper())
	{
		if (C == TEXT(' ') || C == TEXT('-'))
		{
			continue;
		}
		if (!FCString::Strchr(RixeCode::Alphabet, C))
		{
			return FString();
		}
		Out.AppendChar(C);
	}
	return Out;
}

FString URixePrivateCodeSubsystem::LobbyIdForCode(const FString& Code)
{
	const FTCHARToUTF8 Utf8(*(FString(RixeCode::LobbyIdSalt) + Code));
	uint8 Digest[FSHA1::DigestSize];
	FSHA1::HashBuffer(Utf8.Get(), Utf8.Length(), Digest);
	return FString(RixeCode::LobbyIdPrefix) + BytesToHex(Digest, FSHA1::DigestSize).ToLower();
}

bool URixePrivateCodeSubsystem::LooksLikeCode(const FString& Text)
{
	if (RixeConnect::LooksLikeConnectCode(Text))
	{
		return true;
	}
	const FString T = Text.TrimStartAndEnd();
	return T.Len() == RixeCode::CodeLength && !T.Contains(TEXT(".")) && !T.Contains(TEXT(":")) && NormalizeCode(T).Len() == RixeCode::CodeLength;
}

FString URixePrivateCodeSubsystem::BuildVersion()
{
	const UGeneralProjectSettings* S = GetDefault<UGeneralProjectSettings>();
	return S && !S->ProjectVersion.IsEmpty() ? S->ProjectVersion : TEXT("dev");
}

void* URixePrivateCodeSubsystem::GetLobbyHandle() const
{
	UGameInstance* GI = GetGameInstance();
	IOnlineSubsystem* OSS = GI ? Online::GetSubsystem(GI->GetWorld(), FName(TEXT("EOS"))) : nullptr;
	if (!OSS)
	{
		return nullptr;
	}
	IEOSPlatformHandlePtr Platform = static_cast<IOnlineSubsystemEOS*>(OSS)->GetEOSPlatformHandle();
	if (!Platform.IsValid())
	{
		return nullptr;
	}
	const EOS_HPlatform PlatformHandle = *Platform;
	return PlatformHandle ? EOS_Platform_GetLobbyInterface(PlatformHandle) : nullptr;
}

void* URixePrivateCodeSubsystem::GetLocalUser() const
{
	UGameInstance* GI = GetGameInstance();
	URixeOnlineSubsystem* EOS = GI ? GI->GetSubsystem<URixeOnlineSubsystem>() : nullptr;
	if (!EOS || !EOS->IsLoggedIn())
	{
		return nullptr;
	}
	const FTCHARToUTF8 Id(*EOS->GetProductUserId());
	return EOS_ProductUserId_FromString(Id.Get());
}

FString URixePrivateCodeSubsystem::HostAddress() const
{
	// Port actually bound by the listen server's net driver (falls back to the world URL port, then 7777).
	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	int32 Port = World ? World->URL.Port : 0;
	if (UNetDriver* Driver = World ? World->GetNetDriver() : nullptr)
	{
		FString Bound = Driver->LowLevelGetNetworkNumber();
		if (Bound.StartsWith(TEXT("EOS:"), ESearchCase::IgnoreCase))
		{
			// EOS P2P listen server (rixe.net.EOSP2P=1): "EOS:<product user id>", bracketed so FURL keeps it whole.
			return FString::Printf(TEXT("[%s]"), *Bound);
		}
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

void URixePrivateCodeSubsystem::FinishCreate(bool bSuccess, const FString& Message)
{
	bCreateBusy = false;
	LastMessage = Message;
	UE_LOG(LogRixeCode, Log, TEXT("Create code: %s"), bSuccess ? TEXT("published") : *Message);
	RixeCode::ShowNote(GetGameInstance(), Message);
	OnCodeCreated.Broadcast(bSuccess, bSuccess ? CurrentCode : Message);
}

void URixePrivateCodeSubsystem::FinishJoin(bool bSuccess, const FString& Message)
{
	bJoinBusy = false;
	LastMessage = Message;
	UE_LOG(LogRixeCode, Log, TEXT("Join with code: %s"), *Message);
	RixeCode::ShowNote(GetGameInstance(), Message);
	OnJoinResult.Broadcast(bSuccess, Message);
}

void URixePrivateCodeSubsystem::CreateCode(int32 ValidMinutes, int32 MaxUses)
{
	// Rejections that do not start an operation never touch the busy flags.
	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World || World->GetNetMode() != NM_ListenServer)
	{
		LastMessage = TEXT("Code : heberge d'abord une partie (mode hote).");
		OnCodeCreated.Broadcast(false, LastMessage);
		return;
	}
	EOS_HLobby Lobby = static_cast<EOS_HLobby>(GetLobbyHandle());
	EOS_ProductUserId User = static_cast<EOS_ProductUserId>(GetLocalUser());
	if (!Lobby || !User)
	{
		LastMessage = TEXT("Code : connexion EOS necessaire (mode LAN sans code).");
		OnCodeCreated.Broadcast(false, LastMessage);
		return;
	}
	if (bCreateBusy || bJoinBusy)
	{
		LastMessage = TEXT("Code : operation deja en cours.");
		OnCodeCreated.Broadcast(false, LastMessage);
		return;
	}
	if (!CurrentLobbyId.IsEmpty())
	{
		RevokeCode();
	}
	bCreateBusy = true;
	bRevokeRequested = false;
	PendingCode = MakeCode();
	PendingUses = FMath::Clamp(MaxUses, 1, 15);
	PendingExpiry = FDateTime::UtcNow().ToUnixTimestamp() + 60 * FMath::Clamp(ValidMinutes, 1, 240);
	const FTCHARToUTF8 LobbyIdUtf8(*LobbyIdForCode(PendingCode));

	EOS_Lobby_CreateLobbyOptions Opt = {};
	Opt.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
	Opt.LocalUserId = User;
	Opt.MaxLobbyMembers = (uint32_t)PendingUses + 1;	// host + guests
	Opt.PermissionLevel = EOS_ELobbyPermissionLevel::EOS_LPL_JOINVIAPRESENCE;	// never listed in searches
	Opt.bPresenceEnabled = EOS_FALSE;
	Opt.bAllowInvites = EOS_FALSE;
	Opt.BucketId = RixeCode::BucketId;
	Opt.bDisableHostMigration = EOS_TRUE;
	Opt.bEnableRTCRoom = EOS_FALSE;
	Opt.LobbyId = LobbyIdUtf8.Get();
	Opt.bEnableJoinById = EOS_TRUE;
	EOS_Lobby_CreateLobby(Lobby, &Opt, new RixeCode::FCreateCtx{RixeCode::FWeak(this), Lobby, User}, &RixeCode::OnCreated);
}

void URixePrivateCodeSubsystem::HandleCreated(int32 Result, const FString& LobbyId)
{
	if (static_cast<EOS_EResult>(Result) != EOS_EResult::EOS_Success)
	{
		FinishCreate(false, FString::Printf(TEXT("Code : creation du salon EOS impossible (%s)."), *RixeCode::ResultText(Result)));
		return;
	}
	if (bRevokeRequested)
	{
		DestroyLobby(LobbyId);
		FinishCreate(false, TEXT("Code revoque."));
		return;
	}
	CurrentLobbyId = LobbyId;
	EOS_HLobby Lobby = static_cast<EOS_HLobby>(GetLobbyHandle());
	EOS_ProductUserId User = static_cast<EOS_ProductUserId>(GetLocalUser());
	const FTCHARToUTF8 LobbyUtf8(*LobbyId);
	EOS_Lobby_UpdateLobbyModificationOptions ModOpt = {};
	ModOpt.ApiVersion = EOS_LOBBY_UPDATELOBBYMODIFICATION_API_LATEST;
	ModOpt.LocalUserId = User;
	ModOpt.LobbyId = LobbyUtf8.Get();
	EOS_HLobbyModification Mod = nullptr;
	if (!Lobby || !User || EOS_Lobby_UpdateLobbyModification(Lobby, &ModOpt, &Mod) != EOS_EResult::EOS_Success)
	{
		DestroyLobby(LobbyId);
		FinishCreate(false, TEXT("Code : salon cree mais non modifiable."));
		return;
	}
	const FTCHARToUTF8 Version(*BuildVersion());
	const FString HostAddr = HostAddress();
	UE_LOG(LogRixeCode, Log, TEXT("Create code: host transport %s."), HostAddr.StartsWith(TEXT("[EOS:")) ? TEXT("EOS P2P") : TEXT("direct IP"));
	const FTCHARToUTF8 Address(*HostAddr);
	const bool bOk = RixeCode::AddAttribute(Mod, RixeCode::KeyExpiry, nullptr, PendingExpiry)
		&& RixeCode::AddAttribute(Mod, RixeCode::KeyVersion, &Version, 0)
		&& RixeCode::AddAttribute(Mod, RixeCode::KeyAddress, &Address, 0);
	if (!bOk)
	{
		EOS_LobbyModification_Release(Mod);
		DestroyLobby(LobbyId);
		FinishCreate(false, TEXT("Code : attributs du salon refuses."));
		return;
	}
	EOS_Lobby_UpdateLobbyOptions UpOpt = {};
	UpOpt.ApiVersion = EOS_LOBBY_UPDATELOBBY_API_LATEST;
	UpOpt.LobbyModificationHandle = Mod;
	EOS_Lobby_UpdateLobby(Lobby, &UpOpt, new RixeCode::FWeak(this), &RixeCode::OnUpdated);
	EOS_LobbyModification_Release(Mod);
}

void URixePrivateCodeSubsystem::HandleUpdated(int32 Result)
{
	if (static_cast<EOS_EResult>(Result) != EOS_EResult::EOS_Success || bRevokeRequested)
	{
		DestroyLobby(CurrentLobbyId);
		FinishCreate(false, bRevokeRequested ? FString(TEXT("Code revoque."))
			: FString::Printf(TEXT("Code : publication impossible (%s)."), *RixeCode::ResultText(Result)));
		return;
	}
	CurrentCode = PendingCode;
	CurrentExpiry = PendingExpiry;
	RegisterMemberNotify();
	FinishCreate(true, FString::Printf(TEXT("Code de partie : %s (valable %d min, %d joueurs). /code copy pour le copier."), *RixeCode::Grouped(CurrentCode),
		(int32)((CurrentExpiry - FDateTime::UtcNow().ToUnixTimestamp() + 30) / 60), PendingUses));
}

void URixePrivateCodeSubsystem::DestroyLobby(const FString& LobbyId)
{
	if (LobbyId.IsEmpty())
	{
		return;
	}
	const FTCHARToUTF8 LobbyUtf8(*LobbyId);
	RixeCode::DestroyRaw(static_cast<EOS_HLobby>(GetLobbyHandle()), static_cast<EOS_ProductUserId>(GetLocalUser()), LobbyUtf8.Get());
	if (LobbyId == CurrentLobbyId)
	{
		CurrentLobbyId.Reset();
		CurrentCode.Reset();
		CurrentExpiry = 0;
	}
}

void URixePrivateCodeSubsystem::RevokeCode()
{
	if (bCreateBusy)
	{
		bRevokeRequested = true;
	}
	DestroyLobby(CurrentLobbyId);
	LastMessage = TEXT("Code revoque.");
}

void URixePrivateCodeSubsystem::LeaveJoinedLobby()
{
	if (JoinedLobbyId.IsEmpty())
	{
		return;
	}
	EOS_HLobby Lobby = static_cast<EOS_HLobby>(GetLobbyHandle());
	EOS_ProductUserId User = static_cast<EOS_ProductUserId>(GetLocalUser());
	if (Lobby && User)
	{
		const FTCHARToUTF8 LobbyUtf8(*JoinedLobbyId);
		EOS_Lobby_LeaveLobbyOptions Opt = {};
		Opt.ApiVersion = EOS_LOBBY_LEAVELOBBY_API_LATEST;
		Opt.LocalUserId = User;
		Opt.LobbyId = LobbyUtf8.Get();
		EOS_Lobby_LeaveLobby(Lobby, &Opt, nullptr, &RixeCode::OnLeft);
	}
	JoinedLobbyId.Reset();
}

void URixePrivateCodeSubsystem::JoinWithCode(const FString& InCode, const FString& PlayerName)
{
	if (RixeConnect::LooksLikeConnectCode(InCode))
	{
		// The screen says the host will see the player's IP address before anything is sent.
		LastMessage = TEXT("Confirmez dans la fenêtre : l'hôte verra votre adresse IP.");
		OpenConnectPanel(InCode.TrimStartAndEnd());
		return;
	}
	// Rejections that do not start an operation never touch the busy flags.
	if (bJoinBusy || bCreateBusy)
	{
		LastMessage = TEXT("Operation deja en cours.");
		OnJoinResult.Broadcast(false, LastMessage);
		return;
	}
	if (!AllowJoinAttempt())
	{
		LastMessage = TEXT("Trop d'essais de code : attends une minute.");
		OnJoinResult.Broadcast(false, LastMessage);
		return;
	}
	const FString Code = NormalizeCode(InCode);
	if (Code.Len() != RixeCode::CodeLength)
	{
		LastMessage = TEXT("Code invalide : 8 caracteres attendus.");
		OnJoinResult.Broadcast(false, LastMessage);
		return;
	}
	if (!CurrentCode.IsEmpty() && Code == CurrentCode)
	{
		LastMessage = TEXT("C'est ton propre code : donne-le a tes amis.");
		OnJoinResult.Broadcast(false, LastMessage);
		return;
	}
	EOS_HLobby Lobby = static_cast<EOS_HLobby>(GetLobbyHandle());
	EOS_ProductUserId User = static_cast<EOS_ProductUserId>(GetLocalUser());
	if (!Lobby || !User)
	{
		LastMessage = TEXT("Rejoindre avec un code : connexion EOS necessaire.");
		OnJoinResult.Broadcast(false, LastMessage);
		return;
	}
	LeaveJoinedLobby();
	bJoinBusy = true;
	PendingName = PlayerName.Replace(TEXT(" "), TEXT("_")).Replace(TEXT("?"), TEXT("_")).Replace(TEXT("#"), TEXT("_")).Left(24);
	const FTCHARToUTF8 LobbyIdUtf8(*LobbyIdForCode(Code));
	EOS_Lobby_JoinLobbyByIdOptions JOpt = {};
	JOpt.ApiVersion = EOS_LOBBY_JOINLOBBYBYID_API_LATEST;
	JOpt.LobbyId = LobbyIdUtf8.Get();
	JOpt.LocalUserId = User;
	JOpt.bPresenceEnabled = EOS_FALSE;
	EOS_Lobby_JoinLobbyById(Lobby, &JOpt, new RixeCode::FWeak(this), &RixeCode::OnJoined);
}

void URixePrivateCodeSubsystem::HandleJoined(int32 Result, const FString& LobbyId)
{
	const EOS_EResult R = static_cast<EOS_EResult>(Result);
	if (R == EOS_EResult::EOS_Lobby_TooManyPlayers)
	{
		FinishJoin(false, TEXT("Partie complete pour ce code."));
		return;
	}
	if (R == EOS_EResult::EOS_NotFound || R == EOS_EResult::EOS_InvalidParameters)
	{
		FinishJoin(false, TEXT("Code inconnu ou revoque."));
		return;
	}
	if (R != EOS_EResult::EOS_Success)
	{
		FinishJoin(false, FString::Printf(TEXT("Impossible de rejoindre (%s)."), *RixeCode::ResultText(Result)));
		return;
	}
	JoinedLobbyId = LobbyId;	// kept while in the match so the seat counts as one use; left on the next join or exit
	EOS_HLobby Lobby = static_cast<EOS_HLobby>(GetLobbyHandle());
	const FTCHARToUTF8 LobbyUtf8(*LobbyId);
	EOS_Lobby_CopyLobbyDetailsHandleOptions COpt = {};
	COpt.ApiVersion = EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST;
	COpt.LobbyId = LobbyUtf8.Get();
	COpt.LocalUserId = static_cast<EOS_ProductUserId>(GetLocalUser());
	EOS_HLobbyDetails Details = nullptr;
	FString Address, Version, Ignored, Owner;
	int64 Expiry = 0, IgnoredInt = 0;
	if (Lobby && COpt.LocalUserId && EOS_Lobby_CopyLobbyDetailsHandle(Lobby, &COpt, &Details) == EOS_EResult::EOS_Success && Details)
	{
		RixeCode::ReadAttribute(Details, RixeCode::KeyAddress, Address, IgnoredInt);
		RixeCode::ReadAttribute(Details, RixeCode::KeyVersion, Version, IgnoredInt);
		RixeCode::ReadAttribute(Details, RixeCode::KeyExpiry, Ignored, Expiry);
		EOS_LobbyDetails_GetLobbyOwnerOptions OOpt = {};
		OOpt.ApiVersion = EOS_LOBBYDETAILS_GETLOBBYOWNER_API_LATEST;
		Owner = RixeCode::UserIdString(EOS_LobbyDetails_GetLobbyOwner(Details, &OOpt));
		EOS_LobbyDetails_Release(Details);
	}
	FString Problem;
	if (IsBlockedId(GetGameInstance(), Owner))
	{
		Problem = TEXT("Tu as bloque l'hote de cette partie (/unblock pour le debloquer).");
	}
	else if (Expiry <= 0 || FDateTime::UtcNow().ToUnixTimestamp() > Expiry)
	{
		Problem = TEXT("Code expire.");
	}
	else if (Version != BuildVersion())
	{
		Problem = FString::Printf(TEXT("Version incompatible (hote %s, toi %s)."), *Version, *BuildVersion());
	}
	else if (Address.IsEmpty() || Address.Contains(TEXT("?")) || Address.Contains(TEXT("#")))
	{
		Problem = TEXT("Salon rejoint mais adresse de l'hote absente.");
	}
	else if (Address.StartsWith(TEXT("[EOS:"), ESearchCase::IgnoreCase))
	{
		// EOS P2P host: the address must be the lobby owner's own EOS id, and this player needs the P2P transport.
		const URixeOnlineSubsystem* EOS = GetGameInstance()->GetSubsystem<URixeOnlineSubsystem>();
		if (!Address.Equals(FString::Printf(TEXT("[EOS:%s]"), *Owner), ESearchCase::IgnoreCase))
		{
			Problem = TEXT("Adresse de l'hote invalide.");
		}
		else if (!EOS || !EOS->IsP2PActive())
		{
			Problem = TEXT("L'hote utilise EOS P2P : mets rixe.net.EOSP2P=1 et relance le jeu pour le rejoindre.");
		}
	}
	if (!Problem.IsEmpty())
	{
		LeaveJoinedLobby();
		FinishJoin(false, Problem);
		return;
	}
	// The host removes members on its block list as soon as EOS reports them; wait briefly, then check the seat.
	PendingAddress = Address;
	LastMessage = TEXT("Code accepte : verification aupres de l'hote...");
	RixeCode::ShowNote(GetGameInstance(), LastMessage);
	GetGameInstance()->GetTimerManager().SetTimer(ConfirmHandle, FTimerDelegate::CreateUObject(this, &URixePrivateCodeSubsystem::ConfirmJoin), 2.0f, false);
}

void URixePrivateCodeSubsystem::ConfirmJoin()
{
	bool bStillMember = false;
	EOS_HLobby Lobby = static_cast<EOS_HLobby>(GetLobbyHandle());
	EOS_ProductUserId User = static_cast<EOS_ProductUserId>(GetLocalUser());
	const FTCHARToUTF8 LobbyUtf8(*JoinedLobbyId);
	EOS_Lobby_CopyLobbyDetailsHandleOptions COpt = {};
	COpt.ApiVersion = EOS_LOBBY_COPYLOBBYDETAILSHANDLE_API_LATEST;
	COpt.LobbyId = LobbyUtf8.Get();
	COpt.LocalUserId = User;
	EOS_HLobbyDetails Details = nullptr;
	if (Lobby && User && !JoinedLobbyId.IsEmpty() && EOS_Lobby_CopyLobbyDetailsHandle(Lobby, &COpt, &Details) == EOS_EResult::EOS_Success && Details)
	{
		EOS_LobbyDetails_GetMemberCountOptions MOpt = {};
		MOpt.ApiVersion = EOS_LOBBYDETAILS_GETMEMBERCOUNT_API_LATEST;
		const uint32_t Count = EOS_LobbyDetails_GetMemberCount(Details, &MOpt);
		const FString Self = RixeCode::UserIdString(User);
		for (uint32_t i = 0; i < Count && !bStillMember; ++i)
		{
			EOS_LobbyDetails_GetMemberByIndexOptions IOpt = {};
			IOpt.ApiVersion = EOS_LOBBYDETAILS_GETMEMBERBYINDEX_API_LATEST;
			IOpt.MemberIndex = i;
			bStillMember = RixeCode::UserIdString(EOS_LobbyDetails_GetMemberByIndex(Details, &IOpt)) == Self;
		}
		EOS_LobbyDetails_Release(Details);
	}
	if (!bStillMember)
	{
		LeaveJoinedLobby();
		FinishJoin(false, TEXT("Acces refuse par l'hote."));
		return;
	}
	FinishJoin(true, TEXT("Code accepte : connexion a l'hote..."));
	if (APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController())
	{
		PC->ClientTravel(PendingName.IsEmpty() ? PendingAddress : PendingAddress + TEXT("?Name=") + PendingName, TRAVEL_Absolute);
	}
}

void URixePrivateCodeSubsystem::ShowLocalNote(const UGameInstance* GI, const FString& Note)
{
	RixeCode::ShowNote(GI, Note);
}

bool URixePrivateCodeSubsystem::IsBlockedId(const UGameInstance* GI, const FString& ProductUserId)
{
	const URixeSafetySubsystem* Safety = GI ? GI->GetSubsystem<URixeSafetySubsystem>() : nullptr;
	return Safety && Safety->IsProductUserIdBlocked(ProductUserId);
}

void URixePrivateCodeSubsystem::RegisterMemberNotify()
{
	EOS_HLobby Lobby = static_cast<EOS_HLobby>(GetLobbyHandle());
	if (MemberNotifyId != 0 || !Lobby)
	{
		return;
	}
	RixeCode::FWeak* Ctx = new RixeCode::FWeak(this);
	EOS_Lobby_AddNotifyLobbyMemberStatusReceivedOptions Opt = {};
	Opt.ApiVersion = EOS_LOBBY_ADDNOTIFYLOBBYMEMBERSTATUSRECEIVED_API_LATEST;
	const EOS_NotificationId Id = EOS_Lobby_AddNotifyLobbyMemberStatusReceived(Lobby, &Opt, Ctx, &RixeCode::OnMemberStatus);
	if (Id == EOS_INVALID_NOTIFICATIONID)
	{
		delete Ctx;
		UE_LOG(LogRixeCode, Warning, TEXT("Could not watch private lobby members: blocked players are not removed."));
		return;
	}
	MemberNotifyId = (uint64)Id;
	MemberNotifyCtx = Ctx;
}

void URixePrivateCodeSubsystem::UnregisterMemberNotify()
{
	if (MemberNotifyId != 0)
	{
		if (EOS_HLobby Lobby = static_cast<EOS_HLobby>(GetLobbyHandle()))
		{
			EOS_Lobby_RemoveNotifyLobbyMemberStatusReceived(Lobby, (EOS_NotificationId)MemberNotifyId);
		}
		MemberNotifyId = 0;
	}
	delete static_cast<RixeCode::FWeak*>(MemberNotifyCtx);
	MemberNotifyCtx = nullptr;
}

void URixePrivateCodeSubsystem::HandleMemberStatus(const FString& LobbyId, const FString& MemberId, int32 Status)
{
	if (LobbyId.IsEmpty() || LobbyId != CurrentLobbyId || static_cast<EOS_ELobbyMemberStatus>(Status) != EOS_ELobbyMemberStatus::EOS_LMS_JOINED
		|| !IsBlockedId(GetGameInstance(), MemberId))
	{
		return;
	}
	EOS_HLobby Lobby = static_cast<EOS_HLobby>(GetLobbyHandle());
	const FTCHARToUTF8 LobbyUtf8(*LobbyId);
	const FTCHARToUTF8 MemberUtf8(*MemberId);
	EOS_Lobby_KickMemberOptions Opt = {};
	Opt.ApiVersion = EOS_LOBBY_KICKMEMBER_API_LATEST;
	Opt.LobbyId = LobbyUtf8.Get();
	Opt.LocalUserId = static_cast<EOS_ProductUserId>(GetLocalUser());
	Opt.TargetUserId = EOS_ProductUserId_FromString(MemberUtf8.Get());
	if (Lobby && Opt.LocalUserId && Opt.TargetUserId)
	{
		UE_LOG(LogRixeCode, Log, TEXT("A player on the local block list joined the private lobby: removing them."));
		EOS_Lobby_KickMember(Lobby, &Opt, nullptr, &RixeCode::OnKicked);
	}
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
			RevokeCode();
			RevokeConnectCode();
			OutNote = LastMessage;
		}
		else if (Sub == TEXT("menu"))
		{
			OpenConnectPanel(FString());
			OutNote = TEXT("Écran Partie privée ouvert (Échap pour fermer).");
		}
		else if ((Sub == TEXT("show") || Sub == TEXT("copy")) && !GetConnectCode().IsEmpty())
		{
			// Local only: the code is never sent to other players.
			if (Sub == TEXT("copy"))
			{
				CopyConnectCode();
				OutNote = TEXT("Code copié dans le presse-papiers.");
			}
			else
			{
				OutNote = FString::Printf(TEXT("Code de partie : %s (encore %d min)."), *GetConnectCode(),
					(int32)((ConnectExpiry - FDateTime::UtcNow().ToUnixTimestamp() + 59) / 60));
			}
		}
		else if (Sub == TEXT("show") || Sub == TEXT("copy"))
		{
			// Local only: the code is never sent to other players; copy puts it on this machine's clipboard.
			const int64 Left = CurrentExpiry - FDateTime::UtcNow().ToUnixTimestamp();
			if (CurrentCode.IsEmpty() || Left <= 0)
			{
				OutNote = TEXT("Aucun code actif. /code [minutes] pour en creer un.");
			}
			else if (Sub == TEXT("copy"))
			{
				FPlatformApplicationMisc::ClipboardCopy(*RixeCode::Grouped(CurrentCode));
				OutNote = FString::Printf(TEXT("Code %s copie dans le presse-papiers."), *RixeCode::Grouped(CurrentCode));
			}
			else
			{
				OutNote = FString::Printf(TEXT("Code de partie : %s (encore %d min)."), *RixeCode::Grouped(CurrentCode), (int32)((Left + 59) / 60));
			}
			UE_LOG(LogRixeCode, Log, TEXT("Code %s: %s"), *Sub, CurrentCode.IsEmpty() ? TEXT("none") : TEXT("active"));
		}
		else if (Sub == TEXT("eos"))
		{
			const int32 Minutes = Parts.Num() > 2 ? FCString::Atoi(*Parts[2]) : 60;
			CreateCode(Minutes > 0 ? Minutes : 60, DefaultGuestSeats);
			OutNote = bCreateBusy ? TEXT("Creation du code en cours...") : LastMessage;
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
				OutNote += TEXT(" Copié : envoyez-le à vos amis. Vous verrez leur adresse IP et le code contient la vôtre.");
			}
		}
		return true;
	}
	if (Cmd == TEXT("/join"))
	{
		if (Parts.Num() < 2)
		{
			OutNote = TEXT("Usage : /join CODE");
			return true;
		}
		const APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
		JoinWithCode(FString::Join(TArrayView<const FString>(Parts).RightChop(1), TEXT("")), PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString());
		OutNote = bJoinBusy ? TEXT("Recherche du code...") : LastMessage;
		return true;
	}
	if (URixeModerationSubsystem* Moderation = GetGameInstance()->GetSubsystem<URixeModerationSubsystem>(); Moderation && Moderation->HandleChatCommand(Msg, OutNote))
	{
		return true;	// /joueurs, /kick, /ban, /unban: host only
	}
	// Invitations (/inviter, /accepter, /refuser) and the optional Epic account commands (/epic, /amis,
	// /rejoindre, /presence) share the same chat entry point.
	if (URixeMatchmakingSubsystem* MM = GetGameInstance()->GetSubsystem<URixeMatchmakingSubsystem>(); MM && MM->HandleChatCommand(Msg, OutNote))
	{
		return true;	// /jouer: public lobby prototype (phase 4)
	}
	if (URixeLocalProfileSubsystem* Profile = GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>(); Profile && Profile->HandleChatCommand(Msg, OutNote))
	{
		return true;	// /profil: local zero-data profile and friends list
	}
	if (URixePartySubsystem* Party = GetGameInstance()->GetSubsystem<URixePartySubsystem>(); Party && Party->HandleChatCommand(Msg, OutNote))
	{
		return true;
	}
	if (URixeInviteSubsystem* Invites = GetGameInstance()->GetSubsystem<URixeInviteSubsystem>(); Invites && Invites->HandleChatCommand(Msg, OutNote))
	{
		return true;
	}
	if (URixeEpicAccountSubsystem* Epic = GetGameInstance()->GetSubsystem<URixeEpicAccountSubsystem>())
	{
		return Epic->HandleChatCommand(Msg, OutNote);
	}
	return false;
}
