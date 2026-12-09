// RIXE zero-data profile (decision of 6 December 2026, DECISIONS_ZERO_DATA_2026-12-06.md).
#include "RixeLocalProfileSubsystem.h"
#include "RixeSecureExport.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/Paths.h"

namespace
{
	constexpr int32 MaxNameLength = 20;
	constexpr int32 MaxFriends = 200;

	// Writes to a temporary file, then replaces the target, so a crash cannot leave a half-written file.
	bool SaveTextAtomic(const FString& Text, const FString& Path)
	{
		const FString TempPath = Path + TEXT(".tmp");
		if (!FFileHelper::SaveStringToFile(Text, *TempPath))
		{
			return false;
		}
		return IFileManager::Get().Move(*Path, *TempPath, true, true);
	}
}

FString URixeLocalProfileSubsystem::ProfileDir() const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeLocal"));
}

FString URixeLocalProfileSubsystem::CleanName(const FString& Name)
{
	FString Out;
	for (const TCHAR C : Name)
	{
		// '~' and ';' are separators of the codes; tabs and line breaks are separators of the file.
		if (C < 32 || C == TEXT('~') || C == TEXT(';'))
		{
			continue;
		}
		Out.AppendChar(C);
	}
	Out.TrimStartAndEndInline();
	if (Out.Len() > MaxNameLength)
	{
		Out.LeftInline(MaxNameLength);
		Out.TrimEndInline();
	}
	return Out;
}

bool URixeLocalProfileSubsystem::NormalizeId(const FString& Raw, FString& OutId)
{
	FString Id;
	for (const TCHAR C : Raw)
	{
		if (C == TEXT('-') || C == TEXT('{') || C == TEXT('}') || C == TEXT(' '))
		{
			continue;
		}
		Id.AppendChar(C);
	}
	Id.ToLowerInline();
	if (Id.Len() != 32)
	{
		return false;
	}
	for (const TCHAR C : Id)
	{
		const bool bHex = (C >= TEXT('0') && C <= TEXT('9')) || (C >= TEXT('a') && C <= TEXT('f'));
		if (!bHex)
		{
			return false;
		}
	}
	OutId = Id;
	return true;
}

void URixeLocalProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Load();
}

void URixeLocalProfileSubsystem::Deinitialize()
{
	Super::Deinitialize();
}

void URixeLocalProfileSubsystem::CreateNewId()
{
	LocalId = FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
	Save();
}

bool URixeLocalProfileSubsystem::ReadProfileId(const FString& Path, FString& OutId)
{
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		return false;
	}
	Text.TrimStartAndEndInline();
	return NormalizeId(Text, OutId);
}

bool URixeLocalProfileSubsystem::ReadFriendsFile(const FString& Path, TArray<FFriend>& Out, bool& bOutBad)
{
	Out.Reset();
	bOutBad = false;
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		return false;
	}
	TArray<FString> Lines;
	Text.ParseIntoArrayLines(Lines);
	for (const FString& Line : Lines)
	{
		FString IdPart, NamePart, Id;
		if (!Line.Split(TEXT("\t"), &IdPart, &NamePart) || !NormalizeId(IdPart, Id) || CleanName(NamePart).IsEmpty())
		{
			bOutBad = true;
			continue;
		}
		if (Out.Num() < MaxFriends)
		{
			Out.Add({CleanName(NamePart), Id});
		}
	}
	return true;
}

