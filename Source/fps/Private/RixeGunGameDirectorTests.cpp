// Automation tests of the Gun Game director helpers (no world).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeGunGameDirector.h"
#include "RixeMatchClock.h"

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
	}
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

	TestEqual(TEXT("sole winner hears a win"), URixeMatchLibrary::FreeForAllResultFor(One, Ana), 1);
	TestEqual(TEXT("tied winner hears a draw"), URixeMatchLibrary::FreeForAllResultFor(Two, Bo), 3);
	TestEqual(TEXT("other players hear a defeat"), URixeMatchLibrary::FreeForAllResultFor(One, Cy), 2);
	TestEqual(TEXT("no winner: draw"), URixeMatchLibrary::FreeForAllResultFor(Nobody, Cy), 3);
	TestEqual(TEXT("unknown local name: defeat"), URixeMatchLibrary::FreeForAllResultFor(One, FString()), 2);
	return true;
}

#endif
