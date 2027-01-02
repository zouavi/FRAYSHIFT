// RIXE phase 3 item 6 (minimal community safety): local block list.
#include "RixeSafetySubsystem.h"
#include "RixePrivateCodeSubsystem.h"
#include "RixeCrosshair.h"
#include "RixeSaveFile.h"
#include "RixeVoice.h"
#include "RixeCommandTexts.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/Paths.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

namespace RixeSafety
{
	static FString Sanitize(const FString& In, int32 MaxLen)
	{
		FString Out;
		for (const TCHAR C : In)
		{
			Out.AppendChar(FChar::IsPrint(C) ? C : TEXT(' '));
		}
		Out.TrimStartAndEndInline();
		return Out.Left(MaxLen);
	}

	/** Added to the player's message when the change only holds in memory. */
	static FString SavedNote(bool bSaved)
	{
		return bSaved ? TEXT("") : NSLOCTEXT("RixeSafetySubsystem", "LabelWriteFailedThisChangeOnlyLastsUn601", " Non enregistré (écriture impossible) : valable jusqu'à la fermeture du jeu.").ToString();
	}
}

void URixeSafetySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Load();
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().SetTimer(TickHandle, FTimerDelegate::CreateUObject(this, &URixeSafetySubsystem::Tick), 2.0f, true, 1.0f);
		if (!RixeVoice::IsEnabled())
		{
			RixeVoice::CloseSessions(*GI);
		}
	}
}

void URixeSafetySubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		GI->GetTimerManager().ClearTimer(TickHandle);
	}
	Super::Deinitialize();
}

FString URixeSafetySubsystem::FilePath() const
{
	return !FilePathOverride.IsEmpty() ? FilePathOverride
		: FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeSafety"), TEXT("Blocked.txt"));
}

FString URixeSafetySubsystem::CleanName(const FString& Name)
{
	return RixeSafety::Sanitize(Name, 32).ToLower();
}

void URixeSafetySubsystem::Load()
{
	Blocked.Reset();
	bUnread = false;
	FString Text;
	bool bTooLarge = false;
	if (!RixeSaveFile::ReadText(FilePath(), MaxFileBytes, Text, bTooLarge))
	{
		// Too large: not a list this game wrote. It is kept under another name and a new list starts.
		bUnread = IFileManager::Get().FileExists(*FilePath())
			&& (!bTooLarge || RixeSaveFile::MoveAside(FilePath(), TEXT("illisible")).IsEmpty());
		return;
	}
	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines);
	for (const FString& Line : Lines)
	{
		// Older builds wrote "name<TAB>id": only the name is kept.
		FString Name, Rest;
		if (!Line.Split(TEXT("\t"), &Name, &Rest))
		{
			Name = Line;
		}
		Name = CleanName(Name);
		if (!Name.IsEmpty())
		{
			Blocked.AddUnique(Name);
		}
	}
}

bool URixeSafetySubsystem::Save() const
{
	if (bUnread)
	{
		return false;
	}
	FString Text;
	for (const FString& Name : Blocked)
	{
		Text += Name + TEXT("\n");
	}
	if (FTCHARToUTF8(*Text).Length() > MaxFileBytes)
	{
		return false;	// it could not be read back
	}
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(FilePath()), true);
	return RixeSaveFile::WriteText(FilePath(), Text);
}

APlayerState* URixeSafetySubsystem::FindPlayer(const FString& Name, bool* bOutAmbiguous) const
{
	if (bOutAmbiguous)
	{
		*bOutAmbiguous = false;
	}
	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	if (!GS)
	{
		return nullptr;
	}
	// Display names are chosen by players and need not be unique: never pick the local player, and report
	// ambiguity when several other players match so the caller can refuse instead of targeting the wrong one.
	const FString Wanted = CleanName(Name);
	const APlayerState* LocalPS = LocalPlayerState();
	APlayerState* Found = nullptr;
	for (APlayerState* PS : GS->PlayerArray)
	{
		if (PS && PS != LocalPS && !PS->IsABot() && CleanName(PS->GetPlayerName()) == Wanted)
		{
			if (Found)
			{
				if (bOutAmbiguous)
				{
					*bOutAmbiguous = true;
				}
				return nullptr;
			}
			Found = PS;
		}
	}
	return Found;
}

APlayerState* URixeSafetySubsystem::LocalPlayerState() const
{
	const APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	return PC ? PC->PlayerState : nullptr;
}

