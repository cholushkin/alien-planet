// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#include "SuperFlightCharacter.h"
#include "FlightBeamComponent.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SuperFlight.h"

ASuperFlightCharacter::ASuperFlightCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	FlightBeam = CreateDefaultSubobject<UFlightBeamComponent>(TEXT("FlightBeam"));
	FlightBeam->SetupAttachment(RootComponent);

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)

	PrimaryActorTick.bCanEverTick = true;

	SuperheroFlight.MaxSpeed = 1500.f;
	SuperheroFlight.BrakingDeceleration = 3000.f;
	SuperheroFlight.ForwardLean = 70.f;
	SuperheroFlight.SideLean = 30.f;
	SuperheroFlight.TurnRate = 720.f;

	FlightAnimation = TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop.MM_Fall_Loop")));
}

void ASuperFlightCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ASuperFlightCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ASuperFlightCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASuperFlightCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ASuperFlightCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASuperFlightCharacter::Look);

		CreateFlightInput();
		EnhancedInputComponent->BindAction(FlyVerticalAction, ETriggerEvent::Triggered, this, &ASuperFlightCharacter::FlyVertical);
		EnhancedInputComponent->BindAction(SelectBuiltInAction, ETriggerEvent::Started, this, &ASuperFlightCharacter::SetFlightController, EFlightController::BuiltIn);
		EnhancedInputComponent->BindAction(SelectSuperheroAction, ETriggerEvent::Started, this, &ASuperFlightCharacter::SetFlightController, EFlightController::Superhero);
	}
	else
	{
		UE_LOG(LogSuperFlight, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ASuperFlightCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void ASuperFlightCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void ASuperFlightCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);
		const bool bFollowCameraPitch = IsInFlight() && ActiveFlightController == EFlightController::Superhero;

		// get forward vector
		const FVector ForwardDirection = bFollowCameraPitch ? Rotation.Vector() : FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ASuperFlightCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ASuperFlightCharacter::DoJumpStart()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (LastJumpPressTime >= 0.0 && Now - LastJumpPressTime <= DoubleTapTime)
	{
		LastJumpPressTime = -1.0;
		if (IsInFlight())
		{
			StopFlight();
		}
		else
		{
			StartFlight();
		}
		return;
	}

	LastJumpPressTime = Now;

	// signal the character to jump
	Jump();
}

void ASuperFlightCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}

void ASuperFlightCharacter::DoFlyVertical(float Up)
{
	if (IsInFlight() && ActiveFlightController == EFlightController::BuiltIn)
	{
		AddMovementInput(FVector::UpVector, Up);
	}
}

void ASuperFlightCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsInFlight())
	{
		UpdateFlightRotation(DeltaSeconds);
	}

	UpdateFlightLean(DeltaSeconds);
}

void ASuperFlightCharacter::NotifyControllerChanged()
{
	CreateFlightInput();

	if (const APlayerController* OldController = Cast<APlayerController>(PreviousController))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(OldController->GetLocalPlayer()))
		{
			Subsystem->RemoveMappingContext(FlightMappingContext);
		}
	}

	Super::NotifyControllerChanged();

	if (const APlayerController* NewController = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(NewController->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(FlightMappingContext, 1);
		}
	}
}

void ASuperFlightCharacter::MoveBlockedBy(const FHitResult& Impact)
{
	Super::MoveBlockedBy(Impact);

	if (IsInFlight() && GetCharacterMovement()->Velocity.Z < 0.f && GetCharacterMovement()->IsWalkable(Impact))
	{
		StopFlight();
	}
}

void ASuperFlightCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);

	const bool bWasInFlight = PrevMovementMode == MOVE_Flying;
	if (IsInFlight() && !bWasInFlight)
	{
		BeginFlight();
	}
	else if (!IsInFlight() && bWasInFlight)
	{
		EndFlight();
	}
}

bool ASuperFlightCharacter::IsInFlight() const
{
	return GetCharacterMovement()->MovementMode == MOVE_Flying;
}

void ASuperFlightCharacter::SetFlightController(EFlightController NewController)
{
	ActiveFlightController = NewController;

	if (IsInFlight())
	{
		ApplyFlightSettings();
	}

	ShowFlightMessage();
}

void ASuperFlightCharacter::StartFlight()
{
	if (!IsInFlight())
	{
		StopJumping();
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	}
}

void ASuperFlightCharacter::StopFlight()
{
	if (IsInFlight())
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
}

void ASuperFlightCharacter::CreateFlightInput()
{
	if (FlightMappingContext)
	{
		return;
	}

	auto CreateAction = [this](EInputActionValueType ValueType)
	{
		UInputAction* Action = NewObject<UInputAction>(this);
		Action->ValueType = ValueType;
		Action->bConsumeInput = false;
		return Action;
	};

	FlyVerticalAction = CreateAction(EInputActionValueType::Axis1D);
	SelectBuiltInAction = CreateAction(EInputActionValueType::Boolean);
	SelectSuperheroAction = CreateAction(EInputActionValueType::Boolean);

	FlightMappingContext = NewObject<UInputMappingContext>(this);
	FlightMappingContext->MapKey(SelectBuiltInAction, EKeys::One);
	FlightMappingContext->MapKey(SelectBuiltInAction, EKeys::Gamepad_DPad_Left);
	FlightMappingContext->MapKey(SelectSuperheroAction, EKeys::Two);
	FlightMappingContext->MapKey(SelectSuperheroAction, EKeys::Gamepad_DPad_Right);
	FlightMappingContext->MapKey(FlyVerticalAction, EKeys::Gamepad_RightTriggerAxis);
	FlightMappingContext->MapKey(FlyVerticalAction, EKeys::SpaceBar);

	for (const FKey& DownKey : { EKeys::Gamepad_LeftTriggerAxis, EKeys::C })
	{
		FlightMappingContext->MapKey(FlyVerticalAction, DownKey).Modifiers.Add(NewObject<UInputModifierNegate>(FlightMappingContext));
	}
}

