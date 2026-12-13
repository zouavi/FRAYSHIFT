// RIXE phase 3 (community safety): player state that carries the EOS product user id.
#include "RixePlayerState.h"
#include "RixeModeration.h"
#include "Net/UnrealNetwork.h"
#include "RixeOnlineSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UnrealType.h"

void ARixePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARixePlayerState, RixeProductUserId);
	DOREPLIFETIME(ARixePlayerState, RixeKills);
	DOREPLIFETIME(ARixePlayerState, RixeDeaths);
	DOREPLIFETIME(ARixePlayerState, RixeTeamKills);
	DOREPLIFETIME(ARixePlayerState, RixeTeam);
	DOREPLIFETIME_CONDITION(ARixePlayerState, bRixeModerator, COND_OwnerOnly);
}

bool ARixePlayerState::ServerRixeModeratorKick_Validate(const FString& TargetName)
{
	return TargetName.Len() <= 64;
}

void ARixePlayerState::ServerRixeModeratorKick_Implementation(const FString& TargetName)
{
	const UWorld* World = GetWorld();
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	URixeModerationSubsystem* Moderation = GI ? GI->GetSubsystem<URixeModerationSubsystem>() : nullptr;
	const double Now = World ? World->GetRealTimeSeconds() : 0.0;
	if (!Moderation || (LastModeratorKickTime >= 0.0 && Now - LastModeratorKickTime < 1.0))
	{
		return;
	}
	LastModeratorKickTime = Now;
	Moderation->HandleModeratorKick(Cast<APlayerController>(GetOwner()), TargetName);
}

void ARixePlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (ARixePlayerState* Next = Cast<ARixePlayerState>(PlayerState))
	{
		Next->RixeProductUserId = RixeProductUserId;
		// Only the hint: the right itself is kept by connection on the server.
		Next->bRixeModerator = bRixeModerator;
		// The scoreboard counters are not copied: a match restart starts them again from 0.
	}
	// Seamless match restart: the engine keeps a remote player's replaced controller until the client has
	// swapped, and picks the new controller's team before that. The old one must no longer count as a team
	// member (BP_ShooterGameMode.RixeAssignTeam), or a player is balanced against their own past self.
	AController* Replaced = Cast<APlayerController>(GetOwner());
	const AActor* NextOwner = PlayerState ? PlayerState->GetOwner() : nullptr;
	if (Replaced && Cast<APlayerController>(NextOwner) && NextOwner != Replaced)
	{
		if (const FBoolProperty* Assigned = FindFProperty<FBoolProperty>(Replaced->GetClass(), TEXT("bTeamAssigned")))
		{
			Assigned->SetPropertyValue_InContainer(Replaced, false);
		}
	}
}

namespace RixeName
{
	constexpr int32 MaxLength = 20;		// the engine's own limit for the login ?Name= option
	constexpr int32 MaxChanges = 5;		// per player, per window (the login name is not counted)
	constexpr double WindowSeconds = 60.0;

	/** Invisible or direction-changing characters that could make a name look like another one. */
	static bool IsFormatting(TCHAR C)
	{
		return (C >= 0x200B && C <= 0x200F) || (C >= 0x202A && C <= 0x202E) || (C >= 0x2060 && C <= 0x2069) || C == 0xFEFF || C == 0x00AD
			|| C == 0x115F || C == 0x1160 || C == 0x3164 || C == 0xFFA0;	// Hangul fillers: print as nothing
	}

	/** At most Count UTF-16 units, never half of a surrogate pair. */
	static FString Clip(const FString& Name, int32 Count)
	{
		if (Name.Len() > Count && Count > 0 && Name[Count - 1] >= 0xD800 && Name[Count - 1] <= 0xDBFF)
		{
			--Count;
		}
		return Name.Left(Count);
	}
}

FString ARixePlayerState::CleanPlayerName(const FString& In)
{
	const FString Trimmed = In.TrimStartAndEnd();
	FString Out;
	for (int32 i = 0; i < Trimmed.Len() && Out.Len() < RixeName::MaxLength; ++i)
	{
		const TCHAR C = Trimmed[i];
		if (RixeName::IsFormatting(C))
		{
			continue;
		}
		// A character outside the basic plane (emoji, rare ideographs) is a surrogate pair: kept whole.
		if (C >= 0xD800 && C <= 0xDBFF && i + 1 < Trimmed.Len() && Trimmed[i + 1] >= 0xDC00 && Trimmed[i + 1] <= 0xDFFF)
		{
			if (Out.Len() + 2 > RixeName::MaxLength)
			{
				break;
			}
			Out.AppendChar(C);
			Out.AppendChar(Trimmed[++i]);
			continue;
		}
		// ':' (also its full-width twin) separates the name from the text in a chat line, U+00A6 marks the line;
		// spaces would break /block name.
		const bool bReplace = !FChar::IsPrint(C) || FChar::IsWhitespace(C) || C == TEXT(':') || C == 0xFF1A || C == 0x00A6;
		Out.AppendChar(bReplace ? TEXT('_') : C);
	}
	return Out;
}

