// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_Marginalia.generated.h"

class AEchoCharacter;
class UAbilityTask_WaitDelay;

/**
 * MARGINALIA (Verb III, temporal echo): an echo fights beside the player for a few seconds and repeats their recent strikes.
 *
 * What it does: spawns an AEchoCharacter beside the caster, hands it the caster's most recent strikes (from
 * UStrikeLogComponent, which must be on the caster), and keeps it for Duration seconds.
 *
 * Refund: if the echo is still alive when Duration ends, the Margin cost is refunded in full
 * (TemporalResources::RefundMargin) and Event.Time.EchoExpired is sent. If it was destroyed first, nothing is refunded and
 * Event.Time.EchoDestroyed is sent. The refund can happen at most once per cast. An ability that is cancelled early
 * (the caster dies, another ability cancels it) removes the echo and refunds nothing.
 *
 * Cost: ONE cost effect on the ability asset (Margin -35). MarginRefund must equal that amount. Cooldown (9 s) is a cooldown
 * effect on the asset.
 *
 * Safety:
 *  - Needs a recent strike in the strike log and an echo class; otherwise it cannot start.
 *  - The echo is created first and the cost is committed only after it exists, so a failed spawn costs nothing.
 *  - Below the Coherence threshold the verb waits longer to start (TemporalResources::GetCastDelay), on the world clock,
 *    holding State.Time.Casting and spending nothing. Cancelling during the wait costs nothing.
 *  - The echo has no abilities, so it can never cast a verb or create another echo, and it sends no combat events, so
 *    its strikes never fill the combat meter.
 *
 * Events: Event.Time.AbilityActivated, then Event.Time.EchoExpired or Event.Time.EchoDestroyed.
 */
UCLASS()
class ANTATA_API UGa_Marginalia : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()

public:
	UGa_Marginalia();

protected:
	/** The echo to spawn (a Blueprint child of AEchoCharacter with the player's skeleton and a look). Required. */
	UPROPERTY(EditDefaultsOnly, Category = "Marginalia") TSubclassOf<AEchoCharacter> EchoClass;

	/** How long the echo lasts, in world seconds. */
	UPROPERTY(EditDefaultsOnly, Category = "Marginalia", meta = (ClampMin = "0.5")) float Duration = 4.f;

	/** Margin given back if the echo survives. Keep it equal to the Margin amount in the cost effect. */
	UPROPERTY(EditDefaultsOnly, Category = "Marginalia", meta = (ClampMin = "0.0")) float MarginRefund = 35.f;

	/** How many of the caster's latest strikes the echo repeats. */
	UPROPERTY(EditDefaultsOnly, Category = "Marginalia", meta = (ClampMin = "1")) int32 ReplayCount = 3;

	/** Only strikes from the last this-many seconds count as "recent". */
	UPROPERTY(EditDefaultsOnly, Category = "Marginalia", meta = (ClampMin = "0.5")) float RecentStrikeWindow = 6.f;

	/** Where the echo appears: this far to the caster's right. */
	UPROPERTY(EditDefaultsOnly, Category = "Marginalia") float SpawnSideOffset = 150.f;

	/** Extra activation seconds at 0 Coherence (falls to 0 at the Coherence threshold). 0 = no delay. */
	UPROPERTY(EditDefaultsOnly, Category = "Marginalia|Coherence", meta = (ClampMin = "0.0")) float MaxLowCoherenceDelay = 0.6f;

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	/** Creates the echo, commits the cost, starts the timer and sends the activation event. Ends the ability on failure. */
	void StartEcho();

	UFUNCTION() void OnCastDelayFinished();
	UFUNCTION() void OnDurationElapsed();
	void HandleEchoDestroyed(AEchoCharacter* DestroyedEcho);

	void SendVerbEvent(const FGameplayTag& EventTag, float Magnitude, const AActor* Target = nullptr) const;
	void RemoveCastTag();

	TWeakObjectPtr<AEchoCharacter> Echo;
	FDelegateHandle EchoDestroyedHandle;

	UPROPERTY() TObjectPtr<UAbilityTask_WaitDelay> CastDelayTask;
	UPROPERTY() TObjectPtr<UAbilityTask_WaitDelay> DurationTask;
	bool bCastTagApplied = false;

	/** Set the moment the cast is decided (expired or destroyed). Guarantees the refund can happen at most once. */
	bool bResolved = false;
};
