// Copyright Epic Games, Inc. All Rights Reserved.

#include "GOW_AxeThrowCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "GOW_AxeThrow.h"
#include "AxeThrow/ThrowingAxe.h"
#include "Kismet/KismetMathLibrary.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

AGOW_AxeThrowCharacter::AGOW_AxeThrowCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	HandAxeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandAxeMesh"));
	HandAxeMesh->SetupAttachment(GetMesh(), HandSocketName);
	HandAxeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
}

void AGOW_AxeThrowCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (CameraBoom)
	{
		DefaultArmLength = CameraBoom->TargetArmLength;
		DefaultSocketOffset = CameraBoom->SocketOffset;
	}
}

void AGOW_AxeThrowCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (CameraBoom)
	{
		float TargetArmLength = bIsAiming ? AimArmLength : DefaultArmLength;
		FVector TargetSocketOffset = bIsAiming ? AimSocketOffset : DefaultSocketOffset;

		CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetArmLength, DeltaTime, 10.0f);
		CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, TargetSocketOffset, DeltaTime, 10.0f);
	}
	
	if (ActiveThrownAxe)
	{
		float DistSq = FVector::DistSquared(ActiveThrownAxe->GetActorLocation(), HandAxeMesh->GetComponentLocation());
		if (ActiveThrownAxe->IsReturning() && DistSq < FMath::Square(CatchDistance))
		{
			CatchAxe();
		}
	}
	else if (!bAxeInHand && ActiveThrownAxe == nullptr)
	{
		bAxeInHand = true;
		HandAxeMesh->SetVisibility(true);
	}
}




void AGOW_AxeThrowCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AGOW_AxeThrowCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AGOW_AxeThrowCharacter::Look);

		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AGOW_AxeThrowCharacter::Look);

		if (AimAction)
		{
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this, &AGOW_AxeThrowCharacter::StartAim);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this, &AGOW_AxeThrowCharacter::StopAim);
		}

		if (ThrowAction)
		{
			EnhancedInputComponent->BindAction(ThrowAction, ETriggerEvent::Started, this, &AGOW_AxeThrowCharacter::ThrowInput);
		}

		if (RecallAction)
		{
			EnhancedInputComponent->BindAction(RecallAction, ETriggerEvent::Started, this, &AGOW_AxeThrowCharacter::RecallInput);
		}
	}
	else
	{
		UE_LOG(LogGOW_AxeThrow, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AGOW_AxeThrowCharacter::Move(const FInputActionValue& Value)
{
	FVector2D MovementVector = Value.Get<FVector2D>();
	DoMove(MovementVector.X, MovementVector.Y);
}

void AGOW_AxeThrowCharacter::Look(const FInputActionValue& Value)
{
	FVector2D LookAxisVector = Value.Get<FVector2D>();
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AGOW_AxeThrowCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AGOW_AxeThrowCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AGOW_AxeThrowCharacter::DoJumpStart()
{
	Jump();
}

void AGOW_AxeThrowCharacter::DoJumpEnd()
{
	StopJumping();
}

void AGOW_AxeThrowCharacter::StartAim()
{
	bIsAiming = true;
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;

	if (AimMontage)
	{
		if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
		{
			const float Dur = Anim->Montage_Play(AimMontage);
			if (Dur > 0.f && AimMontage->CompositeSections.Num() > 0)
			{
				const FName Section = AimMontage->GetSectionName(0);
				Anim->Montage_SetNextSection(Section, Section, AimMontage);
			}

			UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] StartAim: AimMontage play -> %.2fs (looped to hold; 0 = bad slot/montage)"), Dur);
		}
	}
}

void AGOW_AxeThrowCharacter::StopAim()
{
	bIsAiming = false;
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;

	if (AimMontage)
	{
		if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
		{
			if (Anim->Montage_IsPlaying(AimMontage))
			{
				Anim->Montage_Stop(AimMontageBlendOut, AimMontage);
			}
		}
	}
}

float AGOW_AxeThrowCharacter::GetAimSpreadAlpha() const
{
	const float Speed = GetVelocity().Size2D();
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	const float MaxSpeed = (Move && Move->MaxWalkSpeed > KINDA_SMALL_NUMBER) ? Move->MaxWalkSpeed : 500.f;
	return FMath::Clamp(Speed / MaxSpeed, 0.f, 1.f);
}

void AGOW_AxeThrowCharacter::ThrowInput()
{
	if (bIsAiming && bAxeInHand)
	{
		if (ThrowMontage)
		{
			const float Dur = PlayAnimMontage(ThrowMontage);
			UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] ThrowInput: PlayAnimMontage(ThrowMontage) -> %.2fs (0 = failed: bad slot/montage)"), Dur);
		}
		else
		{
			UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] ThrowInput: no ThrowMontage, releasing immediately"));
			ReleaseAxe();
		}
	}
}

void AGOW_AxeThrowCharacter::ReleaseAxe()
{
	if (!bAxeInHand) return;

	bAxeInHand = false;
	HandAxeMesh->SetVisibility(false);
	
	// Get camera aim direction
	FVector StartLocation = HandAxeMesh->GetComponentLocation();
	FVector AimDirection = FollowCamera->GetForwardVector();

	if (ThrownAxeClass)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.Instigator = GetInstigator();

		FRotator SpawnRotation = HandAxeMesh->GetComponentRotation();
		
		ActiveThrownAxe = GetWorld()->SpawnActor<AThrowingAxe>(ThrownAxeClass, StartLocation, SpawnRotation, SpawnParams);

		if (ActiveThrownAxe)
		{
			ActiveThrownAxe->InitializeThrow(AimDirection, ThrowForce);
		}
		else
		{
			UE_LOG(LogGOW_AxeThrow, Error, TEXT("[Axe] ReleaseAxe: SpawnActor FAILED (ThrownAxeClass=%s)"), *GetNameSafe(ThrownAxeClass));
		}
	}
}