bool URixeSafetySubsystem::IsPlayerStateBlocked(const APlayerState* PS) const
{
	if (!PS || PS->IsABot() || PS == LocalPlayerState())
	{
		return false;
	}
	const FString* Seen = SeenBlocked.Find(PS);
	return Blocked.Contains(CleanName(PS->GetPlayerName())) || (Seen && Blocked.Contains(*Seen));
}

bool URixeSafetySubsystem::IsBlocked(const FString& Name) const
{
	return Blocked.Contains(CleanName(Name));
}

TArray<FString> URixeSafetySubsystem::GetBlockedNames() const
{
	return Blocked;
}

FString URixeSafetySubsystem::BlockPlayer(const FString& Name)
{
	const FString N = CleanName(Name);
	if (N.IsEmpty())
	{
		return NSLOCTEXT("RixeSafetySubsystem", "LabelSpecifyANameBlockName602", "Blocage : indique un nom (/block nom).").ToString();
	}
	const APlayerState* LocalPS = LocalPlayerState();
	if (LocalPS && CleanName(LocalPS->GetPlayerName()) == N && !FindPlayer(N))
	{
		return NSLOCTEXT("RixeSafetySubsystem", "LabelYouCannotBlockYourself603", "Blocage : impossible de se bloquer soi-même.").ToString();
	}
	bool bAmbiguous = false;
	FindPlayer(N, &bAmbiguous);
	Blocked.AddUnique(N);
	const bool bSaved = Save();
	SyncMutedNames();
	ApplyVoiceMutes();
	return (bAmbiguous
		? FString::Format(*NSLOCTEXT("RixeSafetySubsystem", "LabelBlocked0MultiplePlayersUseThisNa604", "Joueur bloqué : {0} (plusieurs joueurs portent ce nom : tous sont masqués sur ce PC).").ToString(), {N})
		: FString::Format(*NSLOCTEXT("RixeSafetySubsystem", "LabelBlocked0ChatHiddenOnThisPc605", "Joueur bloqué : {0} (chat masqué sur ce PC).").ToString(), {N})) + RixeSafety::SavedNote(bSaved);
}

FString URixeSafetySubsystem::UnblockPlayer(const FString& Name)
{
	const FString N = CleanName(Name);
	if (Blocked.Remove(N) == 0)
	{
		return FString::Format(*NSLOCTEXT("RixeSafetySubsystem", "Label0IsNotBlocked606", "{0} n'est pas bloqué.").ToString(), {N});
	}
	const bool bSaved = Save();
	// Remove from the Blueprint mute list too; ApplyVoiceMutes restores voice for players no longer blocked.
	if (UGameInstance* GI = GetGameInstance())
	{
		if (FArrayProperty* Prop = FindFProperty<FArrayProperty>(GI->GetClass(), TEXT("RixeMutedNames")))
		{
			if (CastField<FStrProperty>(Prop->Inner))
			{
				TArray<FString>* Arr = Prop->ContainerPtrToValuePtr<TArray<FString>>(GI);
				Arr->Remove(N);
				for (const FString& Extra : RenamedNames)
				{
					Arr->Remove(Extra);
				}
			}
		}
	}
	RenamedNames.Reset();
	SyncMutedNames();
	ApplyVoiceMutes();
	return FString::Format(*NSLOCTEXT("RixeSafetySubsystem", "LabelUnblocked0607", "Joueur débloqué : {0}.").ToString(), {N}) + RixeSafety::SavedNote(bSaved);
}

void URixeSafetySubsystem::SyncMutedNames()
{
	// BP_RixeGameInstance.RixeMutedNames already hides chat lines; blocked players are added to it.
	UGameInstance* GI = GetGameInstance();
	FArrayProperty* Prop = GI ? FindFProperty<FArrayProperty>(GI->GetClass(), TEXT("RixeMutedNames")) : nullptr;
	if (!Prop || !CastField<FStrProperty>(Prop->Inner))
	{
		return;
	}
	TArray<FString>* Arr = Prop->ContainerPtrToValuePtr<TArray<FString>>(GI);
	for (const FString& Name : Blocked)
	{
		Arr->AddUnique(Name);
	}
	// A blocked player who changes display name is still recognised: hide the new name too.
	const UWorld* World = GI->GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	if (!GS)
	{
		return;
	}
	for (const APlayerState* PS : GS->PlayerArray)
	{
		if (!PS || !IsPlayerStateBlocked(PS))
		{
			continue;
		}
		const FString Current = CleanName(PS->GetPlayerName());
		if (Blocked.Contains(Current))
		{
			SeenBlocked.Add(PS, Current);
		}
		else if (!Current.IsEmpty() && !Arr->Contains(Current))
		{
			Arr->Add(Current);
			RenamedNames.AddUnique(Current);
		}
	}
}

