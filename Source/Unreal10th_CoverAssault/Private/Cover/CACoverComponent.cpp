#include "Cover/CACoverComponent.h"
#include "Cover/CACoverActor.h"
#include "Character/CAPlayerCharacter.h"
#include "Weapons/CAWeapon.h"
#include "GameFramework/CharacterMovementComponent.h"

UCACoverComponent::UCACoverComponent() { PrimaryComponentTick.bCanEverTick = false; }
void UCACoverComponent::RegisterCandidate(ACACoverActor* Cover) { if (IsValid(Cover)) Candidates.Add(Cover); }
void UCACoverComponent::UnregisterCandidate(ACACoverActor* Cover) { Candidates.Remove(Cover); }
ACACoverActor* UCACoverComponent::GetAvailableCover() const
{
    ACACoverActor* Best = nullptr;
    double BestDistance = TNumericLimits<double>::Max();
    for (const TWeakObjectPtr<ACACoverActor>& Candidate : Candidates)
    {
        if (!Candidate.IsValid() || !Candidate->IsAvailable()) continue;
        const double Distance = FVector::DistSquared(GetOwner()->GetActorLocation(), Candidate->GetCoverTransform().GetLocation());
        if (Distance < BestDistance) { Best = Candidate.Get(); BestDistance = Distance; }
    }
    return Best;
}
bool UCACoverComponent::ToggleCover()
{
    return IsInCover() ? ExitCover() : TryEnterCover(GetAvailableCover());
}
bool UCACoverComponent::TryEnterCover(ACACoverActor* Cover)
{
    ACAPlayerCharacter* Character = Cast<ACAPlayerCharacter>(GetOwner());
    if (!Character || !Character->IsAlive() || IsInCover() || !IsValid(Cover)
        || (Character->GetWeapon() && Character->GetWeapon()->IsReloading()) || !Cover->TryOccupy(this)) return false;
    const FTransform Anchor = Cover->GetCoverTransform();
    if (!Character->SetActorLocationAndRotation(Anchor.GetLocation(), Anchor.Rotator(), false, nullptr, ETeleportType::None))
    {
        Cover->Release(this);
        return false;
    }
    CurrentCover = Cover;
    Character->SetAiming(false);
    Character->StopJumping();
    Character->GetCharacterMovement()->StopMovementImmediately();
    OnCoverChanged.Broadcast(true);
    return true;
}
bool UCACoverComponent::ExitCover(bool bForced)
{
    if (!IsInCover()) return false;
    ACAPlayerCharacter* Character = Cast<ACAPlayerCharacter>(GetOwner());
    ACAWeapon* Weapon = Character ? Character->GetWeapon() : nullptr;
    if (!bForced && (Weapon && Weapon->IsReloading())) return false;
    if (!bForced && Character && !Character->IsAlive()) return false;
    if (Character)
    {
        FVector Location = Character->GetActorLocation();
        Location.X = 0.0;
        // Original OutCover changes location without sweeping or changing rotation.
        Character->SetActorLocation(Location, false, nullptr, ETeleportType::None);
    }
    ACACoverActor* Previous = CurrentCover.Get();
    CurrentCover.Reset();
    if (Weapon) Weapon->CancelReload();
    if (IsValid(Previous)) Previous->Release(this);
    OnCoverChanged.Broadcast(false);
    return true;
}
void UCACoverComponent::HandleCoverUnavailable(ACACoverActor* Cover)
{
    UnregisterCandidate(Cover);
    if (CurrentCover == Cover) ExitCover(true);
}
void UCACoverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (CurrentCover.IsValid()) CurrentCover->Release(this);
    CurrentCover.Reset();
    Candidates.Empty();
    Super::EndPlay(EndPlayReason);
}
