// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AxeThrow/AxeDestructible.h"
#include "DestructibleProp.generated.h"

class UStaticMeshComponent;
class UParticleSystem;
class USoundBase;
class AThrowingAxe;

UCLASS()
class GOW_AXETHROW_API ADestructibleProp : public AActor, public IAxeDestructible
{
	GENERATED_BODY()

public:
	ADestructibleProp();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Destructible")
	UStaticMeshComponent* Mesh;

	/** Cascade burst spawned on break (set on the BP) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible")
	UParticleSystem* BreakEffect;

	/** Sound played on break (set on the BP) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible")
	USoundBase* BreakSound;

public:
	/** IAxeDestructible */
	virtual void OnAxeHit_Implementation(AThrowingAxe* Axe, FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection) override;

	/** Custom per-item reaction (loot/score/debris) — runs before Destroy(). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Destructible")
	void OnBroken(FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection);
};
