#include "WSHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "WSGameState.h"
#include "WSPlayerCharacter.h"

void AWSHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas) return;

    APlayerController* PC = GetOwningPlayerController();
    AWSPlayerCharacter* P =
        PC ? Cast<AWSPlayerCharacter>(PC->GetPawn()) : nullptr;
    AWSGameState* GS = GetWorld() ? GetWorld()->GetGameState<AWSGameState>() : nullptr;

    const float CX = Canvas->SizeX * 0.5f;
    const float CY = Canvas->SizeY * 0.5f;

    // ---- прицел
    if (P)
    {
        FLinearColor Col = FLinearColor::White;
        if (P->IsSwinging())          Col = FLinearColor(1.f, 0.25f, 0.2f, 0.9f);
        else if (P->HasWebTarget())    Col = FLinearColor(0.35f, 1.f, 0.35f, 0.9f);
        const float S = 6.f;
        DrawLine(CX - S, CY, CX + S, CY, Col, 1.5f);
        DrawLine(CX, CY - S, CX, CY + S, Col, 1.5f);
    }

    // ---- верхний левый блок
    if (GS)
    {
        const float X = 24.f, Y = 20.f, W = 300.f, H = 96.f;
        DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X, Y, W, H);

        FString Line1 = FString::Printf(TEXT("ОЧКИ: %d"), GS->Score);
        FString Line2 = FString::Printf(TEXT("ОРБЫ: %d / %d"),
                                        GS->Orbs, GS->TotalOrbs);
        const int32 Sec = FMath::FloorToInt(GS->Time);
        FString Line3 = FString::Printf(TEXT("ВРЕМЯ: %d:%02d"),
                                        Sec / 60, Sec % 60);
        DrawText(Line1, FLinearColor::White, X + 14.f, Y + 10.f);
        DrawText(Line2, FLinearColor(1.f, 0.85f, 0.3f), X + 14.f, Y + 40.f);
        DrawText(Line3, FLinearColor(0.8f, 0.9f, 1.f), X + 14.f, Y + 68.f);
    }

    // ---- скорость (низ слева)
    if (P)
    {
        FString Sp = FString::Printf(TEXT("%.0f км/ч"), P->GetSpeedKmh());
        DrawText(Sp, FLinearColor(0.9f, 0.9f, 0.95f, 0.9f), 24.f,
                 Canvas->SizeY - 46.f);
    }

    // ---- подсказка (низ по центру)
    FString Hint = TEXT("ЛКМ — паутина, ПКМ — рывок, ПРОБЕЛ — прыжок, "
                        "SHIFT — бег, T — спавн");
    DrawText(Hint, FLinearColor(0.75f, 0.8f, 0.9f, 0.65f),
             CX - 330.f, Canvas->SizeY - 30.f);

    // ---- всплывающий бонус за полёт
    if (GS)
    {
        if (GS->Score > LastScore + 4)
        {
            BonusPopupTime = 1.4f;
        }
        LastScore = GS->Score;

        if (BonusPopupTime > 0.f)
        {
            BonusPopupTime -= GetWorld()->GetDeltaSeconds();
            const float A = FMath::Clamp(BonusPopupTime / 1.4f, 0.f, 1.f);
            DrawText(TEXT("БОНУС ЗА ДАЛЬНИЙ ПОЛЁТ!"),
                     FLinearColor(0.4f, 1.f, 0.5f, A),
                     CX - 140.f, CY + 60.f);
        }

        // ---- победа
        if (GS->bWon)
        {
            DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), 0, 0,
                     Canvas->SizeX, Canvas->SizeY);
            const FString Title = TEXT("ГОРОД СОБРАН!");
            const FString Sub = FString::Printf(
                TEXT("Все орбы собраны. Очки: %d. Нажмите R — заново."),
                GS->Score);
            DrawText(Title, FLinearColor(1.f, 0.85f, 0.3f),
                     CX - 150.f, CY - 40.f);
            DrawText(Sub, FLinearColor::White, CX - 230.f, CY + 10.f);
        }
    }
}
