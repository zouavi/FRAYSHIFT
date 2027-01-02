// RIXE zero-data profile (decision of 6 December 2026, DECISIONS_ZERO_DATA_2026-12-06.md).
#include "RixeLocalProfileSubsystem.h"
#include "RixeSaveFile.h"
#include "RixeSoundPrefs.h"
#include "RixeSecureExport.h"
#include "RixeConnectCode.h"
#include "RixeKeyBindings.h"
#include "RixePrivateCodeSubsystem.h"
#include "RixeRejoin.h"

#include "Dom/JsonObject.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Base64.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"
#include "HAL/PlatformOutputDevices.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "TimerManager.h"
#include "GameFramework/GameUserSettings.h"
#include "RixeAudio.h"
#include "RixeCrosshair.h"
#include "RixeSafetySubsystem.h"
#include "RixeGraphicsPresets.h"
#include "RixeLoadingScreenSubsystem.h"
#include "RixeMenuButtons.h"
#include "RixeRadar.h"
#include "RixeTeamColours.h"
#include "UserSettings/EnhancedInputUserSettings.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
	constexpr int32 MaxNameLength = 20;
	constexpr int32 MaxFriends = 200;
	constexpr int32 MaxServers = 50;
	constexpr int32 MaxSectionBytes = 64 * 1024;
	// Largest legitimate code: twelve sections of 64 KiB in base64 plus friends and counters is under 2 MiB of text.
	constexpr int32 MaxCodeChars = 2 * 1024 * 1024;
	// Largest legitimate backup file: that code, encrypted and encoded again.
	constexpr int64 MaxBackupFileBytes = 4 * 1024 * 1024;

	// A refused read must not leave the 64-byte version prefix in a profile field.
	bool ReadProfileText(FString& Text, const FString& Path)
	{
		bool bTooLarge = false;
		if (RixeSaveFile::ReadText(Path, MaxSectionBytes, Text, bTooLarge)) return true;
		Text.Reset();
		return false;
	}

	bool ReadSection(const FString& Path, TArray<uint8>& Bytes)
	{
		TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path, FILEREAD_Silent));
		if (!Reader) return false;
		const int64 Size = Reader->TotalSize();
		if (Size <= 0 || Size > MaxSectionBytes) return false;
		Bytes.SetNumUninitialized(static_cast<int32>(Size));
		Reader->Serialize(Bytes.GetData(), Size);
		return !Reader->IsError();
	}

	// Class path of the Blueprint save of the settings (sensitivity, FOV, volume).
	const TCHAR* const SettingsSaveClass = TEXT("/Game/Rixe/Blueprints/BP_RixeSaveSettings.BP_RixeSaveSettings_C");

	// File sections of an export code, "@<key>:<bytes>=<base64>". Settings ones travel in encrypted codes only.
	const TCHAR* const SectionKeys[] = { TEXT("pseudo"), TEXT("serveurs"), TEXT("blocages"), TEXT("graphismes"), TEXT("viseur"), TEXT("reglages"), TEXT("sons"), TEXT("couleurs"), TEXT("radar"), TEXT("menu"), TEXT("parties") };
	// The keys the player has changed: a text made from the live settings (RixeKeyBindings::WriteChanges), not a file.
	const TCHAR* const KeysSection = TEXT("touches");
	bool IsSettingsSection(const FString& Key) { return Key == KeysSection || Key == TEXT("graphismes") || Key == TEXT("viseur") || Key == TEXT("reglages") || Key == TEXT("sons") || Key == TEXT("couleurs") || Key == TEXT("radar") || Key == TEXT("menu"); }

	// The match history tells when the player plays: like the settings, it never goes in a code that anybody can read.
	bool IsEncryptedOnly(const FString& Key) { return IsSettingsSection(Key) || Key == TEXT("parties"); }

	// A save game must be a well-formed save of the class the game loads for that file (the engine creates an object of the class
	// the header names). graphics.json is one JSON object. Text files are cleaned by their own loaders.
	// The settings Blueprint class is also accepted when it is the one of the local file, in case the asset is ever renamed.
	bool IsUsableSection(const FString& Key, const TArray<uint8>& Bytes, const FString& LocalFile = FString())
	{
		if (Key == TEXT("viseur") || Key == TEXT("reglages") || Key == TEXT("sons") || Key == TEXT("couleurs") || Key == TEXT("radar") || Key == TEXT("menu"))
		{
			FString Class;
			if (!RixeSaveFile::ReadSaveClassName(Bytes, Class))
			{
				return false;
			}
			if (Key == TEXT("viseur")) { return Class == URixeCrosshairSave::StaticClass()->GetPathName(); }
			if (Key == TEXT("sons")) { return Class == URixeSoundPrefs::StaticClass()->GetPathName(); }
			if (Key == TEXT("radar")) { return Class == URixeRadarPrefs::StaticClass()->GetPathName(); }
			if (Key == TEXT("menu")) { return Class == URixeMenuChoices::StaticClass()->GetPathName(); }
			if (Key == TEXT("couleurs")) { return Class == URixeColourPrefs::StaticClass()->GetPathName(); }
			TArray<uint8> Local;
			FString LocalClass;
			return Class == SettingsSaveClass
				|| (!LocalFile.IsEmpty() && ReadSection(LocalFile, Local)
					&& RixeSaveFile::ReadSaveClassName(Local, LocalClass) && LocalClass == Class);
		}
		if (Key == TEXT("graphismes"))
		{
			FString Text;
			FFileHelper::BufferToString(Text, Bytes.GetData(), Bytes.Num());
			TSharedPtr<FJsonObject> Object;
			return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Object) && Object.IsValid();
		}
		if (Key == TEXT("parties"))
		{
			FString Text;
			FFileHelper::BufferToString(Text, Bytes.GetData(), Bytes.Num());
			FRixeMatchHistory Unused;
			int32 Version = 0;
			return FRixeMatchHistory::Parse(Text, Unused, Version);
		}
		return true;
	}

	const TCHAR* const FormatFile = TEXT("Version.txt");
	const TCHAR* const FormatHeader = TEXT("RIXE-SAVE ");
	static FString ReadOnlyNote() { return NSLOCTEXT("RixeLocalProfileSubsystem", "LabelReadOnlyProfileAFileIsLockedOrFr306", "Profil en lecture seule : ces données viennent d'une version plus récente du jeu, ou un fichier est verrouillé. Rien n'a été changé.").ToString(); }

	// Favourite servers file: "<address><TAB><name>" per line. Same contract as ReadFriendsFile.
	bool ReadServersFile(const FString& Path, TArray<TPair<FString, FString>>& Out, bool& bOutBad, TFunctionRef<FString(const FString&)> Clean)
	{
		Out.Reset();
		bOutBad = false;
		FString Text;
		if (!ReadProfileText(Text, Path))
		{
			return false;
		}
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines)
		{
			FString Address, Name;
			uint32 Ip = 0;
			uint16 Port = 0;
			if (!Line.Split(TEXT("\t"), &Address, &Name) || !RixeConnect::ParseEndpoint(Address, 7777, Ip, Port) || Clean(Name).IsEmpty())
			{
				bOutBad = true;
			}
			else if (Out.Num() < MaxServers)
			{
				Out.Emplace(Clean(Name), Address.TrimStartAndEnd());
			}
		}
		return true;
	}
}

FString URixeLocalProfileSubsystem::ProfileDir() const
{
	return FPaths::Combine(SavedRoot(), TEXT("RixeLocal"));
}

void URixeLocalProfileSubsystem::WriteFormatMarker() const
{
	RixeSaveFile::WriteText(FPaths::Combine(ProfileDir(), FormatFile), FString::Printf(TEXT("%s%d\n"), FormatHeader, ProfileFormat));
}

bool URixeLocalProfileSubsystem::CanChange(FString& OutNote) const
{
	if (bReadOnly)
	{
		OutNote = ReadOnlyNote();
	}
	return !bReadOnly;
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
	FinishPendingLogCleanup();
	Load();
}

void URixeLocalProfileSubsystem::Deinitialize()
{
	CloseFriendsPanel();
	DropSecureJob();
	FinishCareerWrite();
	Super::Deinitialize();
}

void URixeLocalProfileSubsystem::BeginDestroy()
{
	DropSecureJob();
	FinishCareerWrite();
	Super::BeginDestroy();
}

void URixeLocalProfileSubsystem::CreateNewId()
{
	LocalId = FGuid::NewGuid().ToString(EGuidFormats::Digits).ToLower();
	Save();
}

