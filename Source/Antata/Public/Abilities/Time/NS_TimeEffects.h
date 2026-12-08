// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "ActiveGameplayEffectHandle.h"

class UAbilitySystemComponent;

/**
 * Single entry point for applying and removing time effects, so abilities never build specs by hand.
 * Stacking and resistance rules live in Ge_TimeEffects.h.
 *
 * Ownership: the caller stores the returned handle and is the only one that removes it.
 * (With AggregateBySource/limit 1, a second apply from the same source to the same target returns the SAME handle.)
 */


namespace TimeEffects
{
	/** Self Haste. Never resisted. Scale must be > 1. Returns an invalid handle on bad input. */
	ANTATA_API FActiveGameplayEffectHandle ApplySelfHaste(UAbilitySystemComponent* Self, float Scale);
	
	/**
	 * Whether Target can be hit by a World Slow from Source: both valid, not the same actor, and the target is not
	* fully immune (TimeSense < 1). Who counts as an enemy/NPC is the ability's targeting job, not this function's.
	*/
	
	ANTATA_API bool IsEligibleForWorldSlow(const UAbilitySystemComponent* Source, const UAbilitySystemComponent* Target);
	
	/** World Slow on one target. Scale must be in (0, 1); 0 is reserved for a future Time Stop. Invalid handle if ineligible or bad input. */
	ANTATA_API FActiveGameplayEffectHandle ApplyWorldSlow(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Scale);
	
	/** Targets with TimeSense at or above this cannot be time-stopped (bosses). Grunts (<0.4) and elites (<0.7) sit below it. Placeholder: tune freely. */
	inline constexpr float TimeStopMaxTimeSense = 0.7f;
 
	/** Both valid, not the same actor, and the target's TimeSense is below TimeStopMaxTimeSense. Targeting rules stay with the ability. */
	ANTATA_API bool IsEligibleForTimeStop(const UAbilitySystemComponent* Source, const UAbilitySystemComponent* Target);
 
	/** Time Stop on one target. All-or-nothing: an ineligible target is skipped (invalid handle), never partially stopped. */
	ANTATA_API FActiveGameplayEffectHandle ApplyTimeStop(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target);
 
	/** Removes the effect through its owning ASC (safe if the target is already gone) and resets the handle. */
	ANTATA_API void Remove(FActiveGameplayEffectHandle& Handle);

}