void URixeLocalProfileSubsystem::Load()
{
	LocalId.Empty();
	Friends.Reset();
	const FString Dir = ProfileDir();
	const FString ProfilePath = FPaths::Combine(Dir, TEXT("Profile.txt"));
	const FString FriendsPath = FPaths::Combine(Dir, TEXT("Friends.txt"));
	bool bRewrite = false;

	// A damaged file is never overwritten silently: it is kept as <name>.corrupt-<time>.txt and the last valid copy
	// (<name>.bak, written by Save) is tried.
	const bool bProfileExists = IFileManager::Get().FileExists(*ProfilePath);
	if (!ReadProfileId(ProfilePath, LocalId))
	{
		if (bProfileExists)
		{
			UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: Profile.txt is damaged, kept as %s"), *RixeLocalFiles::SetAsideDamaged(ProfilePath, true));
		}
		if (ReadProfileId(FPaths::Combine(Dir, TEXT("Profile.bak")), LocalId))
		{
			UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: identity restored from Profile.bak"));
			bRewrite = true;
		}
	}

	const bool bFriendsExist = IFileManager::Get().FileExists(*FriendsPath);
	bool bFriendsBad = false;
	ReadFriendsFile(FriendsPath, Friends, bFriendsBad);
	if (bFriendsExist && bFriendsBad)
	{
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: Friends.txt has damaged lines, copy kept as %s"), *RixeLocalFiles::SetAsideDamaged(FriendsPath, false));
		bRewrite = true;
	}
	if (!bFriendsExist || (bFriendsBad && Friends.Num() == 0))
	{
		TArray<FFriend> FromBackup;
		bool bBackupBad = false;
		if (ReadFriendsFile(FPaths::Combine(Dir, TEXT("Friends.bak")), FromBackup, bBackupBad) && !bBackupBad && FromBackup.Num() > 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: friends restored from Friends.bak"));
			Friends = MoveTemp(FromBackup);
			bRewrite = true;
		}
	}

	const FRixeCareerSave::ELoadResult CareerResult = Career.Load(Dir);
	if (CareerResult != FRixeCareerSave::ELoadResult::Loaded && CareerResult != FRixeCareerSave::ELoadResult::NewCareer)
	{
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: career save state %d (1 = recovered from backup, 2 = damaged and started empty, 3 = newer version, read-only)"), (int32)CareerResult - 1);
	}

	if (LocalId.IsEmpty())
	{
		CreateNewId();
	}
	else if (bRewrite)
	{
		Save();
	}
}

void URixeLocalProfileSubsystem::Save() const
{
	const FString Dir = ProfileDir();
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString ProfilePath = FPaths::Combine(Dir, TEXT("Profile.txt"));
	const FString FriendsPath = FPaths::Combine(Dir, TEXT("Friends.txt"));

	// The previous file becomes the backup, but only while it is itself valid.
	FString OldId;
	if (ReadProfileId(ProfilePath, OldId))
	{
		IFileManager::Get().Copy(*FPaths::Combine(Dir, TEXT("Profile.bak")), *ProfilePath, true, true);
	}
	TArray<FFriend> OldFriends;
	bool bOldBad = false;
	if (ReadFriendsFile(FriendsPath, OldFriends, bOldBad) && !bOldBad)
	{
		IFileManager::Get().Copy(*FPaths::Combine(Dir, TEXT("Friends.bak")), *FriendsPath, true, true);
	}

	if (!SaveTextAtomic(LocalId, ProfilePath))
	{
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: could not save Profile.txt"));
	}

	FString FriendsText;
	for (const FFriend& F : Friends)
	{
		FriendsText += F.Id + TEXT("\t") + F.Name + TEXT("\n");
	}
	if (!SaveTextAtomic(FriendsText, FriendsPath))
	{
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: could not save Friends.txt"));
	}
}

void URixeLocalProfileSubsystem::ReloadFromDisk()
{
	Load();
}

FString URixeLocalProfileSubsystem::GetLocalId() const
{
	return LocalId;
}

FString URixeLocalProfileSubsystem::MakeFriendCode(const FString& DisplayName) const
{
	FString Name = CleanName(DisplayName);
	if (Name.IsEmpty())
	{
		Name = TEXT("Joueur");
	}
	return Name + TEXT("~") + LocalId;
}

bool URixeLocalProfileSubsystem::AddFriendFromCode(const FString& Code, FString& OutNote)
{
	FString Trimmed = Code;
	Trimmed.TrimStartAndEndInline();
	FString NamePart, IdPart;
	if (!Trimmed.Split(TEXT("~"), &NamePart, &IdPart, ESearchCase::CaseSensitive, ESearchDir::FromEnd))
	{
		OutNote = TEXT("Code ami invalide.");
		return false;
	}
	return AddFriend(NamePart, IdPart, OutNote);
}

