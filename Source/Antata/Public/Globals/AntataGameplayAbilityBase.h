// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "AntataGameplayAbilityBase.generated.h"

/**
 * Project-wide base ability.
 *
 * STAGGER LOCK: every ability derived from this class is blocked from activating while the owner has State.PostureBroken.
 * This is the single place that rule lives. An ability that genuinely must run while staggered (the posture break itself,
 * passives, a future death ability) calls AllowWhilePostureBroken() in its constructor, or removes the tag in a Blueprint
 * child's class defaults. The lock blocks activation only; abilities already running are cancelled by Ga_PostureBreak.
 */
UCLASS()
class ANTATA_API UAntataGameplayAbilityBase : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UAntataGameplayAbilityBase();
	
	//Input Tag.
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	FGameplayTag InputTag;
	virtual bool IsHoldInput() const { return false; }
	virtual bool IsToggleInput() const { return false; }
	
protected:
	// explicit opt-out from stagger lock. gets called from a derived constructor
	void AllowWhilePostureBroken();
};
