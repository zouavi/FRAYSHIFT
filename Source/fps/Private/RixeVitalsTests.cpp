// Automation tests of the player's own health bar and ammunition digits.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeVitals.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeVitalsTest, "RIXE.Vitals", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeVitalsTest::RunTest(const FString& Parameters)
{
	using namespace RixeVitals;
	const FLinearColor Green = HealthColour(1.0), Orange = HealthColour(0.5), Red = HealthColour(0.25);
	TestTrue(TEXT("full health is green"), Green.G > 0.7f && Green.R < 0.3f);
	TestTrue(TEXT("half health is orange"), Orange.R > 0.9f && Orange.G > 0.25f && Orange.G < 0.6f);
	TestTrue(TEXT("little health is red"), Red.R > 0.9f && Red.G < 0.15f);
	TestTrue(TEXT("just above half is still green"), HealthColour(0.51).Equals(Green));
	TestTrue(TEXT("just above a quarter is still orange"), HealthColour(0.26).Equals(Orange));
	TestTrue(TEXT("no health is red"), HealthColour(0.0).Equals(Red));
	TestEqual(TEXT("rounds left, then the capacity"), AmmoText(24, 30), FString(TEXT("24 / 30")));
	TestEqual(TEXT("an empty magazine"), AmmoText(0, 8), FString(TEXT("0 / 8")));
	const FReading Nothing = Read(nullptr);
	TestTrue(TEXT("nothing without a character"), !Nothing.bHealth && !Nothing.bAmmo);

	// Both are found by name: a renamed variable must fail here.
	const UClass* Character = LoadClass<UObject>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterCharacter.BP_ShooterCharacter_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (TestNotNull(TEXT("the player's character"), Character))
	{
		TestNotNull(TEXT("Max HP"), CastField<FNumericProperty>(Character->FindPropertyByName(TEXT("Max HP"))));
		TestNotNull(TEXT("Current Weapon"), CastField<FObjectPropertyBase>(Character->FindPropertyByName(TEXT("Current Weapon"))));
	}
	return true;
}

#endif
