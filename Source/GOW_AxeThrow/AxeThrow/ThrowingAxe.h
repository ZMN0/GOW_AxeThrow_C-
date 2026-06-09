#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ThrowingAxe.generated.h"

class UStaticMeshComponent;
class URotatingMovementComponent;
class UParticleSystemComponent;
class UParticleSystem;
class USoundBase;

UCLASS()
class GOW_AXETHROW_API AThrowingAxe : public AActor
{
	GENERATED_BODY()
	
public:	
	AThrowingAxe();

protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;

protected:
	// --- COMPONENTS ---
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	USceneComponent* SceneRoot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Components")
	UStaticMeshComponent* AxeMesh;

	/** Place this on the blade/tip in the axe Blueprint for floor/ceiling lodge anchoring. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	USceneComponent* BladeAnchor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	URotatingMovementComponent* RotatingMovement;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UParticleSystemComponent* TrailEffect;

	// --- STATE ---
	UPROPERTY(BlueprintReadOnly, Category = "Axe")
	FVector ImpactNormal;
	
	UPROPERTY(BlueprintReadOnly, Category = "Axe")
	bool bIsEmbedded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Axe")
	bool bIsReturning = false;

	UPROPERTY(BlueprintReadOnly, Category = "Axe")
	bool bIsFlying = false;

	FVector ThrowVelocity;

	FVector RipStartLocation;
	float RipElapsed = 0.0f;
	bool bRipping = false;
	float CurrentReturnSpeed = 0.0f;

	FVector HomeStartLocation;
	FVector HomeControlPoint;
	float HomeParam = 0.0f;
	bool bHomeInit = false;

	// Destructibles already smashed on the current return trip (prevents double-hits across frames).
	TSet<TWeakObjectPtr<AActor>> ReturnHitActors;

	// --- RETURN TUNING ---
	/** How far the axe yanks straight off the surface before homing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Return")
	float RipDistance = 60.0f;

	/** Duration of the outward rip (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Return")
	float RipDuration = 0.1f;

	/** Homing speed at the moment the rip ends (units/sec) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Return")
	float ReturnInitialSpeed = 400.0f;

	/** Acceleration while homing (units/sec^2) — gives the ease-in pull toward the hand */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Return")
	float ReturnAcceleration = 5000.0f;

	/** Cap on homing speed (units/sec) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Return")
	float ReturnMaxSpeed = 4000.0f;

	/** Returns shorter than this come straight in (shortest path); longer ones bow toward the hand */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Return")
	float StraightReturnDistance = 300.0f;

	/** Curve bow height added per unit of distance beyond StraightReturnDistance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Return")
	float ReturnCurveScale = 0.25f;

	/** Cap on the return curve's bow height */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Return")
	float ReturnCurveMaxHeight = 300.0f;

	/** Gravity multiplier during flight (0 = no gravity, 1 = full gravity) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe", meta = (ClampMin = 0, ClampMax = 2))
	float GravityScale = 0.3f;

	/** Radius of the sphere sweep used for hit detection during flight */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe", meta = (ClampMin = 1))
	float CollisionRadius = 20.0f;

	/** How far the axe is offset back OUT along the surface normal on impact, so the body stays
	 *  outside the wall (the blade points inward). Larger = sits further out; 0 = flush; negative = buried. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe")
	float BladeEmbedOffset = 20.0f;

	// --- LODGE (surface-aware embed angle) ---
	/** |ImpactNormal.Z| above this = inclined / ground surface (steeper bite); below = flat wall */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge")
	float InclineThreshold = 0.35f;

	/** |ImpactNormal.Z| above this uses incoming travel direction for floor/ceiling lodge orientation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float FloorNormalThreshold = 0.85f;

	/** For floor/ceiling hits, place the lowest axe geometry this far into the surface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge", meta = (ClampMin = 0.0))
	float FloorBladePenetration = 5.0f;

	/** Handle lift angle on floor/ceiling hits, degrees (lower = more parallel to the ground). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge")
	float FloorPitchMin = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge")
	float FloorPitchMax = 18.0f;

	/** Downward bite pitch range on flat walls, degrees (random within range) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge")
	float RegularPitchMin = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge")
	float RegularPitchMax = 25.0f;

	/** Downward bite pitch range on inclined / ground surfaces, degrees (random within range) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge")
	float InclinedPitchMin = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge")
	float InclinedPitchMax = 55.0f;

	/** Correction applied after the lodge alignment, for a mesh whose blade does NOT run along local +X.
	 *  If the haft lodges into the surface instead of the blade, try Yaw 180 (or Pitch 180). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge")
	FRotator LodgeRotationOffset = FRotator::ZeroRotator;

	/** Extra correction only for floor/ceiling hits, applied after LodgeRotationOffset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Lodge")
	FRotator FloorLodgeRotationOffset = FRotator::ZeroRotator;

	// --- IMPACT FX (wired on the axe BP) ---
	/** Cascade particle system spawned where the axe bites the surface (sparks/debris) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Impact")
	UParticleSystem* ImpactEffect;

	/** Sound played at the impact point */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Impact")
	USoundBase* ImpactSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Audio")
	USoundBase* AxeSpinAudio;

	/** Push the impact FX this far OUT along the surface normal so the burst sits on the wall, not inside it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Impact")
	float ImpactFXOffset = 10.0f;

	/** Draw debug shapes for the flight sweep + impact, and verbose-log the throw lifecycle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Debug")
	bool bDebugDraw = false;

	// Target to return to
	TWeakObjectPtr<USceneComponent> ReturnTarget;

	// --- FUNCTIONS ---
	void HandleImpact(const FHitResult& Hit);

	// Smashes any IAxeDestructible actors the swept segment overlaps (used by the return path).
	void SmashDestructiblesBetween(const FVector& From, const FVector& To);

public:
	UFUNCTION(BlueprintCallable, Category = "Axe")
	void InitializeThrow(FVector ThrowDirection, float Force);

	UFUNCTION(BlueprintCallable, Category = "Axe")
	void StartReturnPath(USceneComponent* TargetHand);

	UFUNCTION(BlueprintCallable, Category = "Axe|Return")
	float EstimateReturnDuration(USceneComponent* TargetHand, float StopDistance) const;

	bool IsReturning() const { return bIsReturning; }
};
