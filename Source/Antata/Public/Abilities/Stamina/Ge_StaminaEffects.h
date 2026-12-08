// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayEffectUIData.h"
#include "GameplayModMagnitudeCalculation.h"
#include "Ge_StaminaEffects.generated.h"

namespace Stamina
{
	// stamina regen and drain periodic effects.
	constexpr float TickPeriod = 0.1f;

	// Regen delay GEs run on the real clock, so the delay is divided by TimeScale. This floors that divisor (a 20x cap).
	constexpr float MinDelayTimeScale = 0.05f;
}

/**
 * Base for stamina MMCs that follow the owner's own time. Captures the target's TimeScale (non-snapshot), so a
 * periodic effect sees the current value on every tick. Periodic GEs run on the world clock, so without this a
 * slowed character would regen and drain at full speed relative to its own actions.
 */
UCLASS(Abstract)
class ANTATA_API UGeMMC_StaminaTimeScaled : public UGameplayModMagnitudeCalculation
{
	GENERATED_BODY()
public:
	UGeMMC_StaminaTimeScaled();

protected:
	/** The target's current TimeScale (never negative). 1 if it cannot be read. */
	float GetTimeScale(const FGameplayEffectSpec& Spec) const;

private:
	FGameplayEffectAttributeCaptureDefinition TimeScaleDef;
};

/** Per-tick regen: Rate * Multiplier * TickPeriod * TimeScale. */
UCLASS()
class ANTATA_API UGeMMC_StaminaRegen : public UGeMMC_StaminaTimeScaled
{
	GENERATED_BODY()
public:
	UGeMMC_StaminaRegen();
	virtual float CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const override;

private:
	FGameplayEffectAttributeCaptureDefinition RateDef;
	FGameplayEffectAttributeCaptureDefinition MultiplierDef;
};

/** Per-tick drain: SetByCaller(Data.Stamina.DrainPerSecond) * TickPeriod * TimeScale. Always negative. */
UCLASS()
class ANTATA_API UGeMMC_StaminaDrain : public UGeMMC_StaminaTimeScaled
{
	GENERATED_BODY()
public:
	virtual float CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const override;
};


UCLASS()
class ANTATA_API UGe_StaminaRegen : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGe_StaminaRegen();	
};



/** Duration (SetByCaller: Data.Stamina.RegenDelay). Grants State.Stamina.RegenBlocked. */

UCLASS()
class ANTATA_API UGe_StaminaRegenDelay : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGe_StaminaRegenDelay();
};


/** Infinite. Grants State.Stamina.Exhausted. Applied/removed by the manager ability. */
UCLASS()
class ANTATA_API UExhausted : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UExhausted();
};
 
/** Instant. Stamina += SetByCaller(Data.Stamina.Cost). Pass a negative value to spend. */
UCLASS()
class ANTATA_API UStaminaSpend : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UStaminaSpend();
};
 
/** Infinite, periodic. Each tick: Stamina += UGeMMC_StaminaDrain (SetByCaller Data.Stamina.DrainPerSecond, scaled by TimeScale). For sprint etc. */
UCLASS()
class ANTATA_API UStaminaDrain : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UStaminaDrain();
};

UCLASS()
class ANTATA_API UStaminaRegenSuppressed : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UStaminaRegenSuppressed();
};


UCLASS()
class ANTATA_API UStaminaLow : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UStaminaLow();
};