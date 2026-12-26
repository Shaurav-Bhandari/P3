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

	/** True when the ability only lasts while its key is down. A buffered press is dropped if the key comes up first. */
	virtual bool IsHoldInput() const { return false; }

	/** True when every press flips it on or off, so two presses that are both still waiting cancel out. */
	virtual bool IsToggleInput() const { return false; }
	
protected:
	// explicit opt-out from stagger lock. gets called from a derived constructor
	void AllowWhilePostureBroken();
};
