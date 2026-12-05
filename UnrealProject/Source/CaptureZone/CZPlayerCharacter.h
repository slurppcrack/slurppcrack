#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CZGameState.h"
#include "TimerManager.h"
#include "Engine/DamageTypes.h"
#include "CZPlayerCharacter.generated.h"

class UCameraComponent;
class USkeletalMeshComponent;
class UInputComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHealthChanged, float, Health, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAmmoChanged, int32, Ammo, int32, MaxAmmo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnKilled, bool, bByPlayer);

/**
 * Игрок от первого лица: движение, прыжок, стрельба (хитскан), здоровье, респаун.
 */
UCLASS()
class CAPTUREZONE_API ACZPlayerCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ACZPlayerCharacter();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UCameraComponent* Camera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    USkeletalMeshComponent* GunMesh;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Team")
    ECZTeam Team = ECZTeam::Blue;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
    float MaxHealth = 100.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
    float Health = 100.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
    float FireRate = 0.11f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
    float Damage = 34.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
    int32 MaxAmmo = 30;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
    int32 Ammo = 30;

    UPROPERTY(BlueprintAssignable)
    FOnHealthChanged OnHealthChanged;

    UPROPERTY(BlueprintAssignable)
    FOnAmmoChanged OnAmmoChanged;

    UPROPERTY(BlueprintAssignable)
    FOnKilled OnKilled;

    UFUNCTION(BlueprintCallable)
    bool IsAlive() const { return bAlive; }

    UFUNCTION(BlueprintCallable)
    void Reload();

    void AddLookInputYaw(float Value);
    void AddLookInputPitch(float Value);

    UFUNCTION(BlueprintCallable)
    virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                             AController* EventInstigator, AActor* DamageCauser) override;

protected:
    virtual void BeginPlay() override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    void MoveForward(float Value);
    void MoveRight(float Value);
    void StartFire();
    void StopFire();
    void JumpAction();
    void TryFire();

    void Die(AController* Killer);
    void Respawn();

    bool bAlive = true;
    bool bFiring = false;
    float FireCooldown = 0.f;
    float ReloadTimeLeft = 0.f;
    FTimerHandle RespawnTimer;
    FTimerHandle ReloadTimer;
    FVector SpawnLocation;
    FRotator SpawnRotation;
};
