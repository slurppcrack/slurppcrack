#include "CZGameMode.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DefaultPawn.h"
#include "CZGameState.h"
#include "CZPlayerCharacter.h"
#include "CZBotCharacter.h"
#include "CZCapturePoint.h"
#include "CZPlayerController.h"
#include "CZHUD.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

ACZGameMode::ACZGameMode()
{
    PrimaryActorTick.bCanEverTick = false;

    GameStateClass = ACZGameState::StaticClass();
    DefaultPawnClass = ACZPlayerCharacter::StaticClass();
    PlayerControllerClass = ACZPlayerController::StaticClass();
    HUDClass = ACZHUD::StaticClass();
}

void ACZGameMode::BeginPlay()
{
    Super::BeginPlay();

    if (!bArenaBuilt)
    {
        BuildArena();
        SpawnCapturePoints();
        SpawnBots();
        bArenaBuilt = true;
    }
    BindMatchEnd();
}

// ---------------------------------------------------------------
// Вся арена собирается из статических мешей движка — не нужны карты.
// ---------------------------------------------------------------
static AStaticMeshActor* SpawnBox(UWorld* World, const FVector& Loc, const FVector& Scale,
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
    {
        MID->SetVectorParameterValue(TEXT("Color"), Color);
    }

    Actor->SetActorScale3D(Scale);
    return Actor;
}

void ACZGameMode::BuildArena()
{
    UWorld* World = GetWorld();
    if (!World) return;

    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));

    // пол 80x80 м
    if (Plane)
    {
        AStaticMeshActor* Floor = SpawnBox(World, FVector(0, 0, -10.f), FVector(80.f, 80.f, 1.f),
                                           Plane, FLinearColor(0.13f, 0.14f, 0.17f));
        if (Floor) Floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    }

    const FLinearColor WallColor(0.22f, 0.24f, 0.30f);
    const FLinearColor CrateColor(0.42f, 0.34f, 0.24f);

    // внешние стены (полуразмер арены = 4000 юнитов = 40 м); куб движка = 100 юнитов
    const float S = 4000.f, H = 300.f, T = 100.f;
    SpawnBox(World, FVector(0, -S, H), FVector(80.f, T / 100.f, (2.f * H) / 100.f), Cube, WallColor);
    SpawnBox(World, FVector(0, S, H), FVector(80.f, T / 100.f, (2.f * H) / 100.f), Cube, WallColor);
    SpawnBox(World, FVector(-S, 0, H), FVector(T / 100.f, 80.f, (2.f * H) / 100.f), Cube, WallColor);
    SpawnBox(World, FVector(S, 0, H), FVector(T / 100.f, 80.f, (2.f * H) / 100.f), Cube, WallColor);

    // центральный крест (укрытие, ~2 м)
    SpawnBox(World, FVector(0, 0, 100.f), FVector(12.f, 0.5f, 2.f), Cube, WallColor);
    SpawnBox(World, FVector(0, 0, 100.f), FVector(0.5f, 12.f, 2.f), Cube, WallColor);

    // угловые блоки
    auto Corner = [&](float X, float Y)
    {
        SpawnBox(World, FVector(X, Y, 150.f), FVector(8.f, 4.f, 6.f), Cube, WallColor);
    };
    Corner(-2000, -2200); Corner(2000, -2200);
    Corner(-2000, 2200);  Corner(2000, 2200);

    // боковые укрытия
    SpawnBox(World, FVector(-3400, 0, 110.f), FVector(4.f, 16.f, 4.4f), Cube, WallColor);
    SpawnBox(World, FVector(3400, 0, 110.f), FVector(4.f, 16.f, 4.4f), Cube, WallColor);

    // низкие ящики (запрыгиваются с прыжком)
    auto Crate = [&](float X, float Y)
    {
        SpawnBox(World, FVector(X, Y, 60.f), FVector(4.f, 4.f, 1.2f), Cube, CrateColor);
    };
    Crate(-1000, -1600); Crate(1000, 1600);
    Crate(-1200, 1200);  Crate(1200, -1200);
}

void ACZGameMode::SpawnCapturePoints()
{
    UWorld* World = GetWorld();
    if (!World) return;

    struct FZoneDef { FVector Loc; FString Id; };
    const FZoneDef Zones[3] = {
        {FVector(0, -2400, 20.f), TEXT("A")},
        {FVector(-2400, 0, 20.f), TEXT("B")},
        {FVector(2400, 0, 20.f),  TEXT("C")},
    };

    for (const FZoneDef& Z : Zones)
    {
        ACZCapturePoint* Point = World->SpawnActor<ACZCapturePoint>(Z.Loc, FRotator::ZeroRotator);
        if (Point)
        {
            Point->ZoneId = Z.Id;
            Point->Radius = 500.f;
        }
    }
}

void ACZGameMode::SpawnBots()
{
    UWorld* World = GetWorld();
    if (!World) return;

    const FVector Corners[4] = {
        FVector(3200, 3200, 100.f),
        FVector(-3200, 3200, 100.f),
        FVector(-3200, -3200, 100.f),
        FVector(3200, -3200, 100.f),
    };

    for (const FVector& Loc : Corners)
    {
        World->SpawnActor<ACZBotCharacter>(Loc, FRotator::ZeroRotator);
    }
}

void ACZGameMode::BindMatchEnd()
{
    if (ACZGameState* GS = Cast<ACZGameState>(GameState))
    {
        GS->OnMatchEnded.AddDynamic(this, &ACZGameMode::OnMatchEnded);
    }
}

void ACZGameMode::OnMatchEnded(bool /*bBlueWon*/)
{
    // останавливаем ботов
    for (TActorIterator<ACZBotCharacter> It(GetWorld()); It; ++It)
    {
        It->GetCharacterMovement()->StopMovementImmediately();
    }
}
