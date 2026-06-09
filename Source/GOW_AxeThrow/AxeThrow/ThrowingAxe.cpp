#include "ThrowingAxe.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "AxeThrow/AxeDestructible.h"
#include "GOW_AxeThrow.h"
#include "DrawDebugHelpers.h"

AThrowingAxe::AThrowingAxe()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	AxeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AxeMesh"));
	AxeMesh->SetupAttachment(SceneRoot);
	AxeMesh->SetCollisionProfileName(TEXT("NoCollision"));
	AxeMesh->SetNotifyRigidBodyCollision(false);

	BladeAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("BladeAnchor"));
	BladeAnchor->SetupAttachment(AxeMesh);

	RotatingMovement = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("RotatingMovement"));
	RotatingMovement->RotationRate = FRotator(0.f, 0.f, 0.f);
	RotatingMovement->bAutoActivate = false;

	TrailEffect = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("TrailEffect"));
	TrailEffect->SetupAttachment(RootComponent);
	TrailEffect->bAutoActivate = false;
}

void AThrowingAxe::BeginPlay()
{
	Super::BeginPlay();
}

void AThrowingAxe::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	
	if (bIsFlying)
	{
		ThrowVelocity.Z += GetWorld()->GetGravityZ() * GravityScale * DeltaTime;

		FVector Start = GetActorLocation();
		const FVector End = Start + ThrowVelocity * DeltaTime;

		FCollisionQueryParams Params;
		Params.AddIgnoredActor(this);
		Params.AddIgnoredActor(GetOwner());

		FCollisionObjectQueryParams ObjectParams;
		ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
		ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

		const FCollisionShape Sphere = FCollisionShape::MakeSphere(CollisionRadius);

		if (bDebugDraw)
		{
			DrawDebugLine(GetWorld(), Start, End, FColor::Yellow, false, 2.0f, 0, 1.5f);
		}

		// Sweep the segment, smashing destructibles and continuing past them in the same frame,
		// until we hit solid geometry (lodge) or reach the end. The cap prevents any infinite loop.
		for (int32 Guard = 0; Guard < 8; ++Guard)
		{
			FHitResult Hit;
			const bool bHit = GetWorld()->SweepSingleByObjectType(
				Hit, Start, End, FQuat::Identity, ObjectParams, Sphere, Params);

			if (!bHit)
			{
				SetActorLocation(End);
				break;
			}

			AActor* HitActor = Hit.GetActor();
			if (HitActor && HitActor->Implements<UAxeDestructible>())
			{
				IAxeDestructible::Execute_OnAxeHit(HitActor, this, Hit.ImpactPoint, Hit.ImpactNormal, ThrowVelocity.GetSafeNormal());
				Params.AddIgnoredActor(HitActor); // in case its Destroy() is deferred a frame
				Start = Hit.ImpactPoint;           // continue the remaining segment this frame
				continue;
			}

			// Solid (non-destructible) hit -> lodge as normal.
			if (bDebugDraw)
			{
				DrawDebugSphere(GetWorld(), Hit.ImpactPoint, CollisionRadius, 8, FColor::Red, false, 2.0f);
			}
			SetActorLocation(Hit.ImpactPoint);
			HandleImpact(Hit);
			break;
		}
	}
	else if (bIsReturning && ReturnTarget.IsValid())
	{
		if (bRipping)
		{
			RipElapsed += DeltaTime;
			const float Alpha = (RipDuration > 0.f) ? FMath::Clamp(RipElapsed / RipDuration, 0.f, 1.f) : 1.f;
			SetActorLocation(RipStartLocation + ImpactNormal * (RipDistance * Alpha));

			if (Alpha >= 1.f)
			{
				bRipping = false;
				CurrentReturnSpeed = ReturnInitialSpeed;
			}
		}
		else
		{

			if (!bHomeInit)
			{
				bHomeInit = true;
				HomeParam = 0.0f;
				HomeStartLocation = GetActorLocation();

				const FVector HandNow = ReturnTarget->GetComponentLocation();
				const FVector Delta = HandNow - HomeStartLocation;
				const float Distance = Delta.Size();
				
				float CurveAmt = 0.0f;
				if (Distance > StraightReturnDistance)
				{
					CurveAmt = FMath::Min((Distance - StraightReturnDistance) * ReturnCurveScale, ReturnCurveMaxHeight);
				}

				FVector Dir = Delta.GetSafeNormal();
				FVector UpPerp = FVector::UpVector - FVector::DotProduct(FVector::UpVector, Dir) * Dir;
				if (!UpPerp.Normalize())
				{
					UpPerp = FVector::UpVector;
				}
				HomeControlPoint = HomeStartLocation + Delta * 0.5f + UpPerp * CurveAmt;
			}

			CurrentReturnSpeed = FMath::Min(CurrentReturnSpeed + ReturnAcceleration * DeltaTime, ReturnMaxSpeed);

			const FVector HandLoc = ReturnTarget->GetComponentLocation(); 
			const float PathLength = FVector::Dist(HomeStartLocation, HandLoc);
			const float Step = CurrentReturnSpeed * DeltaTime;
			HomeParam += (PathLength > KINDA_SMALL_NUMBER) ? (Step / PathLength) : 1.0f;
			HomeParam = FMath::Min(HomeParam, 1.0f);
			const float t = HomeParam;
			const float OneMinusT = 1.0f - t;
			const FVector NewLoc = (OneMinusT * OneMinusT) * HomeStartLocation
			                     + (2.0f * OneMinusT * t) * HomeControlPoint
			                     + (t * t) * HandLoc;

			const FVector PrevLoc = GetActorLocation();
			SetActorLocation(NewLoc);

			// Smash destructibles the return path sweeps through, without stopping the homing.
			SmashDestructiblesBetween(PrevLoc, NewLoc);
		}
	}
}