bool URixeLocalProfileSubsystem::AddFriend(const FString& DisplayName, const FString& FriendId, FString& OutNote)
{
	FString Id;
	if (!NormalizeId(FriendId, Id))
	{
		OutNote = TEXT("Code ami invalide.");
		return false;
	}
	if (Id == LocalId)
	{
		OutNote = TEXT("C'est votre propre code.");
		return false;
	}
	FString Name = CleanName(DisplayName);
	if (Name.IsEmpty())
	{
		Name = TEXT("Joueur");
	}

	for (FFriend& F : Friends)
	{
		if (F.Id == Id)
		{
			F.Name = Name;
			Save();
			OutNote = FString::Printf(TEXT("Ami mis à jour : %s."), *Name);
			return true;
		}
	}
	if (Friends.Num() >= MaxFriends)
	{
		OutNote = TEXT("Liste d'amis pleine.");
		return false;
	}
	Friends.Add({Name, Id});
	Save();
	OutNote = FString::Printf(TEXT("Ami ajouté : %s."), *Name);
	return true;
}

bool URixeLocalProfileSubsystem::RemoveFriend(const FString& NameOrId)
{
	FString Id;
	const bool bIsId = NormalizeId(NameOrId, Id);
	const FString Name = CleanName(NameOrId);
	for (int32 i = 0; i < Friends.Num(); ++i)
	{
		if ((bIsId && Friends[i].Id == Id) || Friends[i].Name.Equals(Name, ESearchCase::IgnoreCase))
		{
			Friends.RemoveAt(i);
			Save();
			return true;
		}
	}
	return false;
}

bool URixeLocalProfileSubsystem::IsFriendId(const FString& FriendId) const
{
	FString Id;
	if (!NormalizeId(FriendId, Id))
	{
		return false;
	}
	for (const FFriend& F : Friends)
	{
		if (F.Id == Id)
		{
			return true;
		}
	}
	return false;
}

TArray<FString> URixeLocalProfileSubsystem::GetFriendNames() const
{
	TArray<FString> Names;
	for (const FFriend& F : Friends)
	{
		Names.Add(F.Name);
	}
	return Names;
}

FString URixeLocalProfileSubsystem::ExportCode() const
{
	FString Out = TEXT("RIXE1;") + LocalId;
	for (const FFriend& F : Friends)
	{
		Out += TEXT(";") + F.Name + TEXT("~") + F.Id;
	}
	// Career section: "#v1" says the code carries the career (an older code without it leaves the career alone).
	Out += TEXT(";#v1");
	for (const FString& N : GetCounterNames())
	{
		Out += FString::Printf(TEXT(";#%s=%lld"), *N, Career.Get(N));
	}
	return Out;
}

