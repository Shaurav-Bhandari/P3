// Ninja Bear Studio Inc., all rights reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "NinjaInputHandler.h"
#include "InputHandler_Move.generated.h"

/**
 * Handles character movement.
 */
UCLASS(meta = (DisplayName = "Character: Move"))
class NINJAINPUT_API UInputHandler_Move : public UNinjaInputHandler
{
	
	GENERATED_BODY()

public:

	UInputHandler_Move();

protected:

	/** Applies movement in world space, which can be useful for locomotion testing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move")
	bool bUseWorldSpace;
	
	/**
	 * Minimum magnitude required for the movement to be accepted.
	 * This is only relevant for analog input from a gamepad.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move")
	float MinimumMagnitudeToMove;
	
	/** 
	 * Threshold to determine if the character is walking or running.
	 * 
	 * This requires a "Scalar" modifier added to the movement input action, set to [1,1,1].
	 * That way, we can determine the walk or run scale, based on the scalar movement.
	 * 
	 * Handling this type of scalar adjustment is only supported by a dynamic input such as
	 * the gamepad (or mouse axis). Keyboard keys wouldn't support this.
	 * 
	 * This requires the Input Manager's Analog Stick Behavior to be set to variable speed.
	 */	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move", meta = (ClampMin = 0.f, ClampMax = 1.f, UIMin = 0.f, UIMax = 1.f))
	float RunScaleThreshold;
	
	/** Scale applied when the movement input indicates walking. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move", meta = (ClampMin = 0.f, ClampMax = 1.f, UIMin = 0.f, UIMax = 1.f))
	float WalkScale;
	
	/** Scale applied when the movement input indicates running. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move", meta = (ClampMin = 0.f, ClampMax = 1.f, UIMin = 0.f, UIMax = 1.f))
	float RunScale;
	
	/** If any of these tags are present, movement is blocked. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Move")
	FGameplayTagContainer BlockMovementTags;
	
	virtual void HandleTriggeredEvent_Implementation(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value,
		const UInputAction* InputAction, float ElapsedTime) const override;

	virtual void HandleOngoingEvent_Implementation(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value,
		const UInputAction* InputAction, float ElapsedTime) const override;

	/**
	 * Checks if the character is allowed to move.
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "NBS|Input|Handlers|Move")	
	bool CanMove(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value) const;
	
	/**
	 * Effective implementation for moving a character.
	 *
	 * @param Manager		Manager component providing access to the affected character.
	 * @param Value			Event magnitude applied to the movement.
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "NBS|Input|Handlers|Move")
	void Move(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value) const;

	/**
	 * Processes the Input Value considering any values from the Input Manager, such as the "AnalogStickBehavior".
	 *
	 * @param Manager		Manager component providing access to the affected character.
	 * @param InputValue	Event magnitude applied to the movement.
	 * @return				The scaled input value.
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "NBS|Input|Handlers|Move")
	FVector2D GetMovementInputScaleValue(const UNinjaInputManagerComponent* Manager, const FVector2D& InputValue) const;
	
};
