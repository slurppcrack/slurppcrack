#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CZGameMode.generated.h"

/**
 * Строит арену из простых примитивов, спавнит точки и ботов,
 * завершает матч при достижении 60 очков.
 */
UCLASS()
class CAPTUREZONE_API ACZGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ACZGameMode();

protected:
    virtual void BeginPlay() override;

    void BuildArena();
    void SpawnCapturePoints();
    void SpawnBots();
    void BindMatchEnd();

    UFUNCTION()
    void OnMatchEnded(bool bBlueWon);

    bool bArenaBuilt = false;
};
