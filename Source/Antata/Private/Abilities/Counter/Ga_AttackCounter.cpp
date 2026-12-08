// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Counter/Ga_AttackCounter.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Counter/CounterTags.h"
#include "Abilities/Posture/PostureCombatLibrary.h"
#include "Abilities/Posture/PostureTags.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "GameFramework/RootMotionSource.h"


UGa_AttackCounter::UGa_AttackCounter()
{
	ActivationOwnedTags.AddTag(TAG_State_Counter_Active);
	
	//Whilw the counter is in flight, nothing else can be started. Dropped on success
	// so the follow up is usable at once. Stagger loock comes from the base
	BlockAbilitiesWithTag.AddTag(TAG_Ability_Attack);
	BlockAbilitiesWithTag.AddTag(TAG_Ability_Block);
	BlockAbilitiesWithTag.AddTag(TAG_Ability_Counter);
}


bool UGa_AttackCounter::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	// Same definition of "recovery" as Ga_Block: never during startup/active attack frames.
	return ASC && UPostureCombatLibrary::CanInterruptAttackRecovery(ASC);
}

FVector UGa_AttackCounter::ComputeStepDirection() const
{
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	FVector Dir = Avatar ? Avatar->GetActorForwardVector() : FVector::ForwardVector;
	Dir.Z = 0.0;
	return Dir.GetSafeNormal();
}

void UGa_AttackCounter::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	const AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!ASC || !World || !Avatar || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Take over from a guard / attack recovery only now that validation and commit have succeeded.
	FGameplayTagContainer TakeOver;
	TakeOver.AddTag(TAG_Ability_Attack);
	TakeOver.AddTag(TAG_Ability_Block);
	ASC->CancelAbilities(&TakeOver, nullptr, this);

	ActivationTime = World->GetTimeSeconds();
	bResolved = false;
	StepStartLocation = Avatar->GetActorLocation();

	// The dedicated counter movement.
	const FVector StepDir = ComputeStepDirection();
	if (StepStrength > 0.f && StepDuration > 0.f && !StepDir.IsNearlyZero())
	{
		StepTask = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
			this, NAME_None, StepDir, StepStrength, StepDuration,
			/*bIsAdditive*/ false, /*StrengthOverTime*/ nullptr,
			ERootMotionFinishVelocityMode::SetVelocity, FVector::ZeroVector, /*ClampVelocityOnFinish*/ 0.f,
			/*bEnableGravity*/ true);
		if (StepTask) { StepTask->ReadyForActivation(); }
	}

	if (CounterMontage)
	{
		if (UAbilityTask_PlayMontageAndWait* Montage = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, CounterMontage))
		{
			Montage->ReadyForActivation();
		}
	}

	if (!StartPhaseTimer(WindowStart + WindowDuration + RecoveryDuration))
	{
		UE_LOG(LogPosture, Error, TEXT("%s could not create its end timer; ending immediately."), *GetNameSafe(this));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	}
}

bool UGa_AttackCounter::StartPhaseTimer(float Duration)
{
	UWorld* World = GetWorld();
	if (!World) { return false; }

	if (PhaseTimer) { PhaseTimer->EndTask(); PhaseTimer = nullptr; }

	const float SafeDuration = FMath::Max(Duration, 0.f);
	PhaseTimer = UAbilityTask_WaitDelay::WaitDelay(this, SafeDuration);
	if (!PhaseTimer) { return false; }

	PhaseEndTime = World->GetTimeSeconds() + SafeDuration;
	PhaseTimer->OnFinish.AddDynamic(this, &UGa_AttackCounter::OnPhaseTimerFinished);
	PhaseTimer->ReadyForActivation();
	return true;
}

void UGa_AttackCounter::OnPhaseTimerFinished()
{
	UWorld* World = GetWorld();
	if (!IsActive() || !World) { return; }

	// Stale-timer guard: the timer was re-armed (counter succeeded) after this one was queued.
	if (World->GetTimeSeconds() < PhaseEndTime - 0.02) { return; }

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

bool UGa_AttackCounter::TryResolveCounter(UAbilitySystemComponent* Attacker, float IncomingPostureDamage, FCounterResolution& OutResolution)
{
	UWorld* World = GetWorld();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!Attacker || !World || !ASC || !IsActive() || bResolved)
	{
		return false;
	}

	// 1) Timing. Too early and too late both fall through to the normal hit/evasion outcome.
	const double Elapsed = World->GetTimeSeconds() - ActivationTime;
	if (Elapsed < WindowStart || Elapsed > WindowStart + WindowDuration)
	{
		UE_LOG(LogPosture, Verbose, TEXT("%s: counter missed on timing (%.3fs into the counter, window %.3f..%.3f)."),
			*GetNameSafe(GetAvatarActorFromActorInfo()), Elapsed, WindowStart, WindowStart + WindowDuration);
		return false;
	}

	// 2) Class-specific geometry (for thrust: facing + a real step toward the attacker).
	if (!ValidateCounter(Attacker))
	{
		UE_LOG(LogPosture, Verbose, TEXT("%s: counter missed on geometry."), *GetNameSafe(GetAvatarActorFromActorInfo()));
		return false;
	}

	// ---- success: one counter per activation ----
	bResolved = true;

	OutResolution.AttackerPostureDamage = FMath::Max(IncomingPostureDamage * AttackerPostureScale, MinAttackerPosture);
	OutResolution.bInterruptAttacker = bInterruptAttacker;

	SetShouldBlockOtherAbilities(false); // the follow-up must be usable immediately
	if (StepTask) { StepTask->EndTask(); StepTask = nullptr; } // stop pushing

	// The Opening: read by the combo's EntryRequirements to pick the follow-up entry node. Removed again in EndAbility.
	ASC->AddLooseGameplayTag(TAG_State_Counter_Opening);
	bOpeningTagApplied = true;

	if (!StartPhaseTimer(OpeningDuration))
	{
		UE_LOG(LogPosture, Error, TEXT("%s could not re-arm its timer for the Opening; ending now."), *GetNameSafe(this));
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
	return true;
}

void UGa_AttackCounter::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Runs once even if EndAbility is reached twice. Every end path (timer, cancel by break/deathblow/combo entry) lands here,
	// so the Opening tag can never outlive the ability.
	if (IsActive())
	{
		if (bOpeningTagApplied)
		{
			if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
			{
				ASC->RemoveLooseGameplayTag(TAG_State_Counter_Opening);
			}
		}
		bOpeningTagApplied = false;
		bResolved = false;
		PhaseTimer = nullptr; // the tasks themselves are ended by Super::EndAbility
		StepTask = nullptr;
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);

}
