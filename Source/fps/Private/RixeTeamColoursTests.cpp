// Automation tests of the ally and enemy colours (spec 88): contrast check, palettes and saved values.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeTeamColours.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeTeamColoursTest, "RIXE.TeamColours",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeTeamColoursTest::RunTest(const FString& Parameters)
{
	using namespace RixeColours;
	auto Accepted = [](const FPair& Pair) { return Check(Pair) != EVerdict::Refused; };

	for (uint8 i = 0; i < static_cast<uint8>(ERixeColourPreset::Custom); ++i)
	{
		TestTrue(FString::Printf(TEXT("palette %d is accepted by the contrast check"), i),
			Accepted(PresetPair(static_cast<ERixeColourPreset>(i))));
	}
	TestFalse(TEXT("the same colour for both sides is refused"), Accepted({ HueColour(30.f), HueColour(30.f) }));
	TestFalse(TEXT("an enemy harder to see than the official one is refused"), Accepted({ HueColour(220.f), HueColour(180.f) }));
	TestFalse(TEXT("a black enemy is refused"), Accepted({ HueColour(220.f), FLinearColor::Black }));

	URixeColourPrefs* Prefs = NewObject<URixeColourPrefs>();
	TestTrue(TEXT("the default choice is the official colours"), PairOf(*Prefs).Ally.Equals(Official(1))
		&& PairOf(*Prefs).Enemy.Equals(Official(0)));
	Prefs->Preset = static_cast<uint8>(ERixeColourPreset::Custom);
	TestTrue(TEXT("the default custom hues are accepted"), Accepted(PairOf(*Prefs)));
	TestTrue(TEXT("the custom choice follows the hues"), PairOf(*Prefs).Enemy.Equals(HueColour(Prefs->EnemyHue)));

	const FPair Pair = PresetPair(ERixeColourPreset::Deuteranopia);
	TestTrue(TEXT("the viewer's team is the ally"), ForTeam(Pair, 1, 1).Equals(Pair.Ally));
	TestTrue(TEXT("the other team is the enemy"), ForTeam(Pair, 0, 1).Equals(Pair.Enemy));
	TestTrue(TEXT("on the red team too"), ForTeam(Pair, 0, 0).Equals(Pair.Ally));

	Prefs->Preset = 200;
	Prefs->AllyHue = std::numeric_limits<float>::quiet_NaN();
	Prefs->EnemyHue = 500.f;
	Prefs->Sanitize();
	TestEqual(TEXT("an unknown palette becomes the official one"), static_cast<int32>(Prefs->Preset), 0);
	TestEqual(TEXT("an invalid hue gets its default"), Prefs->AllyHue, 220.f);
	TestEqual(TEXT("a hue out of range is clamped"), Prefs->EnemyHue, 359.f);
	return true;
}

#endif
