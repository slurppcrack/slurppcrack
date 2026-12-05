#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "CZGameState.generated.h"

UENUM(BlueprintType)
enum class ECZTeam : uint8
{
    Neutral,
    Blue,
    Red
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnScoreChanged, float, BlueScore, float, RedScore);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchEnded, bool, bBlueWon);

/**
 * Хранит счёт команд и условие победы (60 очков).
 */
UCLASS()
class CAPTUREZONE_API ACZGameState : public AGameStateBase
{
    GENERATED_BODY()

public:
    ACZGameState();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Score")
    float TargetScore = 60.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Score")
    float BlueScore = 0.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Score")
    float RedScore = 0.f;

    UPROPERTY(BlueprintAssignable)
    FOnScoreChanged OnScoreChanged;

    UPROPERTY(BlueprintAssignable)
    FOnMatchEnded OnMatchEnded;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    bool bMatchOver = false;

    UFUNCTION(BlueprintCallable)
    void AddScore(ECZTeam Team, float Amount);

    UFUNCTION(BlueprintCallable)
    void AddTickScore(ECZTeam Team, float DeltaSeconds);

    void CheckWinCondition();
};
