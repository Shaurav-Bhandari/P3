#include "Abilities/Equipment/Ga_EquipmentSwitch.h"
#include "Abilities/Equipment/CombatLoadoutComponent.h"
#include "Abilities/Equipment/EquipmentTags.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Posture/PostureTags.h"
#include "Abilities/Counter/CounterTags.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimMontage.h"

namespace
{
	UCombatLoadoutComponent* FindLoadout(const FGameplayAbilityActorInfo* ActorInfo)
	{
		AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
		return Avatar ? Avatar->FindComponentByClass<UCombatLoadoutComponent>() : nullptr;
	}
}

UGa_EquipmentSwitch::UGa_EquipmentSwitch()
{
	// A switch is a committed action. It cannot start in the middle of combat, and while it runs nothing combat-related can start,
	// so it can never be used as a free guard or a way out of a stagger (the stagger lock in the base class already covers a break).
	ActivationBlockedTags.AddTag(TAG_State_Attacking);          // attack frames, combo recovery, stagger-blow executioner
	ActivationBlockedTags.AddTag(TAG_State_Defending);          // a guard or a parry (including its recovery) is in progress
	ActivationBlockedTags.AddTag(TAG_State_Blocking);
	ActivationBlockedTags.AddTag(TAG_State_Deflecting);
	ActivationBlockedTags.AddTag(TAG_State_Counter_Active);
	ActivationBlockedTags.AddTag(TAG_State_Counter_Opening);    // do not burn a follow-up opportunity
	ActivationBlockedTags.AddTag(TAG_State_Equipment_Switching);

	BlockAbilitiesWithTag.AddTag(TAG_Ability_Attack);
	BlockAbilitiesWithTag.AddTag(TAG_Ability_Block);
	BlockAbilitiesWithTag.AddTag(TAG_Ability_Counter);
	BlockAbilitiesWithTag.AddTag(TAG_Ability_StaggerBlow);
	BlockAbilitiesWithTag.AddTag(TAG_Ability_Equipment_Switch);

	ActivationOwnedTags.AddTag(TAG_State_Equipment_Switching);  // removed by GAS on every end path

	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(TAG_Ability_Equipment_Switch);
	SetAssetTags(AssetTags);
}

bool UGa_EquipmentSwitch::ValidateOperation(const UCombatLoadoutComponent& Loadout) const
{
	switch (Operation)
	{
	case ECombatSwitchOp::CycleMainHand:     return Loadout.CanCycle(ECombatHandSlot::MainHand);
	case ECombatSwitchOp::CycleOffHand:      return Loadout.CanCycle(ECombatHandSlot::OffHand);
	case ECombatSwitchOp::ToggleTwoHandMain: return Loadout.CanToggleGrip(ECombatGripMode::TwoHandMainHand);
	case ECombatSwitchOp::ToggleTwoHandOff:  return Loadout.CanToggleGrip(ECombatGripMode::TwoHandOffHand);
	}
	return false;
}

bool UGa_EquipmentSwitch::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)) { return false; }

	// Rejected up front (no montage, no tag flicker) when there is nothing valid to switch to, or a transition is already running.
	const UCombatLoadoutComponent* Loadout = FindLoadout(ActorInfo);
	return Loadout && !Loadout->IsTransitionActive() && ValidateOperation(*Loadout);
}

void UGa_EquipmentSwitch::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UCombatLoadoutComponent* Loadout = FindLoadout(ActorInfo);
	if (!Loadout || !ValidateOperation(*Loadout) || !Loadout->BeginTransition())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	ActiveLoadout = Loadout;
	bTransitionOpen = true;
	bCommitAttempted = false;
	bCommitSucceeded = false;

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true); // EndAbility closes the transition
		return;
	}

	UAnimMontage* Montage = Loadout->GetSwitchMontage(Operation);
	if (!Montage) { Montage = FallbackMontage; }
	if (!Montage)
	{
		UE_LOG(LogCombatLoadout, Warning, TEXT("%s: no montage for this switch (item data and FallbackMontage are empty); switching immediately."), *GetNameSafe(this));
		TryCommit();
		EndAbility(Handle, ActorInfo, ActivationInfo, true, !bCommitSucceeded);
		return;
	}

	// Listen for the commit notify BEFORE the montage starts, so an event on the first frame is not missed.
	if (UAbilityTask_WaitGameplayEvent* Wait = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, TAG_Event_Equipment_Commit, nullptr, /*OnlyTriggerOnce*/ true, /*OnlyMatchExact*/ true))
	{
		Wait->EventReceived.AddDynamic(this, &UGa_EquipmentSwitch::OnCommitEvent);
		Wait->ReadyForActivation();
	}

	if (UAbilityTask_WaitDelay* Timeout = UAbilityTask_WaitDelay::WaitDelay(this, MaxDuration))
	{
		Timeout->OnFinish.AddDynamic(this, &UGa_EquipmentSwitch::OnTimeout);
		Timeout->ReadyForActivation();
	}

	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage);
	if (!Task)
	{
		UE_LOG(LogCombatLoadout, Warning, TEXT("%s: could not create the montage task; switching immediately."), *GetNameSafe(this));
		TryCommit();
		EndAbility(Handle, ActorInfo, ActivationInfo, true, !bCommitSucceeded);
		return;
	}
	Task->OnCompleted.AddDynamic(this, &UGa_EquipmentSwitch::OnMontageFinished);
	Task->OnBlendOut.AddDynamic(this, &UGa_EquipmentSwitch::OnMontageFinished);
	Task->OnInterrupted.AddDynamic(this, &UGa_EquipmentSwitch::OnMontageInterrupted);
	Task->OnCancelled.AddDynamic(this, &UGa_EquipmentSwitch::OnMontageInterrupted);
	Task->ReadyForActivation();
}

