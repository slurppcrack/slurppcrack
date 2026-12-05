#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CZGameState.h"
#include "CZCapturePoint.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnZoneCaptured, FString, ZoneId, ECZTeam, NewOwner, ECZTeam, CapturingTeam);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnZoneProgress, FString, ZoneId, ECZTeam, CapturingTeam, float, Progress);

/**
 * Точка захвата: стоя внутри, команда заполняет прогресс.
 * Удержание приносит очки команде-владельцу.
 */
UCLASS()
class CAPTUREZONE_API ACZCapturePoint : public AActor
{
    GENERATED_BODY()

public:
    ACZCapturePoint();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    USphereComponent* Trigger;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    UStaticMeshComponent* DiscMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
    UPointLightComponent* BeamLight;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zone")
    FString ZoneId = TEXT("A");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zone")
    float Radius = 400.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Zone")
    float CaptureRate = 35.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zone")
    ECZTeam Owner = ECZTeam::Neutral;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zone")
    ECZTeam Capturing = ECZTeam::Neutral;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Zone")
    float Progress = 0.f;

    UPROPERTY(BlueprintAssignable)
    FOnZoneCaptured OnZoneCaptured;

    UPROPERTY(BlueprintAssignable)
    FOnZoneProgress OnZoneProgress;

    UFUNCTION(BlueprintCallable)
    int32 CountTeamInZone(ECZTeam Team) const;

protected:
    virtual void Tick(float DeltaSeconds) override;
    virtual void BeginPlay() override;

    void ApplyOwnerVisuals();
};
