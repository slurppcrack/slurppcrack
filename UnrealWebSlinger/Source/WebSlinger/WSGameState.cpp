#include "WSGameState.h"

AWSGameState::AWSGameState()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AWSGameState::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bWon) Time += DeltaSeconds;
}

void AWSGameState::AddOrb()
{
    Orbs++;
    Score += 100.f;
    if (TotalOrbs > 0 && Orbs >= TotalOrbs && !bWon)
    {
        bWon = true;
        Score += FMath::Max(0.f, 3000.f - Time * 25.f);
    }
}
