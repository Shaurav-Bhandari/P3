// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_PostureRegen.generated.h"

class UCurveFloat;


/**
 * Passive. Auto-activates when granted (AAntataCharacterBase grants it). Drains Posture over time after a delay.
 * Health scaling reads Health / MaxHealth from UGlobalAttributeSet: lower health = slower recovery.
 */
UCLASS()
class ANTATA_API UGa_PostureRegen : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_PostureRegen();
	
	//Seconds after the last posture damage before starting psoture regeneration
	UPROPERTY(EditDefaultsOnly, Category="Posture") float RegenDelay = 1.0f;
	//Regen multiplier when gurading
	UPROPERTY(EditDefaultsOnly, Category="Posture") float BlockingRegenScale = 0.5f;
	UPROPERTY(EditDefaultsOnly, Category="Posture") float TickInterval = 0.1f;
	
	// lower the health = lower the recovery
	UPROPERTY(EditDefaultsOnly, Category="Posture|Health Scaling") bool bScaleRegenByHealth = true;
	// Multiplier at 0% Health, Linearly rising to 1.0 at full health
	UPROPERTY(EditDefaultsOnly, Category = "Posture|Health Scaling", meta = (ClampMin = "0.0", ClampMax = "1.0")) float MinHealthRegenScale = 0.25f;
	/** Optional override: X = health ratio (0..1), Y = regen multiplier. */
	UPROPERTY(EditDefaultsOnly, Category = "Posture|Health Scaling") TObjectPtr<UCurveFloat> HealthRegenCurve;
	
protected:
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual  void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	
private:
	void RegenTick();
	float ComputeHealthScale(const UAbilitySystemComponent& ASC);
	
	FTimerHandle RegenTimer;
	double LastRegenTime = 0.f;
	bool bWarnedMissingVitals = false;
};
