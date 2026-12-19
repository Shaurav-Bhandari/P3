// Ninja Bear Studio Inc., all rights reserved.
#pragma once

#include "AbilitySystemComponent.h"
#include "Components/NinjaInputManagerComponent.h"
#include "Types/FInputGameplayEventRequest.h"

struct FNinjaInputHandlerHelpers
{
    /**
     * Checks if the owner's ASC passes the provided query test.
     * In this context, an empty query will be ignored and the test will return true.
     */
    static bool HasTags(const UNinjaInputManagerComponent* Manager, const FGameplayTagQuery& Query)
    {
        if (Query.IsEmpty())
        {
            // If empty, ignore the execution, but consider valid.
            return true;
        }

        const TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent = Manager->GetAbilitySystemComponent();
        checkf(IsValid(AbilitySystemComponent), TEXT("No ASC received from the Input Manager."));
    
        FGameplayTagContainer OutContainer;
        AbilitySystemComponent->GetOwnedGameplayTags(OutContainer);
        return OutContainer.MatchesQuery(Query);
    }
    
	/**
	 * Sends a Gameplay Event, through the manager's ASC.
	 *
	 * @param Manager               Input manager requesting this event and able to provide the ability component.
	 * @param Request				Data used to build the gameplay event payload, based on an incoming input.
	 * @param Context               Arbitrary description of the context in which this event is being invoked.
	 * @return                      Amount of activations triggered by this event.
	 */
	// ReSharper disable once CppPassValueParameterByConstReference
	static int32 SendGameplayEvent(const UNinjaInputManagerComponent* Manager, const FInputGameplayEventRequest& Request, const FString Context = TEXT("Local Execution"))
    {
    	int32 Activations = 0;
    	
    	if (!Request.IsValid())
    	{
    		return 0;
    	}
    	
		UAbilitySystemComponent* AbilitySystemComponent = Manager->GetAbilitySystemComponent();
		if (ensureMsgf(IsValid(AbilitySystemComponent), TEXT("No ASC received from the Input Manager.")))
		{
			FGameplayEventData Payload;
			Payload.Instigator = Manager->GetOwner();
			Payload.InstigatorTags = Request.InstigatorTags;
			Payload.Target = Manager->GetOwner();
			Payload.TargetTags = Request.TargetTags;
			Payload.EventTag = Request.EventTag;
			Payload.EventMagnitude = Request.Magnitude;
			Payload.OptionalObject = Request.InputAction;
			Payload.OptionalObject2 = Request.OptionalObject2;

			Activations = AbilitySystemComponent->HandleGameplayEvent(Request.EventTag, &Payload);
            
    		UE_LOG(LogNinjaInputHandler, Verbose, TEXT("[%s] Action %s triggered event %s with %d activations. Context: %s"),
				*GetNameSafe(Manager->GetOwner()), *GetNameSafe(Request.InputAction), *Request.EventTag.ToString(), Activations, *Context);
    	}

    	return Activations;
    }

    /**
     * Interrupts an Ability by its class.
     */
    static bool InterruptAbilityByClass(const UNinjaInputManagerComponent* Manager, const UInputAction* InputAction, const TSubclassOf<UGameplayAbility>& AbilityClass)
    {
        const TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent = Manager->GetAbilitySystemComponent();
        if (ensure(IsValid(AbilitySystemComponent)))
        {
            const FGameplayAbilitySpec* Spec = AbilitySystemComponent->FindAbilitySpecFromClass(AbilityClass);
            if (Spec != nullptr && Spec->Handle.IsValid())
            {
                UE_LOG(LogNinjaInputHandler, Verbose, TEXT("[%s] Action %s is interrupting ability with class %s."),
                    *GetNameSafe(Manager->GetOwner()), *GetNameSafe(InputAction), *GetNameSafe(AbilityClass));
                
                AbilitySystemComponent->CancelAbilityHandle(Spec->Handle);
            	return true;
            }
        }

    	return false;
    }

    /**
     * Interrupts an Ability by Gameplay Tags.
     */
    static bool InterruptAbilityByTags(const UNinjaInputManagerComponent* Manager, const UInputAction* InputAction, const FGameplayTagContainer& AbilityTags, const FGameplayTagContainer& CancelFilterTags)
    {
        const TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent = Manager->GetAbilitySystemComponent();
        if (ensure(IsValid(AbilitySystemComponent)))
        {
            UE_LOG(LogNinjaInputHandler, Verbose, TEXT("[%s] Action %s is interrupting abilities with tags %s."),
                *GetNameSafe(Manager->GetOwner()), *GetNameSafe(InputAction), *AbilityTags.ToStringSimple());

            AbilitySystemComponent->CancelAbilities(&AbilityTags, &CancelFilterTags);
        	return true;
        }

    	return false;
    }

    /**
     * Interrupts an Ability by its Input ID.
     */
    static bool InterruptAbilityByInputID(const UNinjaInputManagerComponent* Manager, const UInputAction* InputAction, const int32 InputID)
    {
        const TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent = Manager->GetAbilitySystemComponent();
        if (ensure(IsValid(AbilitySystemComponent)))
        {
            UE_LOG(LogNinjaInputHandler, Verbose, TEXT("[%s] Action %s is interrupting abilities with ID %d."),
                *GetNameSafe(Manager->GetOwner()), *GetNameSafe(InputAction), InputID);
			
            AbilitySystemComponent->AbilityLocalInputReleased(InputID);
        	return true;
        }

    	return false;
    }
};