bool URixeLocalProfileSubsystem::ImportCode(const FString& Code, FString& OutNote)
{
	FString Trimmed = Code;
	Trimmed.TrimStartAndEndInline();
	TArray<FString> Parts;
	Trimmed.ParseIntoArray(Parts, TEXT(";"), true);
	FString NewId;
	if (Parts.Num() < 2 || Parts[0] != TEXT("RIXE1") || !NormalizeId(Parts[1], NewId))
	{
		OutNote = TEXT("Code d'import invalide. Rien n'a été changé.");
		return false;
	}

	TArray<FFriend> NewFriends;
	bool bHasCareer = false;
	TMap<FString, int64> NewCounters;
	for (int32 i = 2; i < Parts.Num(); ++i)
	{
		// A friend part always holds a ~ (CleanName removes it from names), a career part never does.
		if (Parts[i].StartsWith(TEXT("#")) && !Parts[i].Contains(TEXT("~")))
		{
			FString Key, Value;
			int64 Count = 0;
			if (Parts[i] == TEXT("#v1"))
			{
				bHasCareer = true;
			}
			else if (Parts[i].Mid(1).Split(TEXT("="), &Key, &Value) && FRixeCareerSave::IsValidName(Key) && FRixeCareerSave::ParseValue(Value, Count)
				&& !NewCounters.Contains(Key) && NewCounters.Num() < FRixeCareerSave::MaxCounters)
			{
				NewCounters.Add(Key, Count);
			}
			continue;
		}
		if (NewFriends.Num() >= MaxFriends)
		{
			continue;
		}
		FString NamePart, IdPart, Id;
		if (Parts[i].Split(TEXT("~"), &NamePart, &IdPart, ESearchCase::CaseSensitive, ESearchDir::FromEnd)
			&& NormalizeId(IdPart, Id))
		{
			// Skip the profile's own id and ids already imported.
			if (Id == NewId || NewFriends.ContainsByPredicate([&Id](const FFriend& F) { return F.Id == Id; }))
			{
				continue;
			}
			FString Name = CleanName(NamePart);
			if (Name.IsEmpty())
			{
				Name = TEXT("Joueur");
			}
			NewFriends.Add({Name, Id});
		}
	}

	LocalId = NewId;
	Friends = MoveTemp(NewFriends);
	Save();
	FString CareerNote;
	if (bHasCareer)
	{
		if (Career.bReadOnly)
		{
			CareerNote = TEXT(" Progression non importee : la sauvegarde locale vient d'un jeu plus recent.");
		}
		else
		{
			Career.Counters = MoveTemp(NewCounters);
			Career.Save(ProfileDir());
			CareerNote = FString::Printf(TEXT(" Progression : %d compteur(s)."), Career.Counters.Num());
		}
	}
	OutNote = FString::Printf(TEXT("Profil importé : %d ami(s)."), Friends.Num()) + CareerNote;
	return true;
}

void URixeLocalProfileSubsystem::ResetAllData()
{
	IFileManager::Get().DeleteDirectory(*ProfileDir(), false, true);
	Career = FRixeCareerSave();
	Friends.Reset();
	CreateNewId();
}

FString URixeLocalProfileSubsystem::MakeMatchAlias()
{
	return FString::Printf(TEXT("Joueur-%d"), FMath::RandRange(1000, 9999));
}

