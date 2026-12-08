// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemGlobals.h"
#include "AntataAbilitySystemGlobals.generated.h"

class UGameplayEffect;


/**
 * Project-wide ability system singleton (single-player).
 *
 * It owns shared, code-built gameplay assets that must exist exactly once for the whole game. They are real UPROPERTY
 * members of a long-lived object (GC-safe), instead of function-local statics that are rooted by hand.
 */
UCLASS()
class ANTATA_API UAntataAbilitySystemGlobals : public UAbilitySystemGlobals
{
	GENERATED_BODY()
	
public:
	// single call during engine initialization.
	virtual void InitGlobalData() override;
	
	//Typed access.Null when AbilitySystemGlobalsClassName does not point at this class (a configuration error).
	static UAntataAbilitySystemGlobals* TryGet();
	
	/**
	 * Shared instant effect used by the posture system: adds SetByCaller Data.PostureDamage to
	 * UPostureAttributeSet::IncomingPosture. Built on first request (and pre-built in InitGlobalData).
	 */
	UGameplayEffect* GetPostureDamageEffect();

private:
	UGameplayEffect* BuildPostureDamageEffect();

	UPROPERTY(Transient) TObjectPtr<UGameplayEffect> PostureDamageEffect;
};

