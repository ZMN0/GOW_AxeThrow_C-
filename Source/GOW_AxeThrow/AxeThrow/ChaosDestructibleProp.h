// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AxeThrow/AxeDestructible.h"
#include "ChaosDestructibleProp.generated.h"

class UGeometryCollectionComponent;
class UParticleSystem;
class USoundBase;
class AThrowingAxe;

UCLASS()
class GOW_AXETHROW_API AChaosDestructibleProp : public AActor, public IAxeDestructible
{
	GENERATED_BODY()

public:
	AChaosDestructibleProp();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Destructible")
	UGeometryCollectionComponent* GeometryCollection;

	/** External strain applied around the axe hit. Raise this if the collection does not fracture. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible|Chaos", meta = (ClampMin = 0.0))
	float BreakStrain = 500001.0f;

	/** Radius around the impact point that receives break strain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible|Chaos", meta = (ClampMin = 1.0))
	float BreakRadius = 120.0f;

	/** Linear impulse applied in the axe travel direction after strain. Set to 0 to disable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible|Chaos", meta = (ClampMin = 0.0))
	float ImpulseMagnitude = 50.0f;

	/** Prevents repeated axe hits from re-firing FX/events after the first break request. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible|Chaos")
	bool bBreakOnlyOnce = true;

	/** Cascade burst spawned on break (set on the BP). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible|FX")
	UParticleSystem* BreakEffect;

	/** Sound played on break (set on the BP). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible|FX")
	USoundBase* BreakSound;

	UPROPERTY(BlueprintReadOnly, Category = "Destructible|Chaos")
	bool bHasReceivedAxeHit = false;

public:
	/** IAxeDestructible */
	virtual void OnAxeHit_Implementation(AThrowingAxe* Axe, FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection) override;

	/** Custom per-item reaction (loot/score/debris) - runs after Chaos fields are applied. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Destructible")
	void OnBroken(FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection);

	UFUNCTION(BlueprintCallable, Category = "Destructible")
	UGeometryCollectionComponent* GetGeometryCollectionComponent() const { return GeometryCollection; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible|Audio")
	USoundBase* VaseBreakAudio;

private:
	void ApplyBreakFields(const FVector& ImpactPoint, const FVector& AxeDirection);
};
