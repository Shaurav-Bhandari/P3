#include "Abilities/Equipment/Ga_DefenseOpening.h"
#include "Abilities/Equipment/CombatLoadoutComponent.h"
#include "Abilities/Equipment/EquipmentTags.h"
#include "Abilities/Posture/PostureTags.h"
#include "Abilities/Counter/CounterTags.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"

UGa_DefenseOpening::UGa_DefenseOpening()
{
	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(TAG_Ability_Counter_DefenseOpening); // child of Ability.Counter
	SetAssetTags(AssetTags);

	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = TAG_Event_Posture_Deflected;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

void UGa_DefenseOpening::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();

	// The deflect event is delivered to BOTH fighters. Only the one that did the deflecting (the event's Target) gets an opening.
	if (!Avatar || !ASC || !TriggerEventData || TriggerEventData->Target.Get() != Avatar)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	float Duration = FallbackOpeningDuration;
	if (const UCombatLoadoutComponent* Loadout = Avatar->FindComponentByClass<UCombatLoadoutComponent>())
	{
		const FCombatDefenseSource& Source = Loadout->GetActiveDefenseSource();
		if (Source.IsValid()) { Duration = Source.Config->OpeningDuration; }
	}
	if (Duration <= 0.f || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return;
	}

	ASC->AddLooseGameplayTag(TAG_State_Counter_Opening);
	bTagApplied = true;

	UAbilityTask_WaitDelay* Timer = UAbilityTask_WaitDelay::WaitDelay(this, Duration);
	if (!Timer)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false); // never leave an opening that cannot expire
		return;
	}
	Timer->OnFinish.AddDynamic(this, &UGa_DefenseOpening::OnOpeningElapsed);
	Timer->ReadyForActivation();
}

void UGa_DefenseOpening::OnOpeningElapsed()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_DefenseOpening::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bTagApplied)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(TAG_State_Counter_Opening);
		}
		bTagApplied = false;
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
