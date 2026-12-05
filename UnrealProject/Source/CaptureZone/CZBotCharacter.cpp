#include "CZBotCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"
#include "CZCapturePoint.h"
#include "CZPlayerCharacter.h"
#include "CZGameState.h"

ACZBotCharacter::ACZBotCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->MaxWalkSpeed = 450.f;
}

void ACZBotCharacter::BeginPlay()
{
    Super::BeginPlay();
    SpawnLocation = GetActorLocation();
    Health = MaxHealth;
}

void ACZBotCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (!bAlive)
    {
        RespawnTime -= DeltaSeconds;
        if (RespawnTime <= 0.f) Respawn();
        return;
    }

    ACZGameState* GS = GetWorld()->GetGameState<ACZGameState>();
    if (GS && GS->bMatchOver)
    {
        GetCharacterMovement()->StopMovementImmediately();
        return;
    }

    Combat(DeltaSeconds);
    if (bAlive) Think(DeltaSeconds);
}

void ACZBotCharacter::Think(float /*DeltaSeconds*/)
{
    MoveToZone();
}

void ACZBotCharacter::MoveToZone()
{
    // ближайшая точка, не принадлежащая красным
    ACZCapturePoint* Best = nullptr;
    float BestDist = TNumericLimits<float>::Max();

    for (TActorIterator<ACZCapturePoint> It(GetWorld()); It; ++It)
    {
        ACZCapturePoint* Zone = *It;
        if (Zone->Owner == ECZTeam::Red) continue;

        const float D = FVector::DistSquared(Zone->GetActorLocation(), GetActorLocation());
        const float Prefer = (Zone->Owner == ECZTeam::Blue) ? 800000.f : 0.f; // сначала отбиваем
        if (D + Prefer < BestDist)
        {
            BestDist = D + Prefer;
            Best = Zone;
        }
    }

    if (!Best)
    {
        // всё за красными — патрулируем центр
        AddMovementInput((FVector(0, 0, 0) - GetActorLocation()).GetSafeNormal2D());
        return;
    }

    TargetZone = Best;
    const FVector ToZone = (Best->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
    AddMovementInput(ToZone);
}

void ACZBotCharacter::Combat(float DeltaSeconds)
{
    // найти игрока
    ACZPlayerCharacter* Player = nullptr;
    for (TActorIterator<ACZPlayerCharacter> It(GetWorld()); It; ++It)
    {
        if (It->IsAlive() && It->Team != Team)
        {
            Player = *It;
            break;
        }
    }
    if (!Player) return;

    const FVector MyEye = GetActorLocation() + FVector(0, 0, 60.f);
    const FVector PPos = Player->GetActorLocation();
    const float Dist = FVector::Dist(MyEye, PPos);

    if (Dist > SightRange) return;

    // ЛОС
    FHitResult Hit;
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);
    Params.AddIgnoredActor(Player);
    const bool bClear = !GetWorld()->LineTraceSingleByChannel(
        Hit, MyEye, PPos + FVector(0, 0, 40.f), ECC_Visibility, Params);

    if (!bClear) return;

    // смотрим на игрока
    const FVector ToPlayer = (PPos - GetActorLocation()).GetSafeNormal2D();
    FRotator TargetRot = ToPlayer.Rotation();
    TargetRot.Pitch = 0.f;
    TargetRot.Roll = 0.f;
    SetActorRotation(FMath::RInterpTo(GetActorRotation(), TargetRot, DeltaSeconds, 6.f));

    // отходим/подходим + стрейф
    const FVector Side = FVector::CrossProduct(FVector::UpVector, ToPlayer);
    if (Dist > 1200.f) AddMovementInput(ToPlayer);
    else if (Dist < 500.f) AddMovementInput(-ToPlayer);
    AddMovementInput(Side * FMath::Sin(GetGameTimeInSeconds() * 2.5f) * 0.6f);

    // стрельба
    FireCooldown -= DeltaSeconds;
    if (FireCooldown <= 0.f)
    {
        FireCooldown = 0.55f + FMath::FRand() * 0.5f;
        const float Accuracy = FMath::Clamp(1.f - Dist / 4000.f, 0.25f, 0.8f);
        DrawDebugLine(GetWorld(), MyEye, PPos, FColor::Red, false, 0.06f, 0, 0.4f);
        if (FMath::FRand() < Accuracy)
        {
            Player->TakeDamage(9.f + FMath::FRand() * 5.f, FDamageEvent(), GetController(), this);
        }
    }
}

void ACZBotCharacter::OnKilledByPlayer(AController* /*Killer*/)
{
    if (ACZGameState* GS = GetWorld()->GetGameState<ACZGameState>())
        GS->AddScore(ECZTeam::Blue, 2.f);
}

float ACZBotCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                                  AController* EventInstigator, AActor* DamageCauser)
{
    if (!bAlive) return 0.f;

    Health = FMath::Max(0.f, Health - DamageAmount);
    if (Health <= 0.f)
    {
        bAlive = false;
        RespawnTime = 5.f;
        GetCharacterMovement()->DisableMovement();
        SetActorEnableCollision(false);
        SetActorHiddenInGame(true);
        OnKilledByPlayer(EventInstigator);
        return DamageAmount;
    }
    return DamageAmount;
}

void ACZBotCharacter::Respawn()
{
    bAlive = true;
    Health = MaxHealth;
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    SetActorEnableCollision(true);
    SetActorHiddenInGame(false);
    // спавн в углу, симметрично команде
    const float Angle = FMath::FRandRange(0.f, 2.f * PI);
    const FVector Offset(FMath::Cos(Angle) * 3200.f, FMath::Sin(Angle) * 3200.f, 100.f);
    SetActorLocation(SpawnLocation + Offset);
}
