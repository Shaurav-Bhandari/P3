#include "Abilities/Movement/Ga_Walk.h"

#include "Abilities/Movement/MovementTags.h"

UGa_Walk::UGa_Walk()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(MovementTags::Ability_Movement_Walk);
	SetAssetTags(AssetTags);
	ActivationOwnedTags.AddTag(MovementTags::State_Movement_Walking);
	InputTag = MovementTags::Ability_Movement_Walk;
}

void UGa_Walk::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	}
}

void UGa_Walk::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
