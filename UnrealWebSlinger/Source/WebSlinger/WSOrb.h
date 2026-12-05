#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WSOrb.generated.h"

class UStaticMeshComponent;
class USphereComponent;

/**
 * Светящийся орб: вращается, парит, при касании игрока даёт очки.
 */
UCLASS()
class WEBSLINGER_API AWSOrb : public AActor
{
    GENERATED_BODY()

public:
    AWSOrb();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION()
    void OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
                   UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
                   bool bFromSweep, const FHitResult& SweepResult);

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Orb")
    USphereComponent* Trigger;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Orb")
    UStaticMeshComponent* Mesh;

    float BaseZ = 0.f;
};
