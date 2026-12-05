#include "WSPlayerCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "WSGameState.h"

namespace
{
    constexpr float kGravity = 2400.f;      // 24 м/с² в UE-юнитах (см)
    constexpr float kRopeMax = 4600.f;
    constexpr float kSpeedMax = 6200.f;
}

AWSPlayerCharacter::AWSPlayerCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    bUseControllerRotationYaw = false;
    GetCapsuleComponent()->InitCapsuleSize(45.f, 90.f);

    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
    GetCharacterMovement()->JumpZVelocity = 950.f;      // 9.5 м/с
    GetCharacterMovement()->GravityScale = 1.6f;        // ≈2400 см/с²
    GetCharacterMovement()->MaxWalkSpeed = 900.f;       // 9 м/с
    GetCharacterMovement()->AirControl = 0.35f;

    SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
    SpringArm->SetupAttachment(GetCapsuleComponent());
    SpringArm->TargetArmLength = 620.f;
    SpringArm->bUsePawnControlRotation = true;
    SpringArm->bEnableCameraLag = true;
    SpringArm->CameraLagSpeed = 12.f;
    SpringArm->SocketOffset = FVector(0.f, 0.f, 70.f);

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
    Camera->bUsePawnControlRotation = false;
}

// --------------------------------------------------------------- ввод

void AWSPlayerCharacter::MoveForward(float Value)
{
    InputF = Value;
    if (bSwinging || bFrozen) return;
    const FRotator Yaw(0.f, GetBaseAimRotation().Yaw, 0.f);
    AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Value);
}

void AWSPlayerCharacter::MoveRight(float Value)
{
    InputR = Value;
    if (bSwinging || bFrozen) return;
    const FRotator Yaw(0.f, GetBaseAimRotation().Yaw, 0.f);
    AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Value);
}

void AWSPlayerCharacter::LookYaw(float Value)
{
    if (AController* C = GetController())
    {
        FRotator R = C->GetControlRotation();
        R.Yaw += Value;
        C->SetControlRotation(R);
    }
}

void AWSPlayerCharacter::LookPitch(float Value)
{
    if (AController* C = GetController())
    {
        FRotator R = C->GetControlRotation();
        R.Pitch = FMath::Clamp(R.Pitch + Value, -89.f, 89.f);
        C->SetControlRotation(R);
    }
}

void AWSPlayerCharacter::FirePressed()
{
    bFireHeld = true;
    TryAttachWeb();
}

void AWSPlayerCharacter::FireReleased()
{
    bFireHeld = false;
    DetachWeb();
}

void AWSPlayerCharacter::ZipPressed()
{
    if (bSwinging || bFrozen || ZipCd > 0.f || !Camera) return;

    const FVector Loc = Camera->GetComponentLocation();
    const FRotator Rot = Camera->GetComponentRotation();
    const FVector Dir = (Rot.Vector() + FVector(0.f, 0.f, 0.35f)).GetSafeNormal();

    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);

    FHitResult Hit;
    if (!GetWorld()->LineTraceSingleByChannel(Hit, Loc, Loc + Dir * 4000.f,
                                              ECC_Visibility, Params))
        return;
    if (Hit.ImpactPoint.Z < Loc.Z + 50.f) return;

    const FVector To = Hit.ImpactPoint - GetActorLocation();
    const float Dist = To.Size();
    if (Dist <= 300.f) return;

    const float Speed = FMath::Clamp(Dist * 1.15f, 1600.f, 3800.f);
    GetCharacterMovement()->Velocity = To.GetSafeNormal() * Speed + FVector(0.f, 0.f, 300.f);
    if (GetCharacterMovement()->IsMovingOnGround())
        GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    AirJumps = 1;
    ZipCd = 0.45f;
}

void AWSPlayerCharacter::SprintPressed()
{
    GetCharacterMovement()->MaxWalkSpeed = 1400.f;
}

void AWSPlayerCharacter::SprintReleased()
{
    GetCharacterMovement()->MaxWalkSpeed = 900.f;
}

// --------------------------------------------------------------- прыжки

void AWSPlayerCharacter::Jump()
{
    if (bSwinging)
    {
        // прыжок в качелях = отцеп + толчок вверх
        DetachWeb();
        UCharacterMovementComponent* M = GetCharacterMovement();
        M->Velocity.Z = FMath::Max(M->Velocity.Z, 0.f) + 650.f;
        AirJumps = 1;
        return;
    }
    if (bFrozen) return;

    if (GetCharacterMovement()->IsMovingOnGround())
    {
        Super::Jump();
        AirJumps = 1;
        return;
    }

    // в воздухе: сначала стена, потом двойной прыжок
    FVector WallN;
    if (TraceWall(WallN))
    {
        GetCharacterMovement()->Velocity = WallN * 1000.f + FVector(0.f, 0.f, 1100.f);
        AirJumps = 1;
        return;
    }
    if (AirJumps > 0)
    {
        GetCharacterMovement()->Velocity.Z = 950.f;
        AirJumps--;
    }
}

