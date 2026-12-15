// Fill out your copyright notice in the Description page of Project Settings.
/** Single-player only: attributes are not replicated. No ReplicatedUsing / OnRep / GetLifetimeReplicatedProps anywhere in this class. */

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Time/TimeDilationUtils.h"
#include "GlobalAttributeSet.generated.h"

class AActor;
class AController;


// This macro generates getter, setter, and init functions for each attribute.
// Without it, you'd write 4 boilerplate functions per attribute by hand.
#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
    GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
    GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
    GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
    GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)


/**
 *
 */
UCLASS()
class ANTATA_API UGlobalAttributeSet : public UAttributeSet
{
	GENERATED_BODY()
public:
	UGlobalAttributeSet();
	
	UPROPERTY(BlueprintReadOnly, Category="Vitals")
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, Health)
	
	UPROPERTY(BlueprintReadOnly, Category="Vitals")
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, MaxHealth)
	
	UPROPERTY(BlueprintReadOnly, Category="Vitals")
	FGameplayAttributeData Stamina;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, Stamina)
	
	UPROPERTY(BlueprintReadOnly, Category="Vitals")
	FGameplayAttributeData MaxStamina;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, MaxStamina)
	
	 
	UPROPERTY(BlueprintReadOnly, Category = "Attributes")
	FGameplayAttributeData MoveSpeed;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, MoveSpeed)

	
	// --- Meta Attributes (not replicated) ---

	/** Transient damage value used in the damage pipeline. Not replicated. */
	UPROPERTY(BlueprintReadOnly, Category = "Meta")
	FGameplayAttributeData PendingDamage;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, PendingDamage)

	UPROPERTY(BlueprintReadOnly, Category = "Stamina")
	FGameplayAttributeData StaminaRegenRate;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, StaminaRegenRate)
	
	/** Scales regen. 1 = normal, 0 = none. Buffs/debuffs modify this. */
    UPROPERTY(BlueprintReadOnly, Category = "Stamina")
    FGameplayAttributeData StaminaRegenMultiplier;
    ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, StaminaRegenMultiplier)
	
	
	// --- Rewind FP (formerly Focus) ---
	// PLANNED time-rewind cost / gated resource. The attributes and the gate below are kept as they are; the gain pipeline
	// (URewindGain, RewindFP::Gain, RewindGainTable) is not implemented yet. It stays a separate, event-driven,
	// combat-earned resource and is never merged with Margin.
 
	/**
	 * Resource spent on rewinding. NO passive regeneration: it is meant to rise only through a future gain path
	 * (aggressive play), always scaled by RewindGainMultiplier.
	 */
	UPROPERTY(BlueprintReadOnly, Category="Rewind")
	FGameplayAttributeData RewindFP;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, RewindFP)
 
	UPROPERTY(BlueprintReadOnly, Category="Rewind")
	FGameplayAttributeData MaxRewindFP;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, MaxRewindFP)
 
	/** Scales FP GAINS only, never spends. 1 = normal, 0 = no gain. Buffs/debuffs modify this. */
	UPROPERTY(BlueprintReadOnly, Category="Rewind")
	FGameplayAttributeData RewindGainMultiplier;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, RewindGainMultiplier)
 
	// --- Posture (Sekiro style) ---
 
	/** Fills from incoming posture damage and recovers after a delay. Reaching MaxPosture is a posture break. */
	UPROPERTY(BlueprintReadOnly, Category="Posture")
	FGameplayAttributeData Posture;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, Posture)
 
	UPROPERTY(BlueprintReadOnly, Category="Posture")
	FGameplayAttributeData MaxPosture;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, MaxPosture)
 
	
	// --- Temporal resources (see Abilities/Temporal/Ge_TemporalResources.h for the rules) ---

	/** Spent by Hold / Redaction / Marginalia / Fold. Regenerates through UGe_MarginRegen. */
	UPROPERTY(BlueprintReadOnly, Category="Temporal")
	FGameplayAttributeData Margin;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, Margin)

	UPROPERTY(BlueprintReadOnly, Category="Temporal")
	FGameplayAttributeData MaxMargin;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, MaxMargin)

	/** Margin regenerated per second. Read by UGeMMC_MarginRegen. */
	UPROPERTY(BlueprintReadOnly, Category="Temporal")
	FGameplayAttributeData MarginRegenRate;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, MarginRegenRate)

	/** Consistency of the player's own story. No regen; reset when a combat encounter ends. */
	UPROPERTY(BlueprintReadOnly, Category="Temporal")
	FGameplayAttributeData Coherence;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, Coherence)

	UPROPERTY(BlueprintReadOnly, Category="Temporal")
	FGameplayAttributeData MaxCoherence;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, MaxCoherence)

	
	//Damage Funcs:
	
	//Armour system to manipulate damage taken based on buff and so forth
	UPROPERTY(BlueprintReadOnly, Category="Defense")
	FGameplayAttributeData Armor;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, Armor)
	
	//Incoming damage multiplier based on character game state. 1 =  normal damage taken; >1 = the character is debuffed/vulnerable; <1 = sheilded/taken some form of damage reduction
	UPROPERTY(BlueprintReadOnly, Category="Defense")
	FGameplayAttributeData DamageTakenMultiplier;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, DamageTakenMultiplier)
	
	//Outgoing DMG scaling
	UPROPERTY(BlueprintReadOnly, Category="Offense")
	FGameplayAttributeData AttackPower;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, AttackPower)
	
	//Critical hit rate.
	UPROPERTY(BlueprintReadOnly, Category="Offense")
	FGameplayAttributeData CritRate;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, CritRate)
	
	UPROPERTY(BlueprintReadOnly, Category="Offense")
	FGameplayAttributeData CritDamage;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, CritDamage)
	
	// --- Time ---
 
	/**
	 * Local time scale of the owning avatar (drives AActor::CustomTimeDilation). 1 = normal.
	 * Time GEs modify this with MultiplyCompound (Time Stop with Override), so overlapping effects multiply and expire cleanly.
	 */
	UPROPERTY(BlueprintReadOnly, Category="Time")
	FGameplayAttributeData TimeScale;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, TimeScale)
	
	
	/*
	 * determine how strong an opponent will detect the gadbadi in time
	 * Player = 0(initiator), grunts = < 0.4 elite < 0.7 bosses < 0.9 and some bosses are immune to it
	 */
	UPROPERTY(BlueprintReadOnly, Category="Time")
	FGameplayAttributeData TimeSense;
	ATTRIBUTE_ACCESSORS(UGlobalAttributeSet, TimeSense)
	
	
	// re-arm posture break. used to exit the stunned state after posture break
	void ClearPostureBreakLatch() const { bPostureBreakLatched = false; }
	
	
	/** Pushes TimeScale to the avatar and its controller. Safe to call repeatedly. */
	void ApplyTimeScaleToAvatar();
	
	// --- Overrides ---
	/**
	 * Called before an attribute's value is changed.
	 * Use this for clamping — the value hasn't been committed yet.
	 */
	virtual void PreAttributeChange(
		const FGameplayAttribute& Attribute, float& NewValue) override;

	/** Fires for every committed change, incl. aggregator re-evaluation when a duration GE expires. */
	virtual void PostAttributeChange(
		const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
 
	/**
	 * Runs before an effect modifies an attribute. Meant to block any increase of RewindFP that does not come from URewindGain,
	 * so abilities and effects cannot raise it behind the single RewindFP::Gain path. The URewindGain check is disabled
	 * (see the .cpp) until that class exists.
	 */
	virtual bool PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data) override;
	/**
	 * Called after a Gameplay Effect executes.
	 * This is your damage pipeline — process PendingDamage here.
	 */
	virtual void PostGameplayEffectExecute(
		const FGameplayEffectModCallbackData& Data) override;
private:
	float LastStaminaSpendTime = -1000.f;

	/** What ApplyTimeScaleToAvatar last dilated, so it can be released if the avatar changes. */
	TWeakObjectPtr<AActor> DilatedAvatar;
	TWeakObjectPtr<AController> DilatedController;
	FAttachedTimeDilation DilatedAttachments;
	
	/** True while a URewindGain executes, so PostAttributeChange can tell an allowed RewindFP rise from a stray one. */
	bool bRewindGainInProgress = false;
 
	/** Emits Event.Posture.Break once posture reaches max, from PostGameplayEffectExecute. (Declared, not implemented: Posture is not built.) */
	void TryEmitPostureBreak(const FGameplayEffectModCallbackData& Data);
 
	/** True from the moment a break is emitted until UGa_Posture ends it. Stops a second break while one is in progress. */
	mutable bool bPostureBreakLatched = false;	

};
