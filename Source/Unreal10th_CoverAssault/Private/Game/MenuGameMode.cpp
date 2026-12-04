#include "Game/MenuGameMode.h"
#include "Player/MainPlayerController.h"
AMenuGameMode::AMenuGameMode()
{
    PlayerControllerClass=AMainPlayerController::StaticClass();
    DefaultPawnClass=nullptr;
    HUDClass=nullptr;
}
