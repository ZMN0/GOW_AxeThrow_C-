// Copyright Epic Games, Inc. All Rights Reserved.

#include "DestructibleProp.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

ADestructibleProp::ADestructibleProp()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	// Must be query-blocking on a channel the axe sweep tests (WorldStatic/WorldDynamic),
	// so the flight sweep and return overlap detect it.
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Mesh->SetCollisionObjectType(ECC_WorldDynamic);
	Mesh->SetCollisionResponseToAllChannels(ECR_Block);
}

void ADestructibleProp::OnAxeHit_Implementation(AThrowingAxe* Axe, FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection)
{
	if (BreakEffect)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), BreakEffect, ImpactPoint, AxeDirection.Rotation());
	}
	if (BreakSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BreakSound, ImpactPoint);
	}

	OnBroken(ImpactPoint, ImpactNormal, AxeDirection);

	Destroy();
}
