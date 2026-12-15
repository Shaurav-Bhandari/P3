// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;

/**
 * Single entry point for the temporal resources, so abilities never build specs or touch these attributes by hand.
 * Rules live in Ge_TemporalResources.h. Spending is NOT here: each verb's cost is the standard CostGameplayEffectClass
 * on its ability asset, so CommitAbility validates and spends it exactly once.
 */
namespace TemporalResources
{
	/** Below this Coherence the temporal verbs take longer to activate (consumed from Phase 3 on). */
	inline constexpr float LowCoherenceThreshold = 25.f;

	/** Instant refund of Margin (clamped to MaxMargin by the attribute set). False if Amount is not positive or the apply failed. */
	ANTATA_API bool RefundMargin(UAbilitySystemComponent* ASC, float Amount);

	/** Sets Coherence back to MaxCoherence. Call when a combat encounter ends. */
	ANTATA_API void ResetCoherence(UAbilitySystemComponent* ASC);

	/** Coherence is strictly below LowCoherenceThreshold. False for a null ASC. */
	ANTATA_API bool IsCoherenceLow(const UAbilitySystemComponent* ASC);

	/** Coherence is at zero: verbs that rewrite the player's own history are locked. False for a null ASC. */
	ANTATA_API bool IsCoherenceExhausted(const UAbilitySystemComponent* ASC);

	/**
	 * Extra seconds a temporal verb waits before it starts because Coherence is low: 0 at or above LowCoherenceThreshold,
	 * rising linearly to MaxExtraDelay at 0 Coherence. 0 for a null ASC or a non-positive MaxExtraDelay.
	 * The verb waits on the world clock and spends nothing until the wait is over.
	 */
	ANTATA_API float GetCastDelay(const UAbilitySystemComponent* ASC, float MaxExtraDelay);
}