bool URixeLocalProfileSubsystem::ReadProfileId(const FString& Path, FString& OutId)
{
	FString Text;
	if (!ReadProfileText(Text, Path))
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
	if (!ReadProfileText(Text, Path))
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
	FinishCareerWrite();
	LocalId.Empty();
	Friends.Reset();
	bReadOnly = false;
	const FString Dir = ProfileDir();

	// Format of the folder: a newer game may have written files this one does not understand.
	const FString MarkerPath = FPaths::Combine(Dir, FormatFile);
	int32 Format = 0;
	if (IFileManager::Get().FileExists(*MarkerPath))
	{
		FString Marker;
		if (!ReadProfileText(Marker, MarkerPath))
		{
			bReadOnly = true;
		}
		else if (Marker.StartsWith(FormatHeader, ESearchCase::CaseSensitive) && Marker.Mid(FCString::Strlen(FormatHeader)).TrimStartAndEnd().IsNumeric())
		{
			Format = FCString::Atoi(*Marker.Mid(FCString::Strlen(FormatHeader)));
			bReadOnly = Format > ProfileFormat;
		}
		else if (RixeLocalFiles::SetAsideDamaged(MarkerPath, true).IsEmpty())
		{
			bReadOnly = true;
		}
	}

	BackupFolder.Empty();
	if (ReadProfileText(BackupFolder, FPaths::Combine(Dir, TEXT("BackupFolder.txt"))))
	{
		BackupFolder.TrimStartAndEndInline();
	}
	const FString ProfilePath = FPaths::Combine(Dir, TEXT("Profile.txt"));
	const FString FriendsPath = FPaths::Combine(Dir, TEXT("Friends.txt"));
	bool bRewrite = false;

	// A damaged file is never overwritten silently: it is kept as <name>.corrupt-<time>.txt and the last valid copy
	// (<name>.bak, written by Save) is tried.
	const bool bProfileExists = IFileManager::Get().FileExists(*ProfilePath);
	if (IFileManager::Get().FileSize(*ProfilePath) > MaxSectionBytes) bReadOnly = true;
	if (!ReadProfileId(ProfilePath, LocalId))
	{
		if (bProfileExists && !bReadOnly)
		{
			const FString Kept = RixeLocalFiles::SetAsideDamaged(ProfilePath, true);
			UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: Profile.txt is damaged, kept as %s"), *Kept);
			bReadOnly = Kept.IsEmpty();
		}
		if (ReadProfileId(FPaths::Combine(Dir, TEXT("Profile.bak")), LocalId))
		{
			UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: identity restored from Profile.bak"));
			bRewrite = true;
		}
	}

	const bool bFriendsExist = IFileManager::Get().FileExists(*FriendsPath);
	bool bFriendsBad = false;
	const bool bFriendsRead = ReadFriendsFile(FriendsPath, Friends, bFriendsBad);
	if (bFriendsExist && !bFriendsRead)
	{
		bReadOnly = true;	// locked: never replace it with an empty list
	}
	if (bFriendsExist && bFriendsBad && !bReadOnly)
	{
		const FString Kept = RixeLocalFiles::SetAsideDamaged(FriendsPath, false);
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: Friends.txt has damaged lines, copy kept as %s"), *Kept);
		bReadOnly = Kept.IsEmpty();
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

	const FRixeCareerSave::ELoadResult CareerResult = Career.Load(Dir, !bReadOnly);
	if (CareerResult != FRixeCareerSave::ELoadResult::Loaded && CareerResult != FRixeCareerSave::ELoadResult::NewCareer)
	{
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: career save state %d (1 = recovered from backup, 2 = damaged and started empty, 3 = newer version, read-only)"), (int32)CareerResult - 1);
	}
	Matches.Load(Dir, !bReadOnly);
	++MatchesRevision;

	LoadExtras();

	if (LocalId.IsEmpty())
	{
		CreateNewId();
	}
	else if (bRewrite)
	{
		Save();
	}
	// Migration 0 -> 1: the files are unchanged, only the marker is added.
	if (!bReadOnly && Format < ProfileFormat)
	{
		WriteFormatMarker();
	}
}

void URixeLocalProfileSubsystem::RefreshFromDisk()
{
	if (bReadOnly)
	{
		return;
	}
	const FString Dir = ProfileDir();
	FString Id;
	if (ReadProfileId(FPaths::Combine(Dir, TEXT("Profile.txt")), Id))
	{
		LocalId = Id;
	}
	TArray<FFriend> OnDisk;
	bool bBad = false;
	if (ReadFriendsFile(FPaths::Combine(Dir, TEXT("Friends.txt")), OnDisk, bBad) && !bBad)
	{
		Friends = MoveTemp(OnDisk);
	}
	LoadExtras();
}

bool URixeLocalProfileSubsystem::Save() const
{
	if (bReadOnly)
	{
		return false;
	}
	const FString Dir = ProfileDir();
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString ProfilePath = FPaths::Combine(Dir, TEXT("Profile.txt"));
	const FString FriendsPath = FPaths::Combine(Dir, TEXT("Friends.txt"));

	// The previous file becomes the backup, but only while it is itself valid.
	FString OldId;
	if (ReadProfileId(ProfilePath, OldId))
	{
		if (!RixeSaveFile::Copy(FPaths::Combine(Dir, TEXT("Profile.bak")), ProfilePath))
		{
			return false;
		}
	}
	TArray<FFriend> OldFriends;
	bool bOldBad = false;
	if (ReadFriendsFile(FriendsPath, OldFriends, bOldBad) && !bOldBad)
	{
		if (!RixeSaveFile::Copy(FPaths::Combine(Dir, TEXT("Friends.bak")), FriendsPath))
		{
			return false;
		}
	}

	bool bSaved = true;
	if (!RixeSaveFile::WriteText(ProfilePath, LocalId))
	{
		bSaved = false;
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: could not save Profile.txt"));
	}

	FString FriendsText;
	for (const FFriend& F : Friends)
	{
		FriendsText += F.Id + TEXT("\t") + F.Name + TEXT("\n");
	}
	if (!RixeSaveFile::WriteText(FriendsPath, FriendsText))
	{
		bSaved = false;
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: could not save Friends.txt"));
	}
	return bSaved;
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
	FString Name = Pseudonym.IsEmpty() ? CleanName(DisplayName) : Pseudonym;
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
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelInvalidFriendCode307", "Code ami invalide.").ToString();
		return false;
	}
	return AddFriend(NamePart, IdPart, OutNote);
}

bool URixeLocalProfileSubsystem::AddFriend(const FString& DisplayName, const FString& FriendId, FString& OutNote)
{
	RefreshFromDisk();
	if (!CanChange(OutNote))
	{
		return false;
	}
	FString Id;
	if (!NormalizeId(FriendId, Id))
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelInvalidFriendCode307", "Code ami invalide.").ToString();
		return false;
	}
	if (Id == LocalId)
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelThisIsYourOwnCode308", "C'est votre propre code.").ToString();
		return false;
	}
	FString Name = CleanName(DisplayName);
	if (Name.IsEmpty())
	{
		Name = TEXT("Joueur");
	}

	const TArray<FFriend> Before = Friends;
	const auto Undo = [this, &Before, &OutNote]()
	{
		Friends = Before;
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotSaveFriend309", "Ami non enregistré (écriture impossible).").ToString();
		return false;
	};
	for (FFriend& F : Friends)
	{
		if (F.Id == Id)
		{
			F.Name = Name;
			if (!Save())
			{
				return Undo();
			}
			OutNote = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelFriendUpdated0310", "Ami mis à jour : {0}.").ToString(), {Name});
			return true;
		}
	}
	if (Friends.Num() >= MaxFriends)
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelFriendListFull311", "Liste d'amis pleine.").ToString();
		return false;
	}
	Friends.Add({Name, Id});
	if (!Save())
	{
		return Undo();
	}
	OutNote = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelFriendAdded0312", "Ami ajouté : {0}.").ToString(), {Name});
	return true;
}

bool URixeLocalProfileSubsystem::RemoveFriend(const FString& NameOrId)
{
	FString Note;
	return TryRemoveFriend(NameOrId, Note);
}

