// Automation tests of the Gun Game director helpers (no world).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeGunGameDirector.h"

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

	// Every weapon of the ladder must be a weapon class name the director can recognise.
	for (const FName& Weapon : GetDefault<URixeGunGameSettings>()->WeaponSequence)
	{
		const FString ClassName = FString::Printf(TEXT("BP_Rixe_%s_C"), *Weapon.ToString());
		TestEqual(*FString::Printf(TEXT("ladder step %s"), *Weapon.ToString()), FRixeGunGameNames::WeaponFromClassName(ClassName), Weapon);
	}
	return true;
}

#endif
