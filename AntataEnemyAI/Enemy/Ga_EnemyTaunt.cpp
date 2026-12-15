#include "Enemy/Ga_EnemyTaunt.h"
#include "Enemy/EnemyAITags.h"
#include "CoreCombatTags.h"      // TAG_State_Attacking
#include "Enemy/EnemyAIData.h"
#include "Enemy/EnemyBrain.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "GameplayEffect.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/EngineVersionComparison.h"

UGa_EnemyTaunt::UGa_EnemyTaunt()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// Asset tag: lets UGa_ComboBase::CancelOnEntry (Ability.Taunt) cancel us when a counter pattern fires.
#if UE_VERSION_OLD_THAN(5, 5, 0)
	AbilityTags.AddTag(TAG_Ability_Taunt);
#else
	{
		FGameplayTagContainer Asset;
		Asset.AddTag(TAG_Ability_Taunt);
		SetAssetTags(Asset);
	}
#endif

	ActivationOwnedTags.AddTag(TAG_State_Taunting);
	ActivationBlockedTags.AddTag(TAG_State_Attacking);
	ActivationBlockedTags.AddTag(TAG_State_Taunting);
}

void UGa_EnemyTaunt::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UEnemyBrain* Brain = Avatar ? Avatar->FindComponentByClass<UEnemyBrain>() : nullptr;
	const FTauntEntry* Taunt = Brain ? Brain->GetActiveTaunt() : nullptr;
	if (!Taunt || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();

	// Optional self-buff
	bRemoveBuffOnEnd = false;
	if (Taunt->BuffEffect && ASC)
	{
		BuffHandle = ASC->ApplyGameplayEffectToSelf(Taunt->BuffEffect->GetDefaultObject<UGameplayEffect>(), 1.f, ASC->MakeEffectContext());
		bRemoveBuffOnEnd = Taunt->bBuffEndsWithTaunt;
	}

	// Cosmetics: cue (VFX/SFX hooks in BP) + bark
	if (ASC) ASC->ExecuteGameplayCue(TAG_Cue_Enemy_Taunt);
	if (Taunt->Bark) UGameplayStatics::PlaySoundAtLocation(Avatar, Taunt->Bark, Avatar->GetActorLocation());

	// Duration source: montage if set, otherwise a fixed delay.
	if (Taunt->Montage)
	{
		UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
			this, NAME_None, Taunt->Montage, Taunt->PlayRate);
		Task->OnCompleted.AddDynamic(this, &UGa_EnemyTaunt::OnMontageDone);
		Task->OnBlendOut.AddDynamic(this, &UGa_EnemyTaunt::OnMontageDone);
		Task->OnInterrupted.AddDynamic(this, &UGa_EnemyTaunt::OnMontageCancelled);
		Task->OnCancelled.AddDynamic(this, &UGa_EnemyTaunt::OnMontageCancelled);
		Task->ReadyForActivation();
	}
	else
	{
		UAbilityTask_WaitDelay* Delay = UAbilityTask_WaitDelay::WaitDelay(this, Taunt->FallbackDuration);
		Delay->OnFinish.AddDynamic(this, &UGa_EnemyTaunt::OnMontageDone);
		Delay->ReadyForActivation();
	}
}

void UGa_EnemyTaunt::OnMontageDone()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_EnemyTaunt::OnMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UGa_EnemyTaunt::EndAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bRemoveBuffOnEnd && BuffHandle.IsValid() && ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		ActorInfo->AbilitySystemComponent->RemoveActiveGameplayEffect(BuffHandle);
	}
	BuffHandle.Invalidate();
	bRemoveBuffOnEnd = false;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
