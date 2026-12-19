// Ninja Bear Studio Inc., all rights reserved.
#pragma once

/** 
 * Determines where ability targeting confirmation and cancellation is done. 
 */
UENUM(BlueprintType)
enum class EInputAbilityTargeting : uint8
{
	/** Targeting confirmation/cancellation only happens if a targeting actor is provided. */
	TargetingActor,

	/** Targeting confirmation/cancellation only happens in the Ability System Component. */ 
	AbilityComponent,
	
	/** 
	 * Targeting confirmation/cancellation is attempted in the actor first.
	 * If no targeting actor is present, then the Ability System Component is used.
	 */
	TargetingActorAndAbilityComponent

};