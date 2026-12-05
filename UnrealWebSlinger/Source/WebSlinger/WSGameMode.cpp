#include "WSGameMode.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerStart.h"
#include "WSGameState.h"
#include "WSPlayerCharacter.h"
#include "WSPlayerController.h"
#include "WSHUD.h"
#include "WSOrb.h"

AWSGameMode::AWSGameMode()
{
    PrimaryActorTick.bCanEverTick = false;

    GameStateClass = AWSGameState::StaticClass();
    DefaultPawnClass = AWSPlayerCharacter::StaticClass();
    PlayerControllerClass = AWSPlayerController::StaticClass();
    HUDClass = AWSHUD::StaticClass();
}

// --------------------------------------------------------------- город

namespace {

// Тот же LCG, что и в spider/sim.cpp — города в двух версиях совпадают.
struct FCityRng
{
    uint32 S;
    explicit FCityRng(uint32 Seed) : S(Seed ? Seed : 1u) {}
    uint32 Next()
    {
        S ^= S << 13; S ^= S >> 17; S ^= S << 5;
        return S;
    }
    float F() { return (Next() & 0xFFFFFF) / 16777216.f; }
    float Range(float A, float B) { return A + (B - A) * F(); }
    int32 IRand(int32 A, int32 B) { return A + (int32)(Next() % (uint32)(B - A)); }
};

struct FCityBox { FVector Mn, Mx; };

void GenCity(uint32 Seed, TArray<FCityBox>& OutBuildings, TArray<FVector>& OutOrbs)
{
    FCityRng Rng(Seed);
    const float Cell = 40.f;

    bool bEmpty[5][5] = {};
    bEmpty[2][2] = true;
    for (int32 K = 0; K < 3; K++)
        bEmpty[Rng.IRand(0, 5)][Rng.IRand(0, 5)] = true;

    TArray<int32> RoofCandidates;

    for (int32 Gy = 0; Gy < 5; Gy++)
    {
        for (int32 Gx = 0; Gx < 5; Gx++)
        {
            if (bEmpty[Gy][Gx]) continue;
            const float Cx = (Gx - 2) * Cell;
            const float Cy = (Gy - 2) * Cell;
            const float Dc = FMath::Sqrt(Cx * Cx + Cy * Cy) / 113.f;

            const int32 N = Rng.IRand(1, 3);
            for (int32 B = 0; B < N; B++)
            {
                const float S = Rng.Range(16.f, N == 1 ? 30.f : 22.f);
                const float Ox = N == 1 ? Rng.Range(-3.f, 3.f)
                                        : (B == 0 ? -7.f : 7.f) + Rng.Range(-2.f, 2.f);
                const float Oy = Rng.Range(-6.f, 6.f);
                float H = 12.f + Rng.F() * Rng.F() * 55.f;
                H *= (1.15f - 0.45f * Dc);
                H = FMath::Max(9.f, H);

                FCityBox Box;
                Box.Mn = FVector(Cx + Ox - S * 0.5f, Cy + Oy - S * 0.5f, 0.f);
                Box.Mx = FVector(Cx + Ox + S * 0.5f, Cy + Oy + S * 0.5f, H);

                bool bClash = false;
                for (const FCityBox& O : OutBuildings)
                {
                    if (Box.Mn.X < O.Mx.X + 4 && Box.Mx.X > O.Mn.X - 4 &&
                        Box.Mn.Y < O.Mx.Y + 4 && Box.Mx.Y > O.Mn.Y - 4)
                    { bClash = true; break; }
                }
                if (bClash) continue;

                RoofCandidates.Add(OutBuildings.Num());
                OutBuildings.Add(Box);
            }
        }
    }

    // орбы: 10 на крышах + 6 на улицах
    for (int32 I = 0; I < 10 && RoofCandidates.Num() > 0; I++)
    {
        const FCityBox& B = OutBuildings[RoofCandidates[Rng.IRand(0, RoofCandidates.Num())]];
        OutOrbs.Add(FVector((B.Mn.X + B.Mx.X) * 0.5f,
                            (B.Mn.Y + B.Mx.Y) * 0.5f, B.Mx.Z + 1.1f));
    }
    for (int32 I = 0; I < 6; I++)
    {
        float X = 0.f, Y = 0.f;
        for (int32 Attempt = 0; Attempt < 64; Attempt++)
        {
            X = Rng.Range(-85.f, 85.f);
            Y = Rng.Range(-85.f, 85.f);
            if (FMath::Abs(X) < 10.f && FMath::Abs(Y) < 10.f) continue;
            bool bInside = false;
            for (const FCityBox& B : OutBuildings)
            {
                if (X > B.Mn.X - 1 && X < B.Mx.X + 1 &&
                    Y > B.Mn.Y - 1 && Y < B.Mx.Y + 1) { bInside = true; break; }
            }
            if (!bInside) break;
        }
        OutOrbs.Add(FVector(X, Y, 1.1f));
    }
}

AStaticMeshActor* SpawnBox(UWorld* World, const FVector& Loc, const FVector& Scale,
                           UStaticMesh* Mesh, const FLinearColor& Color)
{
    if (!World || !Mesh) return nullptr;

    AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Loc, FRotator::ZeroRotator);
    if (!Actor) return nullptr;

    UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
    Comp->SetStaticMesh(Mesh);
    Comp->SetMobility(EComponentMobility::Movable);
    Comp->SetCollisionProfileName(TEXT("BlockAllDynamic"));

    if (UMaterialInstanceDynamic* MID = Comp->CreateAndSetMaterialInstanceDynamic(0))
        MID->SetVectorParameterValue(TEXT("Color"), Color);

    return Actor;
}

} // namespace

void AWSGameMode::BuildCity()
{
    UWorld* World = GetWorld();
    if (!World) return;

    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Cube) return;

    TArray<FCityBox> Buildings;
    TArray<FVector> Orbs;
    GenCity(7, Buildings, Orbs);

    // земля (квадрат 200×200 м)
    SpawnBox(World, FVector(0, 0, -5.f), FVector(200.f, 200.f, 0.1f), Cube,
             FLinearColor(0.16f, 0.17f, 0.21f));

    // улицы: границы ячеек ±60, ±20
    const float Lines[4] = { -60.f, -20.f, 20.f, 60.f };
    for (float C : Lines)
    {
        SpawnBox(World, FVector(C * 100.f, 0, 1.f), FVector(11.f, 200.f, 0.04f), Cube,
                 FLinearColor(0.21f, 0.22f, 0.26f));
        SpawnBox(World, FVector(0, C * 100.f, 1.f), FVector(200.f, 11.f, 0.04f), Cube,
                 FLinearColor(0.21f, 0.22f, 0.26f));
    }

    // здания (масштаб куба = метры, позиция в сантиметрах)
    for (int32 I = 0; I < Buildings.Num(); I++)
    {
        const FCityBox& B = Buildings[I];
        const float W = B.Mx.X - B.Mn.X;
        const float D = B.Mx.Y - B.Mn.Y;
        const float H = B.Mx.Z - B.Mn.Z;
        const FVector Center((B.Mn.X + B.Mx.X) * 50.f,
                             (B.Mn.Y + B.Mx.Y) * 50.f,
                             H * 50.f);
        const float K = 0.85f + 0.15f * ((I * 37) % 5) / 4.f;
        SpawnBox(World, Center, FVector(W, D, H), Cube,
                 FLinearColor(0.42f * K, 0.45f * K, 0.55f * K));
    }

    // невидимые стены по периметру
    auto AddWall = [&](const FVector& Loc, const FVector& Scale)
    {
        if (AStaticMeshActor* W = SpawnBox(World, Loc, Scale, Cube,
                                           FLinearColor(0, 0, 0)))
            W->SetActorHiddenInGame(true);
    };
    AddWall(FVector(0, 10150.f, 750.f), FVector(204.f, 1.f, 15.f));
    AddWall(FVector(0, -10150.f, 750.f), FVector(204.f, 1.f, 15.f));
    AddWall(FVector(10150.f, 0, 750.f), FVector(1.f, 204.f, 15.f));
    AddWall(FVector(-10150.f, 0, 750.f), FVector(1.f, 204.f, 15.f));

    // спавн-площадка + PlayerStart
    SpawnBox(World, FVector(0, 0, 1.f), FVector(18.f, 18.f, 0.06f), Cube,
             FLinearColor(0.26f, 0.28f, 0.34f));
    World->SpawnActor<APlayerStart>(FVector(0, 0, 110.f), FRotator::ZeroRotator);

    // счётчик орбов в GameState
    if (AWSGameState* GS = GetGameState<AWSGameState>())
        GS->TotalOrbs = Orbs.Num();

    // сами орбы
    for (const FVector& M : Orbs)
    {
        World->SpawnActor<AWSOrb>(FVector(M.X * 100.f, M.Y * 100.f, M.Z * 100.f),
                                  FRotator::ZeroRotator);
    }
}

void AWSGameMode::SpawnOrbs()
{
    // орбы спавнятся внутри BuildCity()
}

void AWSGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (!bCityBuilt)
    {
        BuildCity();
        bCityBuilt = true;
    }
}