bool ARixePlayerState::IsNameHeldByOtherPlayer(const FString& Name) const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	if (!GS)
	{
		return false;
	}
	for (const APlayerState* Other : GS->PlayerArray)
	{
		if (Other && Other != this && !Other->IsABot() && !Other->IsInactive() && Other->GetPlayerName().Equals(Name, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

void ARixePlayerState::SetPlayerName(const FString& S)
{
	if (!HasAuthority())
	{
		Super::SetPlayerName(S);
		return;
	}
	const FString Current = GetPlayerName();
	FString Name = CleanPlayerName(S);
	if (Name.IsEmpty())
	{
		if (!Current.IsEmpty())
		{
			return;
		}
		Name = FString::Printf(TEXT("Joueur%d"), GetPlayerId());
	}
	const FString Base = Name;
	for (int32 Number = 2; IsNameHeldByOtherPlayer(Name) && Number < 100; ++Number)
	{
		const FString Suffix = FString::Printf(TEXT("_%d"), Number);
		Name = RixeName::Clip(Base, RixeName::MaxLength - Suffix.Len()) + Suffix;
	}
	if (Name.Equals(Current, ESearchCase::CaseSensitive))	// a change of case only is a change
	{
		return;
	}
	if (!Current.IsEmpty())
	{
		const double Now = FPlatformTime::Seconds();
		RenameTimes.RemoveAll([Now](double At) { return Now - At > RixeName::WindowSeconds; });
		if (RenameTimes.Num() >= RixeName::MaxChanges)
		{
			// A looping client must not fill the host log: the first refusal, then every 100th.
			if (RefusedRenames++ % 100 == 0)
			{
				UE_LOG(LogTemp, Warning, TEXT("RIXE: name change refused (more than %d in %d s), %d refused so far."),
					RixeName::MaxChanges, FMath::RoundToInt32(RixeName::WindowSeconds), RefusedRenames);
			}
			return;
		}
		RenameTimes.Add(Now);
	}
	Super::SetPlayerName(Name);
}

bool ARixePlayerState::IsValidProductUserId(const FString& Id)
{
	if (Id.Len() != 32)
	{
		return false;
	}
	for (const TCHAR C : Id)
	{
		if (!FChar::IsHexDigit(C))
		{
			return false;
		}
	}
	return true;
}

bool ARixePlayerState::ServerSetProductUserId_Validate(const FString& Id, const FString& IdToken)
{
	// Reject oversized payloads outright; malformed but short values are ignored in _Implementation.
	return Id.Len() <= 64 && IdToken.Len() <= 8192;
}

bool ARixePlayerState::IsIdHeldByOtherPlayer(const FString& Id) const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	if (!GS)
	{
		return false;
	}
	for (const APlayerState* Other : GS->PlayerArray)
	{
		const ARixePlayerState* R = Cast<ARixePlayerState>(Other);
		if (R && R != this && R->RixeProductUserId.Equals(Id, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

void ARixePlayerState::ServerSetProductUserId_Implementation(const FString& Id, const FString& IdToken)
{
	constexpr int32 MaxVerifyRequests = 5;
	if (!IsValidProductUserId(Id) || IdToken.IsEmpty() || bVerifyPending || VerifyRequests >= MaxVerifyRequests
		|| Id.Equals(RixeProductUserId, ESearchCase::IgnoreCase) || IsIdHeldByOtherPlayer(Id))
	{
		return;
	}
	const UGameInstance* GI = GetGameInstance();
	const URixeOnlineSubsystem* EOS = GI ? GI->GetSubsystem<URixeOnlineSubsystem>() : nullptr;
	if (!EOS)
	{
		return;
	}
	++VerifyRequests;
	TWeakObjectPtr<ARixePlayerState> WeakThis(this);
	bVerifyPending = EOS->VerifyIdToken(Id, IdToken, [WeakThis, Id](bool bValid)
	{
		ARixePlayerState* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}
		Self->bVerifyPending = false;
		if (bValid && !Self->IsIdHeldByOtherPlayer(Id))
		{
			Self->RixeProductUserId = Id;
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("RIXE: rejected an EOS product user id claim (token not valid for it, or id already in use)."));
		}
	});
}

void ARixePlayerState::PushProductUserId(const FString& LocalId, const FString& IdToken)
{
	constexpr int32 MaxSends = 3;
	if (!IsValidProductUserId(LocalId) || IdToken.IsEmpty() || LocalId == RixeProductUserId)
	{
		return;
	}
	if (LocalId != LastSentId)
	{
		LastSentId = LocalId;
		SendCount = 0;
	}
	if (SendCount < MaxSends)
	{
		++SendCount;
		ServerSetProductUserId(LocalId, IdToken);
	}
}
