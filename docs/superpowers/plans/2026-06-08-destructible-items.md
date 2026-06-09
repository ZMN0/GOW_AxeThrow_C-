# Destructible Items Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** World items that break in one hit when the thrown or recalled axe strikes them, while the axe smashes through and keeps flying, lodging only in solid geometry.

**Architecture:** An `IAxeDestructible` interface decouples the axe from items — the axe calls `OnAxeHit`, each item performs its own break. `AThrowingAxe`'s flight sweep loops past destructibles (breaking them, continuing to the solid wall behind); the return-homing path does a per-frame overlap sweep that smashes destructibles without stopping. A C++ `ADestructibleProp` base provides a ready-to-subclass breakable.

**Tech Stack:** Unreal Engine 5.7 C++, UInterface/BlueprintNativeEvent, object-type sphere sweeps, Cascade FX + sound via `UGameplayStatics`.

---

## Notes for the implementer

- **No automated test suite exists** in this project (per `CLAUDE.md`). "Verification" per task = a clean compile, plus an in-editor manual check for behaviour tasks. Do not fabricate unit tests — there is no framework.
- **Build command** (substitute `<UE>` with the 5.7 engine root):
  ```powershell
  & "<UE>\Engine\Build\BatchFiles\Build.bat" GOW_AxeThrowEditor Win64 Development -Project="D:\Work\Unreal\GOW_AxeThrow\GOW_AxeThrow.uproject" -WaitMutex
  ```
  Or use **Live Coding** / Build in the editor. UBT auto-discovers new `.h`/`.cpp` files; after adding files, optionally run `GenerateProjectFiles.bat` so the IDE sees them.
- **Git:** this folder is not a git repo yet. Either `git init` first, or skip the commit steps. Commands are included for when git is set up.
- Spec: `docs/superpowers/specs/2026-06-08-destructible-items-design.md`.
- Continuation status (Codex, 2026-06-08): C++ source steps are implemented and `GOW_AxeThrowEditor Win64 Development` builds successfully with UE 5.7. Manual in-editor behavior checks remain open. Commit steps remain open because this folder is not a git repository.
- Chaos update (Codex, 2026-06-08): Added `AChaosDestructibleProp`, a Geometry Collection based implementation of `IAxeDestructible`. Use this for real Chaos fracture instead of the simple `ADestructibleProp` vanish/FX behavior.

---

### Task 1: `IAxeDestructible` interface

**Files:**
- Create: `Source/GOW_AxeThrow/AxeThrow/AxeDestructible.h`

- [x] **Step 1: Create the interface header**

```cpp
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
```

- [x] **Step 2: Build**

Run the build command above.
Expected: compiles cleanly. UHT generates `AxeDestructible.generated.h`. No `.cpp` is needed for a pure `BlueprintNativeEvent` interface.

- [ ] **Step 3: Commit**

```powershell
git add Source/GOW_AxeThrow/AxeThrow/AxeDestructible.h
git commit -m "feat(axe): add IAxeDestructible interface"
```

---

### Task 2: `ADestructibleProp` base actor

**Files:**
- Create: `Source/GOW_AxeThrow/AxeThrow/DestructibleProp.h`
- Create: `Source/GOW_AxeThrow/AxeThrow/DestructibleProp.cpp`

- [x] **Step 1: Create the header**

`Source/GOW_AxeThrow/AxeThrow/DestructibleProp.h`:

```cpp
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
```

- [x] **Step 2: Create the cpp**

`Source/GOW_AxeThrow/AxeThrow/DestructibleProp.cpp`:

```cpp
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
```

- [x] **Step 3: Build**

Run the build command.
Expected: compiles cleanly. `ADestructibleProp` appears as a placeable/parent class in the editor.

- [ ] **Step 4: Commit**

```powershell
git add Source/GOW_AxeThrow/AxeThrow/DestructibleProp.h Source/GOW_AxeThrow/AxeThrow/DestructibleProp.cpp
git commit -m "feat(axe): add ADestructibleProp base actor"
```

---

### Task 3: Throw-flight pass-through detection

**Files:**
- Modify: `Source/GOW_AxeThrow/AxeThrow/ThrowingAxe.cpp` (add include; replace the `if (bIsFlying)` block in `Tick`)

- [x] **Step 1: Add the interface include**

In `ThrowingAxe.cpp`, add to the include block near the top:

```cpp
#include "AxeThrow/AxeDestructible.h"
```

- [x] **Step 2: Replace the flight branch in `Tick`**

Replace the entire `if (bIsFlying) { ... }` block with:

```cpp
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
```

Note: the per-frame `DrawDebugSphere(End, ... Green)` from the old code is dropped in favour of the per-hit red sphere; the yellow path line is kept.

- [x] **Step 3: Build**

Run the build command.
Expected: compiles cleanly.

- [ ] **Step 4: Manual verify in editor**

1. Create a Blueprint subclass of **ADestructibleProp** (`BP_Crate`), give its **Mesh** any static mesh, set a **BreakEffect** (any Cascade) so the break is visible. Place 2–3 in a line in front of a wall in `Lvl_ThirdPerson`.
2. Play, aim, throw through the line at the wall.
3. Expected: each crate breaks (Destroy + FX) as the axe passes, and the axe **lodges in the wall behind**. Non-destructible walls still lodge normally.

- [ ] **Step 5: Commit**

```powershell
git add Source/GOW_AxeThrow/AxeThrow/ThrowingAxe.cpp
git commit -m "feat(axe): smash destructibles on throw and pass through"
```

---