void ASuperFlightCharacter::FlyVertical(const FInputActionValue& Value)
{
	DoFlyVertical(Value.Get<float>());
}

const FFlightSettings& ASuperFlightCharacter::GetFlightSettings() const
{
	return ActiveFlightController == EFlightController::Superhero ? SuperheroFlight : BuiltInFlight;
}

void ASuperFlightCharacter::ApplyFlightSettings()
{
	const FFlightSettings& Settings = GetFlightSettings();
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxFlySpeed = Settings.MaxSpeed;
	Movement->MaxAcceleration = Settings.Acceleration;
	Movement->BrakingDecelerationFlying = Settings.BrakingDeceleration;
}

void ASuperFlightCharacter::BeginFlight()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	GroundMaxAcceleration = Movement->MaxAcceleration;
	bGroundOrientRotationToMovement = Movement->bOrientRotationToMovement;
	Movement->bOrientRotationToMovement = false;
	ApplyFlightSettings();
	FlightBeam->Show();

	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		if (UAnimSequenceBase* Animation = FlightAnimation.LoadSynchronous())
		{
			FlightMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Animation, FlightAnimationSlot);
			if (FlightMontage)
			{
				const FName Section = FlightMontage->GetSectionName(0);
				AnimInstance->Montage_SetNextSection(Section, Section, FlightMontage);
			}
		}
	}

	ShowFlightMessage();
}

void ASuperFlightCharacter::EndFlight()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxAcceleration = GroundMaxAcceleration;
	Movement->bOrientRotationToMovement = bGroundOrientRotationToMovement;
	FlightBeam->Hide();

	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance(); AnimInstance && FlightMontage)
	{
		AnimInstance->Montage_Stop(0.25f, FlightMontage);
	}
	FlightMontage = nullptr;
}

void ASuperFlightCharacter::UpdateFlightRotation(float DeltaSeconds)
{
	FRotator Target = GetActorRotation();
	if (ActiveFlightController == EFlightController::Superhero)
	{
		Target.Yaw = GetControlRotation().Yaw;
	}
	else
	{
		const FVector Acceleration = GetCharacterMovement()->GetCurrentAcceleration();
		if (Acceleration.SizeSquared2D() > 1.f)
		{
			Target.Yaw = Acceleration.ToOrientationRotator().Yaw;
		}
	}

	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Target, DeltaSeconds, GetFlightSettings().TurnRate));
}

void ASuperFlightCharacter::UpdateFlightLean(float DeltaSeconds)
{
	FQuat Target = FQuat::Identity;
	if (IsInFlight())
	{
		const FFlightSettings& Settings = GetFlightSettings();
		if (ActiveFlightController == EFlightController::Superhero)
		{
			Target = FRotator(GetControlRotation().Pitch, 0.f, 0.f).Quaternion();
		}

		const FVector LocalVelocity = (GetActorQuat() * Target).UnrotateVector(GetVelocity()) / FMath::Max(Settings.MaxSpeed, 1.f);
		const float Forward = FMath::Clamp(LocalVelocity.X, -1.f, 1.f);
		const float Right = FMath::Clamp(LocalVelocity.Y, -1.f, 1.f);
		const float Pitch = -Forward * (Forward > 0.f ? Settings.ForwardLean : Settings.SideLean);
		Target *= FRotator(Pitch, 0.f, Right * Settings.SideLean).Quaternion();
	}
	else if (FlightLean.IsIdentity())
	{
		return;
	}

	FlightLean = FMath::QInterpTo(FlightLean, Target, DeltaSeconds, LeanInterpSpeed);
	if (!IsInFlight() && FlightLean.Equals(FQuat::Identity, 0.001f))
	{
		FlightLean = FQuat::Identity;
	}

	GetMesh()->SetRelativeLocationAndRotation(FlightLean.RotateVector(GetBaseTranslationOffset()), FlightLean * GetBaseRotationOffset());
}

void ASuperFlightCharacter::ShowFlightMessage() const
{
	if (GEngine && bShowFlightMessages && IsLocallyControlled())
	{
		const TCHAR* Name = ActiveFlightController == EFlightController::Superhero ? TEXT("2: Superhero (fly where the camera points)") : TEXT("1: Built-in (triggers go up and down)");
		GEngine->AddOnScreenDebugMessage(reinterpret_cast<uint64>(this), 3.f, FColor::Cyan, FString::Printf(TEXT("Flight controller %s"), Name));
	}
}
