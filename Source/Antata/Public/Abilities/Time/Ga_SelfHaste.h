// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayEffectTypes.h"
#include "Ga_SelfHaste.generated.h"

/**
 * Self Haste: accelerates the owner's own timeline. Enemies are untouched and the owner's TimeSense does not resist it.
 * Independent of World Slow / Time Stop: it only owns its own effect handle.
 *
 * Cost and cooldown come from the standard CostGameplayEffectClass / CooldownGameplayEffectClass on the ability asset.
 * Pressing again while active is ignored (no retrigger); end it with CancelAbility(ies).
 */
UCLASS()
class ANTATA_API UGa_SelfHaste : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGa_SelfHaste();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Factor applied to the owner's TimeScale. Must be above 1. */
	UPROPERTY(EditDefaultsOnly, Category = "Time", meta = (ClampMin = "1.01", ClampMax = "4.0"))
	float HasteScale = 1.5f;

	/** Real-time seconds the haste lasts. 0 = until the ability is cancelled. */
	UPROPERTY(EditDefaultsOnly, Category = "Time", meta = (ClampMin = "0.0"))
	float Duration = 5.f;

private:
	UFUNCTION()
	void OnDurationElapsed();

	FActiveGameplayEffectHandle HasteHandle;
};