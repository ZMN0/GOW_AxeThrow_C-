# Destructible Items (Axe-Smashable) — Design

**Date:** 2026-06-08
**Status:** Approved (pending spec review)

## Goal

Items in the world that break when the thrown — or recalled — axe strikes them. The axe smashes through breakables and keeps flying, lodging only in solid geometry.

## Decisions (from brainstorming)

- **Interface-driven.** C++ axe calls an interface method on the item; the item decides its reaction. C++ holds no content references (project convention). Mirrors the existing `Variant_Combat/Interfaces/CombatDamageable` pattern.
- **One hit = break.** The interface call *is* the break trigger. No health/damage concept.
- **Pass-through.** Hitting a destructible breaks it and the axe continues the same throw; it can smash several in a line, then lodges in the wall behind. Solid (non-destructible) hits lodge as today.
- **Both directions.** The outgoing throw (sphere-sweep) and the returning homing path both break destructibles.
- **Ship a C++ base actor** (`ADestructibleProp`) so breakables can be dropped in immediately; pure-Blueprint items also work via the interface alone.
- **No break-side guarantees** for now (no loot/score/hit-stop). The item's Blueprint hook can add those later.

## Components

### 1. `IAxeDestructible` interface — new `AxeThrow/AxeDestructible.h`

```cpp
UINTERFACE(MinimalAPI, Blueprintable)
class UAxeDestructible : public UInterface { GENERATED_BODY() };

class IAxeDestructible
{
    GENERATED_BODY()
public:
    /** Called when a thrown or returning axe strikes this actor. Implement the break in the item. */
    UFUNCTION(BlueprintNativeEvent, Category = "Axe")
    void OnAxeHit(AThrowingAxe* Axe, FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection);
};
```

`AxeDirection` = the axe's normalized travel direction at the moment of the hit (for aiming debris/knockback).

### 2. Throw-flight pass-through — `AThrowingAxe::Tick` (flight branch)

Wrap the existing single sweep in a bounded loop:

```
Start = GetActorLocation(); End = Start + ThrowVelocity * DeltaTime
Params ignore: self, owner
loop (max 8 iterations):
    bHit = SweepSingleByObjectType(Hit, Start, End, Sphere, WorldStatic|WorldDynamic, Params)
    if !bHit: SetActorLocation(End); break
    actor = Hit.GetActor()
    if actor implements UAxeDestructible:
        IAxeDestructible::Execute_OnAxeHit(actor, this, Hit.ImpactPoint, Hit.ImpactNormal, ThrowVelocity.GetSafeNormal())
        Params.AddIgnoredActor(actor)      // in case Destroy() is deferred
        Start = Hit.ImpactPoint            // continue the remaining segment this frame
        continue
    else:
        SetActorLocation(Hit.ImpactPoint); HandleImpact(Hit); break
```

The 8-iteration cap prevents any pathological infinite loop. Destructibles need no special collision channel — they are already caught by the existing `WorldStatic`/`WorldDynamic` object query; the interface check is what routes them to "break + continue" instead of "lodge."

### 3. Return-flight overlap — `AThrowingAxe::Tick` (homing branch)

After computing the new homing location each frame:

```
PrevLoc = GetActorLocation(); SetActorLocation(NewLoc)
SweepMultiByObjectType(Hits, PrevLoc, NewLoc, Sphere(CollisionRadius), WorldDynamic, Params ignore self/owner)
for each Hit:
    actor = Hit.GetActor()
    if actor implements UAxeDestructible AND not in ReturnHitActors:
        ReturnHitActors.Add(actor)
        IAxeDestructible::Execute_OnAxeHit(actor, this, Hit.ImpactPoint, Hit.ImpactNormal, (NewLoc-PrevLoc).GetSafeNormal())
```

The homing path is **never interrupted** — destructibles are smashed in passing. `ReturnHitActors` (a `TSet<TWeakObjectPtr<AActor>>`, cleared in `StartReturnPath`) guards against double-hitting the same item across frames.

### 4. `ADestructibleProp` base actor — new `AxeThrow/DestructibleProp.h/.cpp`

```cpp
UCLASS()
class ADestructibleProp : public AActor, public IAxeDestructible
{
    GENERATED_BODY()
public:
    ADestructibleProp();                 // Mesh collision = BlockAll / WorldDynamic so the sweep hits it

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Destructible")
    UStaticMeshComponent* Mesh;

    /** Cascade burst spawned on break (set on the BP) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible")
    UParticleSystem* BreakEffect;

    /** Sound played on break (set on the BP) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Destructible")
    USoundBase* BreakSound;

    virtual void OnAxeHit_Implementation(AThrowingAxe* Axe, FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection) override;

    /** Per-item custom reaction (loot, score, spawn debris) — runs before Destroy() */
    UFUNCTION(BlueprintImplementableEvent, Category = "Destructible")
    void OnBroken(FVector ImpactPoint, FVector ImpactNormal, FVector AxeDirection);
};
```

`OnAxeHit_Implementation`: spawn `BreakEffect` (`SpawnEmitterAtLocation`) + `BreakSound` (`PlaySoundAtLocation`) at `ImpactPoint`, call `OnBroken(...)`, then `Destroy()`. Mesh has no content reference in C++ — the mesh asset, FX, and sound are assigned on the Blueprint.

## Files

| File | Change |
|------|--------|
| `AxeThrow/AxeDestructible.h` | **new** — `UAxeDestructible` / `IAxeDestructible` |
| `AxeThrow/DestructibleProp.h/.cpp` | **new** — `ADestructibleProp` base |
| `AxeThrow/ThrowingAxe.h` | add `ReturnHitActors` set + include interface |
| `AxeThrow/ThrowingAxe.cpp` | flight pass-through loop, return overlap check, clear set in `StartReturnPath` |

## Edge cases

- **Pass-through miss** (destructible with nothing solid behind): axe flies on — unchanged behavior (no max range today).
- **Several breakables in a line:** handled by the throw loop; cap = 8 per frame.
- **Item Destroy() deferred:** ignore-list on the sweep prevents re-hitting it the same frame.
- **Return double-hit:** `ReturnHitActors` set guards it.
- **Recall while axe is mid-pass-through:** unaffected — recall reads the axe's current position as the rip start, as today.

## Out of scope (for now)

Loot/score, hit-stop, camera shake on break, Chaos/Geometry-Collection physics fracture, health/multi-hit, return-trip lodging. All reachable later via the `OnBroken` Blueprint hook or follow-up work.
