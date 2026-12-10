// RIXE phase 3 item 1: invitations to a private match (EOS Custom Invites).
#include "RixeInviteSubsystem.h"

#include "RixeEpicAccountSubsystem.h"
#include "RixeOnlineSubsystem.h"
#include "RixePartySubsystem.h"
#include "RixePrivateCodeSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformTime.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "IOnlineSubsystemEOS.h"
#include "IEOSSDKManager.h"

#include "eos_connect.h"
#include "eos_custominvites.h"
#include "eos_sdk.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeInvite, Log, All);

namespace RixeInvite
{
	using FWeak = TWeakObjectPtr<URixeInviteSubsystem>;

	static constexpr double PendingLifetime = 120.0;	// s an invitation stays valid
	static constexpr double PerTargetCooldown = 60.0;	// s between two invitations to the same player
	static constexpr int32 MaxPerMinute = 10;
	static constexpr double RefusalMute = 600.0;		// s invitations from a refused sender are ignored
	static const TCHAR* Prefix = TEXT("rixe1:");		// rixe1:<private code>:<name>  (match)
	static const TCHAR* PartyPrefix = TEXT("rixe1p:");	// rixe1p:<group lobby id>:<name>  (group)

	struct FSendCtx
	{
		FWeak Sub;
		FString Label;
	};

	struct FMapCtx
	{
		FWeak Sub;
		FString EpicId;
		FString Name;
	};

	static FString PuidString(EOS_ProductUserId Id)
	{
		char Buffer[EOS_PRODUCTUSERID_MAX_LENGTH + 1] = {};
		int32_t Len = sizeof(Buffer);
		return (Id && EOS_ProductUserId_ToString(Id, Buffer, &Len) == EOS_EResult::EOS_Success) ? FString(UTF8_TO_TCHAR(Buffer)) : FString();
	}

	static FString ResultString(int32 Code)
	{
		return UTF8_TO_TCHAR(EOS_EResult_ToString(static_cast<EOS_EResult>(Code)));
	}

	static void EOS_CALL OnReceived(const EOS_CustomInvites_OnCustomInviteReceivedCallbackInfo* Data)
	{
		if (URixeInviteSubsystem* Sub = static_cast<FWeak*>(Data->ClientData)->Get())
		{
			Sub->HandleInviteReceived(PuidString(Data->TargetUserId),
				Data->CustomInviteId ? FString(UTF8_TO_TCHAR(Data->CustomInviteId)) : FString(),
				Data->Payload ? FString(UTF8_TO_TCHAR(Data->Payload)) : FString());
		}
	}

	static void EOS_CALL OnSent(const EOS_CustomInvites_SendCustomInviteCallbackInfo* Data)
	{
		if (!EOS_EResult_IsOperationComplete(Data->ResultCode))
		{
			return;
		}
		FSendCtx* Ctx = static_cast<FSendCtx*>(Data->ClientData);
		if (URixeInviteSubsystem* Sub = Ctx->Sub.Get())
		{
			Sub->HandleInviteSent(static_cast<int32>(Data->ResultCode), Ctx->Label);
		}
		delete Ctx;
	}

	static void EOS_CALL OnMapped(const EOS_Connect_QueryExternalAccountMappingsCallbackInfo* Data)
	{
		if (!EOS_EResult_IsOperationComplete(Data->ResultCode))
		{
			return;
		}
		FMapCtx* Ctx = static_cast<FMapCtx*>(Data->ClientData);
		if (URixeInviteSubsystem* Sub = Ctx->Sub.Get())
		{
			Sub->HandleMappingQueried(static_cast<int32>(Data->ResultCode), Ctx->EpicId, Ctx->Name);
		}
		delete Ctx;
	}
}

void URixeInviteSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &URixeInviteSubsystem::Tick), 2.0f);
}

void URixeInviteSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Unregister();
	Super::Deinitialize();
}

void* URixeInviteSubsystem::Platform() const
{
	UGameInstance* GI = GetGameInstance();
	UWorld* World = GI ? GI->GetWorld() : nullptr;
	IOnlineSubsystem* OSS = World ? Online::GetSubsystem(World, FName(TEXT("EOS"))) : IOnlineSubsystem::Get(FName(TEXT("EOS")));
	if (!OSS)
	{
		return nullptr;
	}
	IEOSPlatformHandlePtr Handle = static_cast<IOnlineSubsystemEOS*>(OSS)->GetEOSPlatformHandle();
	return Handle.IsValid() ? static_cast<void*>(static_cast<EOS_HPlatform>(*Handle)) : nullptr;
}