bool URixeLocalProfileSubsystem::TryRemoveFriend(const FString& NameOrId, FString& OutNote)
{
	OutNote.Reset();
	RefreshFromDisk();
	if (!CanChange(OutNote))
	{
		return false;
	}
	FString Id;
	const bool bIsId = NormalizeId(NameOrId, Id);
	const FString Name = CleanName(NameOrId);
	for (int32 i = 0; i < Friends.Num(); ++i)
	{
		if ((bIsId && Friends[i].Id == Id) || Friends[i].Name.Equals(Name, ESearchCase::IgnoreCase))
		{
			const FFriend Removed = Friends[i];
			Friends.RemoveAt(i);
			if (!Save())
			{
				Friends.Insert(Removed, i);
				OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotRemoveFriend313", "Ami non retiré (écriture impossible).").ToString();
				return false;
			}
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

TArray<TPair<FString, FString>> URixeLocalProfileSubsystem::GetFriendEntries() const
{
	TArray<TPair<FString, FString>> Entries;
	for (const FFriend& F : Friends)
	{
		Entries.Emplace(F.Name, F.Id);
	}
	return Entries;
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

void URixeLocalProfileSubsystem::LoadExtras()
{
	Pseudonym.Empty();
	Servers.Reset();
	const FString Dir = ProfileDir();

	// Both files: a damaged one is kept aside, then the previous valid version (<name>.bak) is tried.
	auto KeepDamaged = [this](const FString& Path, bool bMove)
	{
		if (!bReadOnly && RixeLocalFiles::SetAsideDamaged(Path, bMove).IsEmpty())
		{
			bReadOnly = true;
		}
	};

	const FString NamePath = FPaths::Combine(Dir, TEXT("Pseudonym.txt"));
	FString Name;
	const bool bNameExists = IFileManager::Get().FileExists(*NamePath);
	if (IFileManager::Get().FileSize(*NamePath) > MaxSectionBytes) bReadOnly = true;
	if (ReadProfileText(Name, NamePath))
	{
		Pseudonym = CleanName(Name);
	}
	if (Pseudonym.IsEmpty())
	{
		if (bNameExists)
		{
			KeepDamaged(NamePath, true);
		}
		if (ReadProfileText(Name, FPaths::Combine(Dir, TEXT("Pseudonym.bak"))) && !CleanName(Name).IsEmpty())
		{
			Pseudonym = CleanName(Name);
			if (!bReadOnly)
			{
				RixeSaveFile::WriteText(NamePath, Pseudonym);
			}
		}
	}

	auto Clean = [](const FString& Raw) { return CleanName(Raw); };
	const FString ServersPath = FPaths::Combine(Dir, TEXT("Servers.txt"));
	const bool bServersExist = IFileManager::Get().FileExists(*ServersPath);
	bool bBad = false;
	const bool bRead = ReadServersFile(ServersPath, Servers, bBad, Clean);
	if (bServersExist && !bRead)
	{
		bReadOnly = true;
	}
	else if (bBad)
	{
		KeepDamaged(ServersPath, false);
	}
	if (!bServersExist || (bBad && Servers.Num() == 0))
	{
		TArray<TPair<FString, FString>> FromBackup;
		bool bBackupBad = false;
		if (ReadServersFile(FPaths::Combine(Dir, TEXT("Servers.bak")), FromBackup, bBackupBad, Clean) && !bBackupBad && FromBackup.Num() > 0)
		{
			Servers = MoveTemp(FromBackup);
			SaveServers();
		}
	}
}

bool URixeLocalProfileSubsystem::SetPseudonym(const FString& Name, FString& OutNote)
{
	if (!CanChange(OutNote))
	{
		return false;
	}
	const FString Clean = CleanName(Name);
	if (Clean.IsEmpty())
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelEmptyOrInvalidDisplayName314", "Pseudonyme vide ou inutilisable.").ToString();
		return false;
	}
	const FString Path = FPaths::Combine(ProfileDir(), TEXT("Pseudonym.txt"));
	FString Old;
	const bool bHasValidOld = ReadProfileText(Old, Path) && !CleanName(Old).IsEmpty();
	if ((bHasValidOld && !RixeSaveFile::Copy(FPaths::Combine(ProfileDir(), TEXT("Pseudonym.bak")), Path))
		|| !RixeSaveFile::WriteText(Path, Clean))
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotSaveDisplayName315", "Pseudonyme non enregistré (écriture impossible).").ToString();
		return false;
	}
	Pseudonym = Clean;
	OutNote = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelDisplayNameSaved0316", "Pseudonyme enregistré : {0}").ToString(), {Clean});
	return true;
}

bool URixeLocalProfileSubsystem::SaveServers() const
{
	if (bReadOnly)
	{
		return false;
	}
	const FString Path = FPaths::Combine(ProfileDir(), TEXT("Servers.txt"));
	TArray<TPair<FString, FString>> Old;
	bool bBad = false;
	if (ReadServersFile(Path, Old, bBad, [](const FString& Raw) { return CleanName(Raw); }) && !bBad)
	{
		if (!RixeSaveFile::Copy(FPaths::Combine(ProfileDir(), TEXT("Servers.bak")), Path))
		{
			return false;
		}
	}
	FString Text;
	for (const TPair<FString, FString>& S : Servers)
	{
		Text += S.Value + TEXT("\t") + S.Key + TEXT("\n");
	}
	if (!RixeSaveFile::WriteText(Path, Text))
	{
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: could not save Servers.txt"));
		return false;
	}
	return true;
}

bool URixeLocalProfileSubsystem::AddServer(const FString& Name, const FString& Address, FString& OutNote)
{
	RefreshFromDisk();
	if (!CanChange(OutNote))
	{
		return false;
	}
	const FString Clean = CleanName(Name);
	uint32 Ip = 0;
	uint16 Port = 0;
	if (Clean.IsEmpty())
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelEnterAServerName317", "Donnez un nom à ce serveur.").ToString();
		return false;
	}
	if (!RixeConnect::ParseEndpoint(Address, 7777, Ip, Port))
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelInvalidAddressExample20301135Or2318", "Adresse invalide : attendu par exemple 203.0.113.5 ou 203.0.113.5:7777.").ToString();
		return false;
	}
	const FString Endpoint = FString::Printf(TEXT("%u.%u.%u.%u:%u"), Ip >> 24, (Ip >> 16) & 255, (Ip >> 8) & 255, Ip & 255, (uint32)Port);
	const TArray<TPair<FString, FString>> Before = Servers;
	if (TPair<FString, FString>* Known = Servers.FindByPredicate([&Clean](const TPair<FString, FString>& S) { return S.Key.Equals(Clean, ESearchCase::IgnoreCase); }))
	{
		Known->Value = Endpoint;
	}
	else if (Servers.Num() >= MaxServers)
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelServerListFull319", "Liste de serveurs pleine.").ToString();
		return false;
	}
	else
	{
		Servers.Emplace(Clean, Endpoint);
	}
	if (!SaveServers())
	{
		Servers = Before;
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotSaveServer320", "Serveur non enregistré (écriture impossible).").ToString();
		return false;
	}
	OutNote = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelServerSaved0321", "Serveur enregistré : {0}").ToString(), {Clean});
	return true;
}

bool URixeLocalProfileSubsystem::RemoveServer(const FString& Name)
{
	FString Note;
	return TryRemoveServer(Name, Note);
}

bool URixeLocalProfileSubsystem::TryRemoveServer(const FString& Name, FString& OutNote)
{
	OutNote.Reset();
	RefreshFromDisk();
	if (!CanChange(OutNote))
	{
		return false;
	}
	const TArray<TPair<FString, FString>> Before = Servers;
	const int32 Removed = Servers.RemoveAll([&Name](const TPair<FString, FString>& S) { return S.Key.Equals(Name.TrimStartAndEnd(), ESearchCase::IgnoreCase); });
	if (Removed > 0 && !SaveServers())
	{
		Servers = Before;
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotRemoveServer322", "Serveur non retiré (écriture impossible).").ToString();
		return false;
	}
	return Removed > 0;
}

bool URixeLocalProfileSubsystem::JoinServer(const FString& Name, FString& OutNote)
{
	const TPair<FString, FString>* Server = Servers.FindByPredicate([&Name](const TPair<FString, FString>& S) { return S.Key.Equals(Name.TrimStartAndEnd(), ESearchCase::IgnoreCase); });
	if (!Server)
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelUnknownServer323", "Serveur inconnu.").ToString();
		return false;
	}
	APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	if (!PC)
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelUnableToJoinRightNow324", "Impossible de rejoindre pour le moment.").ToString();
		return false;
	}
	if (URixeRejoinSubsystem* Rejoin = GetGameInstance()->GetSubsystem<URixeRejoinSubsystem>())
	{
		Rejoin->StopRetrying();
	}
	OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelConnectingToServer325", "Connexion au serveur...").ToString();
	PC->ClientTravel(Server->Value + TEXT("?Name=") + MakeMatchAlias(), TRAVEL_Absolute);
	return true;
}

FString URixeLocalProfileSubsystem::ExportFilePath(const FString& Key) const
{
	// RixeLocal files live in ProfileDir; the others under SavedRoot, which the tests replace.
	if (Key == TEXT("pseudo")) { return FPaths::Combine(ProfileDir(), TEXT("Pseudonym.txt")); }
	if (Key == TEXT("serveurs")) { return FPaths::Combine(ProfileDir(), TEXT("Servers.txt")); }
	if (Key == TEXT("graphismes")) { return FPaths::Combine(ProfileDir(), TEXT("graphics.json")); }
	if (Key == TEXT("blocages")) { return FPaths::Combine(SavedRoot(), TEXT("RixeSafety"), TEXT("Blocked.txt")); }
	if (Key == TEXT("viseur")) { return FPaths::Combine(SavedRoot(), TEXT("SaveGames"), TEXT("RixeCrosshair.sav")); }
	if (Key == TEXT("sons")) { return FPaths::Combine(SavedRoot(), TEXT("SaveGames"), TEXT("RixeSounds.sav")); }
	if (Key == TEXT("radar")) { return FPaths::Combine(SavedRoot(), TEXT("SaveGames"), TEXT("RixeRadar.sav")); }
	if (Key == TEXT("menu")) { return FPaths::Combine(SavedRoot(), TEXT("SaveGames"), TEXT("RixeChoixMenu.sav")); }
	if (Key == TEXT("couleurs")) { return FPaths::Combine(SavedRoot(), TEXT("SaveGames"), TEXT("RixeColours.sav")); }
	if (Key == TEXT("parties")) { return FRixeMatchHistory::FilePath(ProfileDir()); }
	if (Key == TEXT("reglages")) { return FPaths::Combine(SavedRoot(), TEXT("SaveGames"), TEXT("RixeReglages.sav")); }
	return FString();
}

FString URixeLocalProfileSubsystem::ExportCode() const
{
	return BuildExport(false);
}

FString URixeLocalProfileSubsystem::BuildExport(bool bWithSettings) const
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
	for (const TCHAR* Key : SectionKeys)
	{
		TArray<uint8> Bytes;
		const FString Path = ExportFilePath(Key);
		if ((bWithSettings || !IsEncryptedOnly(Key)) && ReadSection(Path, Bytes))
		{
			Out += FString::Printf(TEXT(";@%s:%d=%s"), Key, Bytes.Num(), *FBase64::Encode(Bytes));
		}
	}
	if (UEnhancedInputUserSettings* Keys = bWithSettings ? KeySettings() : nullptr)
	{
		const FTCHARToUTF8 Text(*RixeKeyBindings::WriteChanges(*Keys));
		if (Text.Length() <= MaxSectionBytes)
		{
			Out += FString::Printf(TEXT(";@%s:%d=%s"), KeysSection, Text.Length(), *FBase64::Encode(reinterpret_cast<const uint8*>(Text.Get()), Text.Length()));
		}
	}
	return Out;
}

