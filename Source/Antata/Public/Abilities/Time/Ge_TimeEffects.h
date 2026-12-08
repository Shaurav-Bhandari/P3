// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "GameplayModMagnitudeCalculation.h"
#include "Ge_TimeEffects.generated.h"

/*
 * TIME EFFECT RULES (keep this block in sync with TimeEffects.h)
 *
 *  TimeScale  = the actor's effective personal time rate. 1 = normal. Drives AActor::CustomTimeDilation.
 *  TimeSense  = resistance to EXTERNALLY imposed time manipulation. 0 = none, 1 = immune.
 *
 *  1. Haste and slow effects modify TimeScale with MultiplyCompound and nothing else (no Additive, no Multiplicative).
 *     Result = 1 * product(all factors). The product is commutative, so application order never matters.
 *  2. Resistance is a property of the EFFECT (ETimeResistance), applied to that effect's own factor BEFORE it compounds:
 *        Resisted = Lerp(Scale, 1, TimeSense)
 *     It pulls the factor toward 1 in both directions (a 0.4 slow and a 1.5 haste are both weakened).
 *     Self-applied effects use ETimeResistance::None and are never resisted.
 *  3. One instance per source per target (AggregateBySource, limit 1). Different sources compound.
 *  4. The final value is clamped by UGlobalAttributeSet::PreAttributeChange (the floor/ceiling for stacking).
 *  5. Time Stop: EGameplayModOp::Override with magnitude 0. An Override ignores every other modifier, so a stopped
 *     target stays at the TimeScale floor whatever slows or hastes it carries; those keep stacking underneath and
 *     take effect again when the stop is removed. Stop is all-or-nothing, so it is gated at application by
 *     TimeEffects::IsEligibleForTimeStop (TimeSense below a threshold) instead of being scaled by resistance.
 */

/** How an effect's factor is treated by the target's TimeSense. */
UENUM(BlueprintType)
enum class ETimeResistance : uint8
{
	/** Not resisted. Use for effects a character applies to itself (Self Haste). */
	None,
	/** The target's TimeSense pulls the factor toward 1. Use for effects imposed by someone else (World Slow). */
	TimeSense
};

/**
 * Computes one effect's TimeScale factor.
 *
 * Raw scale comes from SetByCaller CoreTimeTags::Data_Scale (falls back to DefaultScale when unset).
 * Resistance is then applied according to the explicit Resistance policy; there is no implicit bypass.
 * Derived classes call Configure() in their constructor.
 */
UCLASS(Abstract)
class ANTATA_API UGeMMC_TimeScale : public UGameplayModMagnitudeCalculation
{
	GENERATED_BODY()

public:
	virtual float CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const override;

protected:
	void Configure(float InDefaultScale, ETimeResistance InResistance);

	UPROPERTY(VisibleDefaultsOnly, Category = "Time")
	float DefaultScale = 1.f;

	UPROPERTY(VisibleDefaultsOnly, Category = "Time")
	ETimeResistance Resistance = ETimeResistance::TimeSense;

private:
	FGameplayEffectAttributeCaptureDefinition TimeSenseDef;
};

/** Self Haste factor: never resisted. */
UCLASS()
class ANTATA_API UGeMMC_SelfHaste : public UGeMMC_TimeScale
{
	GENERATED_BODY()
public:
	UGeMMC_SelfHaste();
};

/** World Slow factor: resisted by the target's TimeSense. */
UCLASS()
class ANTATA_API UGeMMC_WorldSlow : public UGeMMC_TimeScale
{
	GENERATED_BODY()
public:
	UGeMMC_WorldSlow();
};

/**
 * Base for every TimeScale effect: Infinite, one modifier on TimeScale, one granted state tag,
 * AggregateBySource stacking with a limit of 1. The applier removes it through its FActiveGameplayEffectHandle.
 */
UCLASS(Abstract)
class ANTATA_API UGe_TimeScaleBase : public UGameplayEffect
{
	GENERATED_BODY()

protected:
	/** Call from a derived constructor: one modifier on TimeScale with the given op and magnitude, plus the granted tag. */
	void SetupTimeScale(EGameplayModOp::Type Op, const FGameplayEffectModifierMagnitude& Magnitude, const FGameplayTag& GrantedTag);

	/** Haste/slow shortcut: MultiplyCompound with an MMC-computed factor. */
	void SetupFactor(TSubclassOf<UGeMMC_TimeScale> MagnitudeClass, const FGameplayTag& GrantedTag);
};

/** Accelerates the owner's own timeline. Applied to self; grants State.Time.Hasted. */
UCLASS()
class ANTATA_API UGe_SelfHaste : public UGe_TimeScaleBase
{
	GENERATED_BODY()
public:
	UGe_SelfHaste();
};

/** Slows a target caught in a World Slow. Resisted by the target's TimeSense; grants State.Time.Slowed. */
UCLASS()
class ANTATA_API UGe_WorldSlow : public UGe_TimeScaleBase
{
	GENERATED_BODY()
public:
	UGe_WorldSlow();
};

/**
 * Freezes a target: Override of TimeScale with 0 (the attribute clamp turns that into its floor). Grants State.Time.Stopped.
 * Not scaled by TimeSense; eligibility is checked at application (TimeEffects::ApplyTimeStop).
 */
UCLASS()
class ANTATA_API UGe_TimeStop : public UGe_TimeScaleBase
{
	GENERATED_BODY()
public:
	UGe_TimeStop();
};