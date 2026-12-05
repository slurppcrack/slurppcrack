#include "CZGameState.h"

ACZGameState::ACZGameState()
{
    PrimaryActorTick.bCanEverTick = false;
}

void ACZGameState::AddScore(ECZTeam Team, float Amount)
{
    if (bMatchOver || Amount <= 0.f) return;

    if (Team == ECZTeam::Blue) BlueScore += Amount;
    else if (Team == ECZTeam::Red) RedScore += Amount;

    OnScoreChanged.Broadcast(BlueScore, RedScore);
    CheckWinCondition();
}

void ACZGameState::AddTickScore(ECZTeam Team, float DeltaSeconds)
{
    AddScore(Team, DeltaSeconds * 1.5f); // 1.5 очка/сек за удерживаемую точку
}

void ACZGameState::CheckWinCondition()
{
    if (bMatchOver) return;

    if (BlueScore >= TargetScore || RedScore >= TargetScore)
    {
        bMatchOver = true;
        OnMatchEnded.Broadcast(BlueScore >= TargetScore);
    }
}