void URixeLocalProfileSubsystem::SetKeySettingsForTests(UEnhancedInputUserSettings* Settings)
{
	TestKeySettings = Settings;
}

UEnhancedInputUserSettings* URixeLocalProfileSubsystem::KeySettings() const
{
	if (!SavedRootOverride.IsEmpty())
	{
		return TestKeySettings.Get();
	}
	const UGameInstance* GI = GetGameInstance();
	return RixeKeyBindings::SettingsOf(GI ? GI->GetFirstGamePlayer() : nullptr);
}

bool URixeLocalProfileSubsystem::RestoreKeys(const TArray<uint8>& Section, int32& OutIgnored)
{
	UEnhancedInputUserSettings* Keys = KeySettings();
	const bool bSave = SavedRootOverride.IsEmpty();
	const TCHAR* Slot = TEXT("EnhancedInputUserSettings");	// the one the engine loads at the start
	const FString Path = FPaths::Combine(SavedRoot(), TEXT("SaveGames"), Slot) + TEXT(".sav");
	// As for the other sections: nothing is replaced without a copy of what was there.
	if (bSave && IFileManager::Get().FileExists(*Path)
		&& (IFileManager::Get().FileSize(*Path) > RixeSaveFile::MaxSlotBytes || !RixeSaveFile::Copy(Path + TEXT(".bak"), Path)))
	{
		return false;
	}
	const FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(Section.GetData()), Section.Num());
	const int32 Ignored = Keys ? RixeKeyBindings::ReadChanges(*Keys, FString::ConstructFromPtrSize(Text.Get(), Text.Length())) : INDEX_NONE;
	if (Ignored == INDEX_NONE)
	{
		return false;
	}
	OutIgnored += Ignored;
	// Not SaveSettings(): it does not say whether the file was written.
	return !bSave || UGameplayStatics::SaveGameToSlot(Keys, Slot, 0);
}

bool URixeLocalProfileSubsystem::ImportCode(const FString& Code, FString& OutNote)
{
	return ApplyImport(Code, false, OutNote);
}

bool URixeLocalProfileSubsystem::ApplyImport(const FString& Code, bool bAllowSettings, FString& OutNote)
{
	if (Code.Len() > MaxCodeChars)
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelImportCodeTooLongNoChangesMade326", "Code d'import trop long. Rien n'a été changé.").ToString();
		return false;
	}
	FString Trimmed = Code;
	Trimmed.TrimStartAndEndInline();
	TArray<FString> Parts;
	Trimmed.ParseIntoArray(Parts, TEXT(";"), true);
	FString NewId;
	if (Parts.Num() < 2 || Parts[0] != TEXT("RIXE1") || !NormalizeId(Parts[1], NewId))
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelInvalidImportCodeNoChangesMade327", "Code d'import invalide. Rien n'a été changé.").ToString();
		return false;
	}

	TArray<FFriend> NewFriends;
	bool bHasCareer = false;
	TMap<FString, int64> NewCounters;
	if (!CanChange(OutNote))
	{
		return false;
	}
	FinishCareerWrite(); // Matches.bReadOnly must reflect the completed write before validating sections.
	TMap<FString, TArray<uint8>> Files;
	int32 Skipped = 0;
	for (int32 i = 2; i < Parts.Num(); ++i)
	{
		// A file section: the path comes from the key alone, never from the code.
		if (Parts[i].StartsWith(TEXT("@")) && !Parts[i].Contains(TEXT("~")))
		{
			FString Key, Rest, Size, Data;
			TArray<uint8> Bytes;
			if (!Parts[i].Mid(1).Split(TEXT(":"), &Key, &Rest) || !Rest.Split(TEXT("="), &Size, &Data) || (Key != KeysSection && ExportFilePath(Key).IsEmpty()))
			{
				++Skipped;
			}
			else if ((IsEncryptedOnly(Key) && !bAllowSettings) || (Key == TEXT("parties") && Matches.bReadOnly))
			{
				++Skipped;
			}
			else if (FBase64::Decode(Data, Bytes) && Bytes.Num() > 0 && Bytes.Num() <= MaxSectionBytes
				&& Bytes.Num() == FCString::Atoi(*Size) && IsUsableSection(Key, Bytes, ExportFilePath(Key)))
			{
				Files.Add(Key, MoveTemp(Bytes));
			}
			else
			{
				++Skipped;
			}
			continue;
		}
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

	// An import replaces the profile: what it replaces is kept (<name>.before-import-<time>), never lost silently.
	RefreshFromDisk();
	if (!CanChange(OutNote))
	{
		return false;
	}
	const bool bSameFriends = Friends.Num() == NewFriends.Num() && !Friends.ContainsByPredicate([&NewFriends](const FFriend& Old)
	{
		return !NewFriends.ContainsByPredicate([&Old](const FFriend& F) { return F.Id == Old.Id && F.Name.Equals(Old.Name, ESearchCase::CaseSensitive); });
	});
	if (Career.ChangedOnDisk(ProfileDir()))
	{
		Career.Load(ProfileDir(), !bReadOnly);
	}
	TArray<const TCHAR*> Replaced;
	if (NewId != LocalId)
	{
		Replaced.Add(TEXT("Profile.txt"));
	}
	if (!bSameFriends)
	{
		Replaced.Add(TEXT("Friends.txt"));
	}
	if (bHasCareer && !Career.bReadOnly && !Career.Counters.OrderIndependentCompareEqual(NewCounters))
	{
		Replaced.Add(TEXT("Career.txt"));
	}
	for (const TCHAR* Name : Replaced)
	{
		const FString Path = FPaths::Combine(ProfileDir(), Name);
		if (IFileManager::Get().FileExists(*Path) && RixeSaveFile::KeepCopy(Path, TEXT("before-import")).IsEmpty())
		{
			OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCannotBackUpTheCurrentProfileNoC328", "Impossible de conserver le profil actuel avant l'import. Rien n'a été changé.").ToString();
			return false;
		}
	}

	const FString OldId = LocalId;
	const TArray<FFriend> OldFriends = Friends;
	LocalId = NewId;
	Friends = MoveTemp(NewFriends);
	if (!Save())
	{
		// One of the two files may have been written: put the current profile back.
		LocalId = OldId;
		Friends = OldFriends;
		Save();
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelImportFailedWriteDeniedCurrentPr329", "Import impossible : écriture refusée. Le profil actuel est conservé.").ToString();
		return false;
	}
	int32 Restored = 0;
	bool bSettingsRestored = false;
	for (const TPair<FString, TArray<uint8>>& File : Files)
	{
		if (File.Key == KeysSection)
		{
			// Live at once: no restart is needed for them.
			if (RestoreKeys(File.Value, Skipped))
			{
				++Restored;
			}
			else
			{
				++Skipped;
			}
			continue;
		}
		const FString Path = ExportFilePath(File.Key);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
		// The file being replaced is kept next to it, never overwritten silently.
		const bool bKept = !IFileManager::Get().FileExists(*Path)
			|| (IFileManager::Get().FileSize(*Path) <= RixeSaveFile::MaxSlotBytes && RixeSaveFile::Copy(Path + TEXT(".bak"), Path));
		if (bKept && RixeSaveFile::Write(Path, File.Value))
		{
			++Restored;
			bSettingsRestored |= IsSettingsSection(File.Key);
		}
		else
		{
			++Skipped;
		}
	}
	LoadExtras();
	Matches.Load(ProfileDir(), !bReadOnly);
	++MatchesRevision;
	ReloadImportedState();
	FString CareerNote;
	if (bHasCareer)
	{
		if (Career.bReadOnly)
		{
			CareerNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelProgressNotImportedLocalSaveIsFr330", " Progression non importée : la sauvegarde locale vient d'un jeu plus récent.").ToString();
		}
		else
		{
			const TMap<FString, int64> OldCounters = Career.Counters;
			Career.Counters = MoveTemp(NewCounters);
			if (Career.Save(ProfileDir()))
			{
				CareerNote = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelProgress0Counters331", " Progression : {0} compteur(s).").ToString(), {FString::FromInt(Career.Counters.Num())});
			}
			else
			{
				Career.Counters = OldCounters;
				CareerNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotSaveProgress332", " Progression non enregistrée (écriture impossible).").ToString();
			}
		}
	}
	OutNote = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelProfileImported0Friends333", "Profil importé : {0} ami(s).").ToString(), {FString::FromInt(Friends.Num())}) + CareerNote;
	if (Restored > 0)
	{
		OutNote += FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelFilesRestored0334", " Fichiers restaurés : {0}.").ToString(), {FString::FromInt(Restored)});
	}
	if (Skipped > 0)
	{
		OutNote += FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelMatchesSkipped0335", " Parties ignorées : {0}.").ToString(), {FString::FromInt(Skipped)});
	}
	if (bSettingsRestored)
	{
		OutNote += NSLOCTEXT("RixeLocalProfileSubsystem", "LabelRestartNowToApplySettings336", " Redémarrez le jeu tout de suite pour appliquer les réglages.").ToString();
	}
	return true;
}