void* URixeInviteSubsystem::LocalUser() const
{
	const URixeOnlineSubsystem* Online = GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeOnlineSubsystem>() : nullptr;
	if (!Online || !Online->IsLoggedIn())
	{
		return nullptr;
	}
	const FTCHARToUTF8 Id(*Online->GetProductUserId());
	return EOS_ProductUserId_FromString(Id.Get());
}

bool URixeInviteSubsystem::Tick(float)
{
	// Listen for invitations once the EOS identity is known (and again if it changes).
	const URixeOnlineSubsystem* Online = GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeOnlineSubsystem>() : nullptr;
	const FString Me = (Online && Online->IsLoggedIn()) ? Online->GetProductUserId() : FString();
	if (Me != RegisteredFor)
	{
		Unregister();
		if (!Me.IsEmpty())
		{
			Register();
			RegisteredFor = Me;
		}
	}
	const double Now = FPlatformTime::Seconds();
	Pending.RemoveAll([Now](const FPending& P) { return Now - P.ReceivedAt > RixeInvite::PendingLifetime; });
	return true;
}

void URixeInviteSubsystem::Register()
{
	EOS_HPlatform P = static_cast<EOS_HPlatform>(Platform());
	EOS_HCustomInvites Invites = P ? EOS_Platform_GetCustomInvitesInterface(P) : nullptr;
	if (!Invites)
	{
		return;
	}
	NotifyCtx = new RixeInvite::FWeak(this);
	EOS_CustomInvites_AddNotifyCustomInviteReceivedOptions O = {};
	O.ApiVersion = EOS_CUSTOMINVITES_ADDNOTIFYCUSTOMINVITERECEIVED_API_LATEST;
	ReceivedNotifyId = EOS_CustomInvites_AddNotifyCustomInviteReceived(Invites, &O, NotifyCtx, &RixeInvite::OnReceived);
	UE_LOG(LogRixeInvite, Log, TEXT("Invitations: listening (%s)."), ReceivedNotifyId ? TEXT("ok") : TEXT("failed"));
}

void URixeInviteSubsystem::Unregister()
{
	EOS_HPlatform P = static_cast<EOS_HPlatform>(Platform());
	EOS_HCustomInvites Invites = P ? EOS_Platform_GetCustomInvitesInterface(P) : nullptr;
	if (Invites && ReceivedNotifyId)
	{
		EOS_CustomInvites_RemoveNotifyCustomInviteReceived(Invites, ReceivedNotifyId);
	}
	ReceivedNotifyId = 0;
	delete static_cast<RixeInvite::FWeak*>(NotifyCtx);
	NotifyCtx = nullptr;
	RegisteredFor.Reset();
}

void URixeInviteSubsystem::Note(const FString& Text) const
{
	URixePrivateCodeSubsystem::ShowLocalNote(GetGameInstance(), Text);
}

FString URixeInviteSubsystem::CleanName(const FString& In)
{
	FString Out;
	for (const TCHAR C : In)
	{
		if (FChar::IsAlnum(C) || C == TEXT('_') || C == TEXT('-'))
		{
			Out.AppendChar(C);
		}
		if (Out.Len() >= 24)
		{
			break;
		}
	}
	return Out.IsEmpty() ? FString(TEXT("Un joueur")) : Out;
}