void AThrowingAxe::InitializeThrow(FVector ThrowDirection, float Force)
{
	bIsFlying = true;
	ThrowVelocity = ThrowDirection * Force;

	UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] InitializeThrow dir=%s force=%.0f vel=%s loc=%s"),
		*ThrowDirection.ToString(), Force, *ThrowVelocity.ToString(), *GetActorLocation().ToString());

	if (RotatingMovement)
	{
		RotatingMovement->RotationRate = FRotator(1500.f, 0.f, 0.f);
		RotatingMovement->Activate();
	}
	if (TrailEffect)
	{
		TrailEffect->Activate();
	}

	if (AxeSpinAudio)
	{
		UGameplayStatics::PlaySoundAtLocation(this, AxeSpinAudio, GetActorLocation());
	}
}

void AThrowingAxe::SmashDestructiblesBetween(const FVector& From, const FVector& To)
{
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	Params.AddIgnoredActor(GetOwner());

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	const FCollisionShape Sphere = FCollisionShape::MakeSphere(CollisionRadius);

	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByObjectType(Hits, From, To, FQuat::Identity, ObjectParams, Sphere, Params);

	const FVector Dir = (To - From).GetSafeNormal();
	for (const FHitResult& Hit : Hits)
	{
		AActor* HitActor = Hit.GetActor();
		if (HitActor && HitActor->Implements<UAxeDestructible>() && !ReturnHitActors.Contains(HitActor))
		{
			ReturnHitActors.Add(HitActor);
			IAxeDestructible::Execute_OnAxeHit(HitActor, this, Hit.ImpactPoint, Hit.ImpactNormal, Dir);
		}
	}
}

