// Automation test of the local zero-data profile and its /profil chat commands (no network, no EOS).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.LocalProfile; Quit" -nullrhi -unattended
// The test writes to and deletes <ProjectSaved>/RixeLocal, so run it on a development checkout, not on a PC whose
// profile you want to keep. The clipboard commands (/profil code, /profil exporter) are not exercised.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeLocalProfileSubsystem.h"
#include "RixeSecureExport.h"
#include "Engine/GameInstance.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLocalProfileCommandsTest, "RIXE.LocalProfile.ChatCommands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLocalProfileCommandsTest::RunTest(const FString& Parameters)
{
	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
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
	TestTrue(TEXT("add without code shows the usage"), Note.Contains(TEXT("Usage")));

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

#endif
