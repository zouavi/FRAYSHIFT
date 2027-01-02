// Automation test of the local zero-data profile and its /profil chat commands (no network, no EOS).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.LocalProfile; Quit" -nullrhi -unattended
// The tests write to and delete <ProjectSaved>/RixeResetTest, never the profile in RixeLocal. The clipboard commands (/profil code, /profil exporter) are not exercised.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeLocalProfileSubsystem.h"
#include "RixeCommandTexts.h"
#include "RixeMenuButtons.h"
#include "RixeRadar.h"
#include "RixeCareerSave.h"
#include "RixeSecureExport.h"
#include "RixeSaveFile.h"
#include "RixeCrosshair.h"
#include "RixeKeyBindings.h"
#include "RixeSoundPrefs.h"
#include "GameFramework/SaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "RixeFriendsPanel.h"
#include "RixeConnectPanel.h"
#include "InputCoreTypes.h"
#include "HAL/FileManager.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "UObject/Package.h"
#include "UserSettings/EnhancedInputUserSettings.h"

/** A test that resets everything must never run on the profile of the project it runs in. */
static FString RixeProfileTestRoot()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeResetTest")));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLocalProfileCommandsTest, "RIXE.LocalProfile.ChatCommands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLocalProfileCommandsTest::RunTest(const FString& Parameters)
{
	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeResetTest"))));	// keep the real logs/settings
	P->ResetAllData();	// fresh random id, empty friends list
	const FString OwnId = P->GetLocalId();
	TestEqual(TEXT("own id has 32 hex digits"), OwnId.Len(), 32);

	FString Note;
	TestFalse(TEXT("a non /profil line is not handled"), P->HandleChatCommand(TEXT("/jouer"), Note));
	TestTrue(TEXT("/profil alone shows the help"), P->HandleChatCommand(TEXT("/profil"), Note));
	TestTrue(TEXT("help lists the sub-commands"), Note.Contains(TEXT("ajouter")) && Note.Contains(TEXT("effacer confirmer")));

	const FString AliceId = TEXT("0123456789abcdef0123456789abcdef");
	const FString BobId = TEXT("fedcba9876543210fedcba9876543210");

	TestTrue(TEXT("add Alice"), P->HandleChatCommand(FString::Printf(TEXT("/profil ajouter Alice~%s"), *AliceId), Note));
	TestTrue(TEXT("Alice is a friend"), P->IsFriendId(AliceId));
	P->HandleChatCommand(FString::Printf(TEXT("/profil ajouter Alice2~%s"), *AliceId), Note);
	TestEqual(TEXT("same id added twice stays one friend"), P->GetFriendNames().Num(), 1);
	TestEqual(TEXT("the name was updated"), P->GetFriendNames()[0], FString(TEXT("Alice2")));

	P->HandleChatCommand(FString::Printf(TEXT("/profil ajouter Bob Martin~%s"), *BobId), Note);
	TestEqual(TEXT("two friends"), P->GetFriendNames().Num(), 2);
	TestTrue(TEXT("a name with a space is kept"), P->GetFriendNames().Contains(TEXT("Bob Martin")));

	P->HandleChatCommand(TEXT("/profil ajouter Mallory~not-an-id"), Note);
	TestEqual(TEXT("an invalid code adds nobody"), P->GetFriendNames().Num(), 2);
	P->HandleChatCommand(FString::Printf(TEXT("/profil ajouter Moi~%s"), *OwnId), Note);
	TestEqual(TEXT("own code is refused"), P->GetFriendNames().Num(), 2);
	P->HandleChatCommand(TEXT("/profil ajouter"), Note);
	// In the language the test runs in; RIXE.CommandTexts.Languages compares each language with its own written text.
	TestEqualSensitive(TEXT("add without code shows the usage"), *Note, RixeCommandTexts::Get(TEXT("Profile.AddUsage")));
	TestTrue(TEXT("the usage names the command"), Note.Contains(TEXT("/profil ajouter "), ESearchCase::CaseSensitive));

	P->HandleChatCommand(TEXT("/profil liste"), Note);
	TestTrue(TEXT("list shows both friends"), Note.Contains(TEXT("Alice2")) && Note.Contains(TEXT("Bob Martin")));

	// Export, wipe, import: id and friends come back.
	const FString Export = P->ExportCode();
	TestTrue(TEXT("export code has the RIXE1 header"), Export.StartsWith(TEXT("RIXE1;")));
	P->HandleChatCommand(TEXT("/profil effacer"), Note);
	TestEqual(TEXT("reset without confirmation keeps the friends"), P->GetFriendNames().Num(), 2);
	TestEqual(TEXT("reset without confirmation keeps the id"), P->GetLocalId(), OwnId);
	P->HandleChatCommand(TEXT("/profil effacer confirmer"), Note);
	TestEqual(TEXT("confirmed reset empties the friends"), P->GetFriendNames().Num(), 0);
	TestNotEqual(TEXT("confirmed reset creates a new id"), P->GetLocalId(), OwnId);
	P->HandleChatCommand(FString::Printf(TEXT("/profil importer %s"), *Export), Note);
	TestEqual(TEXT("import restores the id"), P->GetLocalId(), OwnId);
	TestEqual(TEXT("import restores the friends"), P->GetFriendNames().Num(), 2);
	P->HandleChatCommand(TEXT("/profil importer RIXE1;garbage"), Note);
	TestEqual(TEXT("an invalid import changes nothing"), P->GetFriendNames().Num(), 2);

	P->HandleChatCommand(TEXT("/profil retirer Bob Martin"), Note);
	TestEqual(TEXT("friend removed by name"), P->GetFriendNames().Num(), 1);
	P->HandleChatCommand(TEXT("/profil retirer Nobody"), Note);
	TestEqual(TEXT("removing an unknown friend changes nothing"), P->GetFriendNames().Num(), 1);

	P->ResetAllData();	// leave the checkout clean
	return true;
}

