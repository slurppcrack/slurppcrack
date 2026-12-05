#include "CZHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "CZGameState.h"
#include "CZPlayerCharacter.h"
#include "CZCapturePoint.h"
#include "EngineUtils.h"

void ACZHUD::PushFeed(const FString& Text)
{
    Feed.Add(Text);
    FeedTimes.Add(0.f);
    while (Feed.Num() > 5)
    {
        Feed.RemoveAt(0);
        FeedTimes.RemoveAt(0);
    }
}

void ACZHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas) return;

    ACZGameState* GS = GetWorld()->GetGameState<ACZGameState>();
    ACZPlayerCharacter* Player = nullptr;
    if (APlayerController* PC = GetOwningPlayerController())
        Player = Cast<ACZPlayerCharacter>(PC->GetPawn());

    DrawCrosshair();
    if (Player)
    {
        DrawVitals();
        DrawZoneChips();
    }
    if (GS)
    {
        DrawScores();
        if (GS->bMatchOver) DrawEndScreen();
    }
    DrawKillFeed();

    // подсказка управления
    DrawText(TEXT("WASD — движение   ЛКМ — огонь   R — перезарядка   ПРОБЕЛ — прыжок   ESC — пауза"),
             FLinearColor(1, 1, 1, 0.55f), 20.f, (float)Canvas->SizeY - 34.f);
}

void ACZHUD::DrawCrosshair()
{
    const float CX = Canvas->SizeX * 0.5f;
    const float CY = Canvas->SizeY * 0.5f;
    const float G = 7.f, L = 8.f;
    const FLinearColor C(1, 1, 1, 0.9f);

    DrawLine(CX - G - L, CY, CX - G, CY, C, 1.5f);
    DrawLine(CX + G, CY, CX + G + L, CY, C, 1.5f);
    DrawLine(CX, CY - G - L, CX, CY - G, C, 1.5f);
    DrawLine(CX, CY + G, CX, CY + G + L, C, 1.5f);
}

void ACZHUD::DrawVitals()
{
    ACZPlayerCharacter* Player = nullptr;
    if (APlayerController* PC = GetOwningPlayerController())
        Player = Cast<ACZPlayerCharacter>(PC->GetPawn());
    if (!Player) return;

    const float X = 24.f, Y = Canvas->SizeY - 70.f;

    // HP
    DrawRect(FLinearColor(0, 0, 0, 0.55f), X, Y, 260.f, 28.f);
    const float HpF = FMath::Clamp(Player->Health / Player->MaxHealth, 0.f, 1.f);
    const FLinearColor HpC = HpF > 0.55f ? FLinearColor(0.35f, 0.86f, 0.47f)
                          : HpF > 0.25f ? FLinearColor(0.94f, 0.78f, 0.31f)
                                        : FLinearColor(0.94f, 0.35f, 0.35f);
    DrawRect(HpC, X + 2.f, Y + 2.f, 256.f * HpF, 24.f);
    DrawText(FString::Printf(TEXT("HP %d"), (int32)Player->Health), FLinearColor::White,
             X + 10.f, Y + 4.f, nullptr, 1.1f);

    // Аmmo
    const float AX = Canvas->SizeX - 220.f;
    DrawRect(FLinearColor(0, 0, 0, 0.55f), AX, Y, 200.f, 28.f);
    DrawText(FString::Printf(TEXT("ПАТРОНЫ  %d / %d"), Player->Ammo, Player->MaxAmmo),
             Player->Ammo <= 6 ? FLinearColor(1, 0.35f, 0.35f) : FLinearColor::White,
             AX + 10.f, Y + 4.f, nullptr, 1.1f);
}

void ACZHUD::DrawScores()
{
    ACZGameState* GS = GetWorld()->GetGameState<ACZGameState>();
    if (!GS) return;

    const float CX = Canvas->SizeX * 0.5f;
    DrawText(FString::Printf(TEXT("СИНИЕ  %d"), (int32)GS->BlueScore),
             FLinearColor(0.31f, 0.63f, 1.f), CX - 250.f, 18.f, nullptr, 1.4f);
    DrawText(FString::Printf(TEXT("  %d  КРАСНЫЕ", (int32)GS->RedScore)),
             FLinearColor(1.f, 0.35f, 0.35f), CX + 60.f, 18.f, nullptr, 1.4f);
    DrawText(TEXT("до 60"), FLinearColor(0.7f, 0.73f, 0.8f), CX - 24.f, 48.f, nullptr, 0.9f);
}

void ACZHUD::DrawZoneChips()
{
    float X = Canvas->SizeX * 0.5f - 70.f;
    for (TActorIterator<ACZCapturePoint> It(GetWorld()); It; ++It)
    {
        ACZCapturePoint* Z = *It;
        FLinearColor C = FLinearColor::White;
        if (Z->Owner == ECZTeam::Blue) C = FLinearColor(0.31f, 0.63f, 1.f);
        else if (Z->Owner == ECZTeam::Red) C = FLinearColor(1.f, 0.35f, 0.35f);

        DrawRect(FLinearColor(C, 0.25f), X, 76.f, 40.f, 22.f);
        DrawBorder(C, X, 76.f, 40.f, 22.f, 1.f);
        DrawText(Z->ZoneId, C, X + 14.f, 79.f, nullptr, 1.f);

        if (Z->Progress > 1.f)
        {
            const FLinearColor PC = (Z->Capturing == ECZTeam::Blue)
                ? FLinearColor(0.31f, 0.63f, 1.f) : FLinearColor(1.f, 0.35f, 0.35f);
            DrawRect(PC, X + 16.f, 82.f, 22.f * (Z->Progress / 100.f), 10.f);
        }
        X += 46.f;
    }
}

void ACZHUD::DrawKillFeed()
{
    // времена событий обновляем толкающим кодом через PushFeed;
    // здесь только отрисовка
    float Y = 20.f;
    for (int32 i = 0; i < Feed.Num(); ++i)
    {
        DrawText(Feed[i], FLinearColor(0.92f, 0.94f, 0.98f, 0.95f), Canvas->SizeX - 460.f, Y, nullptr, 1.f);
        Y += 22.f;
    }
}

void ACZHUD::DrawEndScreen()
{
    ACZGameState* GS = GetWorld()->GetGameState<ACZGameState>();
    if (!GS) return;

    DrawRect(FLinearColor(0, 0, 0, 0.55f), 0, 0, Canvas->SizeX, Canvas->SizeY);
    const bool bBlueWon = GS->BlueScore >= GS->TargetScore;
    DrawText(bBlueWon ? TEXT("ПОБЕДА СИНИХ!") : TEXT("ПОРАЖЕНИЕ"),
             bBlueWon ? FLinearColor(0.55f, 0.82f, 1.f) : FLinearColor(1.f, 0.6f, 0.6f),
             Canvas->SizeX * 0.5f - 220.f, Canvas->SizeY * 0.3f, nullptr, 3.f);
    DrawText(FString::Printf(TEXT("Счёт  %d : %d"), (int32)GS->BlueScore, (int32)GS->RedScore),
             FLinearColor::White, Canvas->SizeX * 0.5f - 110.f, Canvas->SizeY * 0.3f + 80.f, nullptr, 1.6f);
    DrawText(TEXT("R — заново"),
             FLinearColor(1.f, 0.86f, 0.35f), Canvas->SizeX * 0.5f - 90.f, Canvas->SizeY * 0.62f, nullptr, 1.4f);
}
