// Radar and team pings: the rules that need no match (sections 26, 45 and 46.1).
#include "Misc/AutomationTest.h"
#include "RixeKeyBindings.h"
#include "RixePing.h"
#include "RixeRadar.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRadarScanTest, "RIXE.Radar.StationaryScan", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixeRadarScanTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("empty world"), World)) { return false; }
	FRixeMapGrid Grid;
	auto Scan = [&](FVector Feet, double Range, bool bContrast = false)
	{
		int32 Total = 0;
		for (int32 Frame = 0; Frame < 20; ++Frame)
		{
			Total += Grid.Update(*World, Feet, true, Range, bContrast);
		}
		return Total;
	};
	const FVector Start = FVector::ZeroVector;
	const FVector Step(50, 0, 0);
	const FVector Upstairs(50, 0, 150);
	const int32 Initial = Scan(Start, 300);
	TestTrue(TEXT("filled across frames"), Initial > FRixeMapGrid::PerFrame);
	TestEqual(TEXT("stationary"), Scan(Start, 300), 0);
	TestEqual(TEXT("contrast redraw needs no new traces"), Scan(Start, 300, true), 0);
	const int32 Edge = Scan(Step, 300);
	TestTrue(TEXT("only the new edge"), Edge > 0 && Edge < Initial);
	TestEqual(TEXT("new floor"), Scan(Upstairs, 300), Initial);
	TestTrue(TEXT("larger range"), Scan(Upstairs, 500) > Initial);
	Grid.Reset();
	TestEqual(TEXT("same centre after clearing"), Scan(Upstairs, 300), Initial);
	Grid.Reset();
	TestEqual(TEXT("explicit reset at same range"), Scan(Upstairs, 300), Initial);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixePingRulesTest, "RIXE.Ping.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixePingRulesTest::RunTest(const FString&)
{
	FRixePingRate Rate;
	TestTrue(TEXT("the first ping goes"), Rate.Allow(100.0));
	TestFalse(TEXT("not a second one at once"), Rate.Allow(100.2));
	TestTrue(TEXT("after the gap"), Rate.Allow(100.6));
	TestTrue(TEXT("third"), Rate.Allow(101.2));
	TestTrue(TEXT("fourth"), Rate.Allow(101.8));
	TestFalse(TEXT("the fifth waits"), Rate.Allow(105.0));
	TestTrue(TEXT("the window goes on"), Rate.Allow(110.1));
	TestFalse(TEXT("one place only was free"), Rate.Allow(110.61 - 0.05));

	TestTrue(TEXT("auto on an enemy in sight"), RixePings::Resolve(ERixePing::Auto, true) == ERixePing::Enemy);
	TestTrue(TEXT("auto on the map"), RixePings::Resolve(ERixePing::Auto, false) == ERixePing::Here);
	TestTrue(TEXT("an enemy nobody sees is a supposition"), RixePings::Resolve(ERixePing::Enemy, false) == ERixePing::Danger);
	TestTrue(TEXT("a seen enemy is one"), RixePings::Resolve(ERixePing::Enemy, true) == ERixePing::Enemy);
	TestTrue(TEXT("a possible danger never confirms an enemy"), RixePings::Resolve(ERixePing::Danger, true) == ERixePing::Danger);

	const int32 Kinds = RixePings::Wheel().Num();
	TestEqual(TEXT("every kind but auto is on the wheel"), Kinds, static_cast<int32>(ERixePing::Count) - 1);
	TestEqual(TEXT("up"), RixePings::Sector(FVector2D(0, -5), Kinds, 2), 0);
	TestEqual(TEXT("nine messages"), Kinds, 9);
	for (int32 I = 0; I < Kinds; ++I)
	{
		const double Angle = UE_DOUBLE_TWO_PI * I / Kinds;
		TestEqual(TEXT("sector centre selects itself"), RixePings::Sector(FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * 5.0, Kinds, 2), I);
	}
	TestEqual(TEXT("existing wire kind Defend unchanged"), static_cast<int32>(ERixePing::Defend), 6);
	for (ERixePing Kind : { ERixePing::Reloading, ERixePing::WellPlayed, ERixePing::Thanks })
		TestTrue(TEXT("own message never becomes an enemy marker"), RixePings::Resolve(Kind, true) == Kind);
	TestEqual(TEXT("the centre cancels"), RixePings::Sector(FVector2D(1, 1), Kinds, 2), -1);

	TSet<FString> Labels;
	for (const ERixePing Kind : RixePings::Wheel())
	{
		Labels.Add(RixePings::Label(Kind).ToString());
		TestEqual(TEXT("clear at first"), RixePings::Opacity(Kind, 0.0), 1.f);
		TestEqual(TEXT("gone at the end"), RixePings::Opacity(Kind, RixePings::Life(Kind)), 0.f);
	}
	TestEqual(TEXT("each kind has its own words"), Labels.Num(), Kinds);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRadarPlacesTest, "RIXE.Radar.Places", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixeRadarPlacesTest::RunTest(const FString&)
{
	const auto Near = [this](const TCHAR* What, const FVector2D& Got, const FVector2D& Want)
	{
		TestTrue(FString::Printf(TEXT("%s: %s"), What, *Got.ToString()), Got.Equals(Want, 0.001));
	};
	TestEqual(TEXT("central sector"), RixeRadar::Sector(FVector2D::ZeroVector), FString(TEXT("M13")));
	TestEqual(TEXT("north east"), RixeRadar::Sector(FVector2D(1000, 1000)), FString(TEXT("N12")));
	TestEqual(TEXT("south west"), RixeRadar::Sector(FVector2D(-1001, -1001)), FString(TEXT("L14")));
	TestTrue(TEXT("no wrapped sector"), RixeRadar::Sector(FVector2D(0, 30000)).IsEmpty());
	Near(TEXT("ahead is up"), RixeRadar::ToRadar(FVector2D(1000, 0), 0, 2000), FVector2D(0, -0.5));
	Near(TEXT("on the right"), RixeRadar::ToRadar(FVector2D(0, 1000), 0, 2000), FVector2D(0.5, 0));
	Near(TEXT("ahead once turned"), RixeRadar::ToRadar(FVector2D(0, 1000), 90, 2000), FVector2D(0, -0.5));

	FVector2D Point(3, 4);
	TestTrue(TEXT("too far"), RixeRadar::ClampToEdge(Point, 1.0));
	Near(TEXT("same direction"), Point, FVector2D(0.6, 0.8));
	TestFalse(TEXT("inside"), RixeRadar::ClampToEdge(Point, 1.1));

	const FVector2D Cot(1.0, 16.0 / 9.0);
	const FVector2D Screen(1600, 900);
	FVector2D Place;
	double Angle = 0.0;
	TestFalse(TEXT("ahead is in view"), RixeRadar::ToScreen(FVector(1000, 0, 0), Cot, Screen, 70, Place, Angle));
	Near(TEXT("the middle"), Place, FVector2D(800, 450));
	TestFalse(TEXT("a little right and up"), RixeRadar::ToScreen(FVector(1000, 500, 250), Cot, Screen, 70, Place, Angle));
	Near(TEXT("its place"), Place, FVector2D(1200, 250));
	TestTrue(TEXT("on the right, out of view"), RixeRadar::ToScreen(FVector(0, 1000, 0), Cot, Screen, 70, Place, Angle));
	Near(TEXT("right edge"), Place, FVector2D(1530, 450));
	TestTrue(TEXT("arrow to the right"), FMath::IsNearlyEqual(Angle, UE_DOUBLE_HALF_PI, 0.001));
	TestTrue(TEXT("behind on the left"), RixeRadar::ToScreen(FVector(-1000, -500, 0), Cot, Screen, 70, Place, Angle));
	TestTrue(TEXT("left edge"), Place.X < 71.0);
	TestTrue(TEXT("exactly behind"), RixeRadar::ToScreen(FVector(-1000, 0, 0), Cot, Screen, 70, Place, Angle));
	Near(TEXT("bottom edge"), Place, FVector2D(800, 830));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRadarPrefsTest, "RIXE.Radar.Prefs", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixeRadarPrefsTest::RunTest(const FString&)
{
	URixeRadarPrefs* Prefs = NewObject<URixeRadarPrefs>();
	Prefs->Size = NAN;
	Prefs->Opacity = -3.f;
	Prefs->MarkerSize = 90.f;
	Prefs->PingKey = TEXT("Escape");
	Prefs->Sanitize();
	TestEqual(TEXT("no number: default"), Prefs->Size, 190.f);
	TestEqual(TEXT("never invisible"), Prefs->Opacity, URixeRadarPrefs::MinOpacity);
	TestEqual(TEXT("largest marker"), Prefs->MarkerSize, URixeRadarPrefs::MaxMarker);
	TestTrue(TEXT("a key that is not offered"), Prefs->PingKey == EKeys::MiddleMouseButton.GetFName());
	// An action of the player on the ping key is told in the keys tab, as with the other fixed keys.
	RixeKeyBindings::FAction Jump;
	Jump.Label = FText::FromString(TEXT("Jump"));
	Jump.Keys = { RixeRadar::PingKey() };
	const TArray<RixeKeyBindings::FConflict> Shared = RixeKeyBindings::FindConflicts({ Jump });
	TestTrue(TEXT("the ping key is shown as used"), Shared.Num() == 1 && !Shared[0].FixedUse.IsEmpty());
	TestFalse(TEXT("P stays free for the voice"), RixeRadar::PingKeys().Contains(EKeys::P));

	// Two cells the radar can show together never share a place in the table, on both sides of zero.
	TSet<int32> Places;
	for (int32 X = -40; X < -40 + FRixeMapGrid::Side; ++X)
	{
		for (int32 Y = -10; Y < -10 + FRixeMapGrid::Side; ++Y)
		{
			Places.Add(FRixeMapGrid::Index(X, Y));
		}
	}
	TestEqual(TEXT("one place for each cell"), Places.Num(), FRixeMapGrid::Side * FRixeMapGrid::Side);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRadarMapTest, "RIXE.Radar.Map", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixeRadarMapTest::RunTest(const FString&)
{
	const FVector2D Offset(700.0, -300.0);
	const FVector2D Back = RixeRadar::FromRadar(RixeRadar::ToRadar(Offset, 37.0, 2000.0), 37.0, 2000.0);
	TestTrue(TEXT("the picture and the markers turn together"), Back.Equals(Offset, 0.01));
	TestTrue(TEXT("the picture holds the widest range and its margin"), FRixeMapGrid::Side * FRixeMapGrid::Cell >= 2.0 * (3000.0 + 100.0));

	const auto Plain = [](ERixeMapCell Kind, int32 Above, bool bEdge) { return FRixeMapGrid::Colour(Kind, Above, bEdge, false); };
	TestEqual(TEXT("nothing where there is no ground"), static_cast<int32>(Plain(ERixeMapCell::Void, 0, true).A), 0);
	TestTrue(TEXT("the outline of a wall is lighter than its inside"), Plain(ERixeMapCell::Wall, 0, true).G > Plain(ERixeMapCell::Wall, 0, false).G);
	TestTrue(TEXT("a wall is lighter than the ground"), Plain(ERixeMapCell::Wall, 0, false).G > Plain(ERixeMapCell::Floor, 0, false).G);
	TestTrue(TEXT("a platform is lighter than a pit"), Plain(ERixeMapCell::Floor, 100, false).G > Plain(ERixeMapCell::Floor, -200, false).G);

	FRixeMapGrid Grid;
	const auto Pixel = [&Grid](int32 X, int32 Y) { return Grid.Picture()[FRixeMapGrid::Index(X, Y)]; };
	for (int32 X = -2; X <= 2; ++X)
	{
		for (int32 Y = -2; Y <= 2; ++Y)
		{
			Grid.Set(X, Y, FMath::Max(FMath::Abs(X), FMath::Abs(Y)) <= 1 ? ERixeMapCell::Wall : ERixeMapCell::Floor, 0);
		}
	}
	TestTrue(TEXT("a changed picture has to be sent"), Grid.bChanged);
	TestEqual(TEXT("inside of the block"), Pixel(0, 0), Plain(ERixeMapCell::Wall, 0, false));
	TestEqual(TEXT("outline of the block"), Pixel(-1, 0), Plain(ERixeMapCell::Wall, 0, true));
	TestEqual(TEXT("the ground around"), Pixel(2, 0), Plain(ERixeMapCell::Floor, 0, false));
	Grid.Set(2, 0, ERixeMapCell::Floor, 100);
	TestEqual(TEXT("a crate shows its edge"), Pixel(2, 0), Plain(ERixeMapCell::Floor, 100, true));
	// The same place in the table, one turn further: the old neighbours do not count.
	Grid.Set(FRixeMapGrid::Side, 0, ERixeMapCell::Wall, 0);
	TestEqual(TEXT("a cell far away has no outline from here"), Pixel(0, 0), Plain(ERixeMapCell::Wall, 0, false));
	Grid.Reset();
	TestEqual(TEXT("an empty picture"), static_cast<int32>(Pixel(0, 0).A), 0);
	return true;
}

#endif
