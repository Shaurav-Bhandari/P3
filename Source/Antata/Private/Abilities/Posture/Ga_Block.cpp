#include "Abilities/Posture/Ga_Block.h"
#include "Abilities/Posture/PostureTags.h"
#include "Abilities/Posture/PostureCombatLibrary.h"
#include "Abilities/Equipment/CombatLoadoutComponent.h"
#include "Abilities/Equipment/EquipmentTags.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"

UGa_Block::UGa_Block()
{
	// Stagger lock (State.PostureBroken) is enforced once in UAntataGameplayAbilityBase, not repeated here.
	// State.Attacking is intentionally NOT blocked here: see CanActivateAbility (guard-cancel gate).
	// No CancelAbilitiesWithTag either: that would cancel the attack in PreActivate, before the commit can fail.
	ActivationOwnedTags.AddTag(TAG_State_Defending); // any defensive resolution in progress (equipment switching is refused meanwhile)
	// State.Blocking is NOT an ActivationOwnedTag: only a sustained guard is "blocking"; a tap parry is not (see ActivateAbility).

	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(TAG_Ability_Block);
	SetAssetTags(AssetTags);
}

bool UGa_Block::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC) { return false; }

	// Guard-cancel gate: attacking is only interruptible while the combo window (recovery) is open.
	// Shared definition (also used by counters) so the two can never drift apart.
	if (!UPostureCombatLibrary::CanInterruptAttackRecovery(ASC)) { return false; }

	// With a loadout, the active configuration must offer a defensive source (empty hands cannot defend).
	const AActor* Avatar = ActorInfo->AvatarActor.Get();
	if (const UCombatLoadoutComponent* Loadout = Avatar ? Avatar->FindComponentByClass<UCombatLoadoutComponent>() : nullptr)
	{
		return Loadout->GetActiveDefenseSource().IsValid();
	}
	return true;
}

void UGa_Block::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// ---- the defensive source, resolved once by the loadout (or the legacy defaults when there is none) ----
	bool bHold = true;
	float Window = DeflectWindow;
	float Recovery = 0.f;
	ActiveDefense = FCombatDefenseConfig();
	if (const AActor* Avatar = GetAvatarActorFromActorInfo())
	{
		if (const UCombatLoadoutComponent* Loadout = Avatar->FindComponentByClass<UCombatLoadoutComponent>())
		{
			const FCombatDefenseSource& Source = Loadout->GetActiveDefenseSource();
			if (!Source.IsValid())
			{
				EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
				return;
			}
			ActiveDefense = *Source.Config;
			bHold = ActiveDefense.bHoldToBlock;
			Window = ActiveDefense.DeflectWindow;
			Recovery = ActiveDefense.RecoveryDuration;
		}
	}

	// Guard-cancel. Done after the commit so a failed commit never costs the player their attack.
	if (ASC->HasMatchingGameplayTag(TAG_State_Attacking))
	{
		FGameplayTagContainer AttackTags;
		AttackTags.AddTag(TAG_Ability_Attack);
		ASC->CancelAbilities(&AttackTags, nullptr, this);
	}

	if (ActiveDefense.DefenseMontage)
	{
		if (UAbilityTask_PlayMontageAndWait* Montage = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, ActiveDefense.DefenseMontage))
		{
			Montage->ReadyForActivation(); // purely visual; the timers below drive the gameplay
		}
	}

	// Sustained guards are "blocking"; a tap parry is not.
	if (bHold)
	{
		ASC->AddLooseGameplayTag(TAG_State_Blocking);
		bBlockTagApplied = true;
	}

	// A guard that can never be released is worse than no guard: if the release listener can't exist, bail out.
	UAbilityTask_WaitInputRelease* Release = nullptr;
	if (bHold)
	{
		Release = UAbilityTask_WaitInputRelease::WaitInputRelease(this, true);
		if (!Release)
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}
		Release->OnRelease.AddDynamic(this, &UGa_Block::OnInputReleased);
	}

	if (Window > 0.f)
	{
		ASC->AddLooseGameplayTag(TAG_State_Deflecting);
		bDeflectTagApplied = true;

		UAbilityTask_WaitDelay* Delay = UAbilityTask_WaitDelay::WaitDelay(this, Window);
		if (Delay)
		{
			Delay->OnFinish.AddDynamic(this, &UGa_Block::OnDeflectWindowEnd);
			Delay->ReadyForActivation();
		}
		else
		{
			RemoveGuardTags(); // never leave an un-expirable deflect window behind
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}
	}

	if (!bHold)
	{
		// Tap parry: the ability lasts the window plus its recovery, whatever the input does.
		UAbilityTask_WaitDelay* End = UAbilityTask_WaitDelay::WaitDelay(this, Window + Recovery);
		if (!End)
		{
			EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
			return;
		}
		End->OnFinish.AddDynamic(this, &UGa_Block::OnParryFinished);
		End->ReadyForActivation();
		return;
	}

	// Last on purpose: with bTestAlreadyReleased this can end the ability synchronously, after the tags/timers exist.
	Release->ReadyForActivation();
}

void UGa_Block::OnDeflectWindowEnd()
{
	if (!bDeflectTagApplied) { return; }
	bDeflectTagApplied = false;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(TAG_State_Deflecting);
	}
}

void UGa_Block::OnInputReleased(float TimeHeld)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_Block::OnParryFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_Block::RemoveGuardTags()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (bDeflectTagApplied)
	{
		bDeflectTagApplied = false;
		if (ASC) { ASC->RemoveLooseGameplayTag(TAG_State_Deflecting); }
	}
	if (bBlockTagApplied)
	{
		bBlockTagApplied = false;
		if (ASC) { ASC->RemoveLooseGameplayTag(TAG_State_Blocking); }
	}
}

void UGa_Block::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	RemoveGuardTags(); // every end path (release, parry finished, cancel by break/attack, failure) funnels through here
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
