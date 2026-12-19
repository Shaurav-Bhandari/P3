// Ninja Bear Studio Inc., all rights reserved.
#pragma once

#include "CoreMinimal.h"
#include "NinjaInputHandler.h"
#include "Types/EInputAbilityTargeting.h"
#include "InputHandler_AbilityTargeting.generated.h"

class UAbilitySystemComponent;
class AGameplayAbilityTargetActor;

/**
 * Base ability targeting integration handler.
 */
UCLASS(Abstract, NotBlueprintable)
class NINJAINPUT_API UInputHandler_AbilityTargeting : public UNinjaInputHandler
{
	
	GENERATED_BODY()
	
public:
	
	UInputHandler_AbilityTargeting();
	
	virtual void HandleTriggeredEvent_Implementation(UNinjaInputManagerComponent* Manager,
		const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime) const override;	
	
	/** 
	 * Provides a Targeting Actor to be used for the confirmation.
	 * May be required or optional, depending on "AbilityTargetingConfirmation".
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "NBS|Input|Handlers|Ability Targeting")
	AGameplayAbilityTargetActor* GetAbilityTargetActor(const UNinjaInputManagerComponent* Manager) const;
	
protected:

	/** Determines where confirmation should happen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability Targeting")
	EInputAbilityTargeting AbilityTargetingOperation;
	
	/**
	 * Performs an additional check to verify that the targeting operation is available.
	 * Subclasses can inject their appropriate meaning to this, as/if needed.
	 */
	virtual bool CanApplyTargetingInstruction(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value,
		const UInputAction* InputAction, float ElapsedTime) const;	
	
	/** 
	 * Applies the targeting instruction to a valid Targeting Actor.
	 * Informs if the operation was successfully executed.
	 */
	virtual bool ApplyTargetingInstructionOnTargetingActor(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value,
		const UInputAction* InputAction, float ElapsedTime, AGameplayAbilityTargetActor* TargetingActor) const;

	/** 
	 * Applies the targeting instruction to a valid Ability System Component.
	 * Informs if the operation was successfully executed.
	 */
	virtual bool ApplyTargetingInstructionOnAbilityComponent(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value,
		const UInputAction* InputAction, float ElapsedTime, UAbilitySystemComponent* AbilityComponent) const;	
	
};

/**
 * Sends a target confirm request to the Ability System.
 */
UCLASS(Blueprintable, DisplayName = "GAS: Ability Target Confirm")
class NINJAINPUT_API UInputHandler_AbilityConfirm : public UInputHandler_AbilityTargeting
{
	
	GENERATED_BODY()

protected:

	virtual bool ApplyTargetingInstructionOnTargetingActor(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime, AGameplayAbilityTargetActor* TargetingActor) const override;
	virtual bool ApplyTargetingInstructionOnAbilityComponent(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime, UAbilitySystemComponent* AbilityComponent) const override;
	
};

/**
 * Sends a target cancel request to the Ability System.
 */
UCLASS(Blueprintable, DisplayName = "GAS: Ability Target Cancel")
class NINJAINPUT_API UInputHandler_AbilityCancel : public UInputHandler_AbilityTargeting
{
	
	GENERATED_BODY()

protected:

	virtual bool ApplyTargetingInstructionOnTargetingActor(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime, AGameplayAbilityTargetActor* TargetingActor) const override;
	virtual bool ApplyTargetingInstructionOnAbilityComponent(UNinjaInputManagerComponent* Manager, const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime, UAbilitySystemComponent* AbilityComponent) const override;
	
};