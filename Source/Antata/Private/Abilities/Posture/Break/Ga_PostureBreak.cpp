// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Posture/Break/Ga_PostureBreak.h"

#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Posture/PostureAttributeSet.h"
#include "Abilities/Posture/PostureTags.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"


UGa_PostureBreak::UGa_PostureBreak()
{
	ActivationOwnedTags.AddTag(TAG_State_PostureBroken);
	
	// The ability that creates this stagger must never be locked out by the stagger lock in the ability base.
	AllowWhilePostureBroken();
	
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(TAG_Ability_PostureBreak);
	SetAssetTags(AssetTags);
	
	// Interrupt whatever the victim was doing. Deathblow is included so a staggered EXECUTIONER drops its execution through
	// the normal cancel path (EndAbility releases the victim's claim); this is not invulnerability. Counter is included so
	// a staggered defender loses its counter and its Opening. This ability's own tag (Ability.PostureBreak) is in none of
	// these lists, and CancelAbilities ignores the requesting ability, so the break can never cancel itself.
	CancelAbilitiesWithTag.AddTag(TAG_Ability_Attack);
	CancelAbilitiesWithTag.AddTag(TAG_Ability_Block);
	CancelAbilitiesWithTag.AddTag(TAG_Ability_Deathblow);
	CancelAbilitiesWithTag.AddTag(TAG_Ability_StaggerBlow);
	//CancelAbilitiesWithTag.AddTag(TAG_Ability_Counter);

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = TAG_Event_Posture_Broken;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}


void UGa_PostureBreak::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!GetAbilitySystemComponentFromActorInfo() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	ClaimExtensionElapsed = 0.f;

	if (BreakMontage)
	{
		if (UAbilityTask_PlayMontageAndWait* Montage = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, BreakMontage))	
		{
			Montage->ReadyForActivation(); // stagger length is driven by breakDuration not montage
		}
	}

	if (!StartBreakTimer(BreakDuration))
	{
		//No timer setup and nothing will end this stagger. failsafe instead of some crashes
		//only for debug
		UE_LOG(LogPosture, Error, TEXT("Ga_PostureBreak could not create its timer; ending stagger immediately."));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}


bool UGa_PostureBreak::StartBreakTimer(float Duration)
{
	UAbilityTask_WaitDelay* Delay  = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(Duration, 0.f));
	if (!Delay) return false;
	Delay->OnFinish.AddDynamic(this, &UGa_PostureBreak::OnBreakFinished);
	Delay->ReadyForActivation();
	return true;
}

void UGa_PostureBreak::OnBreakFinished()
{
	if (!IsActive()) return;
	
	// Deathblow owns the victim. hold it till te releases or the dead claimant frees it
	UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo();
	const UPostureAttributeSet* Set = AbilitySystemComponent ? AbilitySystemComponent->GetSet<UPostureAttributeSet>() : nullptr;
	if (Set && Set->HasActiveDeathblowClaim() && ClaimExtensionElapsed < MaxClaimExtension)
	{
		ClaimExtensionElapsed += ClaimPollInterval;
		if (StartBreakTimer(ClaimPollInterval)) { return; }
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}


void UGa_PostureBreak::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// IsActive() makes cleanup run once even if EndAbility is reached twice (timer + cancel in the same frame).
	if (IsActive())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			if (const UPostureAttributeSet* Set = ASC->GetSet<UPostureAttributeSet>())
			{
				Set->ClearDeathblowClaim(); // a claim never outlives the stagger it was made on
			}
			// Recover. Runs on every end path (timer, cancel, death); harmless when the owner is dying.
			ASC->SetNumericAttributeBase(UPostureAttributeSet::GetPostureAttribute(), 0.f);
		}
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
