#include "Game/CAMenuGameMode.h"
#include "Player/CAPlayerController.h"
ACAMenuGameMode::ACAMenuGameMode()
{
    PlayerControllerClass=ACAPlayerController::StaticClass();
    DefaultPawnClass=nullptr;
    HUDClass=nullptr;
}
