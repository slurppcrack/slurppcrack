#include "CZPlayerCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "CZBotCharacter.h"
#include "CZGameState.h"
#include "TimerManager.h"

ACZPlayerCharacter::ACZPlayerCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    GetCharacterMovement()->MaxWalkSpeed = 600.f;
    GetCharacterMovement()->JumpZVelocity = 620.f; // ~1.3 м — перебраться на ящики
    GetCharacterMovement()->AirControl = 0.35f;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(RootComponent);
    Camera->SetRelativeLocation(FVector(0.f, 0.f, 64.f));
    Camera->bUsePawnControlRotation = false;

    GunMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Gun"));
    GunMesh->SetupAttachment(Camera);
    GunMesh->SetRelativeLocation(FVector(40.f, 18.f, -18.f));
    GunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ACZPlayerCharacter::BeginPlay()
{
    Super::BeginPlay();
    SpawnLocation = GetActorLocation();
    SpawnRotation = GetActorRotation();
    Health = MaxHealth;
    Ammo = MaxAmmo;
}

void ACZPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &ACZPlayerCharacter::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &ACZPlayerCharacter::MoveRight);
    PlayerInputComponent->BindAxis(TEXT("Turn"), this, &ACZPlayerCharacter::AddLookInputYaw);
    PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &ACZPlayerCharacter::AddLookInputPitch);

    PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ACZPlayerCharacter::JumpAction);
    PlayerInputComponent->BindAction(TEXT("Fire"), IE_Pressed, this, &ACZPlayerCharacter::StartFire);
    PlayerInputComponent->BindAction(TEXT("Fire"), IE_Released, this, &ACZPlayerCharacter::StopFire);
    PlayerInputComponent->BindAction(TEXT("Reload"), IE_Pressed, this, &ACZPlayerCharacter::Reload);
}

void ACZPlayerCharacter::MoveForward(float Value)
{
    if (!bAlive || FMath::IsNearlyZero(Value)) return;
    AddMovementInput(GetActorForwardVector(), Value);
}

void ACZPlayerCharacter::MoveRight(float Value)
{
    if (!bAlive || FMath::IsNearlyZero(Value)) return;
    AddMovementInput(GetActorRightVector(), Value);
}

void ACZPlayerCharacter::AddLookInputYaw(float Value)
{
    if (FMath::IsNearlyZero(Value)) return;
    AddActorWorldRotation(FRotator(0.f, Value, 0.f));
}

void ACZPlayerCharacter::AddLookInputPitch(float Value)
{
    if (FMath::IsNearlyZero(Value)) return;
    FRotator Rel = Camera->GetRelativeRotation();
    Rel.Pitch = FMath::Clamp(Rel.Pitch + Value, -85.f, 85.f);
    Camera->SetRelativeRotation(Rel);
}

void ACZPlayerCharacter::JumpAction()
{
    if (bAlive) Jump();
}

void ACZPlayerCharacter::StartFire()
{
    bFiring = true;
    TryFire();
}

void ACZPlayerCharacter::StopFire()
{
    bFiring = false;
}

void ACZPlayerCharacter::TryFire()
{
    if (!bAlive || FireCooldown > 0.f) return;
    if (Ammo <= 0)
    {
        Reload();
        return;
    }

    FireCooldown = FireRate;
    Ammo--;
    OnAmmoChanged.Broadcast(Ammo, MaxAmmo);

    // хитскан из камеры
    const FVector Start = Camera->GetComponentLocation();
    const FVector Dir = Camera->GetForwardVector();
    const FVector End = Start + Dir * 10000.f;

    FHitResult Hit;
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);

    if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
    {
        AActor* Target = Hit.GetActor();
        if (ACZBotCharacter* Bot = Cast<ACZBotCharacter>(Target))
        {
            const bool bHead = Hit.ImpactPoint.Z - Bot->GetActorLocation().Z > 60.f;
            Bot->TakeDamage(bHead ? Damage * 1.8f : Damage, FDamageEvent(), GetController(), this);
        }
        DrawDebugPoint(GetWorld(), Hit.ImpactPoint, 12.f, FColor::Yellow, false, 0.25f);
    }

    DrawDebugLine(GetWorld(), Start, End, FColor::Orange, false, 0.06f, 0, 0.5f);
}

void ACZPlayerCharacter::Reload()
{
    if (!bAlive || Ammo == MaxAmmo || ReloadTimeLeft > 0.f) return;
    ReloadTimeLeft = 1.4f;
    GetWorldTimerManager().SetTimer(
        ReloadTimer, FTimerDelegate::CreateLambda([this]()
        {
            ReloadTimeLeft = 0.f;
            if (bAlive)
            {
                Ammo = MaxAmmo;
                OnAmmoChanged.Broadcast(Ammo, MaxAmmo);
            }
        }), 1.4f, false);
}

float ACZPlayerCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                                     AController* EventInstigator, AActor* DamageCauser)
{
    if (!bAlive) return 0.f;

    Health = FMath::Max(0.f, Health - DamageAmount);
    OnHealthChanged.Broadcast(Health, MaxHealth);

    if (Health <= 0.f)
    {
        Die(EventInstigator);
        return DamageAmount;
    }
    return DamageAmount;
}

void ACZPlayerCharacter::Die(AController* Killer)
{
    bAlive = false;
    bFiring = false;
    GetCharacterMovement()->DisableMovement();
    SetActorEnableCollision(false);
    OnKilled.Broadcast(true);

    // красным — очки за фраг
    if (ACZGameState* GS = GetWorld()->GetGameState<ACZGameState>())
        GS->AddScore(ECZTeam::Red, 2.f);

    GetWorldTimerManager().SetTimer(RespawnTimer, this, &ACZPlayerCharacter::Respawn, 3.f, false);
}

void ACZPlayerCharacter::Respawn()
{
    bAlive = true;
    Health = MaxHealth;
    Ammo = MaxAmmo;
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    SetActorEnableCollision(true);
    SetActorLocation(SpawnLocation);
    SetActorRotation(SpawnRotation);
    OnHealthChanged.Broadcast(Health, MaxHealth);
    OnAmmoChanged.Broadcast(Ammo, MaxAmmo);
}
