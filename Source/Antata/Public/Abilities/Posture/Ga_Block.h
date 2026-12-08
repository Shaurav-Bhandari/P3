// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Ga_Block.generated.h"

/**
 * Hold to guard. The first DeflectWindow seconds carry State.Deflecting (perfect guard).
 * Guard-cancel: can start during attack RECOVERY (State.Attack.Cancelable open) and cancels that attack.
 * It can never start during active attack frames. Author the ComboWindow notify state to cover the recovery,
 * and to start after the node's last Event.Attack.Hit notify.
 */

UCLASS()
class ANTATA_API UGa_Block : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UGa_Block();
	UPROPERTY(EditDefaultsOnly, Category = "Block") float DeflectWindow = 0.2f;

protected:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UFUNCTION() void OnDeflectWindowEnd();
	UFUNCTION() void OnInputReleased(float TimeHeld);
	void RemoveDeflectTag();
	bool bDeflectTagApplied = false;
};