namespace
{
	FString Hex(const uint8* D, int32 N)
	{
		FString S;
		for (int32 i = 0; i < N; ++i)
		{
			S += FString::Printf(TEXT("%02x"), D[i]);
		}
		return S;
	}
	TArray<uint8> Bytes(const char* Text)
	{
		TArray<uint8> B;
		B.Append(reinterpret_cast<const uint8*>(Text), FCStringAnsi::Strlen(Text));
		return B;
	}
	TArray<uint8> FromHex(const FString& H)
	{
		TArray<uint8> B;
		B.SetNum(H.Len() / 2);
		for (int32 i = 0; i < B.Num(); ++i)
		{
			B[i] = uint8(FParse::HexNumber(*H.Mid(i * 2, 2)));
		}
		return B;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSecureExportTest, "RIXE.LocalProfile.SecureExport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSecureExportTest::RunTest(const FString& Parameters)
{
	using namespace RixeSecureExport;
	uint8 H[32];

	// SHA-256 (FIPS 180-2 vectors): empty, "abc", and a 56-byte message that needs a second padding block.
	Sha256(nullptr, 0, H);
	TestEqual(TEXT("sha256 empty"), Hex(H, 32), FString(TEXT("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855")));
	const TArray<uint8> Abc = Bytes("abc");
	Sha256(Abc.GetData(), Abc.Num(), H);
	TestEqual(TEXT("sha256 abc"), Hex(H, 32), FString(TEXT("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")));
	const TArray<uint8> Long = Bytes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
	Sha256(Long.GetData(), Long.Num(), H);
	TestEqual(TEXT("sha256 56 bytes"), Hex(H, 32), FString(TEXT("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1")));

	// HMAC-SHA256 (RFC 4231 test case 2).
	HmacSha256(Bytes("Jefe"), Bytes("what do ya want for nothing?"), H);
	TestEqual(TEXT("hmac rfc4231 #2"), Hex(H, 32), FString(TEXT("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843")));

	// PBKDF2-HMAC-SHA256 (published vectors for "password" / "salt").
	const TArray<uint8> P1 = Pbkdf2HmacSha256(Bytes("password"), Bytes("salt"), 1, 32);
	TestEqual(TEXT("pbkdf2 1 iteration"), Hex(P1.GetData(), 32), FString(TEXT("120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b")));
	const TArray<uint8> P2 = Pbkdf2HmacSha256(Bytes("password"), Bytes("salt"), 2, 32);
	TestEqual(TEXT("pbkdf2 2 iterations"), Hex(P2.GetData(), 32), FString(TEXT("ae4d0c95af6b46d32d0adff928f06dd02a303f8ef3c251dfd6e2d85a95474c43")));
	const TArray<uint8> P4096 = Pbkdf2HmacSha256(Bytes("password"), Bytes("salt"), 4096, 32);
	TestEqual(TEXT("pbkdf2 4096 iterations"), Hex(P4096.GetData(), 32), FString(TEXT("c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a")));

	// AES-256-CTR (NIST SP 800-38A F.5.5, first two blocks).
	const TArray<uint8> Key = FromHex(TEXT("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4"));
	const TArray<uint8> Ctr = FromHex(TEXT("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff"));
	TArray<uint8> Data = FromHex(TEXT("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"));
	AesCtr(Data, Key.GetData(), Ctr.GetData());
	TestEqual(TEXT("aes-256-ctr"), Hex(Data.GetData(), Data.Num()), FString(TEXT("601ec313775789a5b7a7f504bbf3d228f443e3ca4d62b59aca84e990cacaf5c5")));

	// Envelope: round trip, wrong passphrase, modification, truncation, other formats, short passphrase.
	const FString Plain = TEXT("RIXE1;0123456789abcdef0123456789abcdef;Zoe\u00e9~fedcba9876543210fedcba9876543210");
	const FString Pass = TEXT("correct horse");
	const FString Code = Encrypt(Plain, Pass, MinIterations);
	TestTrue(TEXT("encrypted text has the RIXE2 header"), Code.StartsWith(TEXT("RIXE2:")));
	TestFalse(TEXT("the clear text is not in the code"), Code.Contains(TEXT("fedcba98")));
	TestNotEqual(TEXT("two encryptions of the same text differ (random salt)"), Encrypt(Plain, Pass, MinIterations), Code);
	FString Out, Note;
	TestTrue(TEXT("round trip"), Decrypt(Code, Pass, Out, Note));
	TestEqual(TEXT("round trip text"), Out, Plain);
	TestFalse(TEXT("wrong passphrase refused"), Decrypt(Code, TEXT("correct horsf"), Out, Note));
	TestTrue(TEXT("nothing returned on failure"), Out.IsEmpty());
	FString Tampered = Code;
	const int32 Mid = Tampered.Len() / 2;
	Tampered[Mid] = (Tampered[Mid] == TEXT('A')) ? TEXT('B') : TEXT('A');
	TestFalse(TEXT("modified code refused"), Decrypt(Tampered, Pass, Out, Note));
	TestFalse(TEXT("truncated code refused"), Decrypt(Code.Left(Code.Len() - 8), Pass, Out, Note));
	TestFalse(TEXT("plain RIXE1 text refused"), Decrypt(TEXT("RIXE1;abc"), Pass, Out, Note));
	TestFalse(TEXT("garbage after the header refused"), Decrypt(TEXT("RIXE2:!!!!"), Pass, Out, Note));
	TestTrue(TEXT("passphrase shorter than the minimum gives no code"), Encrypt(Plain, TEXT("short"), MinIterations).IsEmpty());

	// Through the profile: export encrypted, wipe, import encrypted.
	URixeLocalProfileSubsystem* Prof = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	Prof->SetSavedRootForTests(RixeProfileTestRoot());	// never the profile of this project
	Prof->ResetAllData();
	const FString OwnId = Prof->GetLocalId();
	FString N;
	Prof->AddFriend(TEXT("Alice"), TEXT("0123456789abcdef0123456789abcdef"), N);
	const FString Enc = Prof->ExportEncryptedCode(Pass);
	TestTrue(TEXT("profile encrypted export"), Enc.StartsWith(TEXT("RIXE2:")));
	Prof->ResetAllData();
	TestFalse(TEXT("wrong passphrase changes nothing"), Prof->ImportEncryptedCode(Enc, TEXT("not the right one"), N));
	TestEqual(TEXT("still the new id after a refused import"), Prof->GetFriendNames().Num(), 0);
	TestTrue(TEXT("profile encrypted import"), Prof->ImportEncryptedCode(Enc, Pass, N));
	TestEqual(TEXT("id restored"), Prof->GetLocalId(), OwnId);
	TestTrue(TEXT("friend restored"), Prof->IsFriendId(TEXT("0123456789abcdef0123456789abcdef")));
	Prof->ResetAllData();
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCareerSaveTest, "RIXE.LocalProfile.CareerSave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCareerSaveTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("RixeCareerTest"));
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	const FString Main = FPaths::Combine(Dir, TEXT("Career.txt"));
	const FString Bak = FPaths::Combine(Dir, TEXT("Career.bak"));
	using ER = FRixeCareerSave::ELoadResult;
	auto CorruptFiles = [&Dir]()
	{
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *FPaths::Combine(Dir, TEXT("Career.corrupt-*.txt")), true, false);
		return Found.Num();
	};

	FRixeCareerSave A;
	TestEqual(TEXT("no file: new career"), (int32)A.Load(Dir), (int32)ER::NewCareer);
	TestTrue(TEXT("add xp"), A.Add(TEXT("xp"), 150));
	TestTrue(TEXT("add again"), A.Add(TEXT("xp"), 50));
	TestEqual(TEXT("xp is 200"), A.Get(TEXT("xp")), (int64)200);
	TestTrue(TEXT("second counter"), A.Add(TEXT("matches.played"), 1));
	TestFalse(TEXT("space in a name refused"), A.Add(TEXT("bad name"), 1));
	TestFalse(TEXT("tab in a name refused"), A.Add(TEXT("bad\tname"), 1));
	TestFalse(TEXT("empty name refused"), A.Add(TEXT(""), 1));
	TestFalse(TEXT("too long name refused"), A.Add(FString::ChrN(FRixeCareerSave::MaxNameLength + 1, TEXT('a')), 1));
	A.Add(TEXT("xp"), -100000);
	TestEqual(TEXT("never below zero"), A.Get(TEXT("xp")), (int64)0);
	A.Add(TEXT("big"), FRixeCareerSave::MaxValue);
	A.Add(TEXT("big"), 5);
	TestEqual(TEXT("clamped at the maximum"), A.Get(TEXT("big")), FRixeCareerSave::MaxValue);
	A.Add(TEXT("xp"), 200);
	TestTrue(TEXT("save"), A.Save(Dir));
	TestTrue(TEXT("Career.txt exists"), IFileManager::Get().FileExists(*Main));

	FRixeCareerSave B;
	TestEqual(TEXT("load back"), (int32)B.Load(Dir), (int32)ER::Loaded);
	TestEqual(TEXT("xp survives"), B.Get(TEXT("xp")), (int64)200);
	TestEqual(TEXT("big survives (18 digits)"), B.Get(TEXT("big")), FRixeCareerSave::MaxValue);
	TestEqual(TEXT("matches survive"), B.Get(TEXT("matches.played")), (int64)1);

	B.Add(TEXT("xp"), 25);
	TestTrue(TEXT("second save"), B.Save(Dir));
	TestTrue(TEXT("backup of the previous valid save exists"), IFileManager::Get().FileExists(*Bak));

	// A write cut short: Career.txt damaged, Career.bak valid -> recovered, damaged file kept.
	FString Text;
	FFileHelper::LoadFileToString(Text, *Main);
	FFileHelper::SaveStringToFile(Text.Left(Text.Len() / 2), *Main);
	FRixeCareerSave C;
	TestEqual(TEXT("truncated main recovered from backup"), (int32)C.Load(Dir), (int32)ER::RecoveredFromBackup);
	TestEqual(TEXT("backup data is the previous save"), C.Get(TEXT("xp")), (int64)200);
	TestEqual(TEXT("the damaged file was kept"), CorruptFiles(), 1);
	FRixeCareerSave C2;
	TestEqual(TEXT("recovered data was written back as the main file"), (int32)C2.Load(Dir), (int32)ER::Loaded);

	// A hand edit without fixing the hash is detected.
	FFileHelper::LoadFileToString(Text, *Main);
	FFileHelper::SaveStringToFile(Text.Replace(TEXT("\t200\n"), TEXT("\t999\n")), *Main);
	FRixeCareerSave D;
	TestEqual(TEXT("edited main is not trusted"), (int32)D.Load(Dir), (int32)ER::RecoveredFromBackup);

	// Both files damaged: start empty, never overwrite silently.
	FFileHelper::SaveStringToFile(TEXT("garbage"), *Main);
	FFileHelper::SaveStringToFile(TEXT("garbage"), *Bak);
	FRixeCareerSave E;
	TestEqual(TEXT("both damaged"), (int32)E.Load(Dir), (int32)ER::DamagedStartedEmpty);
	TestEqual(TEXT("empty career"), E.Counters.Num(), 0);
	TestTrue(TEXT("damaged copies are kept"), CorruptFiles() >= 2);
	TestFalse(TEXT("the damaged main file was moved away"), IFileManager::Get().FileExists(*Main));

	// A newer version is left alone.
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	const FString Newer = TEXT("RIXE-CAREER 2\nc\txp\t5\nfuture-field\nSHA256 0000\n");
	FFileHelper::SaveStringToFile(Newer, *Main);
	FRixeCareerSave F;
	TestEqual(TEXT("newer version is read-only"), (int32)F.Load(Dir), (int32)ER::NewerVersionReadOnly);
	TestFalse(TEXT("no add on a read-only career"), F.Add(TEXT("xp"), 1));
	TestFalse(TEXT("no save on a read-only career"), F.Save(Dir));
	FString After;
	FFileHelper::LoadFileToString(After, *Main);
	TestEqual(TEXT("newer file untouched"), After, Newer);
	TestEqual(TEXT("nothing moved aside"), CorruptFiles(), 0);

	// A file above MaxFileBytes is never read whole. It counts as damaged: kept under another name, backup recovered.
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	const FString Huge = FString::ChrN(FRixeCareerSave::MaxFileBytes + 1, TEXT('x'));
	const FString Good = FRixeCareerSave::Serialize(C2.Counters);
	TestTrue(TEXT("largest possible career fits the limit"), FRixeCareerSave::MaxCounters * (FRixeCareerSave::MaxNameLength + 22) + 100 < FRixeCareerSave::MaxFileBytes);
	TestTrue(TEXT("write oversized main"), RixeSaveFile::WriteText(Main, Huge));
	TestTrue(TEXT("write valid backup"), RixeSaveFile::WriteText(Bak, Good));
	FRixeCareerSave LargeMain;
	TestTrue(TEXT("oversized main counts as changed"), LargeMain.ChangedOnDisk(Dir));
	TestEqual(TEXT("oversized main recovered from backup"), (int32)LargeMain.Load(Dir), (int32)ER::RecoveredFromBackup);
	TestEqual(TEXT("backup counters loaded"), LargeMain.Get(TEXT("xp")), (int64)200);
	TArray<FString> KeptNames;
	IFileManager::Get().FindFiles(KeptNames, *FPaths::Combine(Dir, TEXT("Career.corrupt-*.txt")), true, false);
	TestEqual(TEXT("oversized main kept once"), KeptNames.Num(), 1);
	TestTrue(TEXT("oversized main kept unchanged"), KeptNames.Num() == 1 && FFileHelper::LoadFileToString(After, *FPaths::Combine(Dir, KeptNames[0])) && After == Huge);
	TestTrue(TEXT("career still counts after the recovery"), LargeMain.Add(TEXT("xp"), 1) && LargeMain.Save(Dir));

	// Main grew after the load: Save keeps it aside too.
	TestTrue(TEXT("write oversized main again"), RixeSaveFile::WriteText(Main, Huge));
	TestTrue(TEXT("save over an oversized main"), LargeMain.Save(Dir));
	TestEqual(TEXT("both oversized files kept"), CorruptFiles(), 2);

	// An oversized backup does not stop a valid main; an oversized newer save is left alone.
	TestTrue(TEXT("write oversized backup"), RixeSaveFile::WriteText(Bak, Huge));
	FRixeCareerSave LargeBackup;
	TestEqual(TEXT("valid main loads beside an oversized backup"), (int32)LargeBackup.Load(Dir), (int32)ER::Loaded);
	TestEqual(TEXT("its counters are right"), LargeBackup.Get(TEXT("xp")), (int64)201);
	const FString HugeNewer = TEXT("RIXE-CAREER 2\n") + Huge;
	TestTrue(TEXT("write oversized newer save"), RixeSaveFile::WriteText(Main, HugeNewer));
	TestFalse(TEXT("save refuses to replace an oversized newer save"), LargeBackup.Save(Dir));
	FRixeCareerSave LargeNewer;
	TestEqual(TEXT("oversized newer save is read-only"), (int32)LargeNewer.Load(Dir), (int32)ER::NewerVersionReadOnly);
	TestTrue(TEXT("oversized newer save untouched"), FFileHelper::LoadFileToString(After, *Main) && After == HugeNewer);
	TestEqual(TEXT("nothing more set aside"), CorruptFiles(), 2);

	// Limits and parser strictness.
	FRixeCareerSave G;
	for (int32 i = 0; i < FRixeCareerSave::MaxCounters; ++i)
	{
		G.Add(FString::Printf(TEXT("c%d"), i), 1);
	}
	TestFalse(TEXT("table full"), G.Add(TEXT("one-too-many"), 1));
	TestTrue(TEXT("existing counter still updates when full"), G.Add(TEXT("c0"), 1));
	TMap<FString, int64> Parsed;
	int32 Version = 0;
	TestTrue(TEXT("full table round trip"), FRixeCareerSave::Parse(FRixeCareerSave::Serialize(G.Counters), Parsed, Version));
	TestEqual(TEXT("round trip size"), Parsed.Num(), FRixeCareerSave::MaxCounters);
	TestFalse(TEXT("empty text"), FRixeCareerSave::Parse(TEXT(""), Parsed, Version));
	TestFalse(TEXT("header only"), FRixeCareerSave::Parse(TEXT("RIXE-CAREER 1\n"), Parsed, Version));
	int64 V = 0;
	TestFalse(TEXT("negative value refused"), FRixeCareerSave::ParseValue(TEXT("-5"), V));
	TestFalse(TEXT("decimal value refused"), FRixeCareerSave::ParseValue(TEXT("1.5"), V));
	TestFalse(TEXT("exponent value refused"), FRixeCareerSave::ParseValue(TEXT("1e3"), V));
	TestFalse(TEXT("19 digits refused"), FRixeCareerSave::ParseValue(TEXT("1000000000000000000"), V));
	TestTrue(TEXT("plain digits"), FRixeCareerSave::ParseValue(TEXT("0042"), V) && V == 42);

	// Through the profile: counters in the export code, friend names that look like career parts, reset.
	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(RixeProfileTestRoot());	// never the profile of this project
	P->ResetAllData();
	const FString Id = TEXT("0123456789abcdef0123456789abcdef");
	FString Note;
	P->AddFriend(TEXT("#v1"), Id, Note);
	TestTrue(TEXT("counter added"), P->AddToCounter(TEXT("xp"), 150));
	TestFalse(TEXT("invalid counter name refused"), P->AddToCounter(TEXT("a;b"), 1));
	const FString Export = P->ExportCode();
	TestTrue(TEXT("export carries the career"), Export.Contains(TEXT(";#v1;#xp=150")));
	P->ResetAllData();
	TestEqual(TEXT("reset clears counters"), P->GetCounter(TEXT("xp")), (int64)0);
	TestFalse(TEXT("reset removes Career.txt"), IFileManager::Get().FileExists(*FPaths::Combine(RixeProfileTestRoot(), TEXT("RixeLocal"), TEXT("Career.txt"))));
	TestTrue(TEXT("import"), P->ImportCode(Export, Note));
	TestEqual(TEXT("import restores xp"), P->GetCounter(TEXT("xp")), (int64)150);
	TestTrue(TEXT("a friend named like a career part survives"), P->GetFriendNames().Contains(TEXT("#v1")));
	TestTrue(TEXT("import note mentions the progression"), Note.Contains(TEXT("Progression")));
	P->AddToCounter(TEXT("kills"), 7);
	TestTrue(TEXT("an old code without career keeps the counters"), P->ImportCode(FString::Printf(TEXT("RIXE1;%s"), *Id), Note));
	TestEqual(TEXT("xp kept"), P->GetCounter(TEXT("xp")), (int64)150);
	TestTrue(TEXT("a career code replaces the counters"), P->ImportCode(FString::Printf(TEXT("RIXE1;%s;#v1;#xp=5;#bad name=3;#neg=-4;#dec=1.5;#xp=9"), *Id), Note));
	TestEqual(TEXT("first valid xp wins"), P->GetCounter(TEXT("xp")), (int64)5);
	TestEqual(TEXT("replaced: kills gone"), P->GetCounter(TEXT("kills")), (int64)0);
	TestEqual(TEXT("invalid tokens skipped"), P->GetCounterNames().Num(), 1);
	P->HandleChatCommand(TEXT("/profil stats"), Note);
	TestTrue(TEXT("stats command lists the counters"), Note.Contains(TEXT("xp=5")));
	P->ResetAllData();
	P->HandleChatCommand(TEXT("/profil stats"), Note);
	TestTrue(TEXT("stats command with nothing saved"), Note.Contains(TEXT("Aucune")));

	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeProfileDamagedFilesTest, "RIXE.LocalProfile.DamagedFiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeProfileDamagedFilesTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::Combine(RixeProfileTestRoot(), TEXT("RixeLocal"));
	const FString ProfileFile = FPaths::Combine(Dir, TEXT("Profile.txt"));
	const FString ProfileBak = FPaths::Combine(Dir, TEXT("Profile.bak"));
	const FString FriendsFile = FPaths::Combine(Dir, TEXT("Friends.txt"));
	auto Count = [&Dir](const TCHAR* Pattern)
	{
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *FPaths::Combine(Dir, Pattern), true, false);
		return Found.Num();
	};
	const FString A = TEXT("0123456789abcdef0123456789abcdef");
	const FString B = TEXT("fedcba9876543210fedcba9876543210");

	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(RixeProfileTestRoot());	// never the profile of this project
	P->ResetAllData();
	const FString Id1 = P->GetLocalId();
	FString Note;
	P->AddFriend(TEXT("Alice"), A, Note);
	P->AddFriend(TEXT("Bob"), B, Note);
	TestTrue(TEXT("Profile.bak exists after saves"), IFileManager::Get().FileExists(*ProfileBak));

	// Profile.txt damaged, Profile.bak valid: same identity back, damaged file kept.
	FFileHelper::SaveStringToFile(TEXT("not an id"), *ProfileFile);
	P->ReloadFromDisk();
	TestEqual(TEXT("identity restored from the backup"), P->GetLocalId(), Id1);
	TestEqual(TEXT("friends untouched"), P->GetFriendNames().Num(), 2);
	TestEqual(TEXT("damaged Profile.txt kept"), Count(TEXT("Profile.corrupt-*.txt")), 1);
	FString Check;
	TestTrue(TEXT("Profile.txt rewritten with the restored id"), FFileHelper::LoadFileToString(Check, *ProfileFile) && Check.TrimStartAndEnd() == Id1);

	// Both damaged: a new identity, but every damaged file is kept and the friends are not lost.
	FFileHelper::SaveStringToFile(TEXT("garbage"), *ProfileFile);
	FFileHelper::SaveStringToFile(TEXT("garbage"), *ProfileBak);
	P->ReloadFromDisk();
	TestNotEqual(TEXT("a new identity when nothing valid is left"), P->GetLocalId(), Id1);
	TestEqual(TEXT("32 hex digits"), P->GetLocalId().Len(), 32);
	TestEqual(TEXT("friends kept"), P->GetFriendNames().Num(), 2);
	TestEqual(TEXT("the damaged Profile.txt was kept too"), Count(TEXT("Profile.corrupt-*.txt")), 2);

