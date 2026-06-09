// Copyright Epic Games, Inc. All Rights Reserved.

#include "ChaosDestructibleProp.h"
#include "Field/FieldSystemObjects.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionSimulationTypes.h"
#include "Kismet/GameplayStatics.h"

AChaosDestructibleProp::AChaosDestructibleProp()
{
	PrimaryActorTick.bCanEverTick = false;

	GeometryCollection = CreateDefaultSubobject<UGeometryCollectionComponent>(TEXT("GeometryCollection"));
	RootComponent = GeometryCollection;

	// The axe sweeps WorldStatic + WorldDynamic. Geometry collections need query collision so
	// the axe can detect them, and physics collision so Chaos chunks simulate after fracture.
	GeometryCollection->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GeometryCollection->SetCollisionObjectType(ECC_WorldDynamic);
	GeometryCollection->SetCollisionResponseToAllChannels(ECR_Block);
	GeometryCollection->SetSimulatePhysics(true);
	GeometryCollection->SetNotifyBreaks(true);
}

void AChaosDestructibleProp::OnAxeHit_Implementation(AThrowingAxe* Axe, FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection)
{
	if (!GeometryCollection || (bBreakOnlyOnce && bHasReceivedAxeHit))
	{
		return;
	}

	bHasReceivedAxeHit = true;

	if (BreakEffect)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), BreakEffect, ImpactPoint, AxeDirection.Rotation());
	}
	if (BreakSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BreakSound, ImpactPoint);
	}

	GeometryCollection->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ApplyBreakFields(ImpactPoint, AxeDirection.GetSafeNormal());
	OnBroken(ImpactPoint, ImpactNormal, AxeDirection);
	if (VaseBreakAudio)
	{
		UGameplayStatics::PlaySoundAtLocation(this, VaseBreakAudio, ImpactPoint);
	}
}

void AChaosDestructibleProp::ApplyBreakFields(const FVector& ImpactPoint, const FVector& AxeDirection)
{
	UFieldSystemMetaDataFilter* MetaData = NewObject<UFieldSystemMetaDataFilter>(this);
	MetaData->SetMetaDataFilterType(
		EFieldFilterType::Field_Filter_All,
		EFieldObjectType::Field_Object_Destruction,
		EFieldPositionType::Field_Position_CenterOfMass);

	URadialFalloff* StrainField = NewObject<URadialFalloff>(this);
	StrainField->SetRadialFalloff(
		BreakStrain,
		0.0f,
		1.0f,
		0.0f,
		BreakRadius,
		ImpactPoint,
		EFieldFalloffType::Field_Falloff_Linear);

	GeometryCollection->ApplyPhysicsField(
		true,
		EGeometryCollectionPhysicsTypeEnum::Chaos_ExternalClusterStrain,
		MetaData,
		StrainField);

	if (ImpulseMagnitude > 0.0f && !AxeDirection.IsNearlyZero())
	{
		UUniformVector* ImpulseField = NewObject<UUniformVector>(this);
		ImpulseField->SetUniformVector(ImpulseMagnitude, AxeDirection.GetSafeNormal());

		GeometryCollection->ApplyPhysicsField(
			true,
			EGeometryCollectionPhysicsTypeEnum::Chaos_LinearImpulse,
			MetaData,
			ImpulseField);
	}
}
