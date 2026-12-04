#include "Tests/FoundationSmoke.h"

#if !UE_BUILD_SHIPPING
#include "Character/PlayerCharacter.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/MainGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/SpringArmComponent.h"
#include "Gameplay/HealthComponent.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Player/MainPlayerController.h"
#include "Tickable.h"

namespace FoundationSmoke
{
    enum class EPhase { Boot, Move, Aim, ReleaseAim, Jump, Health, WaitingForRestart, AfterRestart, Finished };

    class FRunner final : public FTickableGameObject
    {
    public:
        explicit FRunner(AMainGameMode* InMode) : Mode(InMode), StartedAt(FPlatformTime::Seconds()) {}
        void AttachNewRun(AMainGameMode* InMode)
        {
            Mode = InMode;
            Phase = EPhase::AfterRestart;
            PhaseTime = 0.0f;
        }
        virtual TStatId GetStatId() const override
        {
            RETURN_QUICK_DECLARE_CYCLE_STAT(FoundationSmoke, STATGROUP_Tickables);
        }
        virtual bool IsTickable() const override { return Phase != EPhase::Finished; }
        virtual UWorld* GetTickableGameObjectWorld() const override
        {
            return Mode.IsValid() ? Mode->GetWorld() : nullptr;
        }
        virtual void Tick(float DeltaSeconds) override
        {
            if (FPlatformTime::Seconds() - StartedAt > 30.0)
            {
                Check(false, TEXT("Integration test timeout"));
                Finish();
                return;
            }
            if (!Mode.IsValid() || !Mode->GetWorld()->HasBegunPlay()) return;
            UWorld* World = Mode->GetWorld();
            AMainPlayerController* Controller = Cast<AMainPlayerController>(UGameplayStatics::GetPlayerController(World, 0));
            APlayerCharacter* Pawn = Controller ? Cast<APlayerCharacter>(Controller->GetPawn()) : nullptr;
            PhaseTime += DeltaSeconds;
            if (!Pawn)
            {
                if (PhaseTime > 3.0f) { Check(false, TEXT("Configured C++ pawn was not spawned")); Finish(); }
                return;
            }
            UHealthComponent* Health = Pawn->GetHealthComponent();
            if (!Health) { Check(false, TEXT("Native health component unavailable")); Finish(); return; }
            ULocalPlayer* LocalUser = Controller->GetLocalPlayer();
            UEnhancedInputLocalPlayerSubsystem* Input = LocalUser
                ? LocalUser->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
            if (!Input) { Check(false, TEXT("Enhanced Input subsystem unavailable")); Finish(); return; }

            switch (Phase)
            {
            case EPhase::Boot:
                Check(Health->GetCurrentHealth() == 100.0f && Pawn->IsAlive(), TEXT("Runtime pawn starts alive with one hundred health"));
                if (!Check(Pawn->MoveAction && Pawn->AimAction && Pawn->JumpAction && Pawn->MouseLookAction,
                    TEXT("Native pawn has its input assets"))) { Finish(); return; }
                VerifyCameraTimelines(Pawn);
                StartLocation = Pawn->GetActorLocation();
                Advance(EPhase::Move);
                break;
            case EPhase::Move:
                Input->InjectInputForAction(Pawn->MoveAction, FInputActionValue(FVector2D(1.0f, 0.0f)), {}, {});
                if (PhaseTime >= 0.4f)
                {
                    Check(Pawn->GetActorLocation().Y > StartLocation.Y + 10.0f, TEXT("Injected movement moves along world Y"));
                    Check(FMath::Abs(Pawn->GetActorLocation().X - StartLocation.X) < 1.0f, TEXT("Movement does not add a forward axis"));
                    Advance(EPhase::Aim);
                }
                break;
            case EPhase::Aim:
                Input->InjectInputForAction(Pawn->AimAction, FInputActionValue(true), {}, {});
                if (PhaseTime >= 0.4f)
                {
                    Check(Pawn->IsAiming(), TEXT("Injected aim activates native state"));
                    Check(Pawn->CameraBoom->TargetArmLength < Pawn->HipCameraDistance - 50.0f,
                        TEXT("Aim transitions the camera distance"));
                    Advance(EPhase::ReleaseAim);
                }
                break;
            case EPhase::ReleaseAim:
                Input->InjectInputForAction(Pawn->AimAction, FInputActionValue(false), {}, {});
                if (PhaseTime >= 0.2f)
                {
                    Check(!Pawn->IsAiming(), TEXT("Releasing aim clears native state"));
                    StartJumpZ = Pawn->GetActorLocation().Z;
                    Advance(EPhase::Jump);
                }
                break;
            case EPhase::Jump:
                Input->InjectInputForAction(Pawn->JumpAction, FInputActionValue(PhaseTime < 0.15f), {}, {});
                if (PhaseTime >= 0.25f)
                {
                    Check(Pawn->GetActorLocation().Z > StartJumpZ + 10.0f, TEXT("Injected jump raises the capsule"));
                    Advance(EPhase::Health);
                }
                break;
            case EPhase::Health:
                UGameplayStatics::ApplyDamage(Pawn, 10.0f, Controller, Controller, UDamageType::StaticClass());
                Check(Health->GetCurrentHealth() == 90.0f && Pawn->IsAlive(),
                    TEXT("One ten-damage hit reduces health from one hundred to ninety exactly once"));
                UGameplayStatics::ApplyDamage(Pawn, 10.0f, Controller, Controller, UDamageType::StaticClass());
                Check(Health->GetCurrentHealth() == 80.0f,
                    TEXT("Immediate second hit reduces health to eighty without life-system invulnerability"));
                UGameplayStatics::ApplyDamage(Pawn, 0.0f, Controller, Controller, UDamageType::StaticClass());
                Check(Health->GetCurrentHealth() == 80.0f, TEXT("Zero damage leaves health unchanged"));
                Pawn->SetAiming(true);
                UGameplayStatics::ApplyDamage(Pawn, 1000.0f, Controller, Controller, UDamageType::StaticClass());
                Check(Health->GetCurrentHealth() == 0.0f && !Pawn->IsAlive() && !Mode->IsRunOver(),
                    TEXT("Overkill clamps health to zero and starts death delay"));
                Check(!Pawn->IsAiming() && Pawn->GetCharacterMovement()->MovementMode == MOVE_None,
                    TEXT("Death cancels aim and disables movement"));
                Check(UGameplayStatics::ApplyDamage(Pawn, 10.0f, Controller, Controller, UDamageType::StaticClass()) == 0.0f
                    && Health->GetCurrentHealth() == 0.0f, TEXT("Damage after death is rejected without negative health"));
                Advance(EPhase::WaitingForRestart);
                Controller->Restart();
                break;

            case EPhase::WaitingForRestart:
                if (PhaseTime >= 2.1f)
                {
                    Check(Mode->IsRunOver(), TEXT("Death finishes run after two seconds"));
                    Controller->Restart();
                    PhaseTime = 0.0f;
                }
                break;

            case EPhase::AfterRestart:
                if (PhaseTime >= 0.15f)
                {
                    Check(!Mode->IsRunOver() && Health->GetCurrentHealth() == 100.0f && Pawn->IsAlive(),
                        TEXT("Restart reloads the current map and resets the run"));
                    Finish();
                }
                break;
            default:
                break;
            }
        }
    private:
        TWeakObjectPtr<AMainGameMode> Mode;
        EPhase Phase = EPhase::Boot;
        float PhaseTime = 0.0f;
        float StartJumpZ = 0.0f;
        double StartedAt;
        FVector StartLocation = FVector::ZeroVector;
        bool bFailed = false;
        FString Report;

