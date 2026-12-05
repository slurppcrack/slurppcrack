#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CZHUD.generated.h"

/**
 * Canvas-HUD: прицел, здоровье, патроны, счёт, чипы зон, лента событий.
 */
UCLASS()
class CAPTUREZONE_API ACZHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

protected:
    void DrawCrosshair();
    void DrawVitals();
    void DrawScores();
    void DrawZoneChips();
    void DrawKillFeed();
    void DrawEndScreen();

    TArray<FString> Feed;
    TArray<float> FeedTimes;
    void PushFeed(const FString& Text);
};
