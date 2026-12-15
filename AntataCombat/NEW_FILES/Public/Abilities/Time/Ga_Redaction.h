// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_Redaction.generated.h"

class UAbilityTask_WaitDelay;

/**
 * REDACTION (Verb II, self rewind): strike yourself from the last three seconds of history.
 *
 * What it does: puts the CALLER back where it was RewindSeconds ago (position, facing, velocity, movement mode) and heals
 * at most MaxHeal. It is a self rewind, never a world reset: nothing else in the world is touched.
 * The state comes from UStateHistoryComponent, which must be on the character.
 *
 * Heal rule: min(MaxHeal, RecordedHealth - CurrentHealth, MaxHealth - CurrentHealth), and only if positive. It never
 * restores damage that was taken earlier than the recorded moment would have allowed, and never exceeds MaxHealth.
 *
 * Cost: ONE cost effect on the ability asset with two modifiers (Margin -25 and Coherence -12), so both are checked and
 * spent together, once. Coherence has no regen, so each rewind permanently lowers it for the encounter.
 * Cooldown (8 s) is a cooldown effect on the asset.
 *
 * Safety:
 *  - Needs Coherence above 0, Health above 0, and a history that reaches back RewindSeconds.
 *  - The destination is tested first (TeleportTo as a test, which also looks for a nearby free spot). A blocked
 *    destination fails the rewind BEFORE anything is spent.
 *  - Below the Coherence threshold the verb waits longer to start (TemporalResources::GetCastDelay). The wait uses the
 *    world clock, holds State.Time.Casting, and spends nothing; cancelling during it costs nothing.
 *  - Everything is rechecked after any wait (the player may have died or been moved).
 *  - After a rewind the history is cleared (the old path no longer exists), a chronal scar is recorded on the history
 *    component, and State.Time.Redacting is held for RecoverySeconds.
 *
 * Events: Event.Time.AbilityActivated and Event.Time.RedactionCompleted are sent to the caster's ASC.
 */
UCLASS()
class ANTATA_API UGa_Redaction : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()

public:
	UGa_Redaction();

protected:
	/** How far back to go, in seconds. The history component's HistorySeconds must be longer. */
	UPROPERTY(EditDefaultsOnly, Category = "Redaction", meta = (ClampMin = "0.1")) float RewindSeconds = 3.f;

	/** The most health one rewind can restore. */
	UPROPERTY(EditDefaultsOnly, Category = "Redaction", meta = (ClampMin = "0.0")) float MaxHeal = 15.f;

	/** Extra activation seconds at 0 Coherence (falls to 0 at the Coherence threshold). 0 = no delay. */
	UPROPERTY(EditDefaultsOnly, Category = "Redaction|Coherence", meta = (ClampMin = "0.0")) float MaxLowCoherenceDelay = 0.6f;

	/** How long State.Time.Redacting is held after the rewind (a window for effects and enemy reactions). 0 = none. */
	UPROPERTY(EditDefaultsOnly, Category = "Redaction", meta = (ClampMin = "0.0")) float RecoverySeconds = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category = "Redaction") bool bRestoreVelocity = true;
	UPROPERTY(EditDefaultsOnly, Category = "Redaction") bool bRestoreRotation = true;

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	/** Validates, commits the cost, rewinds, heals, records the scar and sends the events. Ends the ability on failure. */
	void PerformRewind();

	UFUNCTION() void OnCastDelayFinished();
	UFUNCTION() void OnRecoveryFinished();

	void RemoveCastTag();
	void RemoveRedactingTag();

	UPROPERTY() TObjectPtr<UAbilityTask_WaitDelay> CastDelayTask;
	UPROPERTY() TObjectPtr<UAbilityTask_WaitDelay> RecoveryTask;
	bool bCastTagApplied = false;
	bool bRedactingTagApplied = false;
};
