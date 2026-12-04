#include "Cover/CoverComponent.h"
#include "Cover/CoverActor.h"
#include "Character/PlayerCharacter.h"
#include "Weapons/Weapon.h"
#include "GameFramework/CharacterMovementComponent.h"

UCoverComponent::UCoverComponent() { PrimaryComponentTick.bCanEverTick = false; }
void UCoverComponent::RegisterCandidate(ACoverActor* Cover) { if (IsValid(Cover)) Candidates.Add(Cover); }
void UCoverComponent::UnregisterCandidate(ACoverActor* Cover) { Candidates.Remove(Cover); }
ACoverActor* UCoverComponent::GetAvailableCover() const
{
    ACoverActor* Best = nullptr;
    double BestDistance = TNumericLimits<double>::Max();
    for (const TWeakObjectPtr<ACoverActor>& Candidate : Candidates)
    {
        if (!Candidate.IsValid() || !Candidate->IsAvailable()) continue;
        const double Distance = FVector::DistSquared(GetOwner()->GetActorLocation(), Candidate->GetCoverTransform().GetLocation());
        if (Distance < BestDistance) { Best = Candidate.Get(); BestDistance = Distance; }
    }
    return Best;
}
bool UCoverComponent::ToggleCover()
{
    return IsInCover() ? ExitCover() : TryEnterCover(GetAvailableCover());
}
bool UCoverComponent::TryEnterCover(ACoverActor* Cover)
{
    APlayerCharacter* Character = Cast<APlayerCharacter>(GetOwner());
    if (!Character || !Character->IsAlive() || IsInCover() || !IsValid(Cover)
        || (Character->GetWeapon() && Character->GetWeapon()->IsReloading()) || !Cover->TryOccupy(this)) return false;
    const FTransform Anchor = Cover->GetCoverTransform();
    // Remember the lane the player walked on, so exiting returns there on any map.
    const double LaneX = Character->GetActorLocation().X;
    if (!Character->SetActorLocationAndRotation(Anchor.GetLocation(), Anchor.Rotator(), false, nullptr, ETeleportType::None))
    {
        Cover->Release(this);
        return false;
    }
    CurrentCover = Cover;
    ExitLaneX = LaneX;
    Character->SetAiming(false);
    Character->StopJumping();
    Character->GetCharacterMovement()->StopMovementImmediately();
    OnCoverChanged.Broadcast(true);
    return true;
}
bool UCoverComponent::ExitCover(bool bForced)
{
    if (!IsInCover()) return false;
    APlayerCharacter* Character = Cast<APlayerCharacter>(GetOwner());
    AWeapon* Weapon = Character ? Character->GetWeapon() : nullptr;
    if (!bForced && (Weapon && Weapon->IsReloading())) return false;
    if (!bForced && Character && !Character->IsAlive()) return false;
    if (Character)
    {
        FVector Location = Character->GetActorLocation();
        Location.X = ExitLaneX;
        // Original OutCover changes location without sweeping or changing rotation.
        Character->SetActorLocation(Location, false, nullptr, ETeleportType::None);
    }
    ACoverActor* Previous = CurrentCover.Get();
    CurrentCover.Reset();
    if (Weapon) Weapon->CancelReload();
    if (IsValid(Previous)) Previous->Release(this);
    OnCoverChanged.Broadcast(false);
    return true;
}
void UCoverComponent::HandleCoverUnavailable(ACoverActor* Cover)
{
    UnregisterCandidate(Cover);
    if (CurrentCover == Cover) ExitCover(true);
}
void UCoverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (CurrentCover.IsValid()) CurrentCover->Release(this);
    CurrentCover.Reset();
    Candidates.Empty();
    Super::EndPlay(EndPlayReason);
}
