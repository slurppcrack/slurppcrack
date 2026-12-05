#include "WSPlayerController.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void AWSPlayerController::BeginPlay()
{
    Super::BeginPlay();

    bShowMouseCursor = false;
    SetInputMode(FInputModeGameOnly{});
}

void AWSPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (InputComponent)
    {
        InputComponent->BindAction(TEXT("Pause"), IE_Pressed,
                                   this, &AWSPlayerController::TogglePause);
        InputComponent->BindAction(TEXT("Restart"), IE_Pressed,
                                   this, &AWSPlayerController::RestartGame);
    }
}

void AWSPlayerController::TogglePause()
{
    SetPause(!IsPaused());
    bShowMouseCursor = IsPaused();
    SetInputMode(IsPaused() ? FInputModeGameAndUI{} : FInputModeGameOnly{});
}

void AWSPlayerController::RestartGame()
{
    if (UWorld* W = GetWorld())
        UGameplayStatics::OpenLevel(W, FName(*W->GetName()));
}
