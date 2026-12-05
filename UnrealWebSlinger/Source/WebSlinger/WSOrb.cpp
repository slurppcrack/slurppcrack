#include "WSOrb.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "WSGameState.h"
#include "WSPlayerCharacter.h"
#include "Engine/World.h"

AWSOrb::AWSOrb()
{
    PrimaryActorTick.bCanEverTick = true;

    Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
    RootComponent = Trigger;
    Trigger->SetSphereRadius(200.f);
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionObjectType(ECC_WorldDynamic);
    Trigger->SetCollisionResponseToAllChannels(ECR_Overlap);
    Trigger->SetGenerateOverlapEvents(true);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    Mesh->SetupAttachment(RootComponent);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AWSOrb::BeginPlay()
{
    Super::BeginPlay();

    if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
    {
        Mesh->SetStaticMesh(Sphere);
        Mesh->SetWorldScale3D(FVector(1.1f));
    }
    if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(0))
    {
        MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.75f, 0.15f));
    }

    BaseZ = GetActorLocation().Z;
    Trigger->OnComponentBeginOverlap.AddDynamic(this, &AWSOrb::OnOverlap);
}

void AWSOrb::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    AddActorLocalRotation(FRotator(0.f, 90.f * DeltaSeconds, 0.f));
    FVector Loc = GetActorLocation();
    Loc.Z = BaseZ + 15.f * FMath::Sin(GetGameTimeSinceBeginningOfPlay() * 3.f);
    SetActorLocation(Loc);
}

void AWSOrb::OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
                       UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
                       bool bFromSweep, const FHitResult& SweepResult)
{
    (void)OverlappedComp; (void)OtherComp; (void)OtherBodyIndex;
    (void)bFromSweep; (void)SweepResult;

    if (!Cast<AWSPlayerCharacter>(OtherActor)) return;
    if (AWSGameState* GS = GetWorld()->GetGameState<AWSGameState>())
    {
        if (GS->bWon) return;
        GS->AddOrb();
    }
    Destroy();
}