	// Friends.txt with one damaged line: valid lines kept, a copy of the damaged file kept.
	FFileHelper::SaveStringToFile(FString::Printf(TEXT("%s\tAlice\njunk line\n"), *A), *FriendsFile);
	P->ReloadFromDisk();
	TestEqual(TEXT("valid friend line kept"), P->GetFriendNames().Num(), 1);
	TestEqual(TEXT("copy of the damaged Friends.txt kept"), Count(TEXT("Friends.corrupt-*.txt")), 1);

	// Friends.txt completely damaged: friends come back from Friends.bak.
	FFileHelper::SaveStringToFile(TEXT("garbage\n"), *FriendsFile);
	P->ReloadFromDisk();
	TestEqual(TEXT("friends restored from Friends.bak"), P->GetFriendNames().Num(), 2);
	TestEqual(TEXT("second damaged Friends.txt kept"), Count(TEXT("Friends.corrupt-*.txt")), 2);

	// Nothing damaged: a plain reload changes nothing and keeps no extra file.
	const FString IdNow = P->GetLocalId();
	P->ReloadFromDisk();
	TestEqual(TEXT("clean reload keeps the identity"), P->GetLocalId(), IdNow);
	TestEqual(TEXT("clean reload keeps no extra damaged copy"), Count(TEXT("Friends.corrupt-*.txt")), 2);

	P->ResetAllData();	// removes the damaged copies too (the whole folder)
	TestEqual(TEXT("reset removes the damaged copies"), Count(TEXT("*.corrupt-*")), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeProfileBackupFolderTest, "RIXE.LocalProfile.BackupFolder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeProfileBackupFolderTest::RunTest(const FString& Parameters)
{
	// External folder with a space in its name, outside Saved/RixeLocal. Deleted at the end.
	const FString Ext = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeBackupTest"), TEXT("Mes sauvegardes")));
	IFileManager::Get().DeleteDirectory(*FPaths::GetPath(Ext), false, true);
	IFileManager::Get().MakeDirectory(*Ext, true);
	auto CountBackups = [&Ext]()
	{
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *FPaths::Combine(Ext, TEXT("RIXE-Backup-*.rixe")), true, false);
		return Found.Num();
	};
	const FString A = TEXT("0123456789abcdef0123456789abcdef");
	const FString B = TEXT("fedcba9876543210fedcba9876543210");
	const FString Pass = TEXT("motdepasse1");

	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeResetTest"))));	// keep the real logs/settings
	P->ResetAllData();
	FString Note, File;

	TestFalse(TEXT("backup without a folder refused"), P->BackupToFolder(Pass, File, Note));
	TestFalse(TEXT("restore without a folder refused"), P->RestoreFromBackup(Pass, FString(), Note));
	TestFalse(TEXT("relative folder refused"), P->SetBackupFolder(TEXT("Sauvegardes"), Note));
	TestFalse(TEXT("missing folder refused"), P->SetBackupFolder(Ext + TEXT("/absent"), Note));
	const FString Inside = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeResetTest"), TEXT("RixeLocal"), TEXT("sub")));
	IFileManager::Get().MakeDirectory(*Inside, true);
	TestFalse(TEXT("folder inside the game data refused"), P->SetBackupFolder(Inside, Note));
	TestTrue(TEXT("no folder after refusals"), P->GetBackupFolder().IsEmpty());

	// Chat command keeps the spaces of the path and accepts quotes.
	TestTrue(TEXT("/profil dossier handled"), P->HandleChatCommand(FString::Printf(TEXT("/profil dossier \"%s\""), *Ext), Note));
	TestEqual(TEXT("folder set from chat"), P->GetBackupFolder(), Ext);
	TestTrue(TEXT("the note warns about sync services"), Note.Contains(TEXT("synchronisé")));
	P->ReloadFromDisk();
	TestEqual(TEXT("folder remembered after reload"), P->GetBackupFolder(), Ext);

	TestFalse(TEXT("short passphrase refused"), P->BackupToFolder(TEXT("court"), File, Note));
	TestEqual(TEXT("nothing written on refusal"), CountBackups(), 0);

	const FString Id1 = P->GetLocalId();
	P->AddFriend(TEXT("Alice"), A, Note);
	P->AddToCounter(TEXT("xp"), 40);
	TestTrue(TEXT("first backup"), P->BackupToFolder(Pass, File, Note));
	FString Content;
	TestTrue(TEXT("backup file is encrypted"), FFileHelper::LoadFileToString(Content, *File) && Content.StartsWith(TEXT("RIXE2:")) && !Content.Contains(Id1));

	P->AddFriend(TEXT("Bob"), B, Note);
	P->AddToCounter(TEXT("xp"), 2);
	TestTrue(TEXT("second backup from chat"), P->HandleChatCommand(FString::Printf(TEXT("/profil sauvegarder %s"), *Pass), Note) && P->FinishSecureJob(&Note));
	TestEqual(TEXT("two backups (a backup in the same second gets a -2 suffix)"), CountBackups(), 2);

	// Reset: local data gone, external backups kept.
	P->HandleChatCommand(TEXT("/profil effacer confirmer"), Note);
	TestTrue(TEXT("reset note mentions external backups"), Note.Contains(TEXT("dossier externe")));
	TestNotEqual(TEXT("new id after reset"), P->GetLocalId(), Id1);
	TestTrue(TEXT("folder setting forgotten"), P->GetBackupFolder().IsEmpty());
	TestEqual(TEXT("external backups kept"), CountBackups(), 2);

	TestTrue(TEXT("folder chosen again"), P->SetBackupFolder(Ext, Note));
	const FString IdAfterReset = P->GetLocalId();
	TestFalse(TEXT("wrong passphrase refused"), P->RestoreFromBackup(TEXT("mauvaismdp"), FString(), Note));
	TestEqual(TEXT("nothing changed on wrong passphrase"), P->GetLocalId(), IdAfterReset);

	TestTrue(TEXT("restore newest from chat"), P->HandleChatCommand(FString::Printf(TEXT("/profil restaurer %s"), *Pass), Note) && P->FinishSecureJob(&Note));
	TestEqual(TEXT("id restored"), P->GetLocalId(), Id1);
	TestEqual(TEXT("newest backup has two friends"), P->GetFriendNames().Num(), 2);
	TestEqual(TEXT("newest backup has xp 42"), P->GetCounter(TEXT("xp")), (int64)42);

	TestTrue(TEXT("restore a named older file"), P->RestoreFromBackup(Pass, FPaths::GetCleanFilename(File), Note));
	TestEqual(TEXT("older backup has one friend"), P->GetFriendNames().Num(), 1);
	TestEqual(TEXT("older backup has xp 40"), P->GetCounter(TEXT("xp")), (int64)40);

	FFileHelper::SaveStringToFile(TEXT("RIXE2:abc"), *FPaths::Combine(Ext, TEXT("broken.rixe")));
	TestFalse(TEXT("damaged backup refused"), P->RestoreFromBackup(Pass, TEXT("broken.rixe"), Note));
	TestEqual(TEXT("nothing changed on a damaged backup"), P->GetFriendNames().Num(), 1);
	TestFalse(TEXT("missing file refused"), P->RestoreFromBackup(Pass, TEXT("absent.rixe"), Note));

	TestTrue(TEXT("/profil dossier aucun forgets the folder"), P->HandleChatCommand(TEXT("/profil dossier aucun"), Note) && P->GetBackupFolder().IsEmpty());
	TestEqual(TEXT("forgetting keeps the files"), CountBackups(), 2);

	P->ResetAllData();
	IFileManager::Get().DeleteDirectory(*FPaths::GetPath(Ext), false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFullResetTest, "RIXE.LocalProfile.FullReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeFullResetTest::RunTest(const FString& Parameters)
{
	// Live list: every managed location is under this PC's Saved folder, graphics settings included.
	{
		URixeLocalProfileSubsystem* Live = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
		const FString Saved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
		const TArray<FString> L = Live->GetManagedDataLocations();
		TestEqual(TEXT("managed locations besides RixeLocal"), L.Num(), 33 + 6 * 2); // no id loaded: Guest records and .tmp files
		bool bAllUnder = true;
		for (const FString& Path : L)
		{
			bAllUnder &= FPaths::IsUnderDirectory(Path, Saved);
		}
		TestTrue(TEXT("all under Saved"), bAllUnder);
		TestTrue(TEXT("graphics settings file listed"), L.ContainsByPredicate([](const FString& Path) { return Path.EndsWith(TEXT("GameUserSettings.ini")); }));
	}

	// Stand-in Saved folder with one file at every managed location, plus files the reset must not touch.
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeResetTest")));
	const FString Ext = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeResetTestExternal")));
	IFileManager::Get().DeleteDirectory(*Root, false, true);
	IFileManager::Get().DeleteDirectory(*Ext, false, true);
	IFileManager::Get().MakeDirectory(*Ext, true);

	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(Root);
	P->ResetAllData();
	FString Note, File;
	P->AddFriend(TEXT("Alice"), TEXT("0123456789abcdef0123456789abcdef"), Note);
	P->AddToCounter(TEXT("xp"), 5);
	TestTrue(TEXT("backup folder set"), P->SetBackupFolder(Ext, Note));
	TestTrue(TEXT("external backup written"), P->BackupToFolder(TEXT("motdepasse1"), File, Note));
	const FString OldId = P->GetLocalId();

	const FString Platform = ANSI_TO_TCHAR(FPlatformProperties::PlatformName());
	const TArray<FString> Planted = {
		FPaths::Combine(Root, TEXT("RixeSafety"), TEXT("Blocked.txt")),
		FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeReglages.sav")),
		FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeCrosshair.sav")),
		FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeChoixMenu.sav")),
		FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeRadar.sav")),
		FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeReglages.sav.bak")),
		FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeCrosshair.sav.bak")),
		FPaths::Combine(Root, TEXT("RixeEpic.txt")),
		FPaths::Combine(Root, TEXT("Config"), Platform, TEXT("GameUserSettings.ini")),
		FPaths::Combine(Root, TEXT("Crashes"), TEXT("UECC-1"), TEXT("CrashContext.runtime-xml")),
		FPaths::Combine(Root, TEXT("Logs"), TEXT("fps.log")),
		FPaths::Combine(Root, TEXT("Logs"), TEXT("fps-backup-2026.12.09-10.00.00.log")),
	};
	const TArray<FString> Untouched = {
		FPaths::Combine(Root, TEXT("SaveGames"), TEXT("AutreJeu.sav")),
		FPaths::Combine(Root, TEXT("Config"), Platform, TEXT("Engine.ini")),
	};
	for (const FString& Path : Planted)
	{
		FFileHelper::SaveStringToFile(TEXT("donnees"), *Path);
	}
	for (const FString& Path : Untouched)
	{
		FFileHelper::SaveStringToFile(TEXT("autre"), *Path);
	}

	TestTrue(TEXT("confirmed chat reset handled"), P->HandleChatCommand(TEXT("/profil effacer confirmer"), Note));
	TestTrue(TEXT("note says everything was erased"), Note.Contains(TEXT("Toutes vos données")));
	TestTrue(TEXT("note names what is not erased"), Note.Contains(TEXT("dossier externe")));
	for (const FString& Path : Planted)
	{
		TestFalse(*FString::Printf(TEXT("deleted: %s"), *Path), IFileManager::Get().FileExists(*Path));
	}
	TestFalse(TEXT("crash folder deleted"), IFileManager::Get().DirectoryExists(*FPaths::Combine(Root, TEXT("Crashes"))));
	for (const FString& Path : Untouched)
	{
		TestTrue(*FString::Printf(TEXT("kept: %s"), *Path), IFileManager::Get().FileExists(*Path));
	}
	TestNotEqual(TEXT("new id"), P->GetLocalId(), OldId);
	TestEqual(TEXT("no friends"), P->GetFriendNames().Num(), 0);
	TestEqual(TEXT("no career"), P->GetCounter(TEXT("xp")), (int64)0);
	TestTrue(TEXT("backup folder setting forgotten"), P->GetBackupFolder().IsEmpty());
	TestTrue(TEXT("external backup kept"), IFileManager::Get().FileExists(*File));
	TestFalse(TEXT("no log cleanup flag in test mode"), IFileManager::Get().FileExists(*FPaths::Combine(Root, TEXT("RixeLocal"), TEXT("LogCleanupPending.txt"))));

	P->ResetAllData();
	IFileManager::Get().DeleteDirectory(*Root, false, true);
	IFileManager::Get().DeleteDirectory(*Ext, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixePseudonymServersTest, "RIXE.LocalProfile.PseudonymAndServers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixePseudonymServersTest::RunTest(const FString& Parameters)
{
	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeResetTest"))));
	P->ResetAllData();
	FString Note;

	TestTrue(TEXT("no pseudonym at first"), P->GetPseudonym().IsEmpty());
	TestTrue(TEXT("code uses the given name"), P->MakeFriendCode(TEXT("Moi")).StartsWith(TEXT("Moi~")));
	TestFalse(TEXT("separators only is refused"), P->SetPseudonym(TEXT(" ~; "), Note));
	TestTrue(TEXT("set by chat"), P->HandleChatCommand(TEXT("/profil pseudo Lulu~;"), Note));
	TestEqual(TEXT("separators removed"), P->GetPseudonym(), FString(TEXT("Lulu")));
	TestTrue(TEXT("the pseudonym wins in the code"), P->MakeFriendCode(TEXT("Moi")).StartsWith(TEXT("Lulu~")));

	TestFalse(TEXT("name required"), P->AddServer(TEXT(" "), TEXT("203.0.113.5"), Note));
	TestFalse(TEXT("bad address refused"), P->AddServer(TEXT("Club"), TEXT("exemple.test"), Note));
	TestTrue(TEXT("add"), P->AddServer(TEXT("Club"), TEXT(" 203.0.113.5 "), Note));
	TestEqual(TEXT("default port"), P->GetServers()[0].Value, FString(TEXT("203.0.113.5:7777")));
	TestTrue(TEXT("same name replaces the address"), P->AddServer(TEXT("club"), TEXT("203.0.113.9:7800"), Note));
	TestEqual(TEXT("still one server"), P->GetServers().Num(), 1);
	TestFalse(TEXT("unknown server not joined"), P->JoinServer(TEXT("Autre"), Note));
	TestFalse(TEXT("no join without a player"), P->JoinServer(TEXT("Club"), Note));

	P->ReloadFromDisk();
	TestEqual(TEXT("pseudonym survives a reload"), P->GetPseudonym(), FString(TEXT("Lulu")));
	TestTrue(TEXT("server survives a reload"), P->GetServers().Num() == 1 && P->GetServers()[0].Value == TEXT("203.0.113.9:7800"));

	const TSharedRef<SRixeConnectPanel> Panel = SNew(SRixeConnectPanel).Profile(P);
	TestEqual(TEXT("one row"), Panel->NumServerRows(), 1);
	TestTrue(TEXT("add from the screen"), Panel->AddServer(TEXT("Deux"), TEXT("192.168.1.20")));
	TestEqual(TEXT("two rows"), Panel->NumServerRows(), 2);
	TestFalse(TEXT("the status never shows an address"), Panel->GetStatus().Contains(TEXT("192.168")));
	Panel->RemoveServer(TEXT("Deux"));
	TestEqual(TEXT("row removed"), Panel->NumServerRows(), 1);
	TestTrue(TEXT("remove"), P->RemoveServer(TEXT("CLUB")));
	TestEqual(TEXT("none left"), P->GetServers().Num(), 0);

	P->ResetAllData();
	TestTrue(TEXT("reset forgets the pseudonym"), P->GetPseudonym().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCompleteExportTest, "RIXE.LocalProfile.CompleteExport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCompleteExportTest::RunTest(const FString& Parameters)
{
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeExportTest")));
	IFileManager::Get().DeleteDirectory(*Root, false, true);
	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(Root);
	P->ResetAllData();
	FString Note;
	P->SetPseudonym(TEXT("Lulu"), Note);
	P->AddServer(TEXT("Club"), TEXT("203.0.113.5"), Note);
	const FString Id = P->GetLocalId();

	const FString Blocks = FPaths::Combine(Root, TEXT("RixeSafety"), TEXT("Blocked.txt"));
	const FString Crosshair = FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeCrosshair.sav"));
	const FString Settings = FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeReglages.sav"));
	const FString Graphics = FPaths::Combine(Root, TEXT("RixeLocal"), TEXT("graphics.json"));
	FFileHelper::SaveStringToFile(TEXT("toxique\t\n"), *Blocks);
	// Imported settings files must be real saves of the class the game loads: build them with the engine.
	auto SaveBytes = [](UClass* Class)
	{
		TArray<uint8> Bytes;
		UGameplayStatics::SaveGameToMemory(UGameplayStatics::CreateSaveGameObject(Class), Bytes);
		return Bytes;
	};
	UClass* SettingsClass = LoadClass<USaveGame>(nullptr, TEXT("/Game/Rixe/Blueprints/BP_RixeSaveSettings.BP_RixeSaveSettings_C"));
	if (!TestNotNull(TEXT("settings save class (path used by the import check)"), SettingsClass))
	{
		return false;
	}
	const TArray<uint8> CrosshairBytes = SaveBytes(URixeCrosshairSave::StaticClass());
	const TArray<uint8> SettingsBytes = SaveBytes(SettingsClass);
	const FString Menu = FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeChoixMenu.sav"));
	const FString Radar = FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeRadar.sav"));
	const TArray<uint8> MenuBytes = SaveBytes(URixeMenuChoices::StaticClass());
	const TArray<uint8> RadarBytes = SaveBytes(URixeRadarPrefs::StaticClass());
	FFileHelper::SaveArrayToFile(MenuBytes, *Menu);
	FFileHelper::SaveArrayToFile(RadarBytes, *Radar);
	FFileHelper::SaveArrayToFile(CrosshairBytes, *Crosshair);
	FFileHelper::SaveArrayToFile(SettingsBytes, *Settings);
	FFileHelper::SaveStringToFile(TEXT("{\"v\":1}"), *Graphics);

	// The keys the player changed: live settings, not a file.
	UEnhancedInputUserSettings* Keys = NewObject<UEnhancedInputUserSettings>();
	Keys->Initialize(NewObject<ULocalPlayer>(GEngine));
	const FString DefaultKeys = RixeKeyBindings::WriteChanges(*Keys);
	const FString ChangedKeys = DefaultKeys + TEXT("\nJump\t0\tP");
	TestEqual(TEXT("a key is changed"), RixeKeyBindings::ReadChanges(*Keys, ChangedKeys), 0);
	P->SetKeySettingsForTests(Keys);

	TArray<uint8> Oversized;
	Oversized.SetNumZeroed(64 * 1024 + 1);
	TestTrue(TEXT("plant oversized section"), FFileHelper::SaveArrayToFile(Oversized, *Blocks));
	TestFalse(TEXT("oversized section not exported"), P->ExportCode().Contains(TEXT("@blocages:")));
	FFileHelper::SaveStringToFile(TEXT("toxique\t\n"), *Blocks);

	const FString Plain = P->ExportCode();
	TestFalse(TEXT("plain code carries no keys"), Plain.Contains(TEXT("@touches:")));
	TestTrue(TEXT("plain code carries blocks and servers"), Plain.Contains(TEXT("@blocages:")) && Plain.Contains(TEXT("@serveurs:")));
	TestFalse(TEXT("plain code carries no settings"), Plain.Contains(TEXT("@viseur:")) || Plain.Contains(TEXT("@reglages:")) || Plain.Contains(TEXT("@graphismes:")) || Plain.Contains(TEXT("@menu:")) || Plain.Contains(TEXT("@radar:")));
	const FString Secret = P->ExportEncryptedCode(TEXT("motdepasse1"));

	auto Wipe = [&]()
	{
		P->ResetAllData();
		for (const FString& Path : { Blocks, Crosshair, Settings, Graphics, Menu, Radar })
		{
			IFileManager::Get().Delete(*Path, false, true, true);
		}
		RixeKeyBindings::ResetAll(*Keys);
	};
	auto Read = [](const FString& Path)
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *Path);
		return Text;
	};
	auto ReadBytes = [](const FString& Path)
	{
		TArray<uint8> Bytes;
		FFileHelper::LoadFileToArray(Bytes, *Path);
		return Bytes;
	};

	Wipe();
	TestTrue(TEXT("encrypted import"), P->ImportEncryptedCode(Secret, TEXT("motdepasse1"), Note));
	TestEqual(TEXT("id"), P->GetLocalId(), Id);
	TestEqual(TEXT("pseudonym"), P->GetPseudonym(), FString(TEXT("Lulu")));
	TestTrue(TEXT("server"), P->GetServers().Num() == 1 && P->GetServers()[0].Key == TEXT("Club"));
	TestEqual(TEXT("blocks"), Read(Blocks), FString(TEXT("toxique\t\n")));
	TestTrue(TEXT("crosshair"), ReadBytes(Crosshair) == CrosshairBytes);
	TestTrue(TEXT("settings"), ReadBytes(Settings) == SettingsBytes);
	TestTrue(TEXT("menu choices"), ReadBytes(Menu) == MenuBytes);
	TestTrue(TEXT("radar preferences"), ReadBytes(Radar) == RadarBytes);
	TestEqual(TEXT("graphics"), Read(Graphics), FString(TEXT("{\"v\":1}")));
	TestTrue(TEXT("restart is asked"), Note.Contains(TEXT("Redémarrez")));
	TestEqual(TEXT("keys"), RixeKeyBindings::WriteChanges(*Keys), ChangedKeys);
	TestTrue(TEXT("nine files and the keys, nothing refused"), Note.Contains(TEXT("Fichiers restaurés : 9.")) && !Note.Contains(TEXT("ignor")));

	// A replaced file is kept next to the new one.
	FFileHelper::SaveStringToFile(TEXT("autre\t\n"), *Blocks);
	P->ImportEncryptedCode(Secret, TEXT("motdepasse1"), Note);
	TestEqual(TEXT("previous blocks kept"), Read(Blocks + TEXT(".bak")), FString(TEXT("autre\t\n")));

	// A save of another class, or a bare "GVAS" text, is refused: the engine would create an object of the class the header names.
	const FString SoundsPath = FPaths::Combine(Root, TEXT("SaveGames"), TEXT("RixeSounds.sav"));
	FFileHelper::SaveArrayToFile(CrosshairBytes, *SoundsPath);
	const FString WrongClass = P->ExportEncryptedCode(TEXT("motdepasse1"));
	IFileManager::Get().Delete(*SoundsPath, false, true, true);
	Wipe();
	TestTrue(TEXT("import with a wrong-class section still works"), P->ImportEncryptedCode(WrongClass, TEXT("motdepasse1"), Note));
	TestFalse(TEXT("wrong-class sounds file not written"), IFileManager::Get().FileExists(*SoundsPath));
	TestTrue(TEXT("right-class crosshair file written"), ReadBytes(Crosshair) == CrosshairBytes);
	TestTrue(TEXT("refused section reported"), Note.Contains(TEXT("ignor")));

	// An unencrypted code cannot plant settings; a bad, truncated or unknown section is ignored.
	Wipe();
	const FString Forged = FString::Printf(TEXT("RIXE1;%s;@viseur:8=R1ZBUy14eHg=;@blocages:99=dG94;@../x:3=dG94"), *Id);
	TestTrue(TEXT("profile still imported"), P->ImportCode(Forged, Note));
	TestFalse(TEXT("no settings from plain text"), IFileManager::Get().FileExists(*Crosshair));
	TestFalse(TEXT("truncated section ignored"), IFileManager::Get().FileExists(*Blocks));
	TestTrue(TEXT("ignored parts reported"), Note.Contains(TEXT("ignor")));
	TestEqual(TEXT("sections are not friends"), P->GetFriendNames().Num(), 0);
	const auto KeysPart = [](const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		return FString::Printf(TEXT(";@touches:%d=%s"), Utf8.Length(), *FBase64::Encode(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length()));
	};
	TestTrue(TEXT("a plain code with keys is imported"), P->ImportCode(TEXT("RIXE1;") + Id + KeysPart(ChangedKeys), Note));
	TestTrue(TEXT("without its keys, and says so"), RixeKeyBindings::WriteChanges(*Keys) == DefaultKeys && Note.Contains(TEXT("ignor")));
	FString Encrypted = RixeSecureExport::Encrypt(TEXT("RIXE1;") + Id + KeysPart(TEXT("autre chose")), TEXT("motdepasse1"));
	RixeKeyBindings::ReadChanges(*Keys, ChangedKeys);
	TestTrue(TEXT("a backup whose keys are damaged is imported"), P->ImportEncryptedCode(Encrypted, TEXT("motdepasse1"), Note));
	TestTrue(TEXT("the keys of the player stay, and it says so"), RixeKeyBindings::WriteChanges(*Keys) == ChangedKeys && Note.Contains(TEXT("ignor")));
	Encrypted = RixeSecureExport::Encrypt(TEXT("RIXE1;") + Id + TEXT(";#v1"), TEXT("motdepasse1"));
	TestTrue(TEXT("a backup made before the keys were in it is imported"), P->ImportEncryptedCode(Encrypted, TEXT("motdepasse1"), Note));
	TestTrue(TEXT("and leaves the keys alone"), RixeKeyBindings::WriteChanges(*Keys) == ChangedKeys && !Note.Contains(TEXT("ignor")));
	Encrypted = RixeSecureExport::Encrypt(TEXT("RIXE1;") + Id + KeysPart(DefaultKeys), TEXT("motdepasse1"));
	TestTrue(TEXT("the backup of a player with the default keys"), P->ImportEncryptedCode(Encrypted, TEXT("motdepasse1"), Note));
	TestEqual(TEXT("gives them back"), RixeKeyBindings::WriteChanges(*Keys), DefaultKeys);
	RixeKeyBindings::ReadChanges(*Keys, ChangedKeys);
	P->ResetAllGameData();
	TestEqual(TEXT("so does erasing everything"), RixeKeyBindings::WriteChanges(*Keys), DefaultKeys);

	// The local reset also removes the copies an import kept.
	FFileHelper::SaveStringToFile(TEXT("vieux"), *(Settings + TEXT(".bak")));
	TestTrue(TEXT("backup copy is a managed location"), P->GetManagedDataLocations().Contains(Settings + TEXT(".bak")));

	P->ResetAllData();
	IFileManager::Get().Delete(*Graphics, false, true, true);
	IFileManager::Get().DeleteDirectory(*Root, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSaveHeaderTest, "RIXE.LocalProfile.SaveHeaderAndSizeLimits",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSaveHeaderTest::RunTest(const FString& Parameters)
{
	// The header reader returns the class of a real save, and nothing for anything else, whatever the cut or the garbage.
	TArray<uint8> Real;
	UGameplayStatics::SaveGameToMemory(UGameplayStatics::CreateSaveGameObject(URixeCrosshairSave::StaticClass()), Real);
	FString Class;
	TestTrue(TEXT("real save read"), RixeSaveFile::ReadSaveClassName(Real, Class));
	TestEqual(TEXT("class path"), Class, URixeCrosshairSave::StaticClass()->GetPathName());

	// Only the header is read: the first accepted length is the end of the header, and every cut before it is refused.
	int32 HeaderEnd = 0;
	for (int32 Cut = 0; Cut <= Real.Num() && HeaderEnd == 0; ++Cut)
	{
		TArray<uint8> Part(Real.GetData(), Cut);
		FString Name;
		HeaderEnd = RixeSaveFile::ReadSaveClassName(Part, Name) ? Cut : 0;
	}
	TestTrue(TEXT("a header end is found, and it is short"), HeaderEnd > 40 && HeaderEnd < 2048);
	for (int32 Cut = HeaderEnd; Cut <= Real.Num(); ++Cut)
	{
		TArray<uint8> Part(Real.GetData(), Cut);
		FString Name;
		if (!RixeSaveFile::ReadSaveClassName(Part, Name) || Name != Class)
		{
			AddError(TEXT("header read changes with the body length"));
			break;
		}
	}

	TArray<uint8> Text;
	Text.Append(reinterpret_cast<const uint8*>("GVAS-viseur"), 11);
	TestFalse(TEXT("text starting with GVAS refused"), RixeSaveFile::ReadSaveClassName(Text, Class));
	TestFalse(TEXT("empty refused"), RixeSaveFile::ReadSaveClassName(TArray<uint8>(), Class));

	// Every byte changed in turn must never crash or read outside the buffer (the check itself is the test).
	for (int32 i = 0; i < Real.Num() && i < 512; ++i)
	{
		for (const uint8 Value : { uint8(0), uint8(0x7f), uint8(0xff) })
		{
			TArray<uint8> Bad = Real;
			Bad[i] = Value;
			FString Name;
			RixeSaveFile::ReadSaveClassName(Bad, Name);
		}
	}

	// UTF-16 engine branch name: accepted when well formed, refused otherwise. Synthetic headers, nothing is loaded.
	auto AddInt32 = [](TArray<uint8>& Out, int32 Value)
	{
		Out.Append(reinterpret_cast<const uint8*>(&Value), 4);
	};
	auto AddUnits = [](TArray<uint8>& Out, const TArray<uint16>& Units)
	{
		for (const uint16 Unit : Units)
		{
			Out.Add(uint8(Unit & 0xff));
			Out.Add(uint8(Unit >> 8));
		}
	};
	const FString SyntheticClass = TEXT("/Script/fps.Synthetic");
	// Everything up to the length of the branch name.
	auto MakeStart = [&](int32 Version)
	{
		TArray<uint8> Out;
		AddInt32(Out, 0x53415647);
		AddInt32(Out, Version);
		Out.AddZeroed((Version >= 3 ? 8 : 4) + 10);
		return Out;
	};
	auto MakeHeader = [&](int32 Version, int32 BranchLen, const TArray<uint16>& Branch, bool bWideClass = false)
	{
		TArray<uint8> Out = MakeStart(Version);
		AddInt32(Out, BranchLen);
		AddUnits(Out, Branch);
		AddInt32(Out, 3); // optimized custom versions
		AddInt32(Out, 1);
		Out.AddZeroed(20);
		const int32 ClassLen = SyntheticClass.Len() + 1;
		AddInt32(Out, bWideClass ? -ClassLen : ClassLen);
		for (int32 i = 0; i < ClassLen; ++i)
		{
			Out.Add(i < ClassLen - 1 ? uint8(SyntheticClass[i]) : uint8(0));
			if (bWideClass) { Out.Add(0); }
		}
		return Out;
	};

	TArray<uint16> LongestBranch;
	LongestBranch.Init(0x00e9, 1023);
	LongestBranch.Add(0);
	TArray<uint16> TooLongBranch = LongestBranch;
	TooLongBranch.Insert(0x00e9, 0);

	struct FBranchCase
	{
		const TCHAR* What;
		TArray<uint16> Units;
		bool bAccepted;
	};
	const TArray<FBranchCase> BranchCases = {
		{ TEXT("accented name"), { 0x2b, 0x2b, 0xe9, 0x74, 0xe9, 0 }, true },
		{ TEXT("units with a zero low byte"), { 0x0100, 0x4e00, 0 }, true },
		{ TEXT("surrogate pair"), { 0x61, 0xd83d, 0xde00, 0 }, true },
		{ TEXT("two surrogate pairs"), { 0xd800, 0xdc00, 0xdbff, 0xdfff, 0 }, true },
		{ TEXT("units next to the surrogate range"), { 0xd7ff, 0xe000, 0 }, true },
		{ TEXT("terminator only"), { 0 }, true },
		{ TEXT("longest name"), LongestBranch, true },
		{ TEXT("name over the limit"), TooLongBranch, false },
		{ TEXT("no terminator"), { 0x61, 0xe9, 0x62 }, false },
		{ TEXT("single unit, no terminator"), { 0x61 }, false },
		{ TEXT("last unit with a zero low byte"), { 0x61, 0x0100 }, false },
		{ TEXT("null inside"), { 0x61, 0, 0x62, 0 }, false },
		{ TEXT("null first"), { 0, 0x61, 0 }, false },
		{ TEXT("two terminators"), { 0x61, 0, 0 }, false },
		{ TEXT("high surrogate before the terminator"), { 0x61, 0xd83d, 0 }, false },
		{ TEXT("high surrogate as last unit"), { 0x61, 0xd83d }, false },
		{ TEXT("high surrogate before a letter"), { 0xd83d, 0x61, 0 }, false },
		{ TEXT("two high surrogates"), { 0xd83d, 0xd83d, 0xde00, 0 }, false },
		{ TEXT("low surrogate alone"), { 0x61, 0xde00, 0 }, false },
		{ TEXT("reversed pair"), { 0xde00, 0xd83d, 0 }, false },
	};
	for (const int32 Version : { 2, 3 })
	{
		for (const FBranchCase& Case : BranchCases)
		{
			FString Name;
			const bool bRead = RixeSaveFile::ReadSaveClassName(MakeHeader(Version, -Case.Units.Num(), Case.Units), Name);
			TestEqual(*FString::Printf(TEXT("UTF-16 branch, version %d: %s"), Version, Case.What), bRead, Case.bAccepted);
			TestEqual(*FString::Printf(TEXT("class after UTF-16 branch, version %d: %s"), Version, Case.What),
				Name, Case.bAccepted ? SyntheticClass : FString());
		}

		// Every cut is refused, in the middle of a unit too.
		const TArray<uint16> Accented = { 0x2b, 0xe9, 0xd83d, 0xde00, 0 };
		const TArray<uint8> Whole = MakeHeader(Version, -Accented.Num(), Accented);
		for (int32 Cut = 0; Cut < Whole.Num(); ++Cut)
		{
			FString Name;
			if (RixeSaveFile::ReadSaveClassName(TArray<uint8>(Whole.GetData(), Cut), Name))
			{
				AddError(FString::Printf(TEXT("UTF-16 header version %d accepted when cut at %d"), Version, Cut));
				break;
			}
		}

		// Lengths that do not match the data.
		FString Name;
		TArray<uint8> Short = MakeStart(Version);
		AddInt32(Short, -4);
		AddUnits(Short, { 0x61, 0xe9, 0 });
		TestFalse(TEXT("UTF-16 length past the end refused"), RixeSaveFile::ReadSaveClassName(Short, Name));
		TestFalse(TEXT("smallest int32 length refused"), RixeSaveFile::ReadSaveClassName(MakeHeader(Version, MIN_int32, { 0x61, 0 }), Name));
		TestFalse(TEXT("UTF-16 class name still refused"), RixeSaveFile::ReadSaveClassName(MakeHeader(Version, -2, { 0xe9, 0 }, true), Name));
	}

	// The real save with its branch name replaced by a UTF-16 one still gives its class.
	int32 RealVersion = 0, RealBranchLen = 0;
	if (TestTrue(TEXT("real save long enough"), Real.Num() > 30))
	{
		FMemory::Memcpy(&RealVersion, Real.GetData() + 4, 4);
		const int32 BranchAt = MakeStart(RealVersion).Num();
		FMemory::Memcpy(&RealBranchLen, Real.GetData() + BranchAt, 4);
		const int32 BranchBytes = RealBranchLen >= 0 ? RealBranchLen : -RealBranchLen * 2;
		const int32 AfterBranch = BranchAt + 4 + BranchBytes;
		if (TestTrue(TEXT("real branch name inside the save"), BranchBytes <= 2048 && AfterBranch < Real.Num()))
		{
			TArray<uint8> Wide(Real.GetData(), BranchAt);
			AddInt32(Wide, -3);
			AddUnits(Wide, { 0xe9, 0x74, 0 });
			Wide.Append(Real.GetData() + AfterBranch, Real.Num() - AfterBranch);
			FString Name;
			TestTrue(TEXT("real save with a UTF-16 branch read"), RixeSaveFile::ReadSaveClassName(Wide, Name));
			TestEqual(TEXT("class of the real save with a UTF-16 branch"), Name, URixeCrosshairSave::StaticClass()->GetPathName());
		}
	}

	// Oversized codes are refused before they are decoded.
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeSizeTest")));
	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(Root);
	P->ResetAllData();
	FString Note;
	const FString Huge = FString::ChrN(3 * 1024 * 1024, TEXT('A'));
	TestFalse(TEXT("oversized plain code refused"), P->ImportCode(TEXT("RIXE1;") + Huge, Note));
	TestTrue(TEXT("oversized plain code says so"), Note.Contains(TEXT("trop long")));
	TestFalse(TEXT("oversized encrypted code refused"), P->ImportEncryptedCode(TEXT("RIXE2:") + Huge, TEXT("motdepasse1"), Note));
	TestTrue(TEXT("oversized encrypted code says so"), Note.Contains(TEXT("trop long")));

	P->ResetAllData();
	IFileManager::Get().DeleteDirectory(*Root, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFriendsPanelTest, "RIXE.LocalProfile.FriendsPanel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeFriendsPanelTest::RunTest(const FString& Parameters)
{
	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(RixeProfileTestRoot());	// never the profile of this project
	P->ResetAllData();
	const FString A = TEXT("0123456789abcdef0123456789abcdef");
	int32 Closed = 0;
	const TSharedRef<SRixeFriendsPanel> Panel = SNew(SRixeFriendsPanel)
		.Profile(P)
		.DisplayName(TEXT("Moi"))
		.OnClose(FSimpleDelegate::CreateLambda([&Closed]() { ++Closed; }));

	TestEqual(TEXT("empty list"), Panel->NumRows(), 0);
	TestTrue(TEXT("add from a code"), Panel->SubmitCode(TEXT("  Alice~") + A + TEXT("  ")));
	TestEqual(TEXT("one row"), Panel->NumRows(), 1);
	TestTrue(TEXT("saved in the profile"), P->IsFriendId(A));
	TestFalse(TEXT("invalid code refused"), Panel->SubmitCode(TEXT("nimporte quoi")));
	TestFalse(TEXT("a reason is shown"), Panel->GetStatus().IsEmpty());
	TestFalse(TEXT("empty code refused"), Panel->SubmitCode(TEXT("   ")));
	TestFalse(TEXT("own code refused"), Panel->SubmitCode(P->MakeFriendCode(TEXT("Moi"))));
	TestFalse(TEXT("the status never shows the own id"), Panel->GetStatus().Contains(P->GetLocalId()));
	Panel->SubmitCode(TEXT("Alice~") + A);
	TestEqual(TEXT("same code twice stays one row"), Panel->NumRows(), 1);
	Panel->RemoveById(A);
	TestEqual(TEXT("row removed"), Panel->NumRows(), 0);
	TestFalse(TEXT("friend removed from the profile"), P->IsFriendId(A));
	Panel->OnPreviewKeyDown(FGeometry(), FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0));
	TestEqual(TEXT("Escape closes"), Closed, 1);

	P->ResetAllData();
	return true;
}

#endif