void AWSPlayerCharacter::Landed(const FHitResult& Hit)
{
    Super::Landed(Hit);
    AirJumps = 0;

    if (AWSGameState* GS = GetWorld()->GetGameState<AWSGameState>())
    {
        if (AirTime > 2.f && !GS->bWon)
        {
            GS->Score += (float)(int32)(AirTime * 20.f);
        }
    }
    AirTime = 0.f;
}

bool AWSPlayerCharacter::TraceWall(FVector& OutNormal) const
{
    const FRotator Yaw(0.f, GetBaseAimRotation().Yaw, 0.f);
    const FVector F = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
    const FVector R = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
    const FVector Loc = GetActorLocation();
    const FVector Dirs[4] = { F, R, -F, -R };

    FCollisionQueryParams Params;
    Params.AddIgnoredActor(this);

    for (const FVector& D : Dirs)
    {
        FHitResult Hit;
        if (GetWorld()->SweepSingleByChannel(Hit, Loc, Loc + D * 110.f, FQuat::Identity,
                                             ECC_Visibility,
                                             FCollisionShape::MakeSphere(50.f), Params))
        {
            if (FMath::Abs(Hit.ImpactNormal.Z) < 0.4f)
            {
                OutNormal = Hit.ImpactNormal;
                return true;
            }
        }
    }
    return false;
}

// --------------------------------------------------------------- паутина

void AWSPlayerCharacter::TryAttachWeb()
{
    if (bSwinging || bFrozen || !Camera) return;

    const FVector Loc = Camera->GetComponentLocation();
    const FRotator Rot = Camera->GetComponentRotation();

    auto TryDir = [&](const FVector& Dir) -> bool
    {
        FCollisionQueryParams Params;
        Params.AddIgnoredActor(this);

        FHitResult Hit;
        if (!GetWorld()->LineTraceSingleByChannel(Hit, Loc, Loc + Dir * kRopeMax,
                                                  ECC_Visibility, Params))
            return false;
        // точка должна быть заметно выше камеры
        if (Hit.ImpactPoint.Z < Loc.Z + 100.f) return false;

        bSwinging = true;
        Anchor = Hit.ImpactPoint;
        RopeLen = FMath::Max(400.f, Hit.Distance * 0.98f);
        WebTime = 0.f;
        GetCharacterMovement()->SetMovementMode(MOVE_None);
        GetCharacterMovement()->bOrientRotationToMovement = false;
        return true;
    };

    const FVector D1 = (Rot.Vector() + FVector(0.f, 0.f, 0.55f)).GetSafeNormal();
    if (TryDir(D1)) return;
    TryDir(Rot.Vector());
}

void AWSPlayerCharacter::DetachWeb()
{
    if (!bSwinging) return;
    bSwinging = false;
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
    GetCharacterMovement()->bOrientRotationToMovement = true;
}

void AWSPlayerCharacter::SwingPhysics(float DeltaSeconds)
{
    UCharacterMovementComponent* M = GetCharacterMovement();
    const float H = DeltaSeconds / 4.f;      // 4 подшага — стабильно на любом FPS

    for (int32 i = 0; i < 4; i++)
    {
        // гравитация
        M->Velocity.Z -= kGravity * H;

        // тангажное управление (перпендикулярно канату)
        if (FMath::Abs(InputF) > 0.01f || FMath::Abs(InputR) > 0.01f)
        {
            const FRotator Yaw(0.f, GetBaseAimRotation().Yaw, 0.f);
            const FVector Wish =
                FRotationMatrix(Yaw).GetUnitAxis(EAxis::X) * InputF +
                FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y) * InputR;
            const FVector Radial = (GetActorLocation() - Anchor).GetSafeNormal();
            const FVector Push = Wish - Radial * FVector::DotProduct(Wish, Radial);
            if (Push.SizeSquared() > 0.0025f)
                M->Velocity += Push.GetSafeNormal() * (2000.f * H);
        }

        // подтягивание каната вперёд
        if (InputF > 0.5f && RopeLen > 500.f)
            RopeLen = FMath::Max(500.f, RopeLen - 700.f * H);

        // интегрирование
        FVector NewPos = GetActorLocation() + M->Velocity * H;

        // жёсткая проекция на сферу каната (якорь — статичный)
        const FVector ToA = NewPos - Anchor;
        const float D = ToA.Size();
        if (D > RopeLen && D > KINDA_SMALL_NUMBER)
        {
            const FVector Rad = ToA / D;
            NewPos = Anchor + Rad * RopeLen;
            const float Vr = FVector::DotProduct(M->Velocity, Rad);
            if (Vr > 0.f) M->Velocity -= Rad * Vr;   // без отскока
        }

        // границы мира
        NewPos.X = FMath::Clamp(NewPos.X, -10100.f, 10100.f);
        NewPos.Y = FMath::Clamp(NewPos.Y, -10100.f, 10100.f);
        NewPos.Z = FMath::Max(NewPos.Z, 90.f);

        // перемещение со свипом (капсула не проходит сквозь здания)
        FHitResult Hit;
        GetCapsuleComponent()->MoveComponent(NewPos - GetActorLocation(),
                                             FQuat::Identity, true, &Hit);
        if (Hit.bBlockingHit)
        {
            const FVector N = Hit.ImpactNormal;
            const float Vn = FVector::DotProduct(M->Velocity, N);
            if (Vn < 0.f) M->Velocity -= N * Vn;     // скольжение по поверхности
            if (N.Z > 0.7f && M->Velocity.Z <= 0.f)
            {
                M->Velocity.Z = 0.f;
                DetachWeb();                          // коснулся опоры — сели
                return;
            }
        }

        // анти-взрыв скорости
        if (M->Velocity.SizeSquared() > kSpeedMax * kSpeedMax)
            M->Velocity = M->Velocity.GetSafeNormal() * kSpeedMax;
    }

    WebTime += DeltaSeconds;
    if (WebTime > 6.f) DetachWeb();                  // авто-отцеп (как в sim)
}

