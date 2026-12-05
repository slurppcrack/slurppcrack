#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "WSPlayerController.generated.h"

/** Esc — пауза, R — рестарт уровня. */
UCLASS()
class WEBSLINGER_API AWSPlayerController : public APlayerController
{
    GENERATED_BODY()

protected:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;

    void TogglePause();
    void RestartGame();
};