### Task 4: Return-flight overlap detection

**Files:**
- Modify: `Source/GOW_AxeThrow/AxeThrow/ThrowingAxe.h` (add member + helper declaration)
- Modify: `Source/GOW_AxeThrow/AxeThrow/ThrowingAxe.cpp` (clear set in `StartReturnPath`; call helper in homing branch; define helper)

- [x] **Step 1: Declare the return-hit set and helper in the header**

In `ThrowingAxe.h`, inside the return-state section (near `bHomeInit`), add:

```cpp
	// Destructibles already smashed on the current return trip (prevents double-hits across frames).
	TSet<TWeakObjectPtr<AActor>> ReturnHitActors;
```

In the `// --- FUNCTIONS ---` area (near `void HandleImpact(const FHitResult& Hit);`), add:

```cpp
	// Smashes any IAxeDestructible actors the swept segment overlaps (used by the return path).
	void SmashDestructiblesBetween(const FVector& From, const FVector& To);
```

- [x] **Step 2: Clear the set when a return starts**

In `ThrowingAxe.cpp`, in `StartReturnPath`, just after `bHomeInit = false; HomeParam = 0.0f;`, add:

```cpp
	ReturnHitActors.Reset();
```

- [x] **Step 3: Call the helper from the homing branch**

In the homing branch of `Tick`, replace:

```cpp
		const FVector NewLoc = (OneMinusT * OneMinusT) * HomeStartLocation
		                     + (2.0f * OneMinusT * t) * HomeControlPoint
		                     + (t * t) * HandLoc;
		SetActorLocation(NewLoc);
```

with:

```cpp
		const FVector NewLoc = (OneMinusT * OneMinusT) * HomeStartLocation
		                     + (2.0f * OneMinusT * t) * HomeControlPoint
		                     + (t * t) * HandLoc;

		const FVector PrevLoc = GetActorLocation();
		SetActorLocation(NewLoc);

		// Smash destructibles the return path sweeps through, without stopping the homing.
		SmashDestructiblesBetween(PrevLoc, NewLoc);
```

- [x] **Step 4: Define the helper**

Add this function definition to `ThrowingAxe.cpp` (e.g. after `StartReturnPath`):

```cpp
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
```

- [x] **Step 5: Build**

Run the build command.
Expected: compiles cleanly.

- [ ] **Step 6: Manual verify in editor**

1. Lodge the axe in a far wall. Place a `BP_Crate` (from Task 3) between you and the lodged axe.
2. Press recall.
3. Expected: as the axe homes back, it **breaks the crate it passes through** and continues into your hand — the recall is not interrupted. Each crate breaks once.

- [ ] **Step 7: Commit**

```powershell
git add Source/GOW_AxeThrow/AxeThrow/ThrowingAxe.h Source/GOW_AxeThrow/AxeThrow/ThrowingAxe.cpp
git commit -m "feat(axe): smash destructibles on the recall return path"
```

---

## Chaos Destruction Follow-up

Use `AChaosDestructibleProp` when a destructible should fracture through Unreal Chaos instead of disappearing.

**Files added/modified:**
- Create: `Source/GOW_AxeThrow/AxeThrow/ChaosDestructibleProp.h`
- Create: `Source/GOW_AxeThrow/AxeThrow/ChaosDestructibleProp.cpp`
- Modify: `Source/GOW_AxeThrow/GOW_AxeThrow.Build.cs`

**Runtime behavior:**
- The axe still detects destructibles through `IAxeDestructible`.
- `AChaosDestructibleProp` owns a `UGeometryCollectionComponent`.
- On axe hit, it applies a radial `Chaos_ExternalClusterStrain` field at the impact point.
- It optionally applies `Chaos_LinearImpulse` in the axe travel direction.
- It does not call `Destroy()`, so fractured chunks remain in the world.

**Editor setup:**
1. Enable Fracture/Chaos editor tools if Fracture Mode is not visible.
2. Convert the crate/static mesh to a Geometry Collection using Fracture Mode.
3. Fracture the collection and set damage thresholds low enough for runtime breaking.
4. Create a Blueprint class based on `AChaosDestructibleProp`.
5. Assign the Geometry Collection asset to the inherited `GeometryCollection` component.
6. Tune `BreakStrain`, `BreakRadius`, and `ImpulseMagnitude` on the Blueprint.
7. Place the Blueprint in the level and hit it with the thrown or recalled axe.

**Verification:**
- `GOW_AxeThrowEditor Win64 Development` build with UE 5.7 succeeded after adding the Chaos class.

---

## Self-review

- **Spec coverage:** Interface (Task 1) ✓; throw pass-through loop (Task 3) ✓; return overlap + `ReturnHitActors` guard cleared in `StartReturnPath` (Task 4) ✓; data passed = axe/point/normal/direction (Tasks 1,3,4) ✓; `ADestructibleProp` base with `BreakEffect`/`BreakSound`/`OnBroken` (Task 2) ✓; edge cases (8-iteration cap Task 3, ignore-list Task 3, return double-hit guard Task 4) ✓. Out-of-scope items intentionally absent.
- **Type consistency:** `OnAxeHit(AThrowingAxe*, FVector, FVector, FVector)` identical in interface, prop override (`OnAxeHit_Implementation`), and both `Execute_OnAxeHit` call sites. `SmashDestructiblesBetween(const FVector&, const FVector&)` declared and defined identically. `ReturnHitActors` is `TSet<TWeakObjectPtr<AActor>>` everywhere.
- **Placeholders:** none — every code step is complete.
