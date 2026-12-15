// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/Ga_Hold.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Time/CoreVerbTags.h"
#include "Abilities/Time/CoreVerbCueTags.h"
#include "Abilities/Time/NS_VerbCues.h"
// NOTE: use the folder you gave the Phase 1 resource files (they were delivered as Abilities/Temporal/).
#include "Abilities/Temporal/NS_TemporalResources.h"

UGa_Hold::UGa_Hold()
{
	// The numbers from the design: World Slow factor 0.28 (before each target's TimeSense), radius 1500, 3.5 s.
	FieldMode = ETimeFieldMode::WorldSlow;
	Scale = 0.28f;
	Radius = 1500.f;
	Duration = 3.5f;

	// Held for as long as the ability (and so the field) exists.
	ActivationOwnedTags.AddTag(CoreVerbTags::State_Holding.GetTag());
}

void UGa_Hold::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;

	// Enough Coherence: start straight away, exactly as the plain time field does.
	const float Delay = TemporalResources::GetCastDelay(ASC, MaxLowCoherenceDelay);
	if (!ASC || Delay <= UE_KINDA_SMALL_NUMBER)
	{
		Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
		return;
	}

	// Low Coherence: wait first. Nothing is spent and no field exists until the wait is over.
	ASC->AddLooseGameplayTag(CoreVerbTags::State_Casting.GetTag());
	bCastTagApplied = true;
	VerbCues::Add(ASC, CoreVerbCueTags::Casting.GetTag(), GetAvatarActorFromActorInfo());

	CastDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, Delay);
	if (!CastDelayTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	CastDelayTask->OnFinish.AddDynamic(this, &UGa_Hold::OnCastDelayFinished);
	CastDelayTask->ReadyForActivation();
}

void UGa_Hold::OnCastDelayFinished()
{
	RemoveCastTag();

	// The normal start. It re-checks the cost when it commits, so Margin spent during the wait is honored.
	Super::ActivateAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, nullptr);
}

void UGa_Hold::OnFieldStarted(ATimeFieldActor* NewField)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC) return;

	// Tells listeners (enemy AI, telemetry) which verb just started.
	FGameplayEventData Data;
	Data.EventTag = CoreVerbTags::Event_AbilityActivated.GetTag();
	Data.Instigator = GetAvatarActorFromActorInfo();
	Data.Target = NewField;          // the field: enemy AI reads where it is
	Data.InstigatorTags.AddTag(CoreVerbTags::Ability_Hold.GetTag());
	Data.EventMagnitude = Radius;    // and how big it is
	ASC->HandleGameplayEvent(Data.EventTag, &Data);

	// Presentation: a persistent cue for as long as the field lasts (removed in EndAbility).
	VerbCues::Add(ASC, CoreVerbCueTags::Hold.GetTag(), NewField, Radius);
	bHoldCueApplied = true;
}

void UGa_Hold::RemoveCastTag()
{
	if (!bCastTagApplied) return;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(CoreVerbTags::State_Casting.GetTag());
		VerbCues::Remove(ASC, CoreVerbCueTags::Casting.GetTag());
	}
	bCastTagApplied = false;
}

void UGa_Hold::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Cancelled during the wait (or any other end): the casting tag never outlives the ability. The field itself is
	// released by the parent's EndAbility.
	if (bHoldCueApplied)
	{
		VerbCues::Remove(GetAbilitySystemComponentFromActorInfo(), CoreVerbCueTags::Hold.GetTag());
		bHoldCueApplied = false;
	}
	RemoveCastTag();
	CastDelayTask = nullptr;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
