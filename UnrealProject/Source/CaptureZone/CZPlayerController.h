#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CZPlayerController.generated.h"

/**
 * Захват мыши, привязка ввода и обработка паузы/рестарта.
 */
UCLASS()
class CAPTUREZONE_API ACZPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;

    UFUNCTION(BlueprintCallable)
    void TogglePause();

    UFUNCTION(BlueprintCallable)
    void RestartMatch();
};
