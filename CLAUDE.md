# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

Unreal Engine **5.7** C++ project. Single game module `GOW_AxeThrow` (`Type=Runtime`). Derived from Epic's Third Person template; the game-specific work is a God of War–style **axe throw / recall** mechanic in `Source/GOW_AxeThrow/AxeThrow/` plus the throw logic added to `GOW_AxeThrowCharacter`.

Engine plugins enabled: `StateTree`, `GameplayStateTree`, `ModelingToolsEditorMode` (editor only). Module depends on `EnhancedInput`, `AIModule`, `StateTreeModule`, `GameplayStateTreeModule`, `UMG`, `Slate`, `Niagara`.

## Build / Run

No CLI build scripts are checked in — build via the engine's UnrealBuildTool. Substitute `<UE>` with the 5.7 engine install root (associated via `EngineAssociation: "5.7"` in the `.uproject`).

```powershell
# Build editor target (compile C++)
& "<UE>\Engine\Build\BatchFiles\Build.bat" GOW_AxeThrowEditor Win64 Development -Project="D:\Work\Unreal\GOW_AxeThrow\GOW_AxeThrow.uproject" -WaitMutex

# Regenerate Visual Studio project files after adding/removing source files
& "<UE>\Engine\Build\BatchFiles\GenerateProjectFiles.bat" -project="D:\Work\Unreal\GOW_AxeThrow\GOW_AxeThrow.uproject" -game

# Open in editor
& "<UE>\Engine\Binaries\Win64\UnrealEditor.exe" "D:\Work\Unreal\GOW_AxeThrow\GOW_AxeThrow.uproject"
```

Or open `GOW_AxeThrow.sln` in Visual Studio / Rider (config `Development Editor | Win64`) and build, or hit **Compile** / Live Coding in the editor for iteration. No automated test suite exists.

Default map / mode: `/Game/ThirdPerson/Lvl_ThirdPerson`, `BP_ThirdPersonGameMode` (set in `Config/DefaultEngine.ini`).

## Architecture

### Two code layers — know which is live

1. **Active game**: `GOW_AxeThrow*` classes (Character, GameMode, PlayerController) + the `AxeThrow/` mechanic. This is what `BP_ThirdPersonGameMode` / `Lvl_ThirdPerson` run.
2. **Inert template variants**: `Variant_Combat/`, `Variant_SideScrolling/`, `Variant_Platforming/` are Epic's shipped sample variants (melee combat + StateTree AI, 2.5D side-scroller, platformer). They compile but are **not** wired into the default game. Treat as reference unless a task explicitly targets them — don't assume edits there affect the running game.

`Config/DefaultEngine.ini` carries `ActiveGameNameRedirects` / `ActiveClassRedirects` mapping the old `TP_ThirdPerson*` template names to `GOW_AxeThrow*` — preserve these if renaming classes or assets will break in existing maps.

### Axe throw/recall flow (the core mechanic)

State lives on two actors that talk through a deliberately decoupled handshake. Read all of `GOW_AxeThrowCharacter.cpp` + `AxeThrow/ThrowingAxe.cpp` before changing it — the comments document past bugs that the current shape exists to avoid.

- **Throw**: `ThrowInput()` (only when `bIsAiming && bAxeInHand`) plays `ThrowMontage`. The montage fires `UAnimNotify_ReleaseAxe`, which calls `Character::ReleaseAxe()` — that hides the hand mesh, spawns `AThrowingAxe` (class set via `ThrownAxeClass`, a Blueprint) at the hand socket, and calls `InitializeThrow(camera-forward, ThrowForce)`. No montage → throws immediately.
- **Flight**: `AThrowingAxe::Tick` integrates velocity with partial gravity (`GravityScale`) and **sphere-sweeps** (`SweepSingleByObjectType` against `WorldStatic` + `WorldDynamic`) each frame — the mesh itself has collision disabled. On hit → `HandleImpact` deactivates spin and the Cascade particle trail (`TrailEffect`, a `UParticleSystemComponent`), fires impact FX (`ImpactEffect` Cascade + `ImpactSound` at the contact point), and embeds it (`bIsEmbedded`): the blade drives along `-ImpactNormal` but is tilted **downward by a surface-aware random pitch** (flat walls `RegularPitch*`, inclined/ground `InclinedPitch*`, selected via `|ImpactNormal.Z| > InclineThreshold`) so it reads as naturally lodged, then offset back out along the normal by `BladeEmbedOffset`.
- **Recall**: `RecallInput()` → `StartReturnPath(HandAxeMesh)`. Return is **distance-adaptive homing**: a brief outward "rip" off the surface along `ImpactNormal` (`RipDistance` over `RipDuration`, skipped if recalled mid-flight with no normal), then an ease-in accelerate (`ReturnInitialSpeed` + `ReturnAcceleration`, capped at `ReturnMaxSpeed`) along a quadratic Bézier whose control point is the path midpoint bowed along world-up. The bow height scales with distance (`ReturnCurveScale`, capped by `ReturnCurveMaxHeight`) and is **zero below `StraightReturnDistance`** — so short returns collapse to a straight shortest path and long ones arc gently into the hand. The Bézier parameter is advanced by *speed* (`Step/Chord`), not a fixed-time alpha, and `P2` (the hand) is re-read each frame to track the moving character. An earlier fixed-`ReturnTangentStrength` Bézier overshot on close throws; the even earlier spline-*attachment* approach caused a feedback loop — the rule that survives every rewrite: **drive return with plain world-space vectors; never attach the axe to a moving component to drive it.**
- **Catch**: the axe never ends its own return. `Character::Tick` distance-checks the returning axe against the hand each frame; within ~100 units it calls `CatchAxe()`, which destroys the axe, restores the hand mesh, fires catch FX (`CatchEffect` Cascade + `CatchSound` at the hand) and a `CameraShakeClass`, and plays `CatchMontage`. A safety branch in `Tick` resets `bAxeInHand` if the axe is destroyed externally.

Tunables (`ThrowForce`, `GravityScale`, `CollisionRadius`, `BladeEmbedOffset`, the `Axe|Return` group — `RipDistance`/`RipDuration`/`ReturnInitialSpeed`/`ReturnAcceleration`/`ReturnMaxSpeed`/`StraightReturnDistance`/`ReturnCurveScale`/`ReturnCurveMaxHeight`, aim camera offsets) are `UPROPERTY` and meant to be tweaked on the Blueprint, not in C++. `bDebugDraw` on the axe draws the flight sweep + impact and verbose-logs the throw lifecycle.

### Input & camera

Enhanced Input only. Bindings are in `Character::SetupPlayerInputComponent`; `UInputAction` assets are assigned on the Blueprint, not hardcoded. Aim (`StartAim`/`StopAim`) switches the character to controller-yaw orientation and lerps the spring arm to `AimArmLength` / `AimSocketOffset` in `Tick`. Movement/look are routed through `DoMove`/`DoLook` `BlueprintCallable` wrappers so UI/touch can drive them too.

### Convention

C++ holds no direct content (mesh/anim/asset) references — skeletal mesh, anim BP, input actions, montages, and `ThrownAxeClass` are all wired up on derived Blueprints. Keep new gameplay code asset-reference-free and expose hooks via `UPROPERTY`/`UFUNCTION(BlueprintCallable)`.
