// Ninja Bear Studio Inc., all rights reserved.
#include "Input/Handlers/InputHandler_AbilityTargeting.h"

#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTargetActor.h"
#include "Components/NinjaInputManagerComponent.h"
#include "GameFramework/Pawn.h"

// ------------------------------------------------------------------
// Base Targeting Handler

UInputHandler_AbilityTargeting::UInputHandler_AbilityTargeting()
{
	AbilityTargetingOperation = EInputAbilityTargeting::TargetingActorAndAbilityComponent; 
	TriggerEvents.Add(ETriggerEvent::Triggered);
}

void UInputHandler_AbilityTargeting::HandleTriggeredEvent_Implementation(UNinjaInputManagerComponent* Manager,
	const FInputActionValue& Value, const UInputAction* InputAction, const float ElapsedTime) const
{
	if (!IsValid(Manager))
	{
		UE_LOG(LogNinjaInputHandler, Warning, TEXT("Attempt to execute without a valid Input Manager!"));
		return;
	}
	
	if (!CanApplyTargetingInstruction(Manager, Value, InputAction, ElapsedTime))
	{
		return;
	}
	
	bool bExecuted = false;
	if (AbilityTargetingOperation != EInputAbilityTargeting::AbilityComponent)
	{
		AGameplayAbilityTargetActor* TargetingActor = GetAbilityTargetActor(Manager);
		if (IsValid(TargetingActor))
		{
			bExecuted = ApplyTargetingInstructionOnTargetingActor(Manager, Value, InputAction, ElapsedTime, TargetingActor);
		}
	}
	
	if (!bExecuted && AbilityTargetingOperation != EInputAbilityTargeting::TargetingActor)
	{
		UAbilitySystemComponent* AbilitySystemComponent = Manager->GetAbilitySystemComponent();
		if (IsValid(AbilitySystemComponent))
		{
			// We are not using a Targeting Actor, or are executing the fallback.
			bExecuted = ApplyTargetingInstructionOnAbilityComponent(Manager, Value, InputAction, ElapsedTime, AbilitySystemComponent);
		}
	}

	const APawn* Pawn = Manager->GetPawn();
	if (bExecuted)
	{
		UE_LOG(LogNinjaInputHandler, Verbose, TEXT("Successfully executed targeting operation for %s."), *GetNameSafe(Pawn));
	}
	else
	{
		UE_LOG(LogNinjaInputHandler, Verbose, TEXT("Targeting operation was not executed for %s."), *GetNameSafe(Pawn));		
	}	
}

AGameplayAbilityTargetActor* UInputHandler_AbilityTargeting::GetAbilityTargetActor_Implementation(const UNinjaInputManagerComponent* Manager) const
{
	return nullptr;
}

bool UInputHandler_AbilityTargeting::CanApplyTargetingInstruction(UNinjaInputManagerComponent* Manager,
	const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime) const
{
	if (!IsValid(Manager))
	{
		return false;
	}

	if (AbilityTargetingOperation != EInputAbilityTargeting::AbilityComponent)
	{
		const AGameplayAbilityTargetActor* TargetingActor = GetAbilityTargetActor(Manager);
		if (IsValid(TargetingActor))
		{
			return true;
		}

		if (AbilityTargetingOperation == EInputAbilityTargeting::TargetingActor)
		{
			return false;
		}
	}

	const UAbilitySystemComponent* AbilitySystemComponent = Manager->GetAbilitySystemComponent();
	return IsValid(AbilitySystemComponent);
}

bool UInputHandler_AbilityTargeting::ApplyTargetingInstructionOnTargetingActor(UNinjaInputManagerComponent* Manager,
	const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime,
	AGameplayAbilityTargetActor* TargetingActor) const
{
	return false;
}

bool UInputHandler_AbilityTargeting::ApplyTargetingInstructionOnAbilityComponent(UNinjaInputManagerComponent* Manager,
	const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime,
	UAbilitySystemComponent* AbilityComponent) const
{
	return false;
}

// ------------------------------------------------------------------
// Ability Confirm Handler

bool UInputHandler_AbilityConfirm::ApplyTargetingInstructionOnTargetingActor(UNinjaInputManagerComponent* Manager,
	const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime,
	AGameplayAbilityTargetActor* TargetingActor) const
{
	if (IsValid(TargetingActor) && TargetingActor->IsConfirmTargetingAllowed())
	{
		TargetingActor->ConfirmTargeting();
		return true;
	}
	
	return false;
}

bool UInputHandler_AbilityConfirm::ApplyTargetingInstructionOnAbilityComponent(UNinjaInputManagerComponent* Manager,
	const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime,
	UAbilitySystemComponent* AbilityComponent) const
{
	if (IsValid(AbilityComponent))
	{
		AbilityComponent->LocalInputConfirm();
		return true;
	}
	
	return false;
}

// ------------------------------------------------------------------
// Ability Cancel Handler

bool UInputHandler_AbilityCancel::ApplyTargetingInstructionOnTargetingActor(UNinjaInputManagerComponent* Manager,
	const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime,
	AGameplayAbilityTargetActor* TargetingActor) const
{
	if (IsValid(TargetingActor))
	{
		TargetingActor->CancelTargeting();
		return true;
	}
	
	return false;
}

bool UInputHandler_AbilityCancel::ApplyTargetingInstructionOnAbilityComponent(UNinjaInputManagerComponent* Manager,
	const FInputActionValue& Value, const UInputAction* InputAction, float ElapsedTime,
	UAbilitySystemComponent* AbilityComponent) const
{
	if (IsValid(AbilityComponent))
	{
		AbilityComponent->LocalInputCancel();
		return true;
	}
	
	return false;
}
