#include "CZPlayerController.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/GameModeBase.h"
#include "CZGameState.h"

void ACZPlayerController::BeginPlay()
{
    Super::BeginPlay();

    bShowMouseCursor = false;
    FInputModeGameOnly GameOnly;
    SetInputMode(GameOnly);
}

void ACZPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAction(TEXT("Pause"), IE_Pressed, this, &ACZPlayerController::TogglePause);
    InputComponent->BindAction(TEXT("Restart"), IE_Pressed, this, &ACZPlayerController::RestartMatch);
}

void ACZPlayerController::TogglePause()
{
    if (IsPaused()) SetPause(false);
    else
    {
        SetPause(true);
        bShowMouseCursor = true;
        FInputModeGameAndUI GameAndUI;
        SetInputMode(GameAndUI);
    }
}

void ACZPlayerController::RestartMatch()
{
    SetPause(false);
    bShowMouseCursor = false;
    FInputModeGameOnly GameOnly;
    SetInputMode(GameOnly);
    UGameplayStatics::OpenLevel(this, FName(*GetWorld()->GetName()), false);
}
