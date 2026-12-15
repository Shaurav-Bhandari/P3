// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/Ga_Redaction.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/Time/CoreVerbTags.h"
#include "Abilities/Time/CoreVerbCueTags.h"
#include "Abilities/Time/NS_VerbCues.h"
#include "Abilities/Time/Ge_Heal.h"
#include "Abilities/Time/StateHistoryComponent.h"
#include "Globals/GlobalAttributeSet.h"
// NOTE: use the folder you gave the Phase 1 resource files (they were delivered as Abilities/Temporal/).
#include "Abilities/Temporal/NS_TemporalResources.h"

UGa_Redaction::UGa_Redaction()
{
	// Single player game only, same as Ga_Stamina and the time abilities.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;
}

// ---------------------------------------------------------------------------------------------------------------
// Can it start? (Cost and cooldown are checked by the parent through the effects on the asset.)
// ---------------------------------------------------------------------------------------------------------------

bool UGa_Redaction::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	const UStateHistoryComponent* History = Avatar ? Avatar->FindComponentByClass<UStateHistoryComponent>() : nullptr;
	if (!ASC || !History) return false;

	// Verbs that rewrite the player's own history are locked at 0 Coherence.
	if (TemporalResources::IsCoherenceExhausted(ASC)) return false;

	// The dead cannot rewind.
	if (ASC->GetNumericAttribute(UGlobalAttributeSet::GetHealthAttribute()) <= 0.f) return false;

	// There has to be a recorded moment that far back.
	FStateSnapshot Probe;
	return History->GetSnapshotSecondsAgo(RewindSeconds, Probe);
}

// ---------------------------------------------------------------------------------------------------------------
// Activation, with the optional low-Coherence wait
// ---------------------------------------------------------------------------------------------------------------

void UGa_Redaction::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const float Delay = TemporalResources::GetCastDelay(ASC, MaxLowCoherenceDelay);
	if (Delay <= UE_KINDA_SMALL_NUMBER)
	{
		PerformRewind();
		return;
	}

	// Low Coherence: wait first. Nothing is spent and nothing is moved until the wait is over.
	ASC->AddLooseGameplayTag(CoreVerbTags::State_Casting.GetTag());
	bCastTagApplied = true;
	VerbCues::Add(ASC, CoreVerbCueTags::Casting.GetTag(), GetAvatarActorFromActorInfo());

	CastDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, Delay);
	if (!CastDelayTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	CastDelayTask->OnFinish.AddDynamic(this, &UGa_Redaction::OnCastDelayFinished);
	CastDelayTask->ReadyForActivation();
}

void UGa_Redaction::OnCastDelayFinished()
{
	RemoveCastTag();
	PerformRewind();
}

// ---------------------------------------------------------------------------------------------------------------
// The rewind
// ---------------------------------------------------------------------------------------------------------------

void UGa_Redaction::PerformRewind()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	UStateHistoryComponent* History = Character ? Character->FindComponentByClass<UStateHistoryComponent>() : nullptr;

	auto Fail = [this]()
	{
		// Tell the player it did not happen (presentation only).
		VerbCues::Execute(GetAbilitySystemComponentFromActorInfo(), CoreVerbCueTags::Denied.GetTag(), GetAvatarActorFromActorInfo());
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
	};

	if (!ASC || !Character || !History) { Fail(); return; }

	// Rechecked here because time may have passed (the low-Coherence wait): the player may have died, or lost Coherence.
	if (ASC->GetNumericAttribute(UGlobalAttributeSet::GetHealthAttribute()) <= 0.f) { Fail(); return; }
	if (TemporalResources::IsCoherenceExhausted(ASC)) { Fail(); return; }

	FStateSnapshot Target;
	if (!History->GetSnapshotSecondsAgo(RewindSeconds, Target)) { Fail(); return; }

	const FVector DestinationLocation = Target.Location;
	const FRotator DestinationRotation = bRestoreRotation ? Target.Rotation : Character->GetActorRotation();

	// Test the destination first. TeleportTo also searches for a nearby free spot; if there is none, the rewind fails here,
	// before anything has been spent.
	if (!Character->TeleportTo(DestinationLocation, DestinationRotation, /*bIsATest*/ true, /*bNoCheck*/ false)) { Fail(); return; }

	// Margin and Coherence are spent here, once, together with the cooldown.
	if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo)) { Fail(); return; }

	const FVector Origin = Character->GetActorLocation();
	if (!Character->TeleportTo(DestinationLocation, DestinationRotation, /*bIsATest*/ false, /*bNoCheck*/ false)) { Fail(); return; }

	// Movement state: velocity and mode as they were at that moment.
	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		if (bRestoreVelocity)
		{
			Movement->Velocity = Target.Velocity;
		}
		Movement->SetMovementMode(Target.MovementMode, Target.CustomMovementMode);
	}

	// Heal: never more than MaxHeal, never more than what was lost since the recorded moment, never above MaxHealth.
	const float CurrentHealth = ASC->GetNumericAttribute(UGlobalAttributeSet::GetHealthAttribute());
	const float MaxHealth = ASC->GetNumericAttribute(UGlobalAttributeSet::GetMaxHealthAttribute());
	const float Heal = FMath::Min3(MaxHeal, Target.Health - CurrentHealth, MaxHealth - CurrentHealth);
	float HealApplied = 0.f;
	if (Heal > 0.f)
	{
		const FGameplayEffectSpecHandle HealSpec = ASC->MakeOutgoingSpec(UGe_Heal::StaticClass(), 1.f, ASC->MakeEffectContext());
		if (HealSpec.IsValid())
		{
			HealSpec.Data->SetSetByCallerMagnitude(CoreVerbTags::Data_Heal.GetTag(), Heal);
			ASC->ApplyGameplayEffectSpecToSelf(*HealSpec.Data.Get());
			HealApplied = Heal;
		}
	}

	// The recorded path no longer exists. Start a fresh history, and leave the scar for enemies to read.
	History->ClearHistory();
	History->RecordScar(Origin, Character->GetActorLocation());

	// Presentation: where it left from (the scar) and where it landed.
	VerbCues::Execute(ASC, CoreVerbCueTags::Redaction_Depart.GetTag(), Origin, 0.f, Character);
	VerbCues::Execute(ASC, CoreVerbCueTags::Redaction_Arrive.GetTag(), Character->GetActorLocation(), HealApplied, Character);

	// Announce it: which verb started, and that the rewind happened.
	FGameplayEventData Activated;
	Activated.EventTag = CoreVerbTags::Event_AbilityActivated.GetTag();
	Activated.Instigator = Character;
	Activated.InstigatorTags.AddTag(CoreVerbTags::Ability_Redaction.GetTag());
	Activated.EventMagnitude = 1.f;
	ASC->HandleGameplayEvent(Activated.EventTag, &Activated);

	FGameplayEventData Completed;
	Completed.EventTag = CoreVerbTags::Event_RedactionCompleted.GetTag();
	Completed.Instigator = Character;
	Completed.InstigatorTags.AddTag(CoreVerbTags::Ability_Redaction.GetTag());
	Completed.EventMagnitude = HealApplied;
	ASC->HandleGameplayEvent(Completed.EventTag, &Completed);

	// A short window where the state is visible (effects, enemy reactions), then the ability ends.
	if (RecoverySeconds > UE_KINDA_SMALL_NUMBER)
	{
		ASC->AddLooseGameplayTag(CoreVerbTags::State_Redacting.GetTag());
		bRedactingTagApplied = true;

		RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, RecoverySeconds);
		if (RecoveryTask)
		{
			RecoveryTask->OnFinish.AddDynamic(this, &UGa_Redaction::OnRecoveryFinished);
			RecoveryTask->ReadyForActivation();
			return;
		}
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_Redaction::OnRecoveryFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

// ---------------------------------------------------------------------------------------------------------------
// Cleanup
// ---------------------------------------------------------------------------------------------------------------

void UGa_Redaction::RemoveCastTag()
{
	if (!bCastTagApplied) return;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(CoreVerbTags::State_Casting.GetTag());
		VerbCues::Remove(ASC, CoreVerbCueTags::Casting.GetTag());
	}
	bCastTagApplied = false;
}

void UGa_Redaction::RemoveRedactingTag()
{
	if (!bRedactingTagApplied) return;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(CoreVerbTags::State_Redacting.GetTag());
	}
	bRedactingTagApplied = false;
}

void UGa_Redaction::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// However the ability ends (finished, failed, cancelled during a wait, death), none of its tags outlive it.
	RemoveCastTag();
	RemoveRedactingTag();
	CastDelayTask = nullptr;
	RecoveryTask = nullptr;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