void URixeLocalProfileSubsystem::ReloadImportedState()
{
	if (!SavedRootOverride.IsEmpty())
	{
		return;	// tests: the running game is left alone
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		if (URixeSafetySubsystem* Safety = GI->GetSubsystem<URixeSafetySubsystem>())
		{
			Safety->ReloadFromDisk();
		}
		if (URixeGraphicsSubsystem* Graphics = GI->GetSubsystem<URixeGraphicsSubsystem>())
		{
			Graphics->ReloadFromDisk();
		}
		if (URixeAudioSubsystem* Audio = GI->GetSubsystem<URixeAudioSubsystem>())
		{
			Audio->ReloadPrefs();
		}
		if (URixeTeamColoursSubsystem* Colours = GI->GetSubsystem<URixeTeamColoursSubsystem>())
		{
			Colours->ReloadPrefs();
		}
		if (URixeMenuButtonsSubsystem* Menu = GI->GetSubsystem<URixeMenuButtonsSubsystem>())
		{
			Menu->KeepChoices(TEXT("RixeChoixMenu"));
		}
		for (ULocalPlayer* LP : GI->GetLocalPlayers())
		{
			if (URixeRadarSubsystem* Radar = LP ? LP->GetSubsystem<URixeRadarSubsystem>() : nullptr)
			{
				Radar->ReloadPrefs();
			}
			if (URixeCrosshairSubsystem* Crosshair = LP ? LP->GetSubsystem<URixeCrosshairSubsystem>() : nullptr)
			{
				Crosshair->ReloadSettings();
			}
		}
	}
}

void URixeLocalProfileSubsystem::ResetAllData()
{
	ResetProfile();
}

bool URixeLocalProfileSubsystem::ResetProfile()
{
	DropSecureJob();
	FinishCareerWrite();
	const bool bDeleted = IFileManager::Get().DeleteDirectory(*ProfileDir(), false, true);
	bReadOnly = false;	// the player asked for everything to go
	Career = FRixeCareerSave();
	Matches = FRixeMatchHistory();
	++MatchesRevision;
	BackupFolder.Empty();	// the setting is forgotten; backups already written in that folder are not touched
	Friends.Reset();
	Pseudonym.Empty();
	Servers.Reset();
	CreateNewId();
	WriteFormatMarker();
	return bDeleted;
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

	if (Sub == TEXT("pseudo"))
	{
		if (Rest.IsEmpty())
		{
			OutNote = Pseudonym.IsEmpty() ? FString(TEXT("Aucun pseudonyme choisi. Usage : /profil pseudo NOM"))
				: FString::Printf(TEXT("Votre pseudonyme : %s"), *Pseudonym);
		}
		else
		{
			SetPseudonym(Rest, OutNote);
		}
	}
	else if (Sub == TEXT("code"))
	{
		// The friend code is shown and copied only on this PC; it is never sent to other players.
		const APlayerController* PC = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
		const FString Code = MakeFriendCode(PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString());
		FPlatformApplicationMisc::ClipboardCopy(*Code);
		OutNote = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelFriendCodeCopied0339", "Code ami copié dans le presse-papiers : {0}").ToString(), {Code});
	}
	else if (Sub == TEXT("menu"))
	{
		// Next tick: the chat box gives the input back to the game right after this call.
		if (UGameInstance* GI = GetGameInstance())
		{
			GI->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &URixeLocalProfileSubsystem::OpenFriendsPanel));
		}
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelFriendsOpenEscToClose340", "Écran Amis ouvert (Échap pour fermer).").ToString();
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
		FString Why;
		if (!Rest.IsEmpty() && TryRemoveFriend(Rest, Why))
		{
			OutNote = TEXT("Ami retiré.");
		}
		else
		{
			OutNote = Why.IsEmpty() ? FString(TEXT("Usage : /profil retirer NOM (ami introuvable ou nom manquant).")) : Why;
		}
	}
	else if (Sub == TEXT("liste"))
	{
		const TArray<FString> Names = GetFriendNames();
		OutNote = Names.Num() == 0 ? NSLOCTEXT("RixeLocalProfileSubsystem", "LabelNoSavedFriends343", "Aucun ami enregistré.").ToString() : FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelFriends01759", "Amis ({0}) : {1}").ToString(), {FString::FromInt(Names.Num()), FString::Join(Names, TEXT(", "))});
	}
	else if (Sub == TEXT("exporter"))
	{
		// Plain text for now (not encrypted, no progression): the player pastes it on another PC.
		const FString Code = ExportCode();
		FPlatformApplicationMisc::ClipboardCopy(*Code);
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelExportCodeCopiedProfileFriendsPr344", "Code d'export copié dans le presse-papiers (profil, amis, progression, blocages et serveurs ; non chiffré, sans les réglages : utilisez exporter-chiffre). Ne le partagez pas.").ToString();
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
		OutNote = List.IsEmpty() ? NSLOCTEXT("RixeLocalProfileSubsystem", "LabelNoSavedProgressYet346", "Aucune progression enregistrée pour l'instant.").ToString() : TEXT("Progression : ") + List;
	}
	else if (Sub == TEXT("exporter-chiffre"))
	{
		// The passphrase is typed in the chat box of this PC only; nothing is sent to other players.
		const FString Pass = Parts.Num() > 2 ? Parts[2] : FString();
		if (Pass.Len() < RixeSecureExport::MinPassphraseLength)
		{
			OutNote = FString::Printf(TEXT("Usage : /profil exporter-chiffre MOTDEPASSE (au moins %d caractères, sans espace)."), RixeSecureExport::MinPassphraseLength);
		}
		else
		{
			StartSecureJob(OutNote, [Plain = BuildExport(true), Pass]()
			{
				FSecureResult Result;
				Result.Text = RixeSecureExport::Encrypt(Plain, Pass);
				Result.bOk = !Result.Text.IsEmpty();
				return Result;
			},
			[](FSecureResult& Result)
			{
				FPlatformApplicationMisc::ClipboardCopy(*Result.Text);
				Result.Note = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelEncryptedExportCodeCopiedKeepYou348", "Code d'export chiffré copié dans le presse-papiers. Sans le mot de passe, il est illisible : ne le perdez pas, il n'existe aucune récupération.").ToString();
			}, ChatNote());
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
			StartSecureJob(OutNote, [Code = FString::Join(TArrayView<const FString>(Parts).RightChop(3), TEXT("")), Pass = Parts[2]]()
			{
				FSecureResult Result;
				Result.bOk = RixeSecureExport::Decrypt(Code, Pass, Result.Text, Result.Note);
				return Result;
			},
			[this](FSecureResult& Result)
			{
				Result.bOk = Result.bOk && ApplyImport(Result.Text, true, Result.Note);
			}, ChatNote());
		}
	}
	else if (Sub == TEXT("dossier"))
	{
		// Raw text after the sub-command, so a path with spaces is kept as typed.
		const FString Trimmed = Msg.TrimStartAndEnd();
		const FString RawRest = Trimmed.Mid(Trimmed.Find(Parts[1], ESearchCase::IgnoreCase, ESearchDir::FromStart, Parts[0].Len()) + Parts[1].Len()).TrimStartAndEnd();
		if (RawRest.IsEmpty())
		{
			OutNote = BackupFolder.IsEmpty()
				? FString(TEXT("Aucun dossier de sauvegarde. Usage : /profil dossier CHEMIN (ou /profil dossier aucun)."))
				: FString::Printf(TEXT("Dossier de sauvegarde : %s"), *BackupFolder);
		}
		else
		{
			SetBackupFolder(RawRest.ToLower() == TEXT("aucun") ? FString() : RawRest, OutNote);
		}
	}
	else if (Sub == TEXT("sauvegarder"))
	{
		BackupInBackground(Parts.Num() > 2 ? Parts[2] : FString(), OutNote, ChatNote());
	}
	else if (Sub == TEXT("restaurer"))
	{
		if (Parts.Num() < 3)
		{
			OutNote = TEXT("Usage : /profil restaurer MOTDEPASSE [FICHIER] (sans fichier : la plus récente du dossier ; remplace identifiant, amis et progression).");
		}
		else
		{
			const FString Trimmed = Msg.TrimStartAndEnd();
			const int32 PassAt = Trimmed.Find(Parts[2], ESearchCase::CaseSensitive, ESearchDir::FromStart, Trimmed.Find(Parts[1], ESearchCase::IgnoreCase, ESearchDir::FromStart, Parts[0].Len()) + Parts[1].Len());
			RestoreInBackground(Parts[2], Trimmed.Mid(PassAt + Parts[2].Len()).TrimStartAndEnd(), OutNote, ChatNote());
		}
	}
	else if (Sub == TEXT("effacer"))
	{
		if (Rest.ToLower() == TEXT("confirmer"))
		{
			OutNote = ResetAllGameData();
		}
		else
		{
			OutNote = TEXT("Efface sur ce PC toutes vos données de jeu : identifiant, amis, progression, joueurs bloqués, réglages, viseur, journaux et rapports de plantage (pas les sauvegardes de votre dossier externe ni les codes copiés ailleurs). Tapez /profil effacer confirmer pour valider.");
		}
	}
	else
	{
		OutNote = TEXT("/profil menu | pseudo NOM | code | ajouter NOM~CODE | retirer NOM | liste | stats | exporter | importer CODE | exporter-chiffre MOTDEPASSE | importer-chiffre MOTDEPASSE CODE | dossier CHEMIN | sauvegarder MOTDEPASSE | restaurer MOTDEPASSE [FICHIER] | effacer confirmer");
	}
	return true;
}

FString URixeLocalProfileSubsystem::ExportEncryptedCode(const FString& Passphrase) const
{
	return RixeSecureExport::Encrypt(BuildExport(true), Passphrase);
}

