// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Posture/StaggerBlow/Ga_StaggerBlow.h"

#include "AbilitySystemGlobals.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Posture/PostureAttributeSet.h"
#include "Abilities/Posture/PostureTags.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"


UGa_StaggerBlow::UGa_StaggerBlow()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ActivationOwnedTags.AddTag(TAG_State_Attacking); // also keeps Ga_Block locked out (no Cancelable window during a deathblow)
	// Stagger lock (State.PostureBroken) is enforced once in UAntataGameplayAbilityBase, not repeated here.

	FGameplayTagContainer AssetTags;
	AssetTags.AddTag(TAG_Ability_StaggerBlow);
	SetAssetTags(AssetTags);

	// An execution is not interruptible by a combo take-over or a guard press. (Own attack/guard are cancelled
	// manually in ActivateAbility, after the claim and commit succeeded; CancelAbilitiesWithTag would fire in PreActivate.)
	BlockAbilitiesWithTag.AddTag(TAG_Ability_Attack);
	BlockAbilitiesWithTag.AddTag(TAG_Ability_Block);
	//BlockAbilitiesWithTag.AddTag(TAG_Ability_Counter);
}

UAbilitySystemComponent* UGa_StaggerBlow::FindBrokenTarget(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
	if (!World) { return nullptr; }

	const FVector Start = Avatar->GetActorLocation();
	const FVector End = Start + Avatar->GetActorForwardVector() * Range;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Deathblow), false, Avatar);
	TArray<FHitResult> Hits;
	World->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, TraceChannel, FCollisionShape::MakeSphere(Radius), Params);

	UAbilitySystemComponent* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (const FHitResult& Hit : Hits)
	{
		const AActor* Actor = Hit.GetActor();
		if (!Actor || Actor == Avatar) { continue; }

		UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
		if (!TargetASC || !TargetASC->HasMatchingGameplayTag(TAG_State_PostureBroken)) { continue; }

		const UPostureAttributeSet* Set = TargetASC->GetSet<UPostureAttributeSet>();
		if (!Set || Set->HasActiveDeathblowClaim()) { continue; } // someone else is already executing this victim

		if (Hit.Distance < BestDistance)
		{
			BestDistance = Hit.Distance;
			Best = TargetASC;
		}
	}
	return Best;
}


bool UGa_StaggerBlow::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)
		&& FindBrokenTarget(ActorInfo) != nullptr;
}

void UGa_StaggerBlow::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	// The target is re-derived here, at activation, never carried over from CanActivateAbility.
	UAbilitySystemComponent* TargetASC = FindBrokenTarget(ActorInfo);
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!TargetASC || !SourceASC)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Atomic check-and-set: of two executioners racing for one victim, exactly one gets past this line.
	const UPostureAttributeSet* Set = TargetASC->GetSet<UPostureAttributeSet>();
	if (!Set || !TargetASC->HasMatchingGameplayTag(TAG_State_PostureBroken) || !Set->TryClaimDeathblow(GetAvatarActorFromActorInfo()))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	ClaimedTarget = TargetASC;

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true); // EndAbility releases the claim
		return;
	}

	//TODO UncommentCounter
	// Now that the execution is certain: drop our own attack / guard / counter.
	FGameplayTagContainer OwnCancel;
	OwnCancel.AddTag(TAG_Ability_Attack);
	OwnCancel.AddTag(TAG_Ability_Block);
	//OwnCancel.AddTag(TAG_Ability_Counter); // a deathblow during a counter's Opening consumes the Opening
	SourceASC->CancelAbilities(&OwnCancel, nullptr, this);

	if (DamageEffectClass)
	{
		FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(DamageEffectClass, GetAbilityLevel());
		if (FGameplayEffectSpec* Spec = SpecHandle.Data.Get())
		{
			Spec->SetSetByCallerMagnitude(TAG_Data_Damage, Damage);
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec, TargetASC);
		}
	}
	else
	{
		UE_LOG(LogPosture, Warning, TEXT("Ga_Deathblow has no DamageEffectClass: the execution deals no damage."));
	}
	// The victim's stagger is NOT cancelled: it stays held by the claim until this ability ends.

	if (DeathblowMontage)
	{
		if (UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DeathblowMontage))
		{
			Task->OnCompleted.AddDynamic(this, &UGa_StaggerBlow::OnMontageDone);
			Task->OnBlendOut.AddDynamic(this, &UGa_StaggerBlow::OnMontageDone);
			Task->OnInterrupted.AddDynamic(this, &UGa_StaggerBlow::OnMontageDone);
			Task->OnCancelled.AddDynamic(this, &UGa_StaggerBlow::OnMontageDone);
			Task->ReadyForActivation();
			return;
		}
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

void UGa_StaggerBlow::OnMontageDone()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_StaggerBlow::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Every end path (finished, interrupted, cancelled, failed commit, executioner staggered) releases the victim.
	if (UAbilitySystemComponent* Target = ClaimedTarget.Get())
	{
		if (const UPostureAttributeSet* Set = Target->GetSet<UPostureAttributeSet>())
		{
			Set->ReleaseDeathblowClaim(GetAvatarActorFromActorInfo());
		}
	}
	ClaimedTarget.Reset();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
