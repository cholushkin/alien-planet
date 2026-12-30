// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "SuperFlightCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UFlightBeamComponent;
class UInputAction;
class UInputMappingContext;
class UAnimMontage;
class UAnimSequenceBase;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

UENUM(BlueprintType)
enum class EFlightController : uint8
{
	BuiltIn,
	Superhero
};

USTRUCT(BlueprintType)
struct FFlightSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="1", Units="cm/s"))
	float MaxSpeed = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0"))
	float Acceleration = 2048.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0"))
	float BrakingDeceleration = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0", Units="deg"))
	float ForwardLean = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0", Units="deg"))
	float SideLean = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flight", meta=(ClampMin="0"))
	float TurnRate = 500.f;
};

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class ASuperFlightCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UFlightBeamComponent> FlightBeam;
	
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flight")
	EFlightController ActiveFlightController = EFlightController::BuiltIn;

	UPROPERTY(EditAnywhere, Category="Flight")
	FFlightSettings BuiltInFlight;

	UPROPERTY(EditAnywhere, Category="Flight")
	FFlightSettings SuperheroFlight;

	UPROPERTY(EditAnywhere, Category="Flight", meta=(ClampMin="0.05", Units="s"))
	float DoubleTapTime = 0.35f;

	UPROPERTY(EditAnywhere, Category="Flight", meta=(ClampMin="0"))
	float LeanInterpSpeed = 6.f;

	UPROPERTY(EditAnywhere, Category="Flight")
	TSoftObjectPtr<UAnimSequenceBase> FlightAnimation;

	UPROPERTY(EditAnywhere, Category="Flight")
	FName FlightAnimationSlot = TEXT("DefaultSlot");

	UPROPERTY(EditAnywhere, Category="Flight")
	bool bShowFlightMessages = true;

public:

	/** Constructor */
	ASuperFlightCharacter();	

	virtual void Tick(float DeltaSeconds) override;
	virtual void NotifyControllerChanged() override;
	virtual void MoveBlockedBy(const FHitResult& Impact) override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

	UFUNCTION(BlueprintPure, Category="Flight")
	bool IsInFlight() const;

	UFUNCTION(BlueprintCallable, Category="Flight")
	void SetFlightController(EFlightController NewController);

	UFUNCTION(BlueprintCallable, Category="Flight")
	void StartFlight();

	UFUNCTION(BlueprintCallable, Category="Flight")
	void StopFlight();

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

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

	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoFlyVertical(float Up);

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

private:

	void CreateFlightInput();
	void FlyVertical(const FInputActionValue& Value);
	const FFlightSettings& GetFlightSettings() const;
	void ApplyFlightSettings();
	void BeginFlight();
	void EndFlight();
	void UpdateFlightRotation(float DeltaSeconds);
	void UpdateFlightLean(float DeltaSeconds);
	void ShowFlightMessage() const;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> FlightMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FlyVerticalAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SelectBuiltInAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SelectSuperheroAction;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> FlightMontage;

	double LastJumpPressTime = -1.0;
	float GroundMaxAcceleration = 0.f;
	bool bGroundOrientRotationToMovement = true;
	FQuat FlightLean = FQuat::Identity;
};
