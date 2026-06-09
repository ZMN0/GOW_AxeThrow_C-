// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "GOW_AxeThrowCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;
class AThrowingAxe;
class UAnimMontage;
class UParticleSystem;
class USoundBase;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class AGOW_AxeThrowCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

	// --- Axe Components ---
	/** The dummy axe mesh attached to the character's hand */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Axe", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* HandAxeMesh;

protected:

	// --- Axe Configuration ---
	/** The blueprint class of the thrown axe to spawn */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Axe")
	TSubclassOf<AThrowingAxe> ThrownAxeClass;

	/** Reference to the active thrown axe in the world */
	UPROPERTY(BlueprintReadOnly, Category = "Axe")
	AThrowingAxe* ActiveThrownAxe;

	/** Distance from the returning axe actor to the hand before catch fires. Lower = sound/FX wait until the axe is visually closer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe|Catch", meta = (ClampMin = 1.0))
	float CatchDistance = 35.0f;

	/** Force applied to the axe on throw */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe")
	float ThrowForce = 2000.f;

	/** Socket name on the character to attach the axe */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axe")
	FName HandSocketName = FName("hand_r_socket");

	// --- State ---
	UPROPERTY(BlueprintReadOnly, Category = "Axe|State")
	bool bIsAiming = false;

	UPROPERTY(BlueprintReadOnly, Category = "Axe|State")
	bool bAxeInHand = true;

	// --- Animation ---
	/** Held while aiming. Author it as a looping/hold montage or it only shows for its own length. */
	UPROPERTY(EditAnywhere, Category = "Animation")
	UAnimMontage* AimMontage;

	/** Blend-out time when aim is released */
	UPROPERTY(EditAnywhere, Category = "Animation")
	float AimMontageBlendOut = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Animation")
	UAnimMontage* ThrowMontage;

	/** Plays the instant recall is pressed (the reach-out / summon gesture) */
	UPROPERTY(EditAnywhere, Category = "Animation")
	UAnimMontage* RecallMontage;

	/** Plays when the returning axe reaches the hand */
	UPROPERTY(EditAnywhere, Category = "Animation")
	UAnimMontage* CatchMontage;

	/** Hard cap (seconds) on the catch montage. Guards against a mis-assigned/over-long clip locking the character — it's force-blended out past this. Set >= your real catch anim length. */
	UPROPERTY(EditAnywhere, Category = "Animation")
	float MaxCatchMontageTime = 1.0f;

	/** Blend-out time used when the catch montage hits the cap above */
	UPROPERTY(EditAnywhere, Category = "Animation")
	float CatchMontageBlendOut = 0.25f;

	/** Timer driving the catch-montage safety cap */
	FTimerHandle CatchMontageTimer;

	// --- Camera ---
	/** Boom length while aiming — tight over-the-shoulder. Tune live in PIE. */
	UPROPERTY(EditAnywhere, Category = "Camera|Aim")
	float AimArmLength = 140.f;

	/** Boom offset while aiming — Y = right shoulder, Z = up. Tune live in PIE. */
	UPROPERTY(EditAnywhere, Category = "Camera|Aim")
	FVector AimSocketOffset = FVector(0.f, 65.f, 55.f);

	float DefaultArmLength;
	FVector DefaultSocketOffset;
	
protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

	// --- Axe Input Actions ---
	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* AimAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* ThrowAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	UInputAction* RecallAction;

	UPROPERTY(EditAnywhere, Category = "Misc")
	TSubclassOf<UCameraShakeBase>CameraShakeClass;
	
	UPROPERTY(EditAnywhere, Category = "Effects")
	UParticleSystem* CatchEffect;
	
	UPROPERTY(EditAnywhere, Category = "Effects")
	USoundBase* CatchSound;

	/** Schedules CatchSound on recall so this timestamp in the audio lands near catch. Set to the sound's impact/crescendo time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effects|Catch", meta = (ClampMin = 0.0))
	float CatchSoundPeakTime = 0.87f;

	/** Fade-in applied when the timed catch sound starts partway through the asset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Effects|Catch", meta = (ClampMin = 0.0))
	float CatchSoundFadeInTime = 0.1f;

	FTimerHandle CatchSoundTimer;
	float TimedCatchSoundStartTime = 0.0f;
	bool bTimedCatchSoundStarted = false;

public:
	
	AGOW_AxeThrowCharacter();	

protected:
	
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;

protected:

	void Move(const FInputActionValue& Value);

	void Look(const FInputActionValue& Value);

	// Axe Input functions
	void StartAim();
	void StopAim();
	void ThrowInput();
	void RecallInput();

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();


public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

	// --- Crosshair accessors (bIsAiming/bAxeInHand are protected; expose read-only for the HUD widget) ---

	/** True while the aim button is held. Drives crosshair visibility. */
	UFUNCTION(BlueprintPure, Category = "Axe|Crosshair")
	bool IsAiming() const { return bIsAiming; }

	/** False once the axe is thrown and before it's caught. Crosshair dims when false. */
	UFUNCTION(BlueprintPure, Category = "Axe|Crosshair")
	bool HasAxeInHand() const { return bAxeInHand; }

	/** 0 = still (tight reticle) .. 1 = at max move speed (full bloom). */
	UFUNCTION(BlueprintPure, Category = "Axe|Crosshair")
	float GetAimSpreadAlpha() const;

	// Called via Animation Notify in the throw animation 
	UFUNCTION(BlueprintCallable, Category = "Axe")
	void ReleaseAxe();

	// Called when the returning axe finishes its spline path
	UFUNCTION(BlueprintCallable, Category = "Axe")
	void CatchAxe();

protected:

	/** Force-blends out the catch montage when it overruns MaxCatchMontageTime */
	void StopCatchMontage();

	void ScheduleTimedCatchSound(float PredictedReturnDuration);
	void PlayTimedCatchSound();
};