void AGOW_AxeThrowCharacter::RecallInput()
{
	if (!bAxeInHand && ActiveThrownAxe && !ActiveThrownAxe->IsReturning())
	{
		ActiveThrownAxe->StartReturnPath(HandAxeMesh);
		ScheduleTimedCatchSound(ActiveThrownAxe->EstimateReturnDuration(HandAxeMesh, CatchDistance));

		if (RecallMontage)
		{
			const float Dur = PlayAnimMontage(RecallMontage);
			UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] RecallInput: PlayAnimMontage(RecallMontage) -> %.2fs"), Dur);
		}
	}
}

void AGOW_AxeThrowCharacter::ScheduleTimedCatchSound(float PredictedReturnDuration)
{
	GetWorldTimerManager().ClearTimer(CatchSoundTimer);
	bTimedCatchSoundStarted = false;
	TimedCatchSoundStartTime = 0.0f;

	if (!CatchSound || CatchSoundPeakTime <= 0.0f)
	{
		return;
	}

	const float DelayBeforeSound = FMath::Max(0.0f, PredictedReturnDuration - CatchSoundPeakTime);
	TimedCatchSoundStartTime = FMath::Max(0.0f, CatchSoundPeakTime - PredictedReturnDuration);
	const float CatchSoundDuration = CatchSound->GetDuration();
	if (CatchSoundDuration > 0.0f)
	{
		TimedCatchSoundStartTime = FMath::Min(TimedCatchSoundStartTime, FMath::Max(0.0f, CatchSoundDuration - 0.05f));
	}

	if (DelayBeforeSound <= KINDA_SMALL_NUMBER)
	{
		PlayTimedCatchSound();
	}
	else
	{
		GetWorldTimerManager().SetTimer(CatchSoundTimer, this, &AGOW_AxeThrowCharacter::PlayTimedCatchSound, DelayBeforeSound, false);
	}
}

void AGOW_AxeThrowCharacter::PlayTimedCatchSound()
{
	if (!CatchSound || !HandAxeMesh)
	{
		return;
	}

	UAudioComponent* CatchAudio = UGameplayStatics::SpawnSoundAttached(
		CatchSound,
		HandAxeMesh,
		NAME_None,
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		EAttachLocation::SnapToTarget,
		false,
		1.0f,
		1.0f,
		TimedCatchSoundStartTime);

	if (CatchAudio)
	{
		bTimedCatchSoundStarted = true;
		CatchAudio->FadeIn(CatchSoundFadeInTime, 1.0f, TimedCatchSoundStartTime);
	}
}

void AGOW_AxeThrowCharacter::CatchAxe()
{
	GetWorldTimerManager().ClearTimer(CatchSoundTimer);

	if (ActiveThrownAxe)
	{
		ActiveThrownAxe->Destroy();
		ActiveThrownAxe = nullptr;
	}

	bAxeInHand = true;
	HandAxeMesh->SetVisibility(true);

	// Catch FX at the hand (Cascade + sound, assets set on the character BP).
	if (CatchEffect)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), CatchEffect, HandAxeMesh->GetComponentLocation(), HandAxeMesh->GetComponentRotation());
	}
	if (CatchSound)
	{
		if (!bTimedCatchSoundStarted)
		{
			UGameplayStatics::PlaySoundAtLocation(this, CatchSound, HandAxeMesh->GetComponentLocation());
		}
		bTimedCatchSoundStarted = false;
	}

	if (CameraShakeClass)
	{
		APlayerController* PC = Cast<APlayerController>(GetController());
		if (PC && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraShake(CameraShakeClass, 3.0f);
			UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] StartCameraShake called (class=%s). If nothing moves, the shake BP must derive from LegacyCameraShake with oscillation set."), *GetNameSafe(CameraShakeClass));
		}
	}

	if (CatchMontage)
	{
		const float Dur = PlayAnimMontage(CatchMontage);
		UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] CatchAxe: PlayAnimMontage(CatchMontage) -> %.2fs (cap %.2fs)"), Dur, MaxCatchMontageTime);
		
		if (Dur > MaxCatchMontageTime)
		{
			GetWorldTimerManager().SetTimer(CatchMontageTimer, this, &AGOW_AxeThrowCharacter::StopCatchMontage, MaxCatchMontageTime, false);
		}
	}
	else
	{
		UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] CatchAxe: no CatchMontage assigned (character should return to locomotion)"));
	}
}

void AGOW_AxeThrowCharacter::StopCatchMontage()
{
	if (!CatchMontage) return;

	if (UAnimInstance* AnimInst = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		if (AnimInst->Montage_IsPlaying(CatchMontage))
		{
			AnimInst->Montage_Stop(CatchMontageBlendOut, CatchMontage);
			UE_LOG(LogGOW_AxeThrow, Warning, TEXT("[Axe] CatchMontage overran %.2fs cap -> force blend-out (fix the asset: it's the wrong/too-long clip)"), MaxCatchMontageTime);
		}
	}
}