bool URixeInviteSubsystem::InviteProductUsers(const TArray<FString>& ProductUserIds, const FString& Label, FString& OutNote)
{
	UGameInstance* GI = GetGameInstance();
	const URixePrivateCodeSubsystem* Codes = GI ? GI->GetSubsystem<URixePrivateCodeSubsystem>() : nullptr;
	const URixePartySubsystem* Party = GI ? GI->GetSubsystem<URixePartySubsystem>() : nullptr;
	// In a group, the invitation is to the group (members then follow the leader); otherwise to the match.
	const bool bParty = Party && Party->IsInParty();
	const FString Code = bParty ? Party->GetPartyId() : (Codes ? Codes->GetCurrentCode() : FString());
	EOS_HPlatform P = static_cast<EOS_HPlatform>(Platform());
	EOS_HCustomInvites Invites = P ? EOS_Platform_GetCustomInvitesInterface(P) : nullptr;
	const EOS_ProductUserId Me = static_cast<EOS_ProductUserId>(LocalUser());
	if (!Invites || !Me)
	{
		OutNote = TEXT("Invitation impossible : connexion EOS necessaire.");
		return false;
	}
	if (Code.IsEmpty())
	{
		OutNote = TEXT("Cree un groupe (/groupe) ou heberge une partie avec un code (/code eos) avant d'inviter.");
		return false;
	}
	const double Now = FPlatformTime::Seconds();
	SentTimes.RemoveAll([Now](double T) { return Now - T > 60.0; });
	TArray<FString> Targets;
	for (const FString& Id : ProductUserIds)
	{
		const double* Last = LastSent.Find(Id);
		if (!Id.IsEmpty() && (!Last || Now - *Last >= RixeInvite::PerTargetCooldown))
		{
			Targets.AddUnique(Id);
		}
	}
	if (Targets.Num() == 0)
	{
		OutNote = TEXT("Invitation deja envoyee : attends une minute avant de relancer ce joueur.");
		return false;
	}
	if (SentTimes.Num() + Targets.Num() > RixeInvite::MaxPerMinute)
	{
		OutNote = TEXT("Trop d'invitations : reessaie dans une minute.");
		return false;
	}

	const APlayerController* PC = GI->GetFirstLocalPlayerController();
	const FString MyName = CleanName(PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString());
	const FTCHARToUTF8 PayloadUtf8(*(FString(bParty ? RixeInvite::PartyPrefix : RixeInvite::Prefix) + Code + TEXT(":") + MyName));
	EOS_CustomInvites_SetCustomInviteOptions S = {};
	S.ApiVersion = EOS_CUSTOMINVITES_SETCUSTOMINVITE_API_LATEST;
	S.LocalUserId = Me;
	S.Payload = PayloadUtf8.Get();
	if (EOS_CustomInvites_SetCustomInvite(Invites, &S) != EOS_EResult::EOS_Success)
	{
		OutNote = TEXT("Invitation impossible (EOS).");
		return false;
	}
	TArray<TArray<char>> Storage;
	TArray<EOS_ProductUserId> Ids;
	for (const FString& Id : Targets)
	{
		const FTCHARToUTF8 Utf8(*Id);
		Ids.Add(EOS_ProductUserId_FromString(Utf8.Get()));
		LastSent.Add(Id, Now);
		SentTimes.Add(Now);
	}
	EOS_CustomInvites_SendCustomInviteOptions O = {};
	O.ApiVersion = EOS_CUSTOMINVITES_SENDCUSTOMINVITE_API_LATEST;
	O.LocalUserId = Me;
	O.TargetUserIds = Ids.GetData();
	O.TargetUserIdsCount = static_cast<uint32_t>(Ids.Num());
	EOS_CustomInvites_SendCustomInvite(Invites, &O, new RixeInvite::FSendCtx{ RixeInvite::FWeak(this), Label }, &RixeInvite::OnSent);
	UE_LOG(LogRixeInvite, Log, TEXT("Invitation: sending to %d player(s)."), Ids.Num());
	OutNote = FString::Printf(TEXT("Invitation %s envoyee a %s."), bParty ? TEXT("dans ton groupe") : TEXT("dans ta partie"), *Label);
	return true;
}

void URixeInviteSubsystem::HandleInviteSent(int32 Result, const FString& Label)
{
	const bool bOk = static_cast<EOS_EResult>(Result) == EOS_EResult::EOS_Success;
	UE_LOG(LogRixeInvite, Log, TEXT("Invitation sent: %s."), *RixeInvite::ResultString(Result));
	if (!bOk)
	{
		Note(FString::Printf(TEXT("Invitation a %s non envoyee (%s)."), *Label, *RixeInvite::ResultString(Result)));
	}
}

