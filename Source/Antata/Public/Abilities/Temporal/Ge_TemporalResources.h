// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "GameplayModMagnitudeCalculation.h"
#include "Ge_TemporalResources.generated.h"

/*
 * TEMPORAL RESOURCE RULES
 *
 *  Margin      = spent by the four temporal verbs. Regenerates passively (UGe_MarginRegen). Regen runs on the real
 *                clock by default; UGeMMC_MarginRegen::bFollowOwnerTimeScale switches it to the owner's TimeScale.
 *  Coherence   = consistency of the player's story. No regen. Spent only by verbs that rewrite history (Redaction),
 *                through that ability's own cost GE. Reset by TemporalResources::ResetCoherence when an encounter ends.
 *
 *  SPENDING: there is no spend effect in C++. Every verb sets its own CostGameplayEffectClass on the ability asset
 *  (Instant, Additive, negative magnitude on Margin; Redaction's cost GE carries a second modifier on Coherence).
 *  CommitAbility checks and applies all modifiers of that GE together, so a spend happens exactly once or not at all.
 *
 *  CLAMPING: UGlobalAttributeSet clamps the current value in PreAttributeChange and re-clamps the base value in
 *  PostGameplayEffectExecute, so regen and refunds can never leave Margin above MaxMargin.
 */

namespace TemporalResources
{
	/** Margin regen is a periodic effect; this is its period in seconds. */
	inline constexpr float MarginTickPeriod = 0.1f;
}

/**
 * Per-tick Margin regen: MarginRegenRate * MarginTickPeriod, multiplied by the owner's TimeScale only when
 * bFollowOwnerTimeScale is on. Captures the target's attributes non-snapshot, so every tick sees current values.
 */
UCLASS()
class ANTATA_API UGeMMC_MarginRegen : public UGameplayModMagnitudeCalculation
{
	GENERATED_BODY()

public:
	UGeMMC_MarginRegen();
	virtual float CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const override;

	/** Off: regen runs on the real clock. On: regen follows the owner's TimeScale, like stamina. */
	UPROPERTY(EditDefaultsOnly, Category = "Margin")
	bool bFollowOwnerTimeScale = false;

private:
	FGameplayEffectAttributeCaptureDefinition RateDef;
	FGameplayEffectAttributeCaptureDefinition TimeScaleDef;
};

/** Infinite, periodic. Margin += UGeMMC_MarginRegen each tick. Apply once (StartupEffects on the player). */
UCLASS()
class ANTATA_API UGe_MarginRegen : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGe_MarginRegen();
};

/** Instant. Margin += SetByCaller(Data.Resource.Margin). Used by Marginalia when the echo survives. */
UCLASS()
class ANTATA_API UGe_MarginRefund : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGe_MarginRefund();
};
