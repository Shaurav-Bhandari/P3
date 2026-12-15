// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/Time/Ga_TimeField.h"
#include "Ga_Hold.generated.h"

class UAbilityTask_WaitDelay;

/**
 * HOLD (Verb I, stasis bubble): a localized field of thickened time around the player.
 *
 * It IS the existing time field (UGa_TimeField / ATimeFieldActor), configured: World Slow factor 0.28, radius 1500,
 * 3.5 s. There is no second field implementation, so overlapping fields, actors entering and leaving, actors destroyed
 * inside, cancellation and restoring every target's time scale are all handled by the field code you already have.
 *  - The caster is never affected (the field ignores its instigator).
 *  - 0.28 is the nominal factor: each target's own TimeSense pulls it toward normal speed, as for every World Slow.
 *  - Margin cost (30) and cooldown (6 s) come from the Blueprint cost and cooldown effects on the ability asset.
 *
 * VARIANTS BY KEY COMBINATION: make one Blueprint child per variant and bind each to its own input (or input rule).
 * The only setting that differs is bAttachToAvatar: true = the field follows the player, false = it stays where it was cast.
 *
 * LOW COHERENCE: below the Coherence threshold the verb waits a longer activation time (see TemporalResources::GetCastDelay)
 * before anything is spent or created. The wait uses the world clock, so the player's own TimeScale is never touched.
 * Cancelling during the wait costs nothing.
 *
 * Sends Event.Time.AbilityActivated once the field exists and the cost is committed.
 */
UCLASS()
class ANTATA_API UGa_Hold : public UGa_TimeField
{
	GENERATED_BODY()

public:
	UGa_Hold();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	/** Extra seconds of activation delay at 0 Coherence. The delay falls to 0 at the Coherence threshold. 0 = no delay at all. */
	UPROPERTY(EditDefaultsOnly, Category = "Hold|Coherence", meta = (ClampMin = "0.0"))
	float MaxLowCoherenceDelay = 0.6f;

	virtual void OnFieldStarted(ATimeFieldActor* NewField) override;

private:
	UFUNCTION()
	void OnCastDelayFinished();

	void RemoveCastTag();

	UPROPERTY() TObjectPtr<UAbilityTask_WaitDelay> CastDelayTask;
	bool bCastTagApplied = false;
	bool bHoldCueApplied = false;
};
