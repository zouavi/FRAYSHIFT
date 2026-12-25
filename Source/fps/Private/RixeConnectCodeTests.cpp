// Automation tests of the temporary connection code: format, invalid and expired codes, host admission, screen.
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.ConnectCode; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeConnectCode.h"
#include "RixeConnectPanel.h"
#include "RixePrivateCodeSubsystem.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"
#include "UObject/Package.h"

namespace RixeConnectTest
{
	static constexpr int64 Now = 1800000000;

	static RixeConnect::FInvite Sample()
	{
		RixeConnect::FInvite I;
		I.Address = (203u << 24) | (0u << 16) | (113u << 8) | 5u;	// 203.0.113.5 (documentation range)
		I.Port = 7777;
		I.Expiry = Now + 3600;
		I.Secret = 0x42;	// deliberately dull: the repository's secret scan flags random-looking values
		I.Version = RixeConnect::VersionTag(TEXT("0.1.0"));
		return I;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeConnectCodeFormatTest, "RIXE.ConnectCode.Format",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeConnectCodeFormatTest::RunTest(const FString& Parameters)
{
	using namespace RixeConnect;
	const FInvite In = RixeConnectTest::Sample();
	const FString Code = Encode(In);
	TestTrue(TEXT("starts with RIXE-"), Code.StartsWith(TEXT("RIXE-")));
	TestEqual(TEXT("fixed length: prefix and 8 groups of 5"), Code.Len(), 4 + 8 * 6);
	TestFalse(TEXT("no readable address"), Code.Contains(TEXT(".")) || Code.Contains(TEXT(":")));
	TestTrue(TEXT("recognised as a code"), LooksLikeConnectCode(Code));
	TestTrue(TEXT("the join field of the menu takes it as a code"), URixePrivateCodeSubsystem::LooksLikeCode(Code));

	FInvite Out;
	TestTrue(TEXT("decodes"), Decode(Code, Out) == EDecode::Ok);
	TestTrue(TEXT("same content"), Out.Address == In.Address && Out.Port == In.Port && Out.Expiry == In.Expiry
		&& Out.Secret == In.Secret && Out.Version == In.Version);
	TestTrue(TEXT("lower case, spaces and line breaks accepted"),
		Decode(TEXT("  ") + Code.ToLower().Replace(TEXT("-"), TEXT(" ")) + TEXT("\r\n"), Out) == EDecode::Ok);

	TestTrue(TEXT("empty text is not a code"), Decode(TEXT(""), Out) == EDecode::NotACode);
	TestTrue(TEXT("an address is not a code"), Decode(TEXT("192.168.1.10:7777"), Out) == EDecode::NotACode);
	TestFalse(TEXT("an address is not taken for a code"), LooksLikeConnectCode(TEXT("192.168.1.10:7777")));
	TestFalse(TEXT("a short host name is not taken for a code"), LooksLikeConnectCode(TEXT("rixe-pc")));
	TestTrue(TEXT("a truncated code is damaged"), Decode(Code.LeftChop(3), Out) == EDecode::Damaged);
	TestTrue(TEXT("a truncated code is still not taken for an address"), LooksLikeConnectCode(Code.LeftChop(3)));
	TestTrue(TEXT("an extra symbol is damaged"), Decode(Code + TEXT("A"), Out) == EDecode::Damaged);
	TestTrue(TEXT("a symbol outside the alphabet is damaged"), Decode(Code.LeftChop(1) + TEXT("0"), Out) == EDecode::Damaged);

	// Every single mistyped symbol is caught by the check sum.
	int32 Accepted = 0;
	for (int32 i = 5; i < Code.Len(); ++i)
	{
		if (Code[i] != TEXT('-'))
		{
			FString Typo = Code;
			Typo[i] = Code[i] == TEXT('A') ? TEXT('B') : TEXT('A');
			Accepted += Decode(Typo, Out) == EDecode::Ok ? 1 : 0;
		}
	}
	TestEqual(TEXT("no mistyped code is accepted"), Accepted, 0);

	FInvite Bad = In;
	Bad.Address = 0;
	TestTrue(TEXT("address 0.0.0.0 refused"), Decode(Encode(Bad), Out) == EDecode::Damaged);
	Bad = In;
	Bad.Port = 0;
	TestTrue(TEXT("port 0 refused"), Decode(Encode(Bad), Out) == EDecode::Damaged);

	uint32 Address = 0;
	uint16 Port = 0;
	TestTrue(TEXT("address without a port takes the default"), ParseEndpoint(TEXT(" 203.0.113.5 "), 7777, Address, Port));
	TestTrue(TEXT("parsed values"), Address == In.Address && Port == 7777);
	TestTrue(TEXT("address with a port"), ParseEndpoint(TEXT("203.0.113.5:7800"), 7777, Address, Port) && Port == 7800);
	for (const TCHAR* Wrong : { TEXT(""), TEXT("abc"), TEXT("1.2.3"), TEXT("1.2.3.4.5"), TEXT("256.1.1.1"), TEXT("1..2.3"),
		TEXT("0.0.0.0"), TEXT("224.0.0.1"), TEXT("255.255.255.255"), TEXT("1.2.3.4:0"), TEXT("1.2.3.4:70000"), TEXT("1.2.3.4:x") })
	{
		TestFalse(FString::Printf(TEXT("refused address '%s'"), Wrong), ParseEndpoint(Wrong, 7777, Address, Port));
	}
	TestTrue(TEXT("192.168.x is local only"), ParseEndpoint(TEXT("192.168.1.2"), 7777, Address, Port) && IsLocalOnly(Address));
	TestFalse(TEXT("a public address is not local only"), IsLocalOnly(In.Address));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeConnectCodeJoinTest, "RIXE.ConnectCode.JoinChecks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeConnectCodeJoinTest::RunTest(const FString& Parameters)
{
	using namespace RixeConnect;
	const int64 Now = RixeConnectTest::Now;
	FInvite In = RixeConnectTest::Sample();
	FInvite Out;
	TestTrue(TEXT("a fresh code is usable"), CheckForJoin(Encode(In), TEXT("0.1.0"), Now, Out).IsEmpty());
	TestTrue(TEXT("another version is refused"), CheckForJoin(Encode(In), TEXT("0.2.0"), Now, Out).Contains(TEXT("Version")));
	TestTrue(TEXT("expired is refused"), CheckForJoin(Encode(In), TEXT("0.1.0"), In.Expiry + ClockSkewSeconds + 1, Out).Contains(TEXT("expiré")));
	TestTrue(TEXT("a small clock difference is tolerated"), CheckForJoin(Encode(In), TEXT("0.1.0"), In.Expiry + 60, Out).IsEmpty());
	TestFalse(TEXT("garbage is refused"), CheckForJoin(TEXT("bonjour"), TEXT("0.1.0"), Now, Out).IsEmpty());
	TestFalse(TEXT("damaged is refused"), CheckForJoin(Encode(In).LeftChop(1), TEXT("0.1.0"), Now, Out).IsEmpty());

	const FString URL = TravelURL(In, TEXT("Joueur-1234"), TEXT("00000000000000aa"));
	TestEqual(TEXT("travel URL"), URL, FString(TEXT("203.0.113.5:7777?Name=Joueur-1234?RixeKey=0000000000000042?RixeSeat=00000000000000aa")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeConnectGateTest, "RIXE.ConnectCode.HostAdmission",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeConnectGateTest::RunTest(const FString& Parameters)
{
	using namespace RixeConnect;
	const int64 Now = RixeConnectTest::Now;
	const FInvite In = RixeConnectTest::Sample();
	auto Login = [&In](const TCHAR* Seat)
	{
		const FString URL = TravelURL(In, TEXT("Joueur-1"), Seat);
		return URL.Mid(URL.Find(TEXT("?")));
	};
	const TCHAR* A = TEXT("000000000000000a");
	const TCHAR* B = TEXT("000000000000000b");
	const TCHAR* C = TEXT("000000000000000c");

	FRixeConnectGate Gate;
	TestTrue(TEXT("public game: joining by address works"), Gate.Admit(TEXT("?Name=Bob"), Now).IsEmpty());
	TestEqual(TEXT("no code created: refused"), Gate.Admit(Login(A), Now), FString(RefusedRevoked));

	Gate.Open(In.Secret, In.Expiry, 2);
	TestEqual(TEXT("private game: an address alone is refused"), Gate.Admit(TEXT("?Name=Bob"), Now), FString(RefusedPrivate));
	TestEqual(TEXT("still private after expiry"), Gate.Admit(TEXT("?Name=Bob"), In.Expiry + 10), FString(RefusedPrivate));
	TestEqual(TEXT("wrong secret"), Gate.Admit(TEXT("?RixeKey=ffffffffffffffff?RixeSeat=000000000000000a"), Now), FString(RefusedRevoked));
	TestEqual(TEXT("empty secret"), Gate.Admit(TEXT("?RixeKey=?RixeSeat=000000000000000a"), Now), FString(RefusedRevoked));
	TestEqual(TEXT("no seat"), Gate.Admit(TEXT("?RixeKey=0000000000000042"), Now), FString(RefusedRevoked));
	TestEqual(TEXT("expired"), Gate.Admit(Login(A), In.Expiry), FString(RefusedExpired));
	TestTrue(TEXT("first player"), Gate.Admit(Login(A), Now).IsEmpty());
	TestTrue(TEXT("same login checked twice (engine does)"), Gate.Admit(Login(A), Now).IsEmpty());
	TestTrue(TEXT("second player"), Gate.Admit(Login(B), Now).IsEmpty());
	TestEqual(TEXT("third player: no use left"), Gate.Admit(Login(C), Now), FString(RefusedFull));
	TestTrue(TEXT("reconnection after expiry"), Gate.Admit(Login(A), In.Expiry + 10).IsEmpty());

	// One seat is one player: refused while its player is connected, accepted again once that connection is gone.
	UPackage* Conn = NewObject<UPackage>(nullptr, TEXT("/Temp/RixeGateTestConnection"), RF_Transient);
	Gate.Bind(Login(A), Conn);
	TestEqual(TEXT("seat in use by a connected player"), Gate.Admit(Login(A), Now), FString(RefusedInUse));
	TestEqual(TEXT("seat in use, even after expiry"), Gate.Admit(Login(A), In.Expiry + 10), FString(RefusedInUse));
	TestTrue(TEXT("another seat is not affected"), Gate.Admit(Login(B), Now).IsEmpty());
	Gate.Bind(Login(B), nullptr);
	Gate.Refuse(Conn);
	TestEqual(TEXT("kicked seat cannot rejoin"), Gate.Admit(Login(A), Now), FString(RefusedKicked));
	TestEqual(TEXT("kicked seat cannot rejoin after expiry"), Gate.Admit(Login(A), In.Expiry + 10), FString(RefusedKicked));
	TestTrue(TEXT("the kicked seat still counts as a use"), Gate.Admit(Login(C), Now) == FString(RefusedFull));
	UPackage* Gone = NewObject<UPackage>(nullptr, TEXT("/Temp/RixeGateTestGone"), RF_Transient);
	Gate.Bind(Login(B), Gone);
	Gone->MarkAsGarbage();
	TestTrue(TEXT("a dropped connection frees its seat for a reconnection"), Gate.Admit(Login(B), Now).IsEmpty());

	Gate.Revoke();
	TestEqual(TEXT("still private once revoked"), Gate.Admit(TEXT("?Name=Bob"), Now), FString(RefusedPrivate));
	TestEqual(TEXT("revoked: no new player"), Gate.Admit(Login(C), Now), FString(RefusedRevoked));
	TestTrue(TEXT("revoked: a player already in can reconnect"), Gate.Admit(Login(B), Now).IsEmpty());
	Gate.Open(0x1111222233334444ULL, In.Expiry, 2);
	TestEqual(TEXT("a new code replaces the old one"), Gate.Admit(Login(C), Now), FString(RefusedRevoked));
	Gate.BeginPrivateLobby();
	TestEqual(TEXT("no direct entry before code creation"), Gate.Admit(TEXT("?Name=Bob"), Now), FString(RefusedPrivate));
	TestEqual(TEXT("old seat cannot rejoin another lobby"), Gate.Admit(Login(B), Now), FString(RefusedRevoked));
	Gate.Reset();
	TestEqual(TEXT("hosting stopped: nobody is remembered"), Gate.Admit(Login(A), Now), FString(RefusedRevoked));
	TestTrue(TEXT("hosting stopped: the next game is public again"), Gate.Admit(TEXT("?Name=Bob"), Now).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeConnectPanelTest, "RIXE.ConnectCode.Screen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeConnectPanelTest::RunTest(const FString& Parameters)
{
	// A subsystem with no world: nothing is hosted and no connection can start.
	URixePrivateCodeSubsystem* Codes = NewObject<URixePrivateCodeSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	int32 Closed = 0;
	const TSharedRef<SRixeConnectPanel> Panel = SNew(SRixeConnectPanel)
		.Codes(Codes)
		.OnClose(FSimpleDelegate::CreateLambda([&Closed]() { ++Closed; }));

	TestFalse(TEXT("no code without a hosted match"), Panel->CreateAndCopy(FString()));
	TestTrue(TEXT("the player is told to host first"), Panel->GetStatus().Contains(TEXT("Hébergez")));
	TestTrue(TEXT("no code is stored"), Codes->GetConnectCode().IsEmpty());
	TestFalse(TEXT("nothing to copy"), Codes->CopyConnectCode());
	TestFalse(TEXT("empty code refused"), Panel->SubmitCode(TEXT("  ")));
	TestFalse(TEXT("garbage refused"), Panel->SubmitCode(TEXT("bonjour")));
	TestFalse(TEXT("a reason is shown"), Panel->GetStatus().IsEmpty());
	RixeConnect::FInvite Old = RixeConnectTest::Sample();
	Old.Expiry = 1000000000;	// 2001
	Old.Version = RixeConnect::VersionTag(TEXT("not this version"));
	TestFalse(TEXT("an unusable code does not connect"), Panel->SubmitCode(RixeConnect::Encode(Old)));
	TestEqual(TEXT("the screen stays open after a refusal"), Closed, 0);
	Panel->OnPreviewKeyDown(FGeometry(), FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0));
	TestEqual(TEXT("Escape closes"), Closed, 1);
	return true;
}

#endif
