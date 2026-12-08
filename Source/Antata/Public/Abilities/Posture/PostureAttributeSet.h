// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Globals/GlobalAttributeSet.h"
#include "PostureAttributeSet.generated.h"



#define POSTURE_ATTR_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)
/**
 * Posture: 0 = calm, MaxPosture = broken.
 * Never modify Posture directly with a GE; add to IncomingPosture (meta attribute) so clamping and
 * the break event happen in PostGameplayEffectExecute.
 * INIT ORDER: set MaxPosture BEFORE Posture (Posture is clamped to Max).
 */
UCLASS()
class ANTATA_API UPostureAttributeSet : public UGlobalAttributeSet
{
	GENERATED_BODY()
public:
	UPostureAttributeSet();
	UPROPERTY(BlueprintReadOnly, Category="Posture") FGameplayAttributeData Posture;
	POSTURE_ATTR_ACCESSORS(UPostureAttributeSet, Posture);
	
	UPROPERTY(BLueprintReadOnly, Category="Posture") FGameplayAttributeData MaxPosture;
	POSTURE_ATTR_ACCESSORS(UPostureAttributeSet, MaxPosture);
	
	/** Posture recovered per second once the regen delay has passed. */
	UPROPERTY(BlueprintReadOnly, Category="Posture") FGameplayAttributeData PostureRegenRate;
	POSTURE_ATTR_ACCESSORS(UPostureAttributeSet, PostureRegenRate);
	
	/** Meta attribute: posture damage waiting to be applied. Not replicated. */
	UPROPERTY(BlueprintReadOnly, Category = "Posture")
	FGameplayAttributeData IncomingPosture;
	POSTURE_ATTR_ACCESSORS(UPostureAttributeSet, IncomingPosture)
	
	// World time for last posture damage. derives the regeneration delay for posture
	double GetLastPostureDamageTime() const { return LastPostureDamageTime; }
	
	/* ---- Deathblow claim (server only, not replicated) -------------------------------------------
	 * One executioner at a time may own a staggered victim. Check-and-set is atomic on the game thread.
	 * The claim is weak (a destroyed executioner frees it) and is always cleared when the stagger ends.
	 * Methods are const + mutable member because ASC::GetSet<>() only hands out const sets. */
	bool TryClaimDeathblow(const AActor* Executioner) const;
	void ReleaseDeathblowClaim(const AActor* Executioner) const;
	void ClearDeathblowClaim() const { DeathblowClaimant.Reset(); }
	bool HasActiveDeathblowClaim() const { return DeathblowClaimant.IsValid(); }

	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;


private:
	/** Fires Event.Posture.Broken if Posture is at Max and the owner is not already broken. Server only. */
	void CheckPostureBreak(UAbilitySystemComponent& ASC, AActor* Instigator);

	double LastPostureDamageTime = -1000.0;
	mutable TWeakObjectPtr<const AActor> DeathblowClaimant;
};