bool URixeLocalProfileSubsystem::ImportEncryptedCode(const FString& Code, const FString& Passphrase, FString& OutNote)
{
	FString Plain;
	if (!RixeSecureExport::Decrypt(Code, Passphrase, Plain, OutNote))
	{
		return false;
	}
	return ApplyImport(Plain, true, OutNote);
}

int64 URixeLocalProfileSubsystem::GetCounter(const FString& Name) const
{
	FinishCareerWrite();
	return Career.Get(Name);
}

void URixeLocalProfileSubsystem::AddToCountersInBackground(TMap<FString, int64> Deltas)
{
	CareerPipe.Launch(UE_SOURCE_LOCATION, [this, Deltas = MoveTemp(Deltas), Dir = ProfileDir(), bMayWrite = !bReadOnly]
	{
		if (Career.ChangedOnDisk(Dir))
		{
			Career.Load(Dir, bMayWrite);
		}
		bool bAdded = false;
		for (const TPair<FString, int64>& Delta : Deltas)
		{
			bAdded |= Career.Add(Delta.Key, Delta.Value);
		}
		if (bAdded && !Career.Save(Dir))
		{
			UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: could not save Career.txt"));
		}
	});
}

void URixeLocalProfileSubsystem::AddMatchInBackground(FRixeMatchRecord Match)
{
	CareerPipe.Launch(UE_SOURCE_LOCATION, [this, Match = MoveTemp(Match), Dir = ProfileDir(), bMayWrite = !bReadOnly]
	{
		if (Matches.ChangedOnDisk(Dir))
		{
			Matches.Load(Dir, bMayWrite);
		}
		if (!Matches.bEnabled || Matches.bReadOnly)
		{
			return;
		}
		Matches.Add(Match);
		if (!Matches.Save(Dir))
		{
			UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: could not save Matches.txt"));
		}
		++MatchesRevision;
	});
}

TArray<FRixeMatchRecord> URixeLocalProfileSubsystem::GetMatches() const
{
	FinishCareerWrite();
	return Matches.Rows;
}

bool URixeLocalProfileSubsystem::IsMatchHistoryOn() const
{
	FinishCareerWrite();
	return Matches.bEnabled;
}

bool URixeLocalProfileSubsystem::SetMatchHistoryOn(bool bOn, FString& OutNote)
{
	FinishCareerWrite();
	if (Matches.ChangedOnDisk(ProfileDir()))
	{
		Matches.Load(ProfileDir(), !bReadOnly);
	}
	if (Matches.bReadOnly)
	{
		OutNote = ReadOnlyNote();
		return false;
	}
	const bool bBefore = Matches.bEnabled;
	Matches.bEnabled = bOn;
	const bool bSaved = Matches.Save(ProfileDir());
	if (!bSaved)
	{
		Matches.bEnabled = bBefore;
	}
	++MatchesRevision;
	OutNote = !bSaved ? NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotSaveSettingWriteDenied355", "Réglage non enregistré : écriture refusée.").ToString()
		: bOn ? NSLOCTEXT("RixeLocalProfileSubsystem", "LabelHistoryOnFutureCompletedMatchesW356", "Historique activé : les prochaines parties terminées seront gardées sur ce PC.").ToString()
		: NSLOCTEXT("RixeLocalProfileSubsystem", "LabelHistoryOffExistingMatchesKeptFut357", "Historique désactivé : les prochaines parties ne seront pas gardées. Celles déjà enregistrées restent.").ToString();
	return bSaved;
}

bool URixeLocalProfileSubsystem::EraseMatchHistory(FString& OutNote)
{
	FinishCareerWrite();
	if (Matches.ChangedOnDisk(ProfileDir()))
	{
		Matches.Load(ProfileDir(), !bReadOnly);
	}
	const bool bLocked = Matches.bReadOnly;
	const bool bDone = Matches.EraseRows(ProfileDir());
	++MatchesRevision;
	OutNote = bDone ? NSLOCTEXT("RixeLocalProfileSubsystem", "LabelHistoryClearedTotalStatsAndXpKep358", "Historique des parties effacé. Vos statistiques totales et votre XP sont conservées.").ToString()
		: bLocked ? ReadOnlyNote() : NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotClearEverythingAFileIsLo359", "Effacement incomplet : un fichier est verrouillé. Réessayez.").ToString();
	return bDone;
}

bool URixeLocalProfileSubsystem::AddToCounter(const FString& Name, int64 Delta)
{
	FinishCareerWrite();
	// A second copy of the game counted since we read the file: add to its totals, not over them.
	if (Career.ChangedOnDisk(ProfileDir()))
	{
		Career.Load(ProfileDir(), !bReadOnly);
	}
	if (!Career.Add(Name, Delta))
	{
		return false;
	}
	if (!Career.Save(ProfileDir()))
	{
		// Kept in memory: the next successful save writes it.
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: could not save Career.txt"));
		return false;
	}
	return true;
}

TArray<FString> URixeLocalProfileSubsystem::GetCounterNames() const
{
	FinishCareerWrite();
	TArray<FString> Names;
	Career.Counters.GetKeys(Names);
	Names.Sort();
	return Names;
}

namespace
{
	const TCHAR* BackupPrefix = TEXT("RIXE-Backup-");
	const TCHAR* BackupExt = TEXT(".rixe");

	// Absolute, normalized folder path without quotes or trailing separator; empty when the text is not absolute.
	FString CleanFolderPath(FString Folder)
	{
		Folder.TrimStartAndEndInline();
		if (Folder.Len() >= 2 && Folder.StartsWith(TEXT("\"")) && Folder.EndsWith(TEXT("\"")))
		{
			Folder = Folder.Mid(1, Folder.Len() - 2).TrimStartAndEnd();
		}
		if (Folder.IsEmpty() || FPaths::IsRelative(Folder))
		{
			return FString();
		}
		FPaths::NormalizeDirectoryName(Folder);
		FPaths::CollapseRelativeDirectories(Folder);
		return Folder;
	}

	FString BackupFolderSettingPath(const FString& ProfileDir)
	{
		return FPaths::Combine(ProfileDir, TEXT("BackupFolder.txt"));
	}
}

bool URixeLocalProfileSubsystem::SetBackupFolder(const FString& Folder, FString& OutNote)
{
	if (!CanChange(OutNote))
	{
		return false;
	}
	const FString SettingPath = BackupFolderSettingPath(ProfileDir());
	if (Folder.TrimStartAndEnd().IsEmpty())
	{
		BackupFolder.Empty();
		IFileManager::Get().Delete(*SettingPath, false, true, true);
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelBackupFolderForgottenExistingFil360", "Dossier de sauvegarde oublié. Les fichiers déjà écrits dans ce dossier ne sont pas supprimés.").ToString();
		return true;
	}
	const FString Clean = CleanFolderPath(Folder);
	if (Clean.IsEmpty())
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelEnterAFullPathEGDBackupsRixe361", "Indiquez un chemin complet, par exemple D:\\Sauvegardes.").ToString();
		return false;
	}
	if (!IFileManager::Get().DirectoryExists(*Clean))
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelFolderDoesNotExistCreateItFirst362", "Ce dossier n'existe pas. Créez-le d'abord.").ToString();
		return false;
	}
	FString OwnDir = FPaths::ConvertRelativePathToFull(ProfileDir());
	FPaths::NormalizeDirectoryName(OwnDir);
	if (FPaths::IsUnderDirectory(Clean, OwnDir))
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelChooseAFolderOutsideTheGameDataC363", "Choisissez un dossier hors des données du jeu (elles sont effacées par /profil effacer).").ToString();
		return false;
	}
	if (!RixeSaveFile::WriteText(SettingPath, Clean))
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotSaveTheFolderSelection364", "Impossible d'enregistrer le choix du dossier.").ToString();
		return false;
	}
	BackupFolder = Clean;
	OutNote = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelBackupFolder0BackupsHereAreEncry365", "Dossier de sauvegarde : {0}. Les sauvegardes y sont toujours chiffrées. Si ce dossier est synchronisé par un service, ce service voit le nom, la taille et la date des fichiers et peut garder d'anciennes versions.").ToString(), {Clean});
	return true;
}

bool URixeLocalProfileSubsystem::CanBackup(const FString& Passphrase, FString& OutNote) const
{
	if (BackupFolder.IsEmpty() || !IFileManager::Get().DirectoryExists(*BackupFolder))
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelNoValidBackupFolderSetOneWithPro366", "Aucun dossier de sauvegarde valide. Choisissez-en un avec /profil dossier CHEMIN.").ToString();
		return false;
	}
	if (Passphrase.Len() < RixeSecureExport::MinPassphraseLength)
	{
		OutNote = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelPasswordTooShortMinimum0Characte367", "Mot de passe trop court (au moins {0} caractères, sans espace).").ToString(), {FString::FromInt(RixeSecureExport::MinPassphraseLength)});
		return false;
	}
	return true;
}

