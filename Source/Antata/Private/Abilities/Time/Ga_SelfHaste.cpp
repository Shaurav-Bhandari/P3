// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/Ga_SelfHaste.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Time/NS_TimeEffects.h"


UGa_SelfHaste::UGa_SelfHaste()
{
	// Single player game only, same as Ga_Stamina and the combo GAs.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
}

void UGa_SelfHaste::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* AbilitySystemComponent = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	HasteHandle = TimeEffects::ApplySelfHaste(AbilitySystemComponent, HasteScale);
	if (!HasteHandle.IsValid())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (Duration > 0.f)
	{
		// World-timer delay: real time, so the haste is not shortened by the haste itself.
		if (UAbilityTask_WaitDelay* Delay = UAbilityTask_WaitDelay::WaitDelay(this, Duration))
		{
			Delay->OnFinish.AddDynamic(this, &UGa_SelfHaste::OnDurationElapsed);
			Delay->ReadyForActivation();
		}
	}
}

void UGa_SelfHaste::OnDurationElapsed()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_SelfHaste::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Removes through the handle's owning ASC and resets the handle.
	TimeEffects::Remove(HasteHandle);

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}