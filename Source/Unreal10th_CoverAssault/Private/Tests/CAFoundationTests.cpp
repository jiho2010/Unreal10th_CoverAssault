#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Gameplay/CAPlayerLifeComponent.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCALifeInitializationTest,
    "CoverAssault.Foundation.Lives.Initialization",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCALifeInitializationTest::RunTest(const FString& Parameters)
{
    UCAPlayerLifeComponent* Life = NewObject<UCAPlayerLifeComponent>(GetTransientPackage());
    Life->InitializeLives();
    TestEqual(TEXT("Initial test configuration starts with five lives"), Life->GetCurrentLives(), 5);
    Life->StartingLives = 20;
    Life->MaximumLives = 3;
    Life->InitializeLives();
    TestEqual(TEXT("Starting lives cannot exceed maximum"), Life->GetCurrentLives(), 3);
    Life->MaximumLives = -1;
    Life->StartingLives = -1;
    Life->InitializeLives();
    TestEqual(TEXT("Invalid maximum is normalized"), Life->MaximumLives, 1);
    TestEqual(TEXT("A new run begins alive"), Life->GetCurrentLives(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCALifeDamageTest,
    "CoverAssault.Foundation.Lives.DamageAndInvulnerability",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCALifeDamageTest::RunTest(const FString& Parameters)
{
    UCAPlayerLifeComponent* Life = NewObject<UCAPlayerLifeComponent>(GetTransientPackage());
    Life->InvulnerabilitySeconds = 10.0f;
    Life->InitializeLives();
    TestTrue(TEXT("First hit is accepted"), Life->ApplyHit());
    TestFalse(TEXT("Repeated overlapping hit is rejected"), Life->ApplyHit());
    TestEqual(TEXT("Overlap does not consume another life"), Life->GetCurrentLives(), 4);
    Life->InvulnerabilitySeconds = 0.0f;
    Life->LivesLostPerHit = 3;
    TestTrue(TEXT("Configured cost is applied"), Life->ApplyHit());
    TestEqual(TEXT("Three lives removed"), Life->GetCurrentLives(), 1);
    Life->ApplyHit();
    TestEqual(TEXT("Lives never become negative"), Life->GetCurrentLives(), 0);
    TestFalse(TEXT("Death rejects further hits"), Life->ApplyHit());
    TestFalse(TEXT("Player is no longer alive"), Life->IsAlive());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCALifeRecoveryTest,
    "CoverAssault.Foundation.Lives.RecoveryPolicy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCALifeRecoveryTest::RunTest(const FString& Parameters)
{
    UCAPlayerLifeComponent* Life = NewObject<UCAPlayerLifeComponent>(GetTransientPackage());
    Life->StartingLives = 3;
    Life->InvulnerabilitySeconds = 0.0f;
    Life->InitializeLives();
    TestEqual(TEXT("Page clear does not heal under boss policy"),
        Life->TryRecover(ECALifeRecoveryTrigger::PageClear), 0);
    TestEqual(TEXT("Boss clear restores configured amount"),
        Life->TryRecover(ECALifeRecoveryTrigger::BossClear), 2);
    Life->ApplyHit();
    TestEqual(TEXT("Recovery is capped at maximum"),
        Life->TryRecover(ECALifeRecoveryTrigger::BossClear), 1);
    Life->RecoveryTrigger = ECALifeRecoveryTrigger::Disabled;
    Life->ApplyHit();
    TestEqual(TEXT("Recovery can be disabled"),
        Life->TryRecover(ECALifeRecoveryTrigger::BossClear), 0);
    Life->RecoveryTrigger = ECALifeRecoveryTrigger::PageClear;
    TestEqual(TEXT("Recovery timing can be changed"),
        Life->TryRecover(ECALifeRecoveryTrigger::PageClear), 1);
    Life->LivesLostPerHit = 10;
    Life->ApplyHit();
    TestEqual(TEXT("Game over cannot be undone by a late clear event"),
        Life->TryRecover(ECALifeRecoveryTrigger::PageClear), 0);
    return true;
}

#endif
