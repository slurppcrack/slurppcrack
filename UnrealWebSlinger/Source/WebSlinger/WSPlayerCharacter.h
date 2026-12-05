#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "WSPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;

/**
 * Герой от третьего лица: бег/прыжки, паутина (ЛКМ), рывок (ПКМ),
 * wall-jump и двойной прыжок. Физика качелей — жёсткая проекция каната
 * (как в автономной версии), поэтому не «туннелит» и не растягивается.
 */
UCLASS()
class WEBSLINGER_API AWSPlayerCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AWSPlayerCharacter();

    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void Jump() override;
    virtual void Landed(const FHitResult& Hit) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    USpringArmComponent* SpringArm;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UCameraComponent* Camera;

    UFUNCTION(BlueprintCallable, Category = "Web")
    bool IsSwinging() const { return bSwinging; }

    /** Есть ли точка под прицелом для паутины (для раскраски прицела). */
    bool HasWebTarget() const;

    UFUNCTION(BlueprintCallable, Category = "Game")
    float GetSpeedKmh() const;

protected:
    // ввод
    void MoveForward(float Value);
    void MoveRight(float Value);
    void LookYaw(float Value);
    void LookPitch(float Value);
    void FirePressed();
    void FireReleased();
    void ZipPressed();
    void SprintPressed();
    void SprintReleased();

    // паутина
    void TryAttachWeb();
    void DetachWeb();
    void SwingPhysics(float DeltaSeconds);
    bool TraceWall(FVector& OutNormal) const;

    float InputF = 0.f;
    float InputR = 0.f;
    bool bFireHeld = false;
    bool bSwinging = false;
    FVector Anchor;
    float RopeLen = 0.f;
    float WebTime = 0.f;
    float ZipCd = 0.f;
    int32 AirJumps = 0;
    float AirTime = 0.f;
    bool bFrozen = false;
};
