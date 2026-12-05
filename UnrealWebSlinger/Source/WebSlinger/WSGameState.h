#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "WSGameState.generated.h"

/**
 * Счёт, орбы, таймер, условие победы (все орбы собраны).
 */
UCLASS()
class WEBSLINGER_API AWSGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    AWSGameState();

    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game")
    float Score = 0.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game")
    int32 Orbs = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game")
    int32 TotalOrbs = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game")
    float Time = 0.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Game")
    bool bWon = false;

    UFUNCTION(BlueprintCallable, Category = "Game")
    void AddOrb();
};