void AThrowingAxe::HandleImpact(const FHitResult& Hit)
{
	bIsFlying = false;
	bIsEmbedded = true;
	ImpactNormal = Hit.ImpactNormal;

	UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] IMPACT actor=%s comp=%s normal=%s point=%s"),
		*GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()),
		*Hit.ImpactNormal.ToString(), *Hit.ImpactPoint.ToString());

	if (bDebugDraw)
	{
		DrawDebugSphere(GetWorld(), Hit.ImpactPoint, CollisionRadius, 12, FColor::Magenta, false, 5.0f);
		DrawDebugDirectionalArrow(GetWorld(), Hit.ImpactPoint, Hit.ImpactPoint + Hit.ImpactNormal * 100.f, 20.f, FColor::Cyan, false, 5.0f, 0, 2.0f);
	}

	if (RotatingMovement) RotatingMovement->Deactivate();
	if (TrailEffect) TrailEffect->Deactivate();

	UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] Impact FX: effect=%s sound=%s (None = not assigned on the axe BP)"),
		*GetNameSafe(ImpactEffect), *GetNameSafe(ImpactSound));

	// Spawn the FX a touch OUT from the surface so it isn't buried inside the wall.
	const FVector FXLocation = Hit.ImpactPoint + ImpactNormal * ImpactFXOffset;
	if (ImpactEffect)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), ImpactEffect, FXLocation, ImpactNormal.Rotation());
		if (bDebugDraw)
		{
			DrawDebugSphere(GetWorld(), FXLocation, 25.f, 8, FColor::Orange, false, 3.0f);
		}
	}
	if (ImpactSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, FXLocation);
	}

	const FVector IntoSurface = (-ImpactNormal).GetSafeNormal();

	const bool bFloorOrCeiling = FMath::Abs(ImpactNormal.Z) > FloorNormalThreshold;
	const bool bInclined = FMath::Abs(ImpactNormal.Z) > InclineThreshold;
	const float PitchMag = bFloorOrCeiling
		? FMath::RandRange(FloorPitchMin, FloorPitchMax)
		: bInclined
		? FMath::RandRange(InclinedPitchMin, InclinedPitchMax)
		: FMath::RandRange(RegularPitchMin, RegularPitchMax);
	
	FVector LodgeDir;
	if (bFloorOrCeiling)
	{
		FVector SurfaceTravel = FVector::ZeroVector;
		if (const AActor* OwnerActor = GetOwner())
		{
			SurfaceTravel = FVector::VectorPlaneProject(OwnerActor->GetActorLocation() - Hit.ImpactPoint, ImpactNormal).GetSafeNormal();
		}
		if (SurfaceTravel.IsNearlyZero())
		{
			SurfaceTravel = FVector::VectorPlaneProject(-ThrowVelocity.GetSafeNormal(), ImpactNormal).GetSafeNormal();
		}
		if (SurfaceTravel.IsNearlyZero())
		{
			SurfaceTravel = FVector::VectorPlaneProject(FVector::ForwardVector, ImpactNormal).GetSafeNormal();
		}
		if (SurfaceTravel.IsNearlyZero())
		{
			SurfaceTravel = FVector::RightVector;
		}

		const float PitchRadians = FMath::DegreesToRadians(PitchMag);
		LodgeDir = (IntoSurface * FMath::Cos(PitchRadians) + SurfaceTravel * FMath::Sin(PitchRadians)).GetSafeNormal();
	}
	else
	{
		FVector HorizAxis = FVector::CrossProduct(FVector::UpVector, IntoSurface).GetSafeNormal();
		if (HorizAxis.IsNearlyZero())
		{
			HorizAxis = FVector::RightVector;
		}
		LodgeDir = IntoSurface.RotateAngleAxis(PitchMag, HorizAxis);
	}

	// Build a DETERMINISTIC basis so the roll (blade-up) is identical on every surface — this is what
	// lets a single LodgeRotationOffset work on walls AND floors. Up reference is world-up, except when
	// LodgeDir is near-vertical (floor/ceiling) where we fall back to world-forward so the roll can't flip.
	FVector RightAxis;
	FVector UpAxis;
	if (bFloorOrCeiling)
	{
		// On this axe mesh local -Z reads as the handle direction. For floors/ceilings,
		// roll around the blade axis so the handle points away from the hit surface.
		const FVector DesiredUpAxis = -ImpactNormal;
		RightAxis = FVector::CrossProduct(DesiredUpAxis, LodgeDir).GetSafeNormal();
		if (RightAxis.IsNearlyZero())
		{
			RightAxis = FVector::RightVector;
		}
		UpAxis = FVector::CrossProduct(LodgeDir, RightAxis).GetSafeNormal();
	}
	else
	{
		// Walls keep the old behavior: the axe hangs downward with a stable world-up roll reference.
		FVector UpRef = FVector::UpVector;
		if (FMath::Abs(FVector::DotProduct(LodgeDir, UpRef)) > 0.95f)
		{
			UpRef = FVector::ForwardVector;
		}
		RightAxis = FVector::CrossProduct(UpRef, LodgeDir).GetSafeNormal();
		UpAxis = FVector::CrossProduct(LodgeDir, RightAxis).GetSafeNormal();
	}
	const FRotator LodgeRot = UKismetMathLibrary::MakeRotationFromAxes(LodgeDir, RightAxis, UpAxis);

	FQuat FinalRotation = FQuat(LodgeRot) * FQuat(LodgeRotationOffset);
	if (bFloorOrCeiling)
	{
		FinalRotation *= FQuat(FloorLodgeRotationOffset);
	}
	SetActorRotation(FinalRotation.Rotator());

	// Pull the axe back along its own blade axis (not the world normal) so the haft stays out and the
	// blade stays in — consistent for walls and floors. Offsetting along +normal floated it off floors.
	FVector FinalLocation = Hit.ImpactPoint - LodgeDir * BladeEmbedOffset;
	SetActorLocation(FinalLocation);

	if (BladeAnchor)
	{
		const float Penetration = bFloorOrCeiling ? FloorBladePenetration : BladeEmbedOffset;
		const FVector DesiredBladePoint = Hit.ImpactPoint - ImpactNormal * Penetration;
		SetActorLocation(FinalLocation + (DesiredBladePoint - BladeAnchor->GetComponentLocation()));
	}
}

