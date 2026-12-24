// RIXE player state: scoreboard counters, team and cleaned player names.
#include "RixePlayerState.h"
#include "RixeGunGameDirector.h"
#include "RixeMatchClock.h"
#include "RixeModeration.h"
#include "RixeRadar.h"
#include "RixeRejoin.h"
#include "Net/UnrealNetwork.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeRecap, Log, All);

void ARixePlayerState::ClientRixeDeathRecap_Implementation(const FRixeDeathRecap& Recap)
{
	const APlayerController* PC = GetPlayerController();
	DeathRecap = Recap;
	DeathRecapTime = FPlatformTime::Seconds();
	DeathRecapPawn = PC ? PC->GetPawn() : nullptr;
	UE_LOG(LogRixeRecap, Log, TEXT("Death recap shown: %s"), *FString::Join(Recap.Lines(), TEXT(" | ")));
}

const FRixeDeathRecap* ARixePlayerState::GetDeathRecap() const
{
	constexpr double Seconds = 10.0;
	if (DeathRecap.Hits.IsEmpty() || FPlatformTime::Seconds() - DeathRecapTime > Seconds)
	{
		return nullptr;
	}
	// The message can arrive before the health does: only another pawn means a respawn.
	const APlayerController* PC = GetPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	return Pawn && Pawn != DeathRecapPawn.Get() ? nullptr : &DeathRecap;
}

void ARixePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARixePlayerState, RixeKills);
	DOREPLIFETIME(ARixePlayerState, RixeDeaths);
	DOREPLIFETIME(ARixePlayerState, RixeAssists);
	DOREPLIFETIME(ARixePlayerState, RixeTeamKills);
	DOREPLIFETIME(ARixePlayerState, RixeTeam);
	DOREPLIFETIME_CONDITION(ARixePlayerState, bRixeModerator, COND_OwnerOnly);
}

bool ARixePlayerState::ServerRixePing_Validate(ERixePing Kind)
{
	return Kind < ERixePing::Count;
}

void ARixePlayerState::ServerRixePing_Implementation(ERixePing Kind)
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	FRixePing Ping;
	// The limit comes first, so that refused requests cost nothing either.
	if (World && PC && PingRate.Allow(World->GetRealTimeSeconds()) && RixePings::Make(*PC, Kind, Ping))
	{
		RixePings::Send(*PC, Ping);
	}
}

void ARixePlayerState::ClientRixePing_Implementation(const FRixePing& Ping)
{
	const APlayerController* PC = GetPlayerController();
	const ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
	if (URixeRadarSubsystem* Radar = Player ? Player->GetSubsystem<URixeRadarSubsystem>() : nullptr)
	{
		Radar->ReceivePing(Ping);
	}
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
		// Only the hint: the right itself is kept by connection on the server.
		Next->bRixeModerator = bRixeModerator;
		Next->RixeSeat = RixeSeat;
	}
	// The scoreboard counters are not copied: a match restart starts them again from 0.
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

FString ARixePlayerState::NameSkeleton(const FString& Name)
{
	// Look-alikes of Latin letters (ToLower only knows ASCII: capitals have their own lines, by the shape of the capital). Not the full Unicode confusables table: the common cases.
	struct FFold { TCHAR From; TCHAR To; };
	static const FFold Folds[] = {
		{0x0430, 'a'}, {0x0435, 'e'}, {0x043E, 'o'}, {0x0440, 'p'}, {0x0441, 'c'}, {0x0443, 'y'}, {0x0445, 'x'},
		{0x0455, 's'}, {0x0456, 'i'}, {0x0458, 'j'}, {0x04CF, 'l'}, {0x043A, 'k'}, {0x0442, 't'}, {0x043D, 'h'}, {0x043C, 'm'},
		{0x0432, 'b'}, {0x0491, 'r'},
		{0x03B1, 'a'}, {0x03B5, 'e'}, {0x03B9, 'i'}, {0x03BA, 'k'}, {0x03BD, 'v'}, {0x03BF, 'o'}, {0x03C1, 'p'}, {0x03C4, 't'},
		{0x03C5, 'u'}, {0x03C7, 'x'}, {0x03B7, 'n'},
		{0x0410, 'a'}, {0x0412, 'b'}, {0x0415, 'e'}, {0x041A, 'k'}, {0x041C, 'm'}, {0x041D, 'h'}, {0x041E, 'o'}, {0x0420, 'p'},
		{0x0421, 'c'}, {0x0422, 't'}, {0x0423, 'y'}, {0x0425, 'x'}, {0x0405, 's'}, {0x0406, 'i'}, {0x0408, 'j'}, {0x04C0, 'l'},
		{0x0391, 'a'}, {0x0392, 'b'}, {0x0395, 'e'}, {0x0396, 'z'}, {0x0397, 'h'}, {0x0399, 'i'}, {0x039A, 'k'}, {0x039C, 'm'},
		{0x039D, 'n'}, {0x039F, 'o'}, {0x03A1, 'p'}, {0x03A4, 't'}, {0x03A5, 'y'}, {0x03A7, 'x'},
		{'1', 'l'}, {'0', 'o'}, {'|', 'l'}, {0x0131, 'i'},
	};
	FString Out;
	for (const TCHAR Raw : Name.ToLower())
	{
		TCHAR C = Raw;
		if (C >= 0xFF01 && C <= 0xFF5E)
		{
			C = static_cast<TCHAR>(C - 0xFF01 + 0x21);	// full-width ASCII
			C = FChar::ToLower(C);
		}
		for (const FFold& F : Folds)
		{
			if (F.From == C)
			{
				C = F.To;
				break;
			}
		}
		Out.AppendChar(C);
	}
	return Out;
}

bool ARixePlayerState::IsNameHeldByOtherPlayer(const FString& Name) const
{
	const FString Skeleton = NameSkeleton(Name);
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	if (!GS)
	{
		return false;
	}
	for (const APlayerState* Other : GS->PlayerArray)
	{
		if (Other && Other != this && !Other->IsABot() && !Other->IsInactive() && NameSkeleton(Other->GetPlayerName()) == Skeleton)
		{
			return true;
		}
	}
	const UGameInstance* GI = World->GetGameInstance();
	const URixeRejoinSubsystem* Rejoin = GI && !IsABot() ? GI->GetSubsystem<URixeRejoinSubsystem>() : nullptr;
	return Rejoin && Rejoin->IsNameKept(Skeleton);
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
	if (URixeGunGameDirector* GunGame = !IsABot() && GetWorld() ? GetWorld()->GetSubsystem<URixeGunGameDirector>() : nullptr)
	{
		GunGame->HandleRename(Current, Name);
	}
	// Already chosen on the end screen: the line follows the name, like the table above it.
	ARixeGameState* RGS = !IsABot() && GetWorld() ? GetWorld()->GetGameState<ARixeGameState>() : nullptr;
	if (RGS && !Current.IsEmpty() && FRixeDistinctionRule::Rename(RGS->Distinctions, Current, Name))
	{
		RGS->ForceNetUpdate();
	}
}