void URixeInviteSubsystem::HandleMappingQueried(int32 Result, const FString& EpicId, const FString& Name)
{
	EOS_HPlatform P = static_cast<EOS_HPlatform>(Platform());
	EOS_HConnect Connect = P ? EOS_Platform_GetConnectInterface(P) : nullptr;
	const EOS_ProductUserId Me = static_cast<EOS_ProductUserId>(LocalUser());
	FString Target;
	if (static_cast<EOS_EResult>(Result) == EOS_EResult::EOS_Success && Connect && Me)
	{
		const FTCHARToUTF8 EpicUtf8(*EpicId);
		EOS_Connect_GetExternalAccountMappingsOptions G = {};
		G.ApiVersion = EOS_CONNECT_GETEXTERNALACCOUNTMAPPINGS_API_LATEST;
		G.LocalUserId = Me;
		G.AccountIdType = EOS_EExternalAccountType::EOS_EAT_EPIC;
		G.TargetExternalUserId = EpicUtf8.Get();
		Target = RixeInvite::PuidString(EOS_Connect_GetExternalAccountMapping(Connect, &G));
	}
	FString Out;
	if (Target.IsEmpty())
	{
		Out = FString::Printf(TEXT("%s n'a pas encore joue a RIXE avec son compte Epic."), *Name);
	}
	else
	{
		InviteProductUsers({ Target }, Name, Out);
	}
	Note(Out);
}

void URixeInviteSubsystem::HandleInviteReceived(const FString& FromId, const FString& InviteId, const FString& Payload)
{
	UGameInstance* GI = GetGameInstance();
	const double Now = FPlatformTime::Seconds();
	TArray<FString> Parts;
	Payload.ParseIntoArray(Parts, TEXT(":"), false);
	const bool bPartyInvite = Payload.StartsWith(RixeInvite::PartyPrefix);
	const bool bValid = Parts.Num() >= 2 && (bPartyInvite ? URixePartySubsystem::LooksLikeLobbyId(Parts[1])
		: (Payload.StartsWith(RixeInvite::Prefix) && URixePrivateCodeSubsystem::LooksLikeCode(Parts[1])));
	const double* MutedUntil = Muted.Find(FromId);
	const bool bBlocked = URixePrivateCodeSubsystem::IsBlockedId(GI, FromId);
	if (!bValid || bBlocked || (MutedUntil && Now < *MutedUntil))
	{
		UE_LOG(LogRixeInvite, Log, TEXT("Invitation ignored (%s)."), !bValid ? TEXT("invalid") : (bBlocked ? TEXT("blocked player") : TEXT("refused recently")));
		Finalize(FromId, InviteId, false);
		return;
	}
	Pending.RemoveAll([&FromId](const FPending& X) { return X.FromId == FromId; });
	FPending Inv;
	Inv.FromId = FromId;
	Inv.InviteId = InviteId;
	Inv.Code = Parts[1];
	Inv.bParty = bPartyInvite;
	Inv.Name = CleanName(Parts.Num() >= 3 ? Parts[2] : FString());
	Inv.ReceivedAt = Now;
	Pending.Add(Inv);
	UE_LOG(LogRixeInvite, Log, TEXT("Invitation received (%d waiting)."), Pending.Num());
	Note(FString::Printf(TEXT("%s t'invite dans %s : /accepter ou /refuser (2 min)."), *Inv.Name, Inv.bParty ? TEXT("son groupe") : TEXT("sa partie")));
}

void URixeInviteSubsystem::Finalize(const FString& FromId, const FString& InviteId, bool bAccepted)
{
	EOS_HPlatform P = static_cast<EOS_HPlatform>(Platform());
	EOS_HCustomInvites Invites = P ? EOS_Platform_GetCustomInvitesInterface(P) : nullptr;
	const EOS_ProductUserId Me = static_cast<EOS_ProductUserId>(LocalUser());
	if (!Invites || !Me || InviteId.IsEmpty())
	{
		return;
	}
	const FTCHARToUTF8 FromUtf8(*FromId);
	const FTCHARToUTF8 IdUtf8(*InviteId);
	EOS_CustomInvites_FinalizeInviteOptions O = {};
	O.ApiVersion = EOS_CUSTOMINVITES_FINALIZEINVITE_API_LATEST;
	O.TargetUserId = EOS_ProductUserId_FromString(FromUtf8.Get());
	O.LocalUserId = Me;
	O.CustomInviteId = IdUtf8.Get();
	O.ProcessingResult = bAccepted ? EOS_EResult::EOS_Success : EOS_EResult::EOS_Canceled;
	EOS_CustomInvites_FinalizeInvite(Invites, &O);
}