// --------------------------------------------------------------- Tick

void AWSPlayerCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    AWSGameState* GS = GetWorld()->GetGameState<AWSGameState>();

    // победа — замораживаем героя
    if (GS && GS->bWon && !bFrozen)
    {
        bFrozen = true;
        DetachWeb();
        GetCharacterMovement()->DisableMovement();
        GetCharacterMovement()->Velocity = FVector::ZeroVector;
    }
    if (bFrozen) return;

    if (ZipCd > 0.f) ZipCd -= DeltaSeconds;

    // удержание ЛКМ постоянно пытается цепнуться (auto-attach)
    if (bFireHeld && !bSwinging) TryAttachWeb();

    if (bSwinging)
    {
        SwingPhysics(DeltaSeconds);

        // герой разворачивается по скорости
        FVector HV = GetCharacterMovement()->Velocity;
        HV.Z = 0.f;
        if (HV.SizeSquared() > 10000.f)
        {
            const FRotator Target(0.f, HV.Rotation().Yaw, 0.f);
            SetActorRotation(FMath::RInterpTo(GetActorRotation(), Target,
                                              DeltaSeconds, 6.f));
        }
    }

    // бонусы за полёт
    if (!GetCharacterMovement()->IsMovingOnGround())
    {
        AirTime += DeltaSeconds;
        if (GS && !GS->bWon)
        {
            const float Sp = GetVelocity().Size() / 100.f;
            if (Sp > 14.f) GS->Score += (Sp - 14.f) * 0.06f * DeltaSeconds;
        }
    }

    // FOV-кик на скорости
    if (Camera)
    {
        const float TargetFov = 62.f +
            FMath::Min(GetVelocity().Size() / 100.f, 55.f) * 0.32f;
        Camera->SetFOV(FMath::FInterpTo(Camera->FieldOfView, TargetFov,
                                        DeltaSeconds, 6.f));
    }
}

// --------------------------------------------------------------- хелперы

bool AWSPlayerCharacter::HasWebTarget() const
{
    if (bSwinging || !Camera) return false;

    const FVector Loc = Camera->GetComponentLocation();
    const FRotator Rot = Camera->GetComponentRotation();

    auto Check = [&](const FVector& Dir) -> bool
    {
        FCollisionQueryParams Params;
        Params.AddIgnoredActor(this);
        FHitResult Hit;
        if (!GetWorld()->LineTraceSingleByChannel(Hit, Loc, Loc + Dir * kRopeMax,
                                                  ECC_Visibility, Params))
            return false;
        return Hit.ImpactPoint.Z >= Loc.Z + 100.f;
    };

    const FVector D1 = (Rot.Vector() + FVector(0.f, 0.f, 0.55f)).GetSafeNormal();
    return Check(D1) || Check(Rot.Vector());
}

float AWSPlayerCharacter::GetSpeedKmh() const
{
    return GetVelocity().Size() * 0.036f;
}

void AWSPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AWSPlayerCharacter::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AWSPlayerCharacter::MoveRight);
    PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AWSPlayerCharacter::LookYaw);
    PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AWSPlayerCharacter::LookPitch);

    PlayerInputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &AWSPlayerCharacter::Jump);
    PlayerInputComponent->BindAction(TEXT("Fire"), IE_Pressed, this, &AWSPlayerCharacter::FirePressed);
    PlayerInputComponent->BindAction(TEXT("Fire"), IE_Released, this, &AWSPlayerCharacter::FireReleased);
    PlayerInputComponent->BindAction(TEXT("Zip"), IE_Pressed, this, &AWSPlayerCharacter::ZipPressed);
    PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Pressed, this, &AWSPlayerCharacter::SprintPressed);
    PlayerInputComponent->BindAction(TEXT("Sprint"), IE_Released, this, &AWSPlayerCharacter::SprintReleased);
}
