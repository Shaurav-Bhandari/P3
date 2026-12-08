 // Fill out your copyright notice in the Description page of Project Settings.


#include "Globals/AntataGameplayAbilityBase.h"

#include "Abilities/Posture/PostureTags.h"


 UAntataGameplayAbilityBase::UAntataGameplayAbilityBase()
{
	//set Instancing Policy. Has three types: NotInstanced, InstancedPerActor, InstancedPerExecution
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	// Stagger lock: nothing activates while the owner is posture-broken. Derived classes opt out with AllowWhilePostureBroken().
	ActivationBlockedTags.AddTag(TAG_State_PostureBroken);
}

 void UAntataGameplayAbilityBase::AllowWhilePostureBroken()
 {
	 ActivationBlockedTags.RemoveTag(TAG_State_PostureBroken);
 }
