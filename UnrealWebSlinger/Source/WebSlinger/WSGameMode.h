#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "WSGameMode.generated.h"

/**
 * Строит процедурный город (как в автономной версии), спавнит орбы
 * на крышах и улицах, выставляет классы GameState/Player/HUD.
 */
UCLASS()
class WEBSLINGER_API AWSGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AWSGameMode();

protected:
    virtual void BeginPlay() override;

    void BuildCity();
    void SpawnOrbs();

    bool bCityBuilt = false;
};