        bool Check(bool bCondition, const TCHAR* Description)
        {
            bFailed |= !bCondition;
            const FString Line = FString::Printf(TEXT("%s %s\n"), bCondition ? TEXT("PASS") : TEXT("FAIL"), Description);
            Report += Line;
            UE_LOG(LogTemp, Display, TEXT("COVERASSAULT_SMOKE %s"), *Line);
            return bCondition;
        }
        void VerifyCameraTimelines(APlayerCharacter* Pawn)
        {
            const bool bWasTickEnabled = Pawn->IsActorTickEnabled();
            Pawn->SetActorTickEnabled(false);
            auto CameraIs = [Pawn](float Distance, const FVector& Offset)
            {
                return FMath::IsNearlyEqual(Pawn->CameraBoom->TargetArmLength, Distance, 0.01f)
                    && Pawn->CameraBoom->SocketOffset.Equals(Offset, 0.01f);
            };
            Check(FMath::IsNearlyEqual(Pawn->AimCameraBlendDuration, 0.15f), TEXT("Aim camera duration is the original 0.15 seconds"));
            Pawn->SetAiming(true);
            Check(CameraIs(400.0f, FVector::ZeroVector), TEXT("ZoomIn PlayFromStart evaluates its original start point"));
            Pawn->Tick(0.05f);
            Check(CameraIs(316.666667f, FVector(0.0f, 16.666667f, 0.333333f)), TEXT("ZoomIn at 0.05 seconds matches original linear curve"));
            Pawn->Tick(0.05f);
            Check(CameraIs(233.333333f, FVector(0.0f, 33.333333f, 0.666667f)), TEXT("ZoomIn at 0.10 seconds matches original linear curve"));
            Pawn->Tick(0.05f);
            Check(CameraIs(150.0f, FVector(0.0f, 50.0f, 1.0f)) && Pawn->bUseControllerRotationYaw,
                TEXT("ZoomIn reaches the aim endpoint and rotation at 0.15 seconds"));
            Pawn->SetAiming(false);
            Pawn->Tick(0.05f);
            Check(CameraIs(233.333333f, FVector(0.0f, 33.333333f, 0.666667f)), TEXT("ZoomOut at 0.05 seconds matches original linear curve"));
            Pawn->Tick(0.10f);
            Check(CameraIs(400.0f, FVector::ZeroVector) && !Pawn->bUseControllerRotationYaw,
                TEXT("ZoomOut reaches the hip endpoint and rotation at 0.15 seconds"));
            // Complete the preceding track before this isolated long-frame case.
            Pawn->Tick(0.001f);
            Pawn->SetAiming(true);
            Pawn->Tick(0.20f);
            Check(CameraIs(150.0f, FVector(0.0f, 50.0f, 1.0f)), TEXT("A long frame clamps ZoomIn to its endpoint"));
            Pawn->SetAiming(false);
            Pawn->Tick(0.20f);
            Check(CameraIs(400.0f, FVector::ZeroVector), TEXT("A long frame clamps ZoomOut to its endpoint"));
            Pawn->SetAiming(true);
            for (int32 Frame = 0; Frame < 9; ++Frame) Pawn->Tick(1.0f / 60.0f);
            Check(CameraIs(150.0f, FVector(0.0f, 50.0f, 1.0f)), TEXT("Nine 60fps frames reach the same 0.15-second aim endpoint"));
            Pawn->SetAiming(false);
            Pawn->Tick(0.20f);
            Pawn->SetAiming(true);
            Pawn->Tick(0.05f);
            Pawn->SetAiming(false);
            Check(CameraIs(150.0f, FVector(0.0f, 50.0f, 1.0f)), TEXT("Early release starts original ZoomOut from its fixed endpoint"));
            Pawn->Tick(0.03f);
            Pawn->SetAiming(true);
            Check(CameraIs(400.0f, FVector::ZeroVector), TEXT("Quick re-aim restarts original ZoomIn from its fixed endpoint"));
            Pawn->Tick(0.04f);
            Check(CameraIs(266.666667f, FVector(0.0f, 26.666667f, 0.533333f)),
                TEXT("Quick re-aim preserves independent outgoing track with explicit native write order"));
            Pawn->Tick(0.20f);
            Pawn->SetAiming(false);
            Pawn->Tick(0.20f);
            Pawn->SetActorTickEnabled(bWasTickEnabled);
        }
        void Advance(EPhase NewPhase) { Phase = NewPhase; PhaseTime = 0.0f; }
        void Finish()
        {
            Phase = EPhase::Finished;
            FFileHelper::SaveStringToFile(Report, *(FPaths::ProjectSavedDir() / TEXT("FoundationSmoke.txt")));
            UE_LOG(LogTemp, Display, TEXT("COVERASSAULT_SMOKE_RESULT=%s"), bFailed ? TEXT("FAILED") : TEXT("PASSED"));
            FPlatformMisc::RequestExitWithStatus(false, bFailed ? 1 : 0);
        }
    };
    static TUniquePtr<FRunner> Runner;

    void StartIfRequested(AMainGameMode* Mode)
    {
        if (!FParse::Param(FCommandLine::Get(), TEXT("FoundationSmoke"))) return;
        if (Runner) Runner->AttachNewRun(Mode);
        else Runner = MakeUnique<FRunner>(Mode);
    }
}
#endif