URixeLocalProfileSubsystem::FSecureResult URixeLocalProfileSubsystem::WriteBackup(const FString& Folder, const FString& Plain, const FString& Passphrase)
{
	FSecureResult Result;
	const FString Code = RixeSecureExport::Encrypt(Plain, Passphrase);
	const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
	FString Path = FPaths::Combine(Folder, BackupPrefix + Stamp + BackupExt);
	for (int32 N = 2; IFileManager::Get().FileExists(*Path); ++N)
	{
		Path = FPaths::Combine(Folder, FString::Printf(TEXT("%s%s-%d%s"), BackupPrefix, *Stamp, N, BackupExt));
	}
	FString Check;
	if (Code.IsEmpty() || !RixeSaveFile::WriteText(Path, Code) || !FFileHelper::LoadFileToString(Check, *Path) || !Check.Equals(Code, ESearchCase::CaseSensitive))
	{
		Result.Note = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelBackupFailedCheckFreeSpaceAndWri368", "Échec de l'écriture de la sauvegarde (dossier en lecture seule ou plein ?).").ToString();
		return Result;
	}
	Result.bOk = true;
	Result.File = Path;
	Result.Note = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelEncryptedBackupSaved0WithoutTheP369", "Sauvegarde chiffrée écrite : {0}. Sans le mot de passe elle est illisible et aucune récupération n'existe.").ToString(), {FPaths::GetCleanFilename(Path)});
	return Result;
}

bool URixeLocalProfileSubsystem::BackupToFolder(const FString& Passphrase, FString& OutFile, FString& OutNote)
{
	OutFile.Empty();
	if (!CanBackup(Passphrase, OutNote))
	{
		return false;
	}
	const FSecureResult Result = WriteBackup(BackupFolder, BuildExport(true), Passphrase);
	OutFile = Result.File;
	OutNote = Result.Note;
	return Result.bOk;
}

bool URixeLocalProfileSubsystem::BackupInBackground(const FString& Passphrase, FString& OutNote, FSecureDone Done)
{
	return CanBackup(Passphrase, OutNote) && StartSecureJob(OutNote,
		[Folder = BackupFolder, Plain = BuildExport(true), Passphrase]() { return WriteBackup(Folder, Plain, Passphrase); }, nullptr, MoveTemp(Done));
}

URixeLocalProfileSubsystem::FSecureResult URixeLocalProfileSubsystem::ReadBackup(const FString& Folder, const FString& File, const FString& Passphrase)
{
	FSecureResult Result;
	FString Path = File.TrimStartAndEnd().TrimQuotes();
	if (Path.IsEmpty())
	{
		if (Folder.IsEmpty())
		{
			Result.Note = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelNoBackupFolderSelectedUseProfilD370", "Aucun dossier de sauvegarde choisi. Utilisez /profil dossier CHEMIN ou indiquez le fichier.").ToString();
			return Result;
		}
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *FPaths::Combine(Folder, FString(BackupPrefix) + TEXT("*") + BackupExt), true, false);
		if (Found.Num() == 0)
		{
			Result.Note = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelNoRixeBackupRixeFileInTheBackupF371", "Aucune sauvegarde RIXE-Backup-*.rixe dans le dossier de sauvegarde.").ToString();
			return Result;
		}
		// Order by the UTC time in the name, then by the "-2", "-3"... suffix of backups made in the same second.
		Found.Sort([](const FString& A, const FString& B)
		{
			const int32 StampLen = 15;	// YYYYMMDD-HHMMSS
			const int32 Start = FCString::Strlen(BackupPrefix);
			const FString SA = A.Mid(Start, StampLen), SB = B.Mid(Start, StampLen);
			if (SA != SB)
			{
				return SA < SB;
			}
			return A.Len() != B.Len() ? A.Len() < B.Len() : A < B;
		});
		Path = FPaths::Combine(Folder, Found.Last());
	}
	else if (FPaths::IsRelative(Path))
	{
		if (Folder.IsEmpty())
		{
			Result.Note = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelEnterTheFullBackupFilePath372", "Indiquez le chemin complet du fichier de sauvegarde.").ToString();
			return Result;
		}
		Path = FPaths::Combine(Folder, Path);
	}
	if (IFileManager::Get().FileSize(*Path) > MaxBackupFileBytes)
	{
		Result.Note = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelFileTooLargeForARixeBackupNoChan373", "Fichier de sauvegarde trop gros : ce n'est pas une sauvegarde RIXE. Rien n'a été changé.").ToString();
		return Result;
	}
	FString Code;
	if (!FFileHelper::LoadFileToString(Code, *Path))
	{
		Result.Note = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelBackupFileMissingOrUnreadable374", "Fichier de sauvegarde introuvable ou illisible.").ToString();
		return Result;
	}
	Result.bOk = RixeSecureExport::Decrypt(Code.TrimStartAndEnd(), Passphrase, Result.Text, Result.Note);
	Result.File = Path;
	return Result;
}

void URixeLocalProfileSubsystem::ApplyBackup(FSecureResult& Result)
{
	if (!Result.bOk)
	{
		return;
	}
	Result.bOk = ApplyImport(Result.Text, true, Result.Note);
	if (Result.bOk)
	{
		Result.Note = FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelRestoredFrom0375", "Restauré depuis {0}. ").ToString(), {FPaths::GetCleanFilename(Result.File)}) + Result.Note;
	}
}

bool URixeLocalProfileSubsystem::RestoreFromBackup(const FString& Passphrase, const FString& File, FString& OutNote)
{
	FSecureResult Result = ReadBackup(BackupFolder, File, Passphrase);
	ApplyBackup(Result);
	OutNote = Result.Note;
	return Result.bOk;
}

bool URixeLocalProfileSubsystem::RestoreInBackground(const FString& Passphrase, const FString& File, FString& OutNote, FSecureDone Done)
{
	return StartSecureJob(OutNote,
		[Folder = BackupFolder, File, Passphrase]() { return ReadBackup(Folder, File, Passphrase); },
		[this](FSecureResult& Result) { ApplyBackup(Result); }, MoveTemp(Done));
}

bool URixeLocalProfileSubsystem::StartSecureJob(FString& OutNote, TFunction<FSecureResult()> Work, TFunction<void(FSecureResult&)> Apply, FSecureDone Done)
{
	if (SecureJob.IsSet())
	{
		OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelBackupOrRestoreAlreadyInProgress376", "Une sauvegarde ou une restauration est déjà en cours.").ToString();
		return false;
	}
	OutNote = NSLOCTEXT("RixeLocalProfileSubsystem", "LabelEncrypting377", "Chiffrement en cours…").ToString();
	SecureJob.Emplace();
	SecureJob->Task = UE::Tasks::Launch(TEXT("RixeSecureExport"), MoveTemp(Work));
	SecureJob->Apply = MoveTemp(Apply);
	SecureJob->Done = MoveTemp(Done);
	// The core ticker also runs in menus and while a level loads.
	SecureTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		if (SecureJob.IsSet() && !SecureJob->Task.IsCompleted())
		{
			return true;
		}
		FinishSecureJob();
		return false;
	}));
	return true;
}

bool URixeLocalProfileSubsystem::FinishSecureJob(FString* OutNote)
{
	if (!SecureJob.IsSet())
	{
		return false;
	}
	// Out of the member first: Done may start another operation.
	FSecureJob Job = MoveTemp(SecureJob.GetValue());
	SecureJob.Reset();
	FTSTicker::RemoveTicker(SecureTicker);
	SecureTicker.Reset();
	FSecureResult Result = MoveTemp(Job.Task.GetResult());	// waits
	if (Job.Apply)
	{
		Job.Apply(Result);
	}
	if (OutNote)
	{
		*OutNote = Result.Note;
	}
	if (Job.Done)
	{
		Job.Done(Result.bOk, Result.Note);
	}
	return Result.bOk;
}

void URixeLocalProfileSubsystem::DropSecureJob()
{
	if (SecureJob.IsSet())
	{
		SecureJob->Task.Wait();
		SecureJob.Reset();
		FTSTicker::RemoveTicker(SecureTicker);
		SecureTicker.Reset();
	}
}

URixeLocalProfileSubsystem::FSecureDone URixeLocalProfileSubsystem::ChatNote() const
{
	return [Game = TWeakObjectPtr<const UGameInstance>(GetGameInstance())](bool, const FString& Note)
	{
		RixeCode::ShowNote(Game.Get(), Note);
	};
}

// ---- Full local data reset (DECISIONS_ZERO_DATA section 5) ----

namespace
{
	FString IncompleteReset(int32 Count)
	{
		return FString::Format(*NSLOCTEXT("RixeLocalProfileSubsystem", "LabelCouldNotDelete0LocationsCloseThe378", "Effacement incomplet : {0} emplacement(s) n'ont pas pu être supprimés (fichier ouvert ?). Fermez le jeu puis recommencez.").ToString(), {FString::FromInt(Count)});
	}

