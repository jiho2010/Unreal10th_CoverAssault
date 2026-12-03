#include "Tests/CACombatSmoke.h"
#if !UE_BUILD_SHIPPING
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Tests/CADamageEventProbe.h"
#include "UObject/StrongObjectPtr.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/CAPlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/WidgetComponent.h"
#include "Components/ProgressBar.h"
#include "UI/CAHealthBarWidget.h"
#include "Cover/CACoverActor.h"
#include "Cover/CACoverComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Game/CAGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/CAHealthComponent.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Tickable.h"
#include "Weapons/CAWeapon.h"
#include "UnrealClient.h"

namespace CACombatSmoke
{
    enum class EPhase { Boot, Aim, Cooldown, CoverBreak, Restored, RestoredEntry, ReloadStarted, ReloadPaused, Reloaded, InputShot, Interrupted, Destroyed, Death, Done };
    class FRunner final : public FTickableGameObject
    {
    public:
        explicit FRunner(ACAGameMode* InMode) : Mode(InMode), Started(FPlatformTime::Seconds()) {}
        virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(CACombatSmoke, STATGROUP_Tickables); }
        virtual bool IsTickable() const override { return Phase != EPhase::Done; }
        virtual UWorld* GetTickableGameObjectWorld() const override { return Mode.IsValid() ? Mode->GetWorld() : nullptr; }
        virtual void Tick(float DeltaSeconds) override
        {
            if (FPlatformTime::Seconds() - Started > 45.0) { Check(false, TEXT("Timeout")); Finish(); return; }
            if (!Mode.IsValid() || !Mode->GetWorld()->HasBegunPlay()) return;
            UWorld* World = Mode->GetWorld();
            APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
            ACAPlayerCharacter* Pawn = PC ? Cast<ACAPlayerCharacter>(PC->GetPawn()) : nullptr;
            Time += DeltaSeconds;
            if (!Pawn || !Pawn->GetWeapon()) { if (Time > 3) { Check(false, TEXT("Native pawn/weapon spawn")); Finish(); } return; }
            ACAWeapon* Weapon = Pawn->GetWeapon();
            UCACoverComponent* Cover = Pawn->CoverComponent;
            UEnhancedInputLocalPlayerSubsystem* Input = PC->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
            if (!Input) { Check(false, TEXT("Input subsystem")); Finish(); return; }
            switch (Phase)
            {
            case EPhase::Boot:
                if (Time < 0.3f) break;
                if (!Check(Pawn->FireAction && Pawn->ReloadAction && Pawn->CoverAction && Weapon->ReloadMontage
                    && Pawn->GetMesh()->GetAnimInstance(), TEXT("Combat assets and rifle animation load"))) { Finish(); return; }
                Pawn->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
                Check(Weapon->GetAmmo() == 50 && !Weapon->TryFire() && Weapon->GetAmmo() == 50, TEXT("Hip firing rejected without ammo loss"));
                Check(!Weapon->TryReload(), TEXT("Reload outside cover rejected"));
                Capture(TEXT("01_Hip"));
                PC->SetControlRotation(FRotator::ZeroRotator);
                Pawn->SetActorRotation(FRotator::ZeroRotator);
                Advance(EPhase::Aim);
                break;
            case EPhase::Aim:
                Input->InjectInputForAction(Pawn->AimAction, FInputActionValue(true), {}, {});
                if (Time < 0.4f) break;
                {
                    Capture(TEXT("02_Aim"));
                    const FVector Center = PC->PlayerCameraManager->GetCameraLocation() + PC->PlayerCameraManager->GetCameraRotation().Vector() * 700.0f;
                    Target = SpawnCover(World, Center - FVector(0, 0, 80));
                    CheckCoverHealth(Target.Get(), 1.0f, TEXT("Cover health bar starts at one hundred percent"));
                    TStrongObjectPtr<UCADamageEventProbe> Probe(NewObject<UCADamageEventProbe>());
                    Target->OnTakeAnyDamage.AddDynamic(Probe.Get(), &UCADamageEventProbe::HandleAnyDamage);
                    Target->OnTakePointDamage.AddDynamic(Probe.Get(), &UCADamageEventProbe::HandlePointDamage);
                    Target->HealthComponent->OnHealthChanged.AddDynamic(Probe.Get(), &UCADamageEventProbe::HandleHealthChanged);
                    Check(Pawn->IsAiming() && Weapon->TryFire(), TEXT("Aim enables a damaging shot"));
                    Check(!Weapon->TryFire() && Weapon->GetAmmo() == 49, TEXT("Fire cooldown rejects same-frame repeat"));
                    Check(FMath::IsNearlyEqual(Target->HealthComponent->GetCurrentHealth(), 495.0f), TEXT("Camera trace applies five damage"));
                    CheckCoverHealth(Target.Get(), 0.99f, TEXT("Damage event updates rendered progress bar to health ratio"));
                    Capture(TEXT("04_CoverHealthHit"));
                    Check(Probe->AnyDamageCalls == 1 && Probe->PointDamageCalls == 0
                        && FMath::IsNearlyEqual(Probe->LastDamage, 5.0f),
                        TEXT("One shot emits one general damage event and no point damage event"));
                    Check(Probe->HealthChanges == 1 && FMath::IsNearlyEqual(Probe->LastHealth, 495.0f),
                        TEXT("One shot emits one health update; rejected cooldown shot emits no extra update"));
                    Target->OnTakeAnyDamage.RemoveAll(Probe.Get());
                    Target->OnTakePointDamage.RemoveAll(Probe.Get());
                    Target->HealthComponent->OnHealthChanged.RemoveAll(Probe.Get());
                    Advance(EPhase::Cooldown);
                }
                break;
            case EPhase::Cooldown:
                Input->InjectInputForAction(Pawn->AimAction, FInputActionValue(true), {}, {});
                if (Time < 0.2f) break;
                Weapon->FireInterval = 0;
                {
                    int32 Shots = 0;
                    for (int32 Index = 0; Index < 49; ++Index) Shots += Weapon->TryFire() ? 1 : 0;
                    Check(Shots == 49 && Weapon->GetAmmo() == 0 && !Weapon->TryFire(), TEXT("All fifty rounds fire, round fifty-one rejected"));
                    Check(FMath::IsNearlyEqual(Target->HealthComponent->GetCurrentHealth(), 250.0f), TEXT("All fifty rounds deal damage, including final round"));
                    CheckCoverHealth(Target.Get(), 0.5f, TEXT("Repeated damage reduces cover health bar to fifty percent"));
                    FActorSpawnParameters TestSpawn;
                    TestSpawn.Owner = Pawn;
                    TestSpawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                    ACAWeapon* ObstructionWeapon = World->SpawnActor<ACAWeapon>(Pawn->GetActorLocation(), FRotator::ZeroRotator, TestSpawn);
                    const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
                    const FVector Direction = PC->PlayerCameraManager->GetCameraRotation().Vector();
                    ObstructionWeapon->FireInterval = 0.0f;
                    ObstructionWeapon->Muzzle->SetWorldLocation(Eye + Direction * 300 - FVector(0, 0, 100));
                    ACACoverActor* Obstruction = SpawnCover(World, Eye + Direction * 400 - FVector(0, 0, 200));
                    Check(ObstructionWeapon->TryFire() && Obstruction->HealthComponent->GetCurrentHealth() == 500
                        && Target->HealthComponent->GetCurrentHealth() == 245,
                        TEXT("Muzzle-only obstruction does not change the camera hit target"));
                    Obstruction->SetActorLocation(Eye + Direction * 400 - FVector(0, 0, 80));
                    Check(ObstructionWeapon->TryFire() && Obstruction->HealthComponent->GetCurrentHealth() == 495
                        && Target->HealthComponent->GetCurrentHealth() == 245,
                        TEXT("Camera obstruction receives damage and protects the target behind it"));
                    const FVector AlternateEye = Eye + FVector(0, 1500, 500);
                    ACameraActor* TestCamera = World->SpawnActor<ACameraActor>(AlternateEye,
                        PC->PlayerCameraManager->GetCameraRotation(), TestSpawn);
                    ACACoverActor* AlternateTarget = SpawnCover(World, AlternateEye + Direction * 700 - FVector(0, 0, 80));
                    if (!TestCamera || !AlternateTarget) { Check(false, TEXT("Alternate camera test setup")); Finish(); return; }
                    PC->SetViewTarget(TestCamera);
                    PC->PlayerCameraManager->UpdateCamera(0.0f);
                    Check(ObstructionWeapon->TryFire() && AlternateTarget->HealthComponent->GetCurrentHealth() == 495
                        && Target->HealthComponent->GetCurrentHealth() == 245,
                        TEXT("Shot follows PlayerCameraManager view target instead of the pawn camera component"));
                    PC->SetViewTarget(Pawn);
                    PC->PlayerCameraManager->UpdateCamera(0.0f);
                    TestCamera->Destroy();
                    AlternateTarget->Destroy();
                    ObstructionWeapon->Destroy();
                    Obstruction->Destroy();
                    Target->Destroy();
                    const FVector Base(150, Pawn->GetActorLocation().Y, 0);
                    MainCover = SpawnCover(World, Base);
                    OtherCover = SpawnCover(World, Base + FVector(0, 400, 0));
                    MainCover->RespawnDelay = 0.25f;
                    Check(!Cover->TryEnterCover(OtherCover.Get()), TEXT("Distant cover cannot be occupied"));
                    MainCover->InteractionArea->UpdateOverlaps();
                    Check(Cover->TryEnterCover(MainCover.Get()) && !Pawn->IsAiming() && Pawn->IsInCover,
                        TEXT("Nearby cover snaps player and cancels aim"));
                    CoveredLocation = Pawn->GetActorLocation();
                    UAnimMontage* LoadedReloadMontage = Weapon->ReloadMontage;
                    Weapon->ReloadMontage = nullptr;
                    Check(!Weapon->TryReload() && !Weapon->IsReloading() && Weapon->GetAmmo() == 0,
                        TEXT("Missing reload montage rejects reload without changing ammo or state"));
                    Weapon->ReloadMontage = LoadedReloadMontage;
                    Check(Weapon->TryReload() && !Weapon->TryReload() && !Cover->ToggleCover(), TEXT("Cover-only reload blocks duplicate reload and voluntary exit"));
                    UGameplayStatics::ApplyDamage(OtherCover.Get(), 500, PC, Pawn, nullptr);
                    Check(Cover->GetCurrentCover() == MainCover.Get() && Weapon->IsReloading(), TEXT("Breaking another cover preserves current cover and reload"));
                    Advance(EPhase::CoverBreak);
                }
                break;
            case EPhase::CoverBreak:
                Input->InjectInputForAction(Pawn->MoveAction, FInputActionValue(FVector2D(1, 0)), {}, {});
                Input->InjectInputForAction(Pawn->JumpAction, FInputActionValue(true), {}, {});
                Input->InjectInputForAction(Pawn->AimAction, FInputActionValue(true), {}, {});
                if (Time < 0.1f) break;
                Check(FVector::DistSquaredXY(Pawn->GetActorLocation(), CoveredLocation) < 1.0f
                    && !Pawn->GetCharacterMovement()->IsFalling() && !Pawn->IsAiming(),
                    TEXT("Cover blocks movement, jump, and aim input"));
                Capture(TEXT("03_Cover"));
                {
                    Pawn->SetActorRotation(FRotator(0, 37, 0));
                    const FVector BeforeExit = Pawn->GetActorLocation();
                    const FRotator BeforeRotation = Pawn->GetActorRotation();
                    UGameplayStatics::ApplyDamage(MainCover.Get(), 500, PC, Pawn, nullptr);
                    Check(!Cover->IsInCover() && !Pawn->IsInCover && !Weapon->IsReloading() && !MainCover->IsAvailable(),
                        TEXT("Current cover destruction exits and cancels reload"));
                    Check(Pawn->GetActorLocation().Equals(FVector(0, BeforeExit.Y, BeforeExit.Z), 0.01f),
                        TEXT("Forced cover exit sets X zero and preserves current Y and Z"));
                    Check(Pawn->GetActorRotation().Equals(BeforeRotation, 0.01f),
                        TEXT("Forced cover exit preserves current rotation"));
                    CheckCoverHealth(MainCover.Get(), 0.0f, TEXT("Destroyed cover health bar reaches zero percent"));
                    Check(!MainCover->HealthBarWidget->IsVisible(), TEXT("Destroyed cover hides world health bar"));
                }
                Advance(EPhase::Restored);
                break;
            case EPhase::Restored:
                if (Time < 0.55f) break;
                Check(Weapon->GetAmmo() == 0, TEXT("Canceled reload montage never grants ammo"));
                Check(MainCover->IsAvailable() && MainCover->HealthComponent->GetCurrentHealth() == 500,
                    TEXT("Destroyed cover restores full health after delay"));
                CheckCoverHealth(MainCover.Get(), 1.0f, TEXT("Restored cover health bar returns to one hundred percent"));
                Check(MainCover->HealthBarWidget->IsVisible(), TEXT("Restored cover shows world health bar"));
                UGameplayStatics::ApplyDamage(MainCover.Get(), 100.0f, PC, Pawn, nullptr);
                CheckCoverHealth(MainCover.Get(), 0.8f, TEXT("Restored cover continues receiving health change events"));
                MainCover->InteractionArea->UpdateOverlaps();
                Input->InjectInputForAction(Pawn->CoverAction, FInputActionValue(true), {}, {});
                Advance(EPhase::RestoredEntry);
                break;
            case EPhase::RestoredEntry:
                if (Time < 0.1f) break;
                Check(Cover->GetCurrentCover() == MainCover.Get(), TEXT("F input occupies restored cover"));
                Input->InjectInputForAction(Pawn->ReloadAction, FInputActionValue(true), {}, {});
                Advance(EPhase::ReloadStarted);
                break;
            case EPhase::ReloadStarted:
                if (Time < 0.1f) break;
                Check(Weapon->IsReloading() && Weapon->GetAmmo() == 0
                    && FMath::IsNearlyEqual(Pawn->GetMesh()->GetAnimInstance()->Montage_GetPlayRate(Weapon->ReloadMontage), 1.0f),
                    TEXT("Reload uses original montage play rate one and does not grant ammo early"));
                Pawn->GetMesh()->GetAnimInstance()->Montage_Pause(Weapon->ReloadMontage);
                Advance(EPhase::ReloadPaused);
                break;
            case EPhase::ReloadPaused:
                if (Time < Weapon->ReloadMontage->GetPlayLength() + 0.25f) break;
                Check(Weapon->IsReloading() && Weapon->GetAmmo() == 0,
                    TEXT("Paused montage grants no ammo even after its full duration has elapsed"));
                Pawn->GetMesh()->GetAnimInstance()->Montage_Resume(Weapon->ReloadMontage);
                Advance(EPhase::Reloaded);
                break;
            case EPhase::Reloaded:
                if (Time < Weapon->ReloadMontage->GetPlayLength() + 0.25f) break;
                Check(Weapon->GetAmmo() == 50 && !Weapon->IsReloading(), TEXT("R input completes covered reload to capacity"));
                {
                    Pawn->SetActorLocation(Pawn->GetActorLocation() + FVector(0, 17, 12));
                    Pawn->SetActorRotation(FRotator(0, -48, 0));
                    const FVector BeforeExit = Pawn->GetActorLocation();
                    const FRotator BeforeRotation = Pawn->GetActorRotation();
                    Check(Cover->ToggleCover(), TEXT("Exit allowed after reload"));
                    Check(Pawn->GetActorLocation().Equals(FVector(0, BeforeExit.Y, BeforeExit.Z), 0.01f),
                        TEXT("Voluntary cover exit preserves current Y and Z instead of restoring entry position"));
                    Check(Pawn->GetActorRotation().Equals(BeforeRotation, 0.01f),
                        TEXT("Voluntary cover exit preserves current rotation instead of restoring entry rotation"));
                }
                Input->InjectInputForAction(Pawn->AimAction, FInputActionValue(true), {}, {});
                Advance(EPhase::InputShot);
                break;
            case EPhase::InputShot:
                Input->InjectInputForAction(Pawn->AimAction, FInputActionValue(true), {}, {});
                if (Time < 0.3f) break;
                if (!bShotInjected)
                {
                    Input->InjectInputForAction(Pawn->FireAction, FInputActionValue(true), {}, {});
                    bShotInjected = true;
                    break;
                }
                Check(Weapon->GetAmmo() == 49, TEXT("LMB action reaches native weapon once"));
                MainCover->InteractionArea->UpdateOverlaps();
                Check(Cover->TryEnterCover(MainCover.Get()) && Weapon->TryReload(), TEXT("Reload can start again after one shot"));
                Pawn->GetMesh()->GetAnimInstance()->Montage_Stop(0.0f, Weapon->ReloadMontage);
                Advance(EPhase::Interrupted);
                break;
            case EPhase::Interrupted:
                if (Time < 0.55f) break;
                Check(!Weapon->IsReloading() && Weapon->GetAmmo() == 49, TEXT("Interrupted reload montage cancels ammo grant"));
                Check(Weapon->TryReload(), TEXT("Reload starts after interruption"));
                MainCover->Destroy();
                Check(!Cover->IsInCover() && !Weapon->IsReloading(), TEXT("Removing occupied cover releases ownership and reload"));
                Advance(EPhase::Destroyed);
                break;
            case EPhase::Destroyed:
                if (Time < 0.55f) break;
                Check(Weapon->GetAmmo() == 49, TEXT("Removed cover leaves no delayed ammo grant"));
                MainCover = SpawnCover(World, FVector(150, Pawn->GetActorLocation().Y, 0));
                MainCover->InteractionArea->UpdateOverlaps();
                Check(Cover->TryEnterCover(MainCover.Get()) && Weapon->TryReload(), TEXT("New cover can be used after previous cover removed"));
                UGameplayStatics::ApplyDamage(Pawn, 1000.0f, PC, Weapon, nullptr);
                Check(!Weapon->IsReloading() && !Cover->IsInCover() && !Pawn->IsAlive() && Pawn->GetHealthComponent()->GetCurrentHealth() == 0.0f && !Mode->IsRunOver(), TEXT("Health depletion clears reload and cover before delayed result"));
                Check(!Weapon->TryFire() && !Weapon->TryReload(), TEXT("Dead player cannot fire or reload"));
                Advance(EPhase::Death);
                break;
            case EPhase::Death:
                if (Time >= 2.1f)
                {
                    Check(Mode->IsRunOver(), TEXT("Death result appears after original two second delay"));
                    Check(Weapon->GetAmmo() == 49, TEXT("Death leaves no delayed ammo grant"));
                    Finish();
                }
                break;
            default: break;
            }
        }
    private:
        TWeakObjectPtr<ACAGameMode> Mode;
        TWeakObjectPtr<ACACoverActor> Target, MainCover, OtherCover;
        EPhase Phase = EPhase::Boot;
        double Started;
        float Time = 0;
        FVector CoveredLocation;
        bool bFailed = false, bShotInjected = false;
        FString Report;
        ACACoverActor* SpawnCover(UWorld* World, FVector Location)
        {
            FActorSpawnParameters Spawn;
            Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            return World->SpawnActor<ACACoverActor>(Location, FRotator::ZeroRotator, Spawn);
        }
        void CheckCoverHealth(ACACoverActor* Cover, float Expected, const TCHAR* Description)
        {
            UCAHealthBarWidget* Widget = Cover ? Cast<UCAHealthBarWidget>(Cover->HealthBarWidget->GetUserWidgetObject()) : nullptr;
            if (Widget) Widget->TakeWidget();
            UProgressBar* Bar = Widget ? Cast<UProgressBar>(Widget->GetWidgetFromName(TEXT("ProgressBar"))) : nullptr;
            Check(Bar && FMath::IsNearlyEqual(Bar->GetPercent(), Expected), Description);
        }
        bool Check(bool Condition, const TCHAR* Description)
        {
            bFailed |= !Condition;
            const FString Line = FString::Printf(TEXT("%s %s\n"), Condition ? TEXT("PASS") : TEXT("FAIL"), Description);
            Report += Line;
            UE_LOG(LogTemp, Display, TEXT("CA_COMBAT %s"), *Line);
            return Condition;
        }
        void Capture(const TCHAR* Name)
        {
            if (FParse::Param(FCommandLine::Get(), TEXT("CACombatCapture")))
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Validation/CombatVisual") / Name, true, false);
        }
        void Advance(EPhase NewPhase) { Phase = NewPhase; Time = 0; }
        void Finish()
        {
            Phase = EPhase::Done;
            FFileHelper::SaveStringToFile(Report, *(FPaths::ProjectSavedDir() / TEXT("CACombatSmoke.txt")));
            UE_LOG(LogTemp, Display, TEXT("CA_COMBAT_RESULT=%s"), bFailed ? TEXT("FAILED") : TEXT("PASSED"));
            FPlatformMisc::RequestExitWithStatus(false, bFailed ? 1 : 0);
        }
    };
    static TUniquePtr<FRunner> Runner;
    void StartIfRequested(ACAGameMode* Mode)
    {
        if (FParse::Param(FCommandLine::Get(), TEXT("CACombatSmoke"))) Runner = MakeUnique<FRunner>(Mode);
    }
}
#endif