void URixeSafetySubsystem::ApplyVoiceMutes()
{
	UGameInstance* GI = GetGameInstance();
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	const UWorld* World = GI ? GI->GetWorld() : nullptr;
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	if (!PC || !GS)
	{
		return;
	}
	// Purely local mute: ClientMutePlayer/ClientUnmutePlayer run on this machine and are symmetric
	// (GameplayMutePlayer leaves a "Muted" reason that GameplayUnmutePlayer never clears).
	TSet<FString> Wanted;
	for (const APlayerState* PS : GS->PlayerArray)
	{
		if (IsPlayerStateBlocked(PS) && PS->GetUniqueId().IsValid())
		{
			const FString Key = PS->GetUniqueId().ToString();
			Wanted.Add(Key);
			if (!VoiceMuted.Contains(Key))
			{
				PC->ClientMutePlayer(PS->GetUniqueId());
				VoiceMuted.Add(Key, PS->GetUniqueId());
			}
		}
	}
	for (auto It = VoiceMuted.CreateIterator(); It; ++It)
	{
		if (!Wanted.Contains(It.Key()))
		{
			PC->ClientUnmutePlayer(It.Value());
			It.RemoveCurrent();
		}
	}
}

void URixeSafetySubsystem::Tick()
{
	SyncMutedNames();
	ApplyVoiceMutes();
}

bool URixeSafetySubsystem::HandleChatCommand(const FString& Msg, FString& OutNote)
{
	FString Line = Msg.TrimStartAndEnd();
	if (!Line.StartsWith(TEXT("/")))
	{
		return false;
	}
	// Private match codes (/code, /join) live in their own subsystem; the HUD only calls this one.
	if (UGameInstance* GI = GetGameInstance())
	{
		if (URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>())
		{
			if (Codes->HandleChatCommand(Line, OutNote))
			{
				return true;
			}
		}
	}
	// Crosshair settings (/xhair) belong to the local player's crosshair subsystem.
	if (UGameInstance* GI = GetGameInstance())
	{
		if (ULocalPlayer* LP = GI->GetFirstGamePlayer())
		{
			if (URixeCrosshairSubsystem* Crosshair = LP->GetSubsystem<URixeCrosshairSubsystem>())
			{
				if (Crosshair->HandleChatCommand(Line, OutNote))
				{
					return true;
				}
			}
		}
	}
	TArray<FString> Parts;
	Line.ParseIntoArrayWS(Parts);
	const FString Cmd = Parts.Num() > 0 ? Parts[0].ToLower() : FString();
	if (Cmd == TEXT("/block"))
	{
		OutNote = Parts.Num() > 1 ? BlockPlayer(Parts[1]) : FString(RixeCommandTexts::Get(TEXT("Block.Usage")));
		return true;
	}
	if (Cmd == TEXT("/unblock"))
	{
		OutNote = Parts.Num() > 1 ? UnblockPlayer(Parts[1]) : NSLOCTEXT("RixeSafetySubsystem", "LabelUsageUnblockName609", "Usage : /unblock nom").ToString();
		return true;
	}
	if (Cmd == TEXT("/blocks"))
	{
		const TArray<FString> Names = GetBlockedNames();
		OutNote = Names.Num() ? NSLOCTEXT("RixeSafetySubsystem", "LabelBlocked610", "Bloqués : ").ToString() + FString::Join(Names, TEXT(", ")) : NSLOCTEXT("RixeSafetySubsystem", "LabelNoBlockedPlayers611", "Aucun joueur bloqué.").ToString();
		return true;
	}
	if (Cmd == TEXT("/report"))
	{
		OutNote = NSLOCTEXT("RixeSafetySubsystem", "LabelNoReportingServiceBlockThePlayer612", "Il n'y a pas de service de signalement. Bloquez le joueur (/block nom) ; sur un serveur communautaire, contactez son administrateur.").ToString();
		return true;
	}
	return false;
}
