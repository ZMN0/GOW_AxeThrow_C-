// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AxeDestructible.generated.h"

class AThrowingAxe;

UINTERFACE(MinimalAPI, Blueprintable)
class UAxeDestructible : public UInterface
{
	GENERATED_BODY()
};

/**
 *  Implemented by world items that break when struck by the thrown or returning axe.
 *  The axe calls OnAxeHit; the item performs its own break (FX, debris, Destroy()).
 */
class IAxeDestructible
{
	GENERATED_BODY()

public:
	/** Called when a thrown or returning axe strikes this actor. AxeDirection is the axe's
	 *  normalized travel direction at the moment of the hit (for aiming debris/knockback). */
	UFUNCTION(BlueprintNativeEvent, Category = "Axe")
	void OnAxeHit(AThrowingAxe* Axe, FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection);
};
