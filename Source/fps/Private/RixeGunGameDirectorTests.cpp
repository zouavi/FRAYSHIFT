// Automation tests of the Gun Game director helpers (no world).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeGunGameDirector.h"
#include "RixeConnectCode.h"
#include "RixeMatchClock.h"
#include "RixeScoreboard.h"
#include "GameFramework/Pawn.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameDirectorNamesTest, "RIXE.GunGame.Director",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameDirectorNamesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("weapon class"), FRixeGunGameNames::WeaponFromClassName(TEXT("BP_Rixe_SMG_C")), FName(TEXT("SMG")));
	TestEqual(TEXT("instance name"), FRixeGunGameNames::WeaponFromClassName(TEXT("BP_Rixe_Sniper_C_3")), FName(TEXT("Sniper")));
	TestEqual(TEXT("no _C"), FRixeGunGameNames::WeaponFromClassName(TEXT("BP_Rixe_AR")), FName(TEXT("AR")));
	TestTrue(TEXT("projectile is not a weapon"), FRixeGunGameNames::WeaponFromClassName(TEXT("BP_ShooterProjectileBase_C")).IsNone());
	TestTrue(TEXT("empty"), FRixeGunGameNames::WeaponFromClassName(TEXT("BP_Rixe_")).IsNone());

	TestTrue(TEXT("?GunGame"), FRixeGunGameNames::IsRequested(TEXT("?listen?GunGame")));
	TestTrue(TEXT("?GunGame=1"), FRixeGunGameNames::IsRequested(TEXT("?GunGame=1?listen")));
	TestFalse(TEXT("?GunGame=0"), FRixeGunGameNames::IsRequested(TEXT("?GunGame=0")));
	TestFalse(TEXT("no option"), FRixeGunGameNames::IsRequested(TEXT("?listen")));
	FRixeConnectGate Gate;
	TestFalse(TEXT("public listen gate"), Gate.IsPrivate());
	TestTrue(TEXT("offline bot progression"), FRixeGunGameNames::AllowsBotProgression(NM_Standalone, false));
	TestFalse(TEXT("public bot progression refused"), FRixeGunGameNames::AllowsBotProgression(NM_ListenServer, Gate.IsPrivate()));
	Gate.BeginPrivateLobby();
	TestTrue(TEXT("private listen bot progression"), FRixeGunGameNames::AllowsBotProgression(NM_ListenServer, Gate.IsPrivate()));
	Gate.Revoke();
	TestTrue(TEXT("revoking a code does not become public"), Gate.IsPrivate());
	TestFalse(TEXT("client may not enable bot progression"), FRixeGunGameNames::AllowsBotProgression(NM_Client, true));
	TestFalse(TEXT("dedicated server stays player-only"), FRixeGunGameNames::AllowsBotProgression(NM_DedicatedServer, true));
	Gate.Reset();
	TestFalse(TEXT("new public hosting cannot inherit private scope"), FRixeGunGameNames::AllowsBotProgression(NM_ListenServer, Gate.IsPrivate()));

	const FString Ana(TEXT("Ana")), Bo(TEXT("Bo")), Nobody;
	TestTrue(TEXT("killed by a player"), FRixeGunGameNames::CauseOf(Ana, Bo, true) == ERixeGunGameDeath::Weapon);
	TestFalse(TEXT("killed by a bot: no step change"), FRixeGunGameNames::CauseOf(Ana, Nobody, true).IsSet());
	TestTrue(TEXT("fall"), FRixeGunGameNames::CauseOf(Ana, Nobody, false) == ERixeGunGameDeath::Suicide);
	TestTrue(TEXT("own damage"), FRixeGunGameNames::CauseOf(Ana, Ana, false) == ERixeGunGameDeath::Suicide);

	// Every weapon of the ladder must be a weapon class name the director can recognise.
	for (const FName& Weapon : GetDefault<URixeGunGameSettings>()->WeaponSequence)
	{
		const FString ClassName = FString::Printf(TEXT("BP_Rixe_%s_C"), *Weapon.ToString());
		TestEqual(*FString::Printf(TEXT("ladder step %s"), *Weapon.ToString()), FRixeGunGameNames::WeaponFromClassName(ClassName), Weapon);
		TestNotEqual(*FString::Printf(TEXT("%s can be given"), *Weapon.ToString()), FRixeGunGameNames::SpawnIndexOf(Weapon), static_cast<int32>(INDEX_NONE));
	}
	TestEqual(TEXT("first weapon of RixeSpawnWeapon"), FRixeGunGameNames::SpawnIndexOf(TEXT("AR")), 0);
	TestEqual(TEXT("last weapon of RixeSpawnWeapon"), FRixeGunGameNames::SpawnIndexOf(TEXT("Revolver")), 7);
	TestEqual(TEXT("no such weapon"), FRixeGunGameNames::SpawnIndexOf(TEXT("GrenadeLauncher")), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("no weapon"), FRixeGunGameNames::SpawnIndexOf(NAME_None), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameTeamsTest, "RIXE.GunGame.Teams",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameTeamsTest::RunTest(const FString& Parameters)
{
	TMap<FString, uint8> Teams;
	const uint8 Ana = FRixeGunGameNames::TeamFor(Teams, TEXT("Ana"));
	const uint8 Bo = FRixeGunGameNames::TeamFor(Teams, TEXT("Bo"));
	TestTrue(TEXT("never red or blue"), Ana > 1 && Bo > 1);
	TestTrue(TEXT("two players are enemies"), FRixeKillCredit::AreEnemies(Ana, Bo));
	TestEqual(TEXT("a player keeps the same team after a respawn"), FRixeGunGameNames::TeamFor(Teams, TEXT("Ana")), Ana);
	Teams.Remove(TEXT("Ana"));
	const uint8 Cy = FRixeGunGameNames::TeamFor(Teams, TEXT("Cy"));
	TestNotEqual(TEXT("a newcomer never shares a present player's team"), Cy, Bo);

	const FByteProperty* Param = nullptr;
	const UClass* Character = LoadClass<APawn>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterCharacter.BP_ShooterCharacter_C"));
	TestNotNull(TEXT("the match character takes a team byte"), FRixeGunGameNames::FindSetTeam(Character, Param));
	TestNotNull(TEXT("team parameter"), Param);
	TestTrue(TEXT("the match character can be given a ladder weapon"), FRixeGunGameNames::CanHoldLadderWeapon(Character));
	TestFalse(TEXT("a plain pawn cannot"), FRixeGunGameNames::CanHoldLadderWeapon(APawn::StaticClass()));
	TestNull(TEXT("a plain pawn has no team"), FRixeGunGameNames::FindSetTeam(APawn::StaticClass(), Param));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameEndTest, "RIXE.GunGame.End",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameEndTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("one winner: free-for-all win"), FRixeGunGameNames::ResultValue(1), ARixeGameState::FreeForAllWin);
	TestEqual(TEXT("same-tick winners: draw"), FRixeGunGameNames::ResultValue(2), 3);
	TestEqual(TEXT("nobody: draw"), FRixeGunGameNames::ResultValue(0), 3);

	const FString Ana(TEXT("Ana")), Bo(TEXT("Bo")), Cy(TEXT("Cy"));
	const TArray<FString> One{ Ana }, Two{ Ana, Bo }, Nobody;
	TestTrue(TEXT("banner keeps the name as written"), URixeMatchLibrary::GunGameEndText(One).Equals(TEXT("VICTOIRE DE Ana"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("draw banner"), URixeMatchLibrary::GunGameEndText(Two).Equals(URixeMatchLibrary::EndBannerText(3), ESearchCase::CaseSensitive));
	TestTrue(TEXT("no banner without winners"), URixeMatchLibrary::GunGameEndText(Nobody).IsEmpty());
	TestFalse(TEXT("free-for-all end banner"), URixeMatchLibrary::EndBannerText(ARixeGameState::FreeForAllWin).IsEmpty());

	TArray<FRixeGunGameStanding> Rows;
	Rows.SetNum(3);
	Rows[0].Player = Ana; Rows[0].Step = 3; Rows[0].Eliminations = 2; Rows[0].bConnected = false;
	Rows[1].Player = Bo; Rows[1].Step = 2; Rows[1].Eliminations = 1;
	Rows[2].Player = Cy;
	const TArray<FName> Ladder{ TEXT("AR"), TEXT("SMG"), TEXT("Pistol") };
	const auto Hud = [&](const FString& Player) { return FString::Join(URixeMatchLibrary::GunGameHudLines(Rows, Ladder, Player), TEXT("|")); };
	TestTrue(TEXT("last step"), Hud(Ana).Equals(TEXT("PALIER 3/3 : PISTOL|DERNIÈRE ARME|MEILLEUR ADVERSAIRE : Bo, PALIER 2"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("a player who left is not the best opponent"), Hud(Bo).Equals(TEXT("PALIER 2/3 : SMG|ENSUITE : PISTOL|MEILLEUR ADVERSAIRE : Cy, PALIER 1"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("nothing for someone outside the match"), Hud(TEXT("Dee")).IsEmpty() && Hud(FString()).IsEmpty());
	TestTrue(TEXT("nothing before the ladder is received"), URixeMatchLibrary::GunGameHudLines(Rows, {}, Ana).IsEmpty());
	TestTrue(TEXT("final table"), FString::Join(URixeMatchLibrary::GunGameResultLines(Rows, 3), TEXT("|")).Equals(
		TEXT("1. Ana : palier 3/3, 2 éliminations|2. Bo : palier 2/3, 1 élimination|3. Cy : palier 1/3, 0 élimination"), ESearchCase::CaseSensitive));

	TestEqual(TEXT("sole winner hears a win"), URixeMatchLibrary::FreeForAllResultFor(One, Ana), 1);
	TestEqual(TEXT("tied winner hears a draw"), URixeMatchLibrary::FreeForAllResultFor(Two, Bo), 3);
	TestEqual(TEXT("other players hear a defeat"), URixeMatchLibrary::FreeForAllResultFor(One, Cy), 2);
	TestEqual(TEXT("no winner: draw"), URixeMatchLibrary::FreeForAllResultFor(Nobody, Cy), 3);
	TestEqual(TEXT("unknown local name: defeat"), URixeMatchLibrary::FreeForAllResultFor(One, FString()), 2);
	return true;
}

#endif
