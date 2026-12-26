#include "Abilities/Movement/Ga_Crouch.h"

#include "Abilities/Movement/MovementTags.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

UGa_Crouch::UGa_Crouch()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(MovementTags::Ability_Movement_Crouch);
	SetAssetTags(AssetTags);

	ActivationOwnedTags.AddTag(MovementTags::State_Movement_Crouching);
	ActivationBlockedTags.AddTag(MovementTags::State_Movement_Parkour);
	CancelAbilitiesWithTag.AddTag(MovementTags::Ability_Movement_Sprint);
	InputTag = MovementTags::Ability_Movement_Crouch;
}

bool UGa_Crouch::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)) return false;
	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Character && (Character->bIsCrouched || Character->CanCrouch());
}

void UGa_Crouch::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacter* Character = GetCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	bStandRequested = false;
	Character->Crouch();
}

void UGa_Crouch::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(StandPollHandle);
	bStandRequested = false;
	if (ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr) Character->UnCrouch();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UGa_Crouch::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputPressed(Handle, ActorInfo, ActivationInfo);
	if (bStandRequested) CancelStandRequest();
	else if (bToggle) RequestStand();
}

void UGa_Crouch::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::InputReleased(Handle, ActorInfo, ActivationInfo);
	if (!bToggle) RequestStand();
}

void UGa_Crouch::RequestStand()
{
	ACharacter* Character = GetCharacter();
	UWorld* World = GetWorld();
	if (!Character || !World)
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
		return;
	}
	bStandRequested = true;
	Character->UnCrouch();
	World->GetTimerManager().SetTimer(StandPollHandle, this, &UGa_Crouch::PollStand, StandPollInterval, true);
}

void UGa_Crouch::CancelStandRequest()
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(StandPollHandle);
	bStandRequested = false;
	if (ACharacter* Character = GetCharacter()) Character->Crouch();
}

void UGa_Crouch::PollStand()
{
	const ACharacter* Character = GetCharacter();
	if (!Character || !Character->bIsCrouched)
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

ACharacter* UGa_Crouch::GetCharacter() const
{
	return Cast<ACharacter>(GetAvatarActorFromActorInfo());
}
