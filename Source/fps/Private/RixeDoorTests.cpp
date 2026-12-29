#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeCharacter.h"
#include "RixeDoor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeDoorSeamTest, "RIXE.Interaction.DoorSeam",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeDoorSeamTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Left = World->SpawnActor<ARixeDoor>(FVector(-100, 0, 0), FRotator::ZeroRotator);
	auto* Right = World->SpawnActor<ARixeDoor>(FVector(100, 0, 0), FRotator(0, 180, 0));
	auto* Player = World->SpawnActor<ARixeCharacter>(FVector(0, -120, 92), FRotator(0, 90, 0));
	for (double Side : {-120., 120.})
	{
		Player->SetActorLocation(FVector(0, Side, 92));
		TestTrue(TEXT("left leaf at the seam"), Player->RixeServerCanReach(Left));
		TestTrue(TEXT("right leaf at the seam"), Player->RixeServerCanReach(Right));
	}
	World->SpawnActor<ARixeDoor>(FVector(-50, 60, 0), FRotator::ZeroRotator);
	TestFalse(TEXT("an intervening leaf still blocks interaction"), Player->RixeServerCanReach(Right));
	Player->SetActorLocation(FVector(0, -1000, 92));
	TestFalse(TEXT("no remote opening"), Player->RixeServerCanReach(Left));
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