bool URixeLocalProfileSubsystem::HandleChatCommand(const FString& Msg, FString& OutNote)
{
	TArray<FString> Parts;
	Msg.TrimStartAndEnd().ParseIntoArrayWS(Parts);
	if (Parts.Num() == 0 || Parts[0].ToLower() != TEXT("/profil"))
	{
		return false;
	}
	const FString Sub = Parts.Num() > 1 ? Parts[1].ToLower() : FString();
	const FString Rest = Parts.Num() > 2 ? FString::Join(TArrayView<const FString>(Parts).RightChop(2), TEXT(" ")) : FString();

	if (Sub == TEXT("code"))
	{
		// The friend code is shown and copied only on this PC; it is never sent to other players.
		const APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
		const FString Code = MakeFriendCode(PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString());
		FPlatformApplicationMisc::ClipboardCopy(*Code);
		OutNote = FString::Printf(TEXT("Code ami copie dans le presse-papiers : %s"), *Code);
	}
	else if (Sub == TEXT("ajouter"))
	{
		if (Rest.IsEmpty())
		{
			OutNote = TEXT("Usage : /profil ajouter NOM~CODE");
		}
		else
		{
			AddFriendFromCode(Rest, OutNote);
		}
	}
	else if (Sub == TEXT("retirer"))
	{
		OutNote = (!Rest.IsEmpty() && RemoveFriend(Rest)) ? TEXT("Ami retire.") : TEXT("Usage : /profil retirer NOM (ami introuvable ou nom manquant).");
	}
	else if (Sub == TEXT("liste"))
	{
		const TArray<FString> Names = GetFriendNames();
		OutNote = Names.Num() == 0 ? FString(TEXT("Aucun ami enregistre.")) : FString::Printf(TEXT("Amis (%d) : %s"), Names.Num(), *FString::Join(Names, TEXT(", ")));
	}
	else if (Sub == TEXT("exporter"))
	{
		// Plain text for now (not encrypted, no progression): the player pastes it on another PC.
		const FString Code = ExportCode();
		FPlatformApplicationMisc::ClipboardCopy(*Code);
		OutNote = TEXT("Code d'export copie dans le presse-papiers (profil et amis, non chiffre). Ne le partagez pas.");
	}
	else if (Sub == TEXT("importer"))
	{
		if (Rest.IsEmpty())
		{
			OutNote = TEXT("Usage : /profil importer CODE (remplace votre identifiant et vos amis).");
		}
		else
		{
			ImportCode(Rest.TrimStartAndEnd(), OutNote);
		}
	}
	else if (Sub == TEXT("stats"))
	{
		FString List;
		for (const FString& N : GetCounterNames())
		{
			List += FString::Printf(TEXT("%s%s=%lld"), List.IsEmpty() ? TEXT("") : TEXT(", "), *N, Career.Get(N));
		}
		OutNote = List.IsEmpty() ? FString(TEXT("Aucune progression enregistree pour l'instant.")) : TEXT("Progression : ") + List;
	}
	else if (Sub == TEXT("exporter-chiffre"))
	{
		// The passphrase is typed in the chat box of this PC only; nothing is sent to other players.
		const FString Pass = Parts.Num() > 2 ? Parts[2] : FString();
		const FString Code = ExportEncryptedCode(Pass);
		if (Code.IsEmpty())
		{
			OutNote = FString::Printf(TEXT("Usage : /profil exporter-chiffre MOTDEPASSE (au moins %d caracteres, sans espace)."), RixeSecureExport::MinPassphraseLength);
		}
		else
		{
			FPlatformApplicationMisc::ClipboardCopy(*Code);
			OutNote = TEXT("Code d'export chiffre copie dans le presse-papiers. Sans le mot de passe, il est illisible : ne le perdez pas, il n'existe aucune recuperation.");
		}
	}
	else if (Sub == TEXT("importer-chiffre"))
	{
		if (Parts.Num() < 4)
		{
			OutNote = TEXT("Usage : /profil importer-chiffre MOTDEPASSE CODE (remplace votre identifiant et vos amis).");
		}
		else
		{
			ImportEncryptedCode(FString::Join(TArrayView<const FString>(Parts).RightChop(3), TEXT("")), Parts[2], OutNote);
		}
	}
	else if (Sub == TEXT("effacer"))
	{
		if (Rest.ToLower() == TEXT("confirmer"))
		{
			ResetAllData();
			OutNote = TEXT("Donnees locales du profil effacees. Un nouvel identifiant a ete cree.");
		}
		else
		{
			OutNote = TEXT("Efface votre identifiant et vos amis sur ce PC. Tapez /profil effacer confirmer pour valider.");
		}
	}
	else
	{
		OutNote = TEXT("/profil code | ajouter NOM~CODE | retirer NOM | liste | stats | exporter | importer CODE | exporter-chiffre MOTDEPASSE | importer-chiffre MOTDEPASSE CODE | effacer confirmer");
	}
	return true;
}

FString URixeLocalProfileSubsystem::ExportEncryptedCode(const FString& Passphrase) const
{
	return RixeSecureExport::Encrypt(ExportCode(), Passphrase);
}

bool URixeLocalProfileSubsystem::ImportEncryptedCode(const FString& Code, const FString& Passphrase, FString& OutNote)
{
	FString Plain;
	if (!RixeSecureExport::Decrypt(Code, Passphrase, Plain, OutNote))
	{
		return false;
	}
	return ImportCode(Plain, OutNote);
}

int64 URixeLocalProfileSubsystem::GetCounter(const FString& Name) const
{
	return Career.Get(Name);
}

bool URixeLocalProfileSubsystem::AddToCounter(const FString& Name, int64 Delta)
{
	if (!Career.Add(Name, Delta))
	{
		return false;
	}
	if (!Career.Save(ProfileDir()))
	{
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: could not save Career.txt"));
	}
	return true;
}

TArray<FString> URixeLocalProfileSubsystem::GetCounterNames() const
{
	TArray<FString> Names;
	Career.Counters.GetKeys(Names);
	Names.Sort();
	return Names;
}