bool URixeInviteSubsystem::HasPendingInvite() const
{
	return Pending.Num() > 0;
}

bool URixeInviteSubsystem::HandleChatCommand(const FString& Msg, FString& OutNote)
{
	TArray<FString> Parts;
	Msg.TrimStartAndEnd().ParseIntoArrayWS(Parts);
	if (Parts.Num() == 0)
	{
		return false;
	}
	const FString Cmd = Parts[0].ToLower();
	UGameInstance* GI = GetGameInstance();
	if (Cmd == TEXT("/inviter"))
	{
		if (Parts.Num() < 2)
		{
			OutNote = TEXT("Usage : /inviter NOM_DE_L_AMI (ami Epic)");
			return true;
		}
		URixeEpicAccountSubsystem* Epic = GI ? GI->GetSubsystem<URixeEpicAccountSubsystem>() : nullptr;
		FString EpicId, Name;
		if (!Epic || !Epic->FindFriend(FString::Join(TArrayView<const FString>(Parts).RightChop(1), TEXT(" ")), EpicId, Name, OutNote))
		{
			return true;
		}
		EOS_HPlatform P = static_cast<EOS_HPlatform>(Platform());
		EOS_HConnect Connect = P ? EOS_Platform_GetConnectInterface(P) : nullptr;
		const EOS_ProductUserId Me = static_cast<EOS_ProductUserId>(LocalUser());
		if (!Connect || !Me)
		{
			OutNote = TEXT("Invitation impossible : connexion EOS necessaire.");
			return true;
		}
		const FTCHARToUTF8 EpicUtf8(*EpicId);
		const char* Ids[] = { EpicUtf8.Get() };
		EOS_Connect_QueryExternalAccountMappingsOptions Q = {};
		Q.ApiVersion = EOS_CONNECT_QUERYEXTERNALACCOUNTMAPPINGS_API_LATEST;
		Q.LocalUserId = Me;
		Q.AccountIdType = EOS_EExternalAccountType::EOS_EAT_EPIC;
		Q.ExternalAccountIds = Ids;
		Q.ExternalAccountIdCount = 1;
		EOS_Connect_QueryExternalAccountMappings(Connect, &Q, new RixeInvite::FMapCtx{ RixeInvite::FWeak(this), EpicId, Name }, &RixeInvite::OnMapped);
		OutNote = FString::Printf(TEXT("Invitation de %s en cours..."), *Name);
		return true;
	}
	if (Cmd == TEXT("/accepter") || Cmd == TEXT("/refuser"))
	{
		if (Pending.Num() == 0)
		{
			OutNote = TEXT("Aucune invitation en attente.");
			return true;
		}
		const FPending Inv = Pending.Last();
		Pending.Pop();
		const bool bAccept = Cmd == TEXT("/accepter");
		Finalize(Inv.FromId, Inv.InviteId, bAccept);
		if (!bAccept)
		{
			Muted.Add(Inv.FromId, FPlatformTime::Seconds() + RixeInvite::RefusalMute);
			OutNote = FString::Printf(TEXT("Invitation de %s refusee."), *Inv.Name);
			return true;
		}
		if (Inv.bParty)
		{
			if (URixePartySubsystem* Party = GI ? GI->GetSubsystem<URixePartySubsystem>() : nullptr)
			{
				Party->JoinParty(Inv.Code, Inv.Name);
			}
			UE_LOG(LogRixeInvite, Log, TEXT("Invitation accepted: joining the group."));
			OutNote = FString::Printf(TEXT("Connexion au groupe de %s..."), *Inv.Name);
			return true;
		}
		URixePrivateCodeSubsystem* Codes = GI ? GI->GetSubsystem<URixePrivateCodeSubsystem>() : nullptr;
		const APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
		if (Codes)
		{
			Codes->JoinWithCode(Inv.Code, PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString());
		}
		UE_LOG(LogRixeInvite, Log, TEXT("Invitation accepted: joining with the code."));
		OutNote = FString::Printf(TEXT("Connexion a la partie de %s..."), *Inv.Name);
		return true;
	}
	return false;
}
