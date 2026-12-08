// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayModMagnitudeCalculation.h"
#include "TemporalResources.generated.h"



namespace TemporalResources
{
	// Margin/Mana regen is periodic affect and this period is in seconds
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
	
	// false = regen runs on real clock. true = regen runs on timescale of owner.
	UPROPERTY(EditDefaultsOnly, Category="Margin") bool bFollowOwnerTimeScale = false;
	
private:
	FGameplayEffectAttributeCaptureDefinition RateDef;
	FGameplayEffectAttributeCaptureDefinition TimeScaleDef;
};

//Infinite, periodic. Margin += UGeMMC_MarginRegen each tick. Apply once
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
 