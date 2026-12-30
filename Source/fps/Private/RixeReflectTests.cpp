// Automation tests of the cached Blueprint variable lookup and of the start of the match clock.
#include "RixeMatchClock.h"
#include "RixeReflect.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeClientGameStateTest, "RIXE.MatchClock.ClientStateDestroyed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeClientGameStateTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ARixeGameState* Old = World->SpawnActor<ARixeGameState>();
	ARixeGameState* Current = World->SpawnActor<ARixeGameState>();
	if (TestNotNull(TEXT("old state"), Old) && TestNotNull(TEXT("current state"), Current))
	{
		Old->SwapRoles();
		Current->SwapRoles();
		World->SetGameState(Current);
		World->DestroyActor(Old, true);
		TestTrue(TEXT("late removal preserves the replacement"), World->GetGameState() == Current);
		World->DestroyActor(Current, true);
		TestNull(TEXT("HUD cannot retrieve a destroyed state"), World->GetGameState());
		for (const FLevelCollection& Collection : World->GetLevelCollections())
		{
			TestNull(TEXT("level switches cannot restore the destroyed state"), Collection.GetGameState());
		}
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeReflectCacheTest, "RIXE.Reflect.CachedLookup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeReflectCacheTest::RunTest(const FString& Parameters)
{
	const UClass* PawnBP = LoadClass<APawn>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterCharacter.BP_ShooterCharacter_C"));
	if (!TestNotNull(TEXT("BP_ShooterCharacter loads"), PawnBP))
	{
		return false;
	}
	for (const TCHAR* Text : { TEXT("Team Byte"), TEXT("Current HP"), TEXT("Current Weapon"), TEXT("No Such Variable") })
	{
		const FName Name(Text);
		const FProperty* Direct = PawnBP->FindPropertyByName(Name);
		TestTrue(FString::Printf(TEXT("%s: first lookup"), Text), RixeReflect::FindCached(PawnBP, Name) == Direct);
		TestTrue(FString::Printf(TEXT("%s: remembered lookup"), Text), RixeReflect::FindCached(PawnBP, Name) == Direct);
	}
	TestNull(TEXT("another class keeps its own answer"), RixeReflect::FindCached(APawn::StaticClass(), TEXT("Team Byte")));
	TestNull(TEXT("no class"), RixeReflect::FindCached(nullptr, TEXT("Team Byte")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMatchClockStartTest, "RIXE.MatchClock.Start",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMatchClockStartTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("every mode has a full eight seconds"), ARixeGameState::WarmupSeconds, 8.0);
	TestTrue(TEXT("team members"), ARixeGameState::CanSharePractice(false, false, 1, 1));
	TestFalse(TEXT("opponents"), ARixeGameState::CanSharePractice(false, false, 0, 1));
	TestFalse(TEXT("unassigned"), ARixeGameState::CanSharePractice(false, false, -1, -1));
	TestFalse(TEXT("FFA even on the same underlying team"), ARixeGameState::CanSharePractice(true, false, 0, 0));
	TestTrue(TEXT("FFA self"), ARixeGameState::CanSharePractice(true, true, -1, -1));
	TestTrue(TEXT("everybody loaded"), URixeMatchLibrary::CanStartClock(2, 0, 0.0));
	TestFalse(TEXT("one player still loading"), URixeMatchLibrary::CanStartClock(1, 1, 5.0));
	TestFalse(TEXT("nobody there yet"), URixeMatchLibrary::CanStartClock(0, 0, 5.0));
	TestTrue(TEXT("a player who never loads does not block the match"), URixeMatchLibrary::CanStartClock(1, 1, 20.0));
	return true;
}

#endif
