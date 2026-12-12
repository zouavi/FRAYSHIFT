// Automation tests of the server authority rules of phase 2 item 2 (no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Authority; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeCharacter.h"
#include "RixeCharacterMovement.h"
#include "RixeScoreboard.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAuthorityDecidingDeathTest, "RIXE.Authority.DecidingDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeAuthorityDecidingDeathTest::RunTest(const FString& Parameters)
{
	// Score limit: the death that reached it (losing team) is counted although the match is already over.
	TestTrue(TEXT("red wins, a blue died"), FRixeKillCredit::CanBeDecidingDeath(1, false, 1));
	TestTrue(TEXT("blue wins, a red died"), FRixeKillCredit::CanBeDecidingDeath(2, false, 0));
	TestFalse(TEXT("red wins, a red died"), FRixeKillCredit::CanBeDecidingDeath(1, false, 0));
	TestFalse(TEXT("blue wins, a blue died"), FRixeKillCredit::CanBeDecidingDeath(2, false, 1));
	TestFalse(TEXT("unknown victim team"), FRixeKillCredit::CanBeDecidingDeath(1, false, -1));
	// Result on time: no death decided it.
	TestFalse(TEXT("red wins on time"), FRixeKillCredit::CanBeDecidingDeath(1, true, 1));
	TestFalse(TEXT("blue wins on time"), FRixeKillCredit::CanBeDecidingDeath(2, true, 0));
	TestFalse(TEXT("draw"), FRixeKillCredit::CanBeDecidingDeath(3, true, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAuthorityActionGateTest, "RIXE.Authority.ActionGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeAuthorityActionGateTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("alive, match running"), ARixeCharacter::RixeIsActionAllowed(0, true, 100.0));
	TestTrue(TEXT("no health variable"), ARixeCharacter::RixeIsActionAllowed(0, false, 0.0));
	TestFalse(TEXT("dead"), ARixeCharacter::RixeIsActionAllowed(0, true, 0.0));
	TestFalse(TEXT("overkill"), ARixeCharacter::RixeIsActionAllowed(0, true, -35.0));
	TestFalse(TEXT("red won"), ARixeCharacter::RixeIsActionAllowed(1, true, 100.0));
	TestFalse(TEXT("draw"), ARixeCharacter::RixeIsActionAllowed(3, false, 0.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAuthorityDeadMovementTest, "RIXE.Authority.DeadMovement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeAuthorityDeadMovementTest::RunTest(const FString& Parameters)
{
	UClass* PawnClass = LoadClass<ARixeCharacter>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterCharacter.BP_ShooterCharacter_C"));
	if (!TestNotNull(TEXT("BP_ShooterCharacter is an ARixeCharacter"), PawnClass))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ARixeCharacter* Pawn = World->SpawnActor<ARixeCharacter>(PawnClass);
	URixeCharacterMovement* Move = Pawn ? Cast<URixeCharacterMovement>(Pawn->GetCharacterMovement()) : nullptr;
	const FNumericProperty* Health = CastField<FNumericProperty>(PawnClass->FindPropertyByName(TEXT("Current HP")));
	const FStructProperty* Accel = FindFProperty<FStructProperty>(UCharacterMovementComponent::StaticClass(), TEXT("Acceleration"));
	if (TestNotNull(TEXT("pawn"), Pawn) && TestNotNull(TEXT("movement"), Move) && TestNotNull(TEXT("Current HP"), Health)
		&& TestNotNull(TEXT("Acceleration"), Accel))
	{
		auto SetHealth = [&](double Value)
		{
			void* Ptr = Health->ContainerPtrToValuePtr<void>(Pawn);
			if (Health->IsFloatingPoint()) { Health->SetFloatingPointPropertyValue(Ptr, Value); }
			else { Health->SetIntPropertyValue(Ptr, static_cast<int64>(Value)); }
		};
		Move->SetMovementMode(MOVE_Walking);

		SetHealth(100.0);
		TestFalse(TEXT("alive"), Move->RixeServerOwnerIsDead());
		TestTrue(TEXT("alive: may jump"), Move->CanAttemptJump());
		*Accel->ContainerPtrToValuePtr<FVector>(Move) = FVector(1000.0, 0.0, 0.0);
		Move->UpdateCharacterStateBeforeMovement(0.016f);
		TestFalse(TEXT("alive: input kept"), Move->GetCurrentAcceleration().IsNearlyZero());

		SetHealth(0.0);
		TestTrue(TEXT("dead"), Move->RixeServerOwnerIsDead());
		TestFalse(TEXT("dead: no jump"), Move->CanAttemptJump());
		*Accel->ContainerPtrToValuePtr<FVector>(Move) = FVector(1000.0, 0.0, 0.0);
		Move->UpdateCharacterStateBeforeMovement(0.016f);
		TestTrue(TEXT("dead: input ignored"), Move->GetCurrentAcceleration().IsNearlyZero());
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
