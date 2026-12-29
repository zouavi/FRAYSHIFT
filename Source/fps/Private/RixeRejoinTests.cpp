// Automation tests of coming back after a lost connection: places kept by the host, attempts of the player, notes.
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Rejoin; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeConnectCode.h"
#include "RixePlayerState.h"
#include "RixeRejoin.h"
#include "Engine/Engine.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "UObject/Package.h"

namespace RixeRejoinTest
{
	static FRixeRejoinRecord Player(const TCHAR* Name, int32 Team, int32 Kills)
	{
		FRixeRejoinRecord R;
		R.Name = Name;
		R.Team = Team;
		R.Kills = Kills;
		return R;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRejoinDeskTest, "RIXE.Rejoin.PlacesKept",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeRejoinDeskTest::RunTest(const FString& Parameters)
{
	using RixeRejoinTest::Player;
	const FString A = TEXT("000000000000000a");
	const FString B = TEXT("000000000000000b");
	const FString Skeleton = ARixePlayerState::NameSkeleton(TEXT("Joueur-1"));
	FRixeRejoinDesk Desk;
	FRixeRejoinRecord Out;

	TestFalse(TEXT("no seat (joined by address): nothing kept"), Desk.Leave(FString(), Player(TEXT("Joueur-1"), 0, 3), 100.0, 120.0));
	TestFalse(TEXT("no grace period: nothing kept"), Desk.Leave(A, Player(TEXT("Joueur-1"), 0, 3), 100.0, 0.0));
	TestEqual(TEXT("no place kept"), Desk.Reserved(FString(), 100.0), 0);

	TestTrue(TEXT("place kept"), Desk.Leave(A, Player(TEXT("Joueur-1"), 1, 3), 100.0, 120.0));
	TestTrue(TEXT("second place kept"), Desk.Leave(B, Player(TEXT("Joueur-2"), 0, 5), 150.0, 120.0));
	TestEqual(TEXT("both count for a newcomer"), Desk.Reserved(FString(), 160.0), 2);
	TestEqual(TEXT("a returning player does not wait for their own place"), Desk.Reserved(A, 160.0), 1);
	TestTrue(TEXT("the name is kept"), Desk.IsNameKept(Skeleton, 160.0));
	TestFalse(TEXT("the name is free after the grace period"), Desk.IsNameKept(Skeleton, 220.0));
	TestEqual(TEXT("an expired place is free"), Desk.Reserved(FString(), 220.0), 1);

	TestFalse(TEXT("unknown seat"), Desk.Return(TEXT("000000000000000c"), 160.0, Out));
	TestFalse(TEXT("empty seat"), Desk.Return(FString(), 160.0, Out));
	TestTrue(TEXT("back in time"), Desk.Return(A, 219.0, Out));
	TestTrue(TEXT("same name, team and counters"), Out.Name == TEXT("Joueur-1") && Out.Team == 1 && Out.Kills == 3 && Out.LeftAt == 100.0);
	TestFalse(TEXT("given back only once"), Desk.Return(A, 219.0, Out));
	TestFalse(TEXT("back too late: a new player"), Desk.Return(B, 270.0, Out));

	Desk.Leave(A, Player(TEXT("Joueur-1"), 1, 3), 300.0, 120.0);
	Desk.Leave(A, Player(TEXT("Joueur-1"), 1, 4), 310.0, 120.0);
	TestEqual(TEXT("one seat keeps one place"), Desk.Reserved(FString(), 311.0), 1);
	TestTrue(TEXT("the last departure counts"), Desk.Return(A, 425.0, Out) && Out.Kills == 4);
	Desk.Leave(A, Player(TEXT("Joueur-1"), 1, 3), 500.0, 120.0);
	Desk.Reset();
	TestEqual(TEXT("hosting stopped: nothing kept"), Desk.Reserved(FString(), 501.0), 0);

	const auto From = [](const TCHAR* Name, const TCHAR* Address) { FRixeRejoinRecord R = Player(Name, 0, 0); R.Address = Address; return R; };
	TestTrue(TEXT("first place of an address"), Desk.Leave(TEXT("1"), From(TEXT("P1"), TEXT("203.0.113.5")), 600.0, 120.0));
	TestTrue(TEXT("second place of an address"), Desk.Leave(TEXT("2"), From(TEXT("P2"), TEXT("203.0.113.5")), 600.0, 120.0));
	TestFalse(TEXT("no third place"), Desk.Leave(TEXT("3"), From(TEXT("P3"), TEXT("203.0.113.5")), 600.0, 120.0));
	TestTrue(TEXT("the same seat again is not one more"), Desk.Leave(TEXT("2"), From(TEXT("P2"), TEXT("203.0.113.5")), 601.0, 120.0));
	TestTrue(TEXT("another address"), Desk.Leave(TEXT("4"), From(TEXT("P4"), TEXT("203.0.113.6")), 602.0, 120.0));
	FString Seat;
	TestFalse(TEXT("nobody of that name is away"), Desk.Remove(TEXT("P9"), 610.0, Seat, Out));
	TestTrue(TEXT("the host removes an absent player"), Desk.Remove(TEXT("p1"), 610.0, Seat, Out) && Seat == TEXT("1") && Out.Address == TEXT("203.0.113.5"));
	TestFalse(TEXT("their place is gone"), Desk.Return(TEXT("1"), 611.0, Out));
	TestFalse(TEXT("not after the grace period"), Desk.Remove(TEXT("P4"), 722.0, Seat, Out));
	TestTrue(TEXT("expired places do not count for the address"), Desk.Leave(TEXT("3"), From(TEXT("P3"), TEXT("203.0.113.5")), 730.0, 120.0));

	TestTrue(TEXT("old team when even"), FRixeRejoinDesk::KeepsTeam(0, 2, 2));
	TestTrue(TEXT("old team when it is short"), FRixeRejoinDesk::KeepsTeam(1, 1, 2));
	TestFalse(TEXT("not when it is already larger"), FRixeRejoinDesk::KeepsTeam(1, 3, 2));
	TestFalse(TEXT("no team known"), FRixeRejoinDesk::KeepsTeam(-1, 0, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRejoinAttemptsTest, "RIXE.Rejoin.Attempts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeRejoinAttemptsTest::RunTest(const FString& Parameters)
{
	const FString URL = TEXT("203.0.113.5:7777/Game/Map");
	const ENetworkFailure::Type Drop = ENetworkFailure::ConnectionTimeout;
	const ENetworkFailure::Type Refusal = ENetworkFailure::PendingConnectionFailure;

	for (const TCHAR* Final : { RixeConnect::RefusedRevoked, RixeConnect::RefusedExpired, RixeConnect::RefusedFull,
		RixeConnect::RefusedPrivate, RixeConnect::RefusedKicked, TEXT("Host closed the connection.") })
	{
		TestFalse(FString::Printf(TEXT("final answer: %s"), Final), FRixeRejoinClient::IsWorthRetrying(Refusal, Final));
	}
	TestTrue(TEXT("seat still in use: the host has not seen the loss yet"), FRixeRejoinClient::IsWorthRetrying(Refusal, RixeConnect::RefusedInUse));
	TestTrue(TEXT("server full can change"), FRixeRejoinClient::IsWorthRetrying(Refusal, TEXT("Server full.")));
	TestFalse(TEXT("another version never works"), FRixeRejoinClient::IsWorthRetrying(ENetworkFailure::OutdatedClient, FString()));

	FRixeRejoinClient C;
	TestFalse(TEXT("nothing to do before a loss"), C.Due(0.0) || C.IsActive());
	TestFalse(TEXT("no address: no attempt"), C.Lost(Drop, FString(), FString(), 100.0, 120.0, 5.0));
	TestFalse(TEXT("switched off: no attempt"), C.Lost(Drop, FString(), URL, 100.0, 0.0, 5.0));
	TestTrue(TEXT("a loss starts the attempts"), C.Lost(Drop, FString(), URL, 100.0, 120.0, 5.0));
	TestFalse(TEXT("the same loss reported twice"), C.Lost(Drop, FString(), URL, 100.1, 120.0, 5.0));
	TestFalse(TEXT("not at once"), C.Due(104.0));
	TestTrue(TEXT("first attempt"), C.Due(105.0));
	TestFalse(TEXT("one attempt at a time"), C.Due(106.0));
	TestTrue(TEXT("a failed attempt is followed by another"), C.AttemptFailed(Drop, FString(), 165.0));
	TestTrue(TEXT("second attempt after the pause"), !C.Due(169.0) && C.Due(170.0));
	TestEqual(TEXT("attempts counted"), C.GetAttempts(), 2);
	TestFalse(TEXT("time is up"), C.AttemptFailed(Drop, FString(), 216.0));
	TestFalse(TEXT("the series is over"), C.IsActive());

	TestTrue(TEXT("a new loss starts again"), C.Lost(Drop, FString(), URL, 300.0, 120.0, 5.0));
	TestFalse(TEXT("a final answer stops at once"), C.AttemptFailed(Refusal, RixeConnect::RefusedKicked, 306.0));
	TestFalse(TEXT("the loss reported right after a final answer is ignored"), C.Lost(Drop, FString(), URL, 307.0, 120.0, 5.0));
	TestTrue(TEXT("a later loss is a new one"), C.Lost(Drop, FString(), URL, 400.0, 120.0, 5.0));
	C.Stop();
	TestFalse(TEXT("stopped by the player"), C.IsActive() || C.Due(500.0));
	FRixeRejoinClient D;
	TestTrue(TEXT("a loss"), D.Lost(Drop, FString(), URL, 1000.0, 120.0, 5.0));
	TestTrue(TEXT("no attempt once the time is up"), !D.IsOver(1119.0) && D.IsOver(1120.0) && !D.Due(1120.0));
	D.Back(1100.0);
	TestFalse(TEXT("back in the match"), D.IsActive() || D.IsOver(2000.0));
	TestTrue(TEXT("lost again at once"), D.Lost(Drop, FString(), URL, 1110.0, 120.0, 5.0));
	TestTrue(TEXT("same time limit"), D.IsOver(1120.0));
	D.Back(1119.0);
	TestFalse(TEXT("lost again at once after the time limit"), D.Lost(Drop, FString(), URL, 1125.0, 120.0, 5.0));
	TestTrue(TEXT("lost again later: the whole time"), D.Lost(Drop, FString(), URL, 1150.0, 120.0, 5.0) && !D.IsOver(1269.0));
	D.Back(1200.0);
	D.Stop();
	TestTrue(TEXT("another game: the whole time"), D.Lost(Drop, FString(), URL, 1210.0, 120.0, 5.0) && !D.IsOver(1329.0));

	TestFalse(TEXT("the host left on purpose"), C.Lost(Drop, TEXT("Host closed the connection."), URL, 600.0, 120.0, 5.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRejoinSeatTest, "RIXE.Rejoin.SeatAndNotes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeRejoinSeatTest::RunTest(const FString& Parameters)
{
	const int64 Now = 1800000000;
	const FString Seat = TEXT("000000000000000a");
	const FString Login = TEXT("?Name=Joueur-1?RixeKey=0000000000000042?RixeSeat=") + Seat;
	FRixeConnectGate Gate;
	Gate.Open(0x42, Now + 3600, 2);
	TestTrue(TEXT("no seat before the first login"), Gate.SeatOf(Login).IsEmpty());
	TestTrue(TEXT("admitted"), Gate.Admit(Login, Now).IsEmpty());
	TestEqual(TEXT("the seat of this login"), Gate.SeatOf(Login), Seat);
	TestTrue(TEXT("a seat without the right key is not believed"), Gate.SeatOf(TEXT("?RixeKey=0000000000000043?RixeSeat=") + Seat).IsEmpty());
	TestTrue(TEXT("a seat alone is not believed"), Gate.SeatOf(TEXT("?RixeSeat=") + Seat).IsEmpty());
	UPackage* Conn = NewObject<UPackage>(nullptr, TEXT("/Temp/RixeRejoinTestConnection"), RF_Transient);
	Gate.Bind(Login, Conn);
	TestFalse(TEXT("a connected player is not refused"), Gate.IsRefused(Seat));
	Gate.Refuse(Conn);
	TestTrue(TEXT("kicked: no place kept"), Gate.IsRefused(Seat));

	Gate.RefuseSeat(TEXT("000000000000000b"));
	TestEqual(TEXT("removed while away: refused"), Gate.Admit(TEXT("?RixeKey=0000000000000042?RixeSeat=000000000000000b"), Now), FString(RixeConnect::RefusedKicked));
	TestTrue(TEXT("joined by code"), RixeConnect::HasSeat(TEXT("203.0.113.5:7777/Game/Map") + Login));
	TestFalse(TEXT("joined by address"), RixeConnect::HasSeat(TEXT("203.0.113.5:7777/Game/Map?Name=Joueur-1")));
	TestFalse(TEXT("no options"), RixeConnect::HasSeat(TEXT("203.0.113.5:7777/Game/Map")));

	TestEqual(TEXT("loss, minutes"), URixeRejoinSubsystem::NoticeText(TEXT("Joueur-1"), 120),
		FString(TEXT("Joueur-1 a perdu la connexion : reconnexion possible pendant 2 min.")));
	TestEqual(TEXT("loss, seconds"), URixeRejoinSubsystem::NoticeText(TEXT("Joueur-1"), 90),
		FString(TEXT("Joueur-1 a perdu la connexion : reconnexion possible pendant 90 s.")));
	TestEqual(TEXT("back"), URixeRejoinSubsystem::NoticeText(TEXT("Joueur-1"), 0), FString(TEXT("Joueur-1 est de retour.")));
	const URixeRejoinSettings* Settings = GetDefault<URixeRejoinSettings>();
	TestTrue(TEXT("a grace period in both modes, within bounds"), Settings->GraceFor(false) > 0 && Settings->GraceFor(true) > 0
		&& Settings->GraceFor(false) <= 600 && Settings->RetrySeconds > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRejoinFrozenHostTest, "RIXE.Rejoin.FrozenHost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeRejoinFrozenHostTest::RunTest(const FString& Parameters)
{
	const double Lost = FRixeRejoinDesk::LostAfter;
	TestFalse(TEXT("someone who quits is heard until the end"), FRixeRejoinDesk::IsDropOut(0.1, 0.5, 1000.0));
	TestTrue(TEXT("a player who fell silent dropped out"), FRixeRejoinDesk::IsDropOut(Lost, 0.5, 1000.0));
	TestFalse(TEXT("a slow frame is not a freeze"), FRixeRejoinDesk::IsDropOut(0.1, Lost - 1.0, 1000.0));
	TestTrue(TEXT("farewell read in the first frame after a freeze of the host"), FRixeRejoinDesk::IsDropOut(0.0, 16.0, 1000.0));
	TestTrue(TEXT("farewell read just after the freeze"), FRixeRejoinDesk::IsDropOut(0.0, 0.5, 1.0));
	TestFalse(TEXT("quits long after a freeze"), FRixeRejoinDesk::IsDropOut(0.1, 0.5, Lost));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRejoinPendingTest, "RIXE.Rejoin.PendingIsNotBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeRejoinPendingTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);
	TestTrue(TEXT("offline map"), URixeRejoinSubsystem::ModeOf(World) == NM_Standalone);

	UPendingNetGame* Pending = NewObject<UPendingNetGame>();
	Pending->URL = FURL(nullptr, TEXT("203.0.113.5:7777/Game/Map"), TRAVEL_Absolute);
	Context.PendingNetGame = Pending;
	TestTrue(TEXT("the engine already says client while the connection is only tried"), World->GetNetMode() == NM_Client);
	TestTrue(TEXT("still the offline map"), URixeRejoinSubsystem::ModeOf(World) == NM_Standalone);
	TestTrue(TEXT("no world"), URixeRejoinSubsystem::ModeOf(nullptr) == NM_Standalone);

	Context.PendingNetGame = nullptr;
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
