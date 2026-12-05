#include "CZCapturePoint.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "CZGameState.h"
#include "CZPlayerCharacter.h"
#include "CZBotCharacter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

ACZCapturePoint::ACZCapturePoint()
{
    PrimaryActorTick.bCanEverTick = true;

    Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
    Trigger->SetSphereRadius(Radius);
    Trigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
    SetRootComponent(Trigger);

    DiscMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Disc"));
    DiscMesh->SetupAttachment(Trigger);
    DiscMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    BeamLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("Beam"));
    BeamLight->SetupAttachment(Trigger);
    BeamLight->SetRelativeLocation(FVector(0, 0, 300.f));
    BeamLight->SetIntensity(6000.f);
    BeamLight->SetAttenuationRadius(800.f);
    BeamLight->SetLightColor(FColor::White);
}

void ACZCapturePoint::BeginPlay()
{
    Super::BeginPlay();
    Trigger->SetSphereRadius(Radius);

    // плоский диск из примитива движка
    if (UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
    {
        DiscMesh->SetStaticMesh(Cylinder);
        DiscMesh->SetWorldScale3D(FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, 0.04f));
        DiscMesh->SetWorldLocation(GetActorLocation() + FVector(0, 0, -Radius * 0.9f));
    }
    ApplyOwnerVisuals();
}

int32 ACZCapturePoint::CountTeamInZone(ECZTeam Team) const
{
    int32 Count = 0;
    TArray<AActor*> Overlaps;
    GetOverlappingActors(Overlaps);

    for (AActor* Actor : Overlaps)
    {
        if (ACZPlayerCharacter* Player = Cast<ACZPlayerCharacter>(Actor))
        {
            if (Player->Team == Team && Player->IsAlive()) Count++;
        }
        else if (ACZBotCharacter* Bot = Cast<ACZBotCharacter>(Actor))
        {
            if (Bot->Team == Team && Bot->IsAlive()) Count++;
        }
    }
    return Count;
}

void ACZCapturePoint::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    ACZGameState* GS = GetWorld()->GetGameState<ACZGameState>();
    if (!GS || GS->bMatchOver) return;

    const int32 BlueIn = CountTeamInZone(ECZTeam::Blue);
    const int32 RedIn = CountTeamInZone(ECZTeam::Red);

    ECZTeam Present = ECZTeam::Neutral;
    if (BlueIn > 0 && RedIn == 0) Present = ECZTeam::Blue;
    else if (RedIn > 0 && BlueIn == 0) Present = ECZTeam::Red;

    if (Present != ECZTeam::Neutral && Present != Owner)
    {
        if (Capturing != Present)
        {
            Capturing = Present;
            Progress = 0.f;
        }

        const float Rate = (Present == ECZTeam::Blue)
            ? CaptureRate
            : CaptureRate * 0.65f + RedIn * 6.f;

        Progress += Rate * DeltaSeconds;

        if (Progress >= 100.f)
        {
            Owner = Present;
            Progress = 0.f;
            Capturing = ECZTeam::Neutral;
            ApplyOwnerVisuals();
            OnZoneCaptured.Broadcast(ZoneId, Owner, Present);
        }
        OnZoneProgress.Broadcast(ZoneId, Capturing, Progress);
    }
    else if (Present == ECZTeam::Neutral && Progress > 0.f && Capturing != Owner)
    {
        // контест или пустая зона — прогресс медленно спадает
        Progress = FMath::Max(0.f, Progress - 10.f * DeltaSeconds);
    }
    else if (Present == Owner)
    {
        Progress = 0.f;
        Capturing = ECZTeam::Neutral;
    }

    // очки за удержание
    if (Owner == ECZTeam::Blue) GS->AddTickScore(ECZTeam::Blue, DeltaSeconds);
    else if (Owner == ECZTeam::Red) GS->AddTickScore(ECZTeam::Red, DeltaSeconds);
}

void ACZCapturePoint::ApplyOwnerVisuals()
{
    FColor Color = FColor::White;
    if (Owner == ECZTeam::Blue) Color = FColor(80, 160, 255);
    else if (Owner == ECZTeam::Red) Color = FColor(255, 90, 90);

    BeamLight->SetLightColor(Color);

    if (UMaterialInterface* Mat = DiscMesh->GetMaterial(0))
    {
        if (UMaterialInstanceDynamic* MID = DiscMesh->CreateAndSetMaterialInstanceDynamic(0))
        {
            MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(Color));
        }
    }
}
