// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "GameplayModMagnitudeCalculation.h"
#include "Ge_CombatEffects.generated.h"

/*
 * MODULE: combat effects (damage and the boost state)
 *
 *  - UGe_Damage / UGeMMC_Damage : how a combo hit becomes damage on the target.
 *  - UGe_CombatBoost            : the timed outgoing-damage boost that UCombatMeterComponent applies when its meter is full.
 *                                 (Design-document name: Flow State.)
 */

namespace CombatBoost
{
	/** Boost length in seconds (world clock, so the player's own TimeScale does not stretch or shorten it). */
	inline constexpr float Duration = 5.f;

	/** Outgoing damage multiplier while boosted, applied to the owner's AttackPower with MultiplyCompound. */
	inline constexpr float DamageMultiplier = 1.5f;
}

/**
 * Damage magnitude: SetByCaller(Data.Damage) * the SOURCE's AttackPower (captured when the spec is made).
 * AttackPower defaults to 1, so a hit deals exactly its node's Damage until something (the boost) changes AttackPower.
 * Armor, DamageTakenMultiplier and crits are NOT applied here: the existing pipeline does not use them.
 */
UCLASS()
class ANTATA_API UGeMMC_Damage : public UGameplayModMagnitudeCalculation
{
	GENERATED_BODY()

public:
	UGeMMC_Damage();
	virtual float CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const override;

private:
	FGameplayEffectAttributeCaptureDefinition AttackPowerDef;
};

/**
 * Instant. PendingDamage += UGeMMC_Damage. UGlobalAttributeSet::PostGameplayEffectExecute turns PendingDamage into
 * Health loss. Assign this to DamageEffectClass on the combo abilities (or a node's DamageEffectOverride).
 */
UCLASS()
class ANTATA_API UGe_Damage : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGe_Damage();
};

/**
 * Combat boost: HasDuration (CombatBoost::Duration), AttackPower x CombatBoost::DamageMultiplier, grants State.Combat.Boosted.
 * Applied by UCombatMeterComponent when its meter is full. The boost start and end events come from the granted tag changing.
 */
UCLASS()
class ANTATA_API UGe_CombatBoost : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGe_CombatBoost();
};
