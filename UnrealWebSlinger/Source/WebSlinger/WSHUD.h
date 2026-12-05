#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "WSHUD.generated.h"

/**
 * HUD: прицел (зелёный = точка под прицелом, красный = на паутине),
 * очки/орбы/время, скорость, бонусы, экран победы.
 */
UCLASS()
class WEBSLINGER_API AWSHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    float BonusPopupTime = 0.f;
    int32 LastScore = 0;
};