	// ARixeTrial::RecordPath writes directly under Saved. Only the current id and Guest belong to this reset.
	TArray<FString> TrialRecords(const FString& Root, const FString& LocalId)
	{
		TArray<FString> Prefixes = { TEXT("Guest") };
		FGuid Id;
		if (FGuid::ParseExact(LocalId, EGuidFormats::Digits, Id))
		{
			Prefixes.Add(Id.ToString(EGuidFormats::Digits));
		}
		TArray<FString> Paths;
		for (const FString& Prefix : Prefixes)
		{
			for (const TCHAR* Map : { TEXT("-Canopy"), TEXT("-Drift") })
			{
				for (const TCHAR* Version : { TEXT("-v3-open-move2.txt"), TEXT("-v2-flow-easy-move2.txt"), TEXT("-v2-flow-hard-move2.txt") })
				{
					const FString Path = Root / (Prefix + Map + Version);
					Paths.Add(Path);
					Paths.Add(Path + TEXT(".tmp")); // RixeSaveFile::Write interrupted before replacement
				}
			}
		}
		return Paths;
	}

#if PLATFORM_WINDOWS
	bool SafeResetRoot(FString Path)
	{
		Path = FPaths::ConvertRelativePathToFull(Path);
		FPaths::NormalizeDirectoryName(Path);
		while (Path.Len() > 3)
		{
			const DWORD Attr = ::GetFileAttributesW(*Path);
			if (Attr == INVALID_FILE_ATTRIBUTES || (Attr & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
			Path = FPaths::GetPath(Path);
		}
		return true;
	}
#endif

	bool DeleteTrialRecord(const FString& Path)
	{
#if PLATFORM_WINDOWS
		const DWORD Attr = ::GetFileAttributesW(*Path);
		if (Attr == INVALID_FILE_ATTRIBUTES) return ::GetLastError() == ERROR_FILE_NOT_FOUND;
		// Never recurse into an unexpected directory or follow links, even to clear read-only flags.
		return !(Attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) && ::DeleteFileW(*Path);
#else
		return IFileManager::Get().Delete(*Path, false, false, true);
#endif
	}

	const TCHAR* LogCleanupFlag = TEXT("LogCleanupPending.txt");

	// Deletes every file of the Logs folder except the running log. Returns the number of files left.
	int32 DeleteOldLogs(const FString& LogsDir, const FString& RunningLog)
	{
		TArray<FString> Files;
		IFileManager::Get().FindFilesRecursive(Files, *LogsDir, TEXT("*"), true, false);
		int32 Left = 0;
		for (const FString& File : Files)
		{
			if (FPaths::IsSamePath(File, RunningLog) || !IFileManager::Get().Delete(*File, false, true, true))
			{
				++Left;
			}
		}
		return Left;
	}

	FString RunningLogFile()
	{
		return FPaths::ConvertRelativePathToFull(FPlatformOutputDevices::GetAbsoluteLogFilename());
	}
}

FString URixeLocalProfileSubsystem::SavedRoot() const
{
	return SavedRootOverride.IsEmpty() ? FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()) : SavedRootOverride;
}

static TArray<FString> OtherManagedLocations(const FString& Root, bool bLive)
{
	// Keep this list in step with PRIVACY_RULES.md (player data locations).
	TArray<FString> L;
	L.Add(FPaths::Combine(Root, TEXT("RixeSafety")));								// local block list
	// Settings (BP_RixeGameInstance), crosshair and Enhanced Input key settings saves, with what an import keeps (.bak)
	// and what an interrupted write can leave behind (.tmp).
	for (const TCHAR* Save : { TEXT("RixeReglages.sav"), TEXT("RixeCrosshair.sav"), TEXT("RixeSounds.sav"), TEXT("RixeColours.sav"), TEXT("RixeChoixMenu.sav"), TEXT("RixeRadar.sav"), TEXT("EnhancedInputUserSettings.sav") })
	{
		for (const TCHAR* Suffix : { TEXT(""), TEXT(".bak"), TEXT(".tmp"), TEXT(".bak.tmp") })
		{
			L.Add(FPaths::Combine(Root, TEXT("SaveGames"), FString(Save) + Suffix));
		}
	}
	L.Add(FPaths::Combine(Root, TEXT("RixeEpic.txt")));								// legacy optional Epic account choice
	const FString ConfigDir = bLive ? FPaths::GeneratedConfigDir() : FPaths::Combine(Root, TEXT("Config/"));
	L.Add(FPaths::ConvertRelativePathToFull(FConfigCacheIni::GetDestIniFilename(TEXT("GameUserSettings"), nullptr, *ConfigDir)));	// graphics settings
	L.Add(FPaths::Combine(Root, TEXT("Crashes")));									// crash reports
	L.Add(FPaths::Combine(Root, TEXT("Logs")));										// logs (the running log is removed at the next start)
	return L;
}

TArray<FString> URixeLocalProfileSubsystem::GetManagedDataLocations() const
{
	TArray<FString> L = OtherManagedLocations(SavedRoot(), SavedRootOverride.IsEmpty());
	L.Append(TrialRecords(SavedRoot(), LocalId));
	return L;
}

FString URixeLocalProfileSubsystem::ResetAllGameData()
{
	bool bComplete;
	return TryResetAllGameData(bComplete);
}

FString URixeLocalProfileSubsystem::TryResetAllGameData(bool& bComplete)
{
	bComplete = false;
	DropSecureJob();
	FinishCareerWrite();
	const FString Root = SavedRoot();
	const FString LogsDir = FPaths::Combine(Root, TEXT("Logs"));
	const FString RunningLog = SavedRootOverride.IsEmpty() ? RunningLogFile() : FString();
	TArray<FString> Failed;
#if PLATFORM_WINDOWS
	if (!SafeResetRoot(Root)) return IncompleteReset(1);
#endif
	// Keep the identity on failure so a retry (even after restart) can still find every record.
	for (const FString& Record : TrialRecords(Root, LocalId))
	{
		if (!DeleteTrialRecord(Record)) Failed.Add(Record);
	}
	if (!Failed.IsEmpty()) return IncompleteReset(Failed.Num());

	for (const FString& Path : OtherManagedLocations(Root, SavedRootOverride.IsEmpty()))
	{
		if (Path == LogsDir)
		{
			if (DeleteOldLogs(Path, RunningLog) > (RunningLog.IsEmpty() ? 0 : 1))
			{
				Failed.Add(Path);
			}
		}
		else if (IFileManager::Get().DirectoryExists(*Path))
		{
			if (!IFileManager::Get().DeleteDirectory(*Path, false, true))
			{
				Failed.Add(Path);
			}
		}
		else if (IFileManager::Get().FileExists(*Path) && !IFileManager::Get().Delete(*Path, false, true, true))
		{
			Failed.Add(Path);
		}
	}

	// Saved/RixeLocal: identity, friends, career, backup folder setting; a fresh id is created.
	if (!ResetProfile())
	{
		Failed.Add(ProfileDir());
	}

	// The running log cannot be deleted while the game runs: the next start removes it (it is then an old log).
	if (!RunningLog.IsEmpty())
	{
		RixeSaveFile::WriteText(FPaths::Combine(ProfileDir(), LogCleanupFlag), TEXT("1"));
	}

	// Live state back to defaults, so nothing re-saves the old values.
	if (UEnhancedInputUserSettings* Keys = KeySettings())
	{
		RixeKeyBindings::ResetAll(*Keys);	// not saved: their file was deleted
	}
	if (SavedRootOverride.IsEmpty())
	{
		if (GEngine)
		{
			if (UGameUserSettings* Settings = GEngine->GetGameUserSettings())
			{
				Settings->SetToDefaults();
				Settings->SaveSettings();	// writes the default graphics settings, not the player's
			}
		}
		if (UGameInstance* GI = GetGameInstance())
		{
			if (URixeSafetySubsystem* Safety = GI->GetSubsystem<URixeSafetySubsystem>())
			{
				Safety->ReloadFromDisk();
			}
			if (URixeGraphicsSubsystem* Graphics = GI->GetSubsystem<URixeGraphicsSubsystem>())
			{
				Graphics->ResetToFirstInstall();	// graphics.json was deleted with Saved/RixeLocal: back to Equilibre
			}
			if (URixeAudioSubsystem* Audio = GI->GetSubsystem<URixeAudioSubsystem>())
			{
				Audio->ReloadPrefs();
			}
			if (URixeTeamColoursSubsystem* Colours = GI->GetSubsystem<URixeTeamColoursSubsystem>())
			{
				Colours->ReloadPrefs();
			}
			if (URixeMenuButtonsSubsystem* Menu = GI->GetSubsystem<URixeMenuButtonsSubsystem>())
			{
				Menu->ForgetChoices();	// map, mode and weapon models
			}
			if (URixeLoadingScreenSubsystem* Loading = GI->GetSubsystem<URixeLoadingScreenSubsystem>())
			{
				Loading->Refresh();	// the player's image was deleted with Saved/RixeLocal
			}
			for (ULocalPlayer* LP : GI->GetLocalPlayers())
			{
				if (URixeRadarSubsystem* Radar = LP ? LP->GetSubsystem<URixeRadarSubsystem>() : nullptr)
				{
					Radar->ReloadPrefs();
				}
				if (URixeCrosshairSubsystem* Crosshair = LP ? LP->GetSubsystem<URixeCrosshairSubsystem>() : nullptr)
				{
					Crosshair->ReloadSettings();
				}
			}
		}
	}

	if (Failed.Num() > 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("RixeLocalProfile: reset could not delete: %s"), *FString::Join(Failed, TEXT(", ")));
		return IncompleteReset(Failed.Num());
	}
	bComplete = true;
	return NSLOCTEXT("RixeLocalProfileSubsystem", "LabelAllLocalGameDataErasedIdNameFrie379", "Toutes vos données de jeu sur ce PC ont été effacées (identifiant, pseudonyme, amis, serveurs favoris, progression, blocages, réglages, viseur, journaux, rapports de plantage). Redémarrez le jeu pour revenir aux réglages par défaut. Ne sont pas supprimés : les sauvegardes de votre dossier externe, les codes copiés ailleurs et les copies de Windows ou d'un service de stockage.").ToString();
}

void URixeLocalProfileSubsystem::FinishPendingLogCleanup()
{
	const FString Flag = FPaths::Combine(ProfileDir(), LogCleanupFlag);
	if (!IFileManager::Get().FileExists(*Flag))
	{
		return;
	}
	DeleteOldLogs(FPaths::Combine(SavedRoot(), TEXT("Logs")), RunningLogFile());
	IFileManager::Get().Delete(*Flag, false, true, true);
}
