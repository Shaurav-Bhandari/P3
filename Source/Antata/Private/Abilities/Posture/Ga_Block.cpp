// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Posture/Ga_Block.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Posture/PostureCombatLibrary.h"
#include "Abilities/Posture/PostureTags.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"


UGa_Block::UGa_Block()
{
	ActivationOwnedTags.AddTag(TAG_State_Blocking);
	//Stagger lock is enforced oonce in gameplayabilitybase file so doesn't need to be repeated here
	//State.Attacking is intentionally not blocked.
	// no cancelAbilitiesWithTag here either as that would cancel the attack in PreActivate, before can commit
	
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(TAG_Ability_Block);
	SetAssetTags(AssetTags);
}

bool UGa_Block::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)) return false;
	
	const UAbilitySystemComponent* AbilitySystemComponent = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!AbilitySystemComponent) return false;
	
	//Guard cancel gate. Attacking is only interruptible while the combo recove4ry window is open
	// any other attacking owner keeps the guard locked out
	return UPostureCombatLibrary::CanInterruptAttackRecovery(AbilitySystemComponent);
}

void UGa_Block::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo();
	if (!AbilitySystemComponent || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	// Guard cancel which is done after commit so that a failed commit never costs the player their attack
	if (AbilitySystemComponent->HasMatchingGameplayTag(TAG_State_Attacking))
	{
		FGameplayTagContainer AttackingTags;
		AttackingTags.AddTag(TAG_Ability_Attack);
		AbilitySystemComponent->CancelAbilities(&AttackingTags, nullptr, this);
	}
	//punishing an unreleased guard
	UAbilityTask_WaitInputRelease* Release = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
	if (!Release)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Release->OnRelease.AddDynamic(this, &UGa_Block::OnInputReleased);
	if (DeflectWindow > 0.f)
	{
		AbilitySystemComponent->AddLooseGameplayTag(TAG_State_Deflecting);
		bDeflectTagApplied = true;
		UAbilityTask_WaitDelay* Delay = UAbilityTask_WaitDelay::WaitDelay(this, DeflectWindow);
		if (Delay)
		{
			Delay->OnFinish.AddDynamic(this, &UGa_Block::OnDeflectWindowEnd);
			Delay->ReadyForActivation();
		}
		else
		{
			RemoveDeflectTag(); //Minimise the runtime bugs like forever on deflect window which breaks the gmae
		}
	}
	//Last on purpose with bTestAlreadyReleased this can end the abilkity synchronously after the tag/Timer exists
	Release->ReadyForActivation();
}

void UGa_Block::OnDeflectWindowEnd()
{
	RemoveDeflectTag();
}

void UGa_Block::OnInputReleased(float TimeHeld)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UGa_Block::RemoveDeflectTag()
{
	if (!bDeflectTagApplied) return;
	bDeflectTagApplied = false;
	if (UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo())
	{
		AbilitySystemComponent->RemoveLooseGameplayTag(TAG_State_Deflecting);
	}
}

void UGa_Block::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	RemoveDeflectTag();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