void AThrowingAxe::StartReturnPath(USceneComponent* TargetHand)
{
	if (!TargetHand) return;

	bIsReturning = true;
	bIsEmbedded = false;
	bIsFlying = false;
	ReturnTarget = TargetHand;
	
	RipStartLocation = GetActorLocation();
	RipElapsed = 0.0f;
	bRipping = (RipDuration > 0.0f && RipDistance > 0.0f && !ImpactNormal.IsNearlyZero());
	CurrentReturnSpeed = ReturnInitialSpeed;

	// Force the homing curve to recompute on the first homing frame (after the rip).
	bHomeInit = false;
	HomeParam = 0.0f;
	ReturnHitActors.Reset();

	UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] StartReturnPath rip=%s dist=%.0f dur=%.2fs initSpeed=%.0f start=%s target=%s"),
		bRipping ? TEXT("yes") : TEXT("no"), RipDistance, RipDuration, ReturnInitialSpeed, *RipStartLocation.ToString(), *GetNameSafe(TargetHand));

	if (RotatingMovement)
	{
		RotatingMovement->RotationRate = FRotator(1500.f, 0.f, 0.f);
		RotatingMovement->Activate();
	}
	if (TrailEffect)
	{
		TrailEffect->Activate();
	}
	if (AxeSpinAudio)
	{
		UGameplayStatics::PlaySoundAtLocation(this, AxeSpinAudio, GetActorLocation());
	}
}

float AThrowingAxe::EstimateReturnDuration(USceneComponent* TargetHand, float StopDistance) const
{
	if (!TargetHand)
	{
		return 0.0f;
	}

	const float RemainingRipTime = bRipping
		? FMath::Max(0.0f, RipDuration - RipElapsed)
		: (RipDuration > 0.0f && RipDistance > 0.0f && !ImpactNormal.IsNearlyZero() ? RipDuration : 0.0f);

	const float Distance = FVector::Dist(GetActorLocation(), TargetHand->GetComponentLocation());
	const float TravelDistance = FMath::Max(0.0f, Distance - StopDistance);
	const float InitialSpeed = FMath::Max(ReturnInitialSpeed, 1.0f);
	const float MaxSpeed = FMath::Max(ReturnMaxSpeed, InitialSpeed);

	float HomingTime = 0.0f;
	if (TravelDistance > KINDA_SMALL_NUMBER)
	{
		if (ReturnAcceleration <= KINDA_SMALL_NUMBER)
		{
			HomingTime = TravelDistance / InitialSpeed;
		}
		else
		{
			const float TimeToMaxSpeed = (MaxSpeed - InitialSpeed) / ReturnAcceleration;
			const float DistanceToMaxSpeed = InitialSpeed * TimeToMaxSpeed + 0.5f * ReturnAcceleration * FMath::Square(TimeToMaxSpeed);

			if (TravelDistance <= DistanceToMaxSpeed)
			{
				HomingTime = (FMath::Sqrt(FMath::Square(InitialSpeed) + 2.0f * ReturnAcceleration * TravelDistance) - InitialSpeed) / ReturnAcceleration;
			}
			else
			{
				HomingTime = TimeToMaxSpeed + (TravelDistance - DistanceToMaxSpeed) / MaxSpeed;
			}
		}
	}

	return RemainingRipTime + HomingTime;
}