void UGa_EquipmentSwitch::TryCommit()
{
	if (bCommitAttempted) { return; } // exactly one attempt per activation, never a second commit
	bCommitAttempted = true;

	UCombatLoadoutComponent* Loadout = ActiveLoadout.Get();
	if (!Loadout) { return; }

	switch (Operation)
	{
	case ECombatSwitchOp::CycleMainHand:     bCommitSucceeded = Loadout->CommitCycle(ECombatHandSlot::MainHand); break;
	case ECombatSwitchOp::CycleOffHand:      bCommitSucceeded = Loadout->CommitCycle(ECombatHandSlot::OffHand); break;
	case ECombatSwitchOp::ToggleTwoHandMain: bCommitSucceeded = Loadout->CommitToggleGrip(ECombatGripMode::TwoHandMainHand); break;
	case ECombatSwitchOp::ToggleTwoHandOff:  bCommitSucceeded = Loadout->CommitToggleGrip(ECombatGripMode::TwoHandOffHand); break;
	}
	if (!bCommitSucceeded)
	{
		UE_LOG(LogCombatLoadout, Warning, TEXT("%s: the commit was rejected (state changed since the switch started?). Equipment is unchanged."), *GetNameSafe(this));
	}
}

void UGa_EquipmentSwitch::OnCommitEvent(FGameplayEventData Payload)
{
	TryCommit();
}

void UGa_EquipmentSwitch::OnMontageFinished()
{
	if (!bCommitAttempted)
	{
		if (bCommitIfNotifyMissing)
		{
			UE_LOG(LogCombatLoadout, Warning, TEXT("%s: the montage ended without an Equipment Commit notify; committing now. Add the notify to the montage."), *GetNameSafe(this));
			TryCommit();
		}
		else
		{
			UE_LOG(LogCombatLoadout, Warning, TEXT("%s: the montage ended without an Equipment Commit notify; aborting, equipment unchanged."), *GetNameSafe(this));
		}
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, !bCommitSucceeded);
}

void UGa_EquipmentSwitch::OnMontageInterrupted()
{
	// Interrupted before the commit: nothing was changed, so there is nothing to undo. After the commit the state is already final.
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, !bCommitSucceeded);
}

void UGa_EquipmentSwitch::OnTimeout()
{
	if (!IsActive()) { return; }
	if (!bCommitAttempted && bCommitIfNotifyMissing) { TryCommit(); }
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, !bCommitSucceeded);
}

void UGa_EquipmentSwitch::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Every end path (finished, interrupted, cancelled by a break, failed activation) closes the transition exactly once.
	if (bTransitionOpen)
	{
		if (UCombatLoadoutComponent* Loadout = ActiveLoadout.Get()) { Loadout->EndTransition(); }
		bTransitionOpen = false;
	}
	ActiveLoadout.Reset();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

/* ---- the four concrete operations: nothing but the operation and (optionally) their own montages/inputs in Blueprint ---- */
UGa_CycleMainHand::UGa_CycleMainHand()       { Operation = ECombatSwitchOp::CycleMainHand; }
UGa_CycleOffHand::UGa_CycleOffHand()         { Operation = ECombatSwitchOp::CycleOffHand; }
UGa_ToggleTwoHandMain::UGa_ToggleTwoHandMain() { Operation = ECombatSwitchOp::ToggleTwoHandMain; }
UGa_ToggleTwoHandOff::UGa_ToggleTwoHandOff()   { Operation = ECombatSwitchOp::ToggleTwoHandOff; }
