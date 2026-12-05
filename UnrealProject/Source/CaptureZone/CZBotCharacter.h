#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CZGameState.h"
#include "Engine/DamageTypes.h"
#include "CZBotCharacter.generated.h"

/**
 * Красный бот: идёт к ближайшей незанятой/синей точке,
 * при виде игрока — стреляет с шансом попадания.
 */
UCLASS()
class CAPTUREZONE_API ACZBotCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ACZBotCharacter();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Team")
    ECZTeam Team = ECZTeam::Red;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
    float MaxHealth = 100.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat")
    float Health = 100.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI")
    float SightRange = 3000.f;

    UFUNCTION(BlueprintCallable)
    bool IsAlive() const { return bAlive; }

    UFUNCTION(BlueprintCallable)
    virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                             AController* EventInstigator, AActor* DamageCauser) override;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    void Think(float DeltaSeconds);
    void Combat(float DeltaSeconds);
    void MoveToZone();
    void OnKilledByPlayer(AController* Killer);
    void Respawn();

    bool bAlive = true;
    float FireCooldown = 1.f;
    float RespawnTime = 0.f;
    FVector SpawnLocation;
    class ACZCapturePoint* TargetZone = nullptr;
};
