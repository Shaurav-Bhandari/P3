// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "TimerManager.h"
#include "CombatMeterComponent.generated.h"

class UAbilitySystemComponent;
class UCombatMeterProfile;
struct FGameplayEventData;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnCombatMeterChanged, float /*OldValue*/, float /*NewValue*/);

/**
 * MODULE: combat meter component
 *
 * A 0..Max meter that rises when the player fights with variety and falls when they stop. A full meter starts a
 * short boost state (more outgoing damage). Add this component to the player Blueprint and assign a profile.
 * Design-document names: the meter is Cadence, the boost state is Flow State.
 *
 * It owns ONLY the meter value. It knows nothing about combo abilities, Margin, Coherence or enemies. It only listens
 * to gameplay events on the owner's ability system component:
 *
 *   events in   : the events named by the profile's entries (usually Event.Combat.NodeStarted), plus
 *                 Event.Combat.EncounterEnded
 *   events out  : Event.Combat.MeterChanged, Event.Combat.BoostStarted, Event.Combat.BoostEnded
 *
 * What each part does:
 *  - Gain       : a profile entry turns an event into meter points. Repeats of the same action inside a short window
 *                 are worth less each time, so spamming one attack cannot fill the meter.
 *  - Decay      : after a delay with no gains the meter falls. A world-clock timer, running only while the meter is
 *                 above 0 (the component has no Tick).
 *  - Boost      : a full meter applies UGe_CombatBoost. The boost start and end are detected from the State.Combat.Boosted
 *                 tag changing, which is the only place the boost events are sent from, so expiry and removal behave alike.
 *  - Encounter  : when an encounter ends the meter, the remembered actions and the entry cooldowns are cleared.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class ANTATA_API UCombatMeterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatMeterComponent();

	/** All tuning. Without it the component does nothing (a warning is logged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat Meter")
	TObjectPtr<UCombatMeterProfile> Profile;

	float GetMeterValue() const { return MeterValue; }
	float GetMaxMeterValue() const;
	bool IsBoosted() const { return bBoosted; }

	/**
	 * A combat encounter ended: the meter, the remembered actions and the per-entry cooldowns are cleared.
	 * A boost that is already running is left to expire on its own. Also triggered by Event.Combat.EncounterEnded.
	 */
	UFUNCTION(BlueprintCallable, Category = "Combat Meter")
	void NotifyEncounterEnded();

	/** Fires after the meter value changes (UI, telemetry). */
	FOnCombatMeterChanged OnMeterChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** One remembered action. The key is: which attack set, which node, which event. */
	struct FRecentAction
	{
		TWeakObjectPtr<const UObject> AttackSet;
		int32 Node = INDEX_NONE;
		FGameplayTag Event;
		double Time = 0.0;
	};

	// Gain: an incoming event becomes meter points
	void OnCombatEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);
	void AddMeter(float Amount);
	void SetMeter(float NewValue);

	// Boost state
	void StartBoost();
	void OnBoostTagChanged(const FGameplayTag Tag, int32 NewCount);

	// Decay
	void StartDecayTimer();
	void StopDecayTimer();
	void DecayTick();

	// Outgoing events
	void SendEvent(const FGameplayTag& Tag, float Magnitude) const;

	TWeakObjectPtr<UAbilitySystemComponent> OwnerASC;

	FGameplayTagContainer ListenTags;
	FDelegateHandle CombatEventHandle;
	FDelegateHandle BoostTagHandle;

	TArray<FRecentAction> History;
	TMap<int32, double> LastGainTimeByEntry;

	float MeterValue = 0.f;
	bool bBoosted = false;
	double LastGainTime = -1000.0;

	FTimerHandle DecayTimer;
};
