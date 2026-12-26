// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/Ga_ComboBase.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Abilities/Tasks/AbilityTask_WaitInputPress.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameplayEffect.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Combat/CombatMeter/CoreCombatMeterTags.h"
#include "Abilities/Equipment/CombatLoadoutComponent.h"

#include "Logs.h"

DEFINE_LOG_CATEGORY(LogAntataGAS);

namespace
{
	/** Tells the owner's ASC about a combat action (the combat meter, telemetry). The payload carries what a listener needs to tell actions apart. */
	void SendComboEvent(UAbilitySystemComponent* ASC, const AActor* Avatar, const FGameplayTag& EventTag, const UObject* AttackSet, int32 NodeIndex, const FGameplayTagContainer& NodeTags, const AActor* Target)
	{
		if (!ASC) { return; }

		FGameplayEventData Data;
		Data.EventTag = EventTag;
		Data.Instigator = Avatar;
		Data.Target = Target;
		Data.OptionalObject = AttackSet;                            // which attack set
		Data.EventMagnitude = static_cast<float>(NodeIndex);        // which node in it
		Data.InstigatorTags = NodeTags;                             // the node's GrantedTags (e.g. State.Combat.Finisher)
		ASC->HandleGameplayEvent(EventTag, &Data);
	}
}


UGa_ComboBase::UGa_ComboBase()
{
	// State lives on the instance
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ActivationOwnedTags.AddTag(TAG_State_Attacking);
}

/* ================================================================== */
/* Activation                                                         */
/* ================================================================== */
bool UGa_ComboBase::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const UAbilitySystemComponent* AbilitySystemComponent = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	UAttackSetData* ResolvedAttackSet = ResolveAttackSet(ActorInfo);
	if (!AbilitySystemComponent || !ResolvedAttackSet)
	{
		return false;
	}
	FGameplayTagContainer Tags;
	AbilitySystemComponent->GetOwnedGameplayTags(Tags);
	const int32 Entry = ResolvedAttackSet->FindEntry(Tags);
	const bool bCanActivate = ResolvedAttackSet->Nodes.IsValidIndex(Entry) && CanAffordNode(ResolvedAttackSet->Nodes[Entry], AbilitySystemComponent);
	UE_LOG(LogAntataGAS, Verbose, TEXT("CanActivate entry=%d result=%d"), Entry, bCanActivate);
	return bCanActivate;
}

void UGa_ComboBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ActiveAttackSet = ResolveAttackSet(ActorInfo);

	// 1) Choose the entry node from the tags as they are NOW (e.g. Combo.Light.2 from a running light combo)...
	FGameplayTagContainer Tags;
	UAbilitySystemComponent* AbilitySystemComponent = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!AbilitySystemComponent || !AttackSet)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	AbilitySystemComponent->GetOwnedGameplayTags(Tags);
	const int32 Entry = ActiveAttackSet->FindEntry(Tags);
	if (!ActiveAttackSet->Nodes.IsValidIndex(Entry))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
 
	// 2) ...then cancel the ability we are taking over from.
	if (!CancelOnEntry.IsEmpty())
	{
		AbilitySystemComponent->CancelAbilities(&CancelOnEntry, nullptr, this);
	}
 
	ListenForEvent(TAG_Event_Attack_Hit, true, false);
	ListenForEvent(TAG_Event_Attack_WindowOpen, false, true);
	ListenForEvent(TAG_Event_Attack_WindowClose, false, false);
	ListenForInput();
 
	StartNode(Entry);

}

void UGa_ComboBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ClearNodeState();
	CurrentNode = INDEX_NONE;
	bInputBuffered = false;
	MontageTask = nullptr;
	CurrentMontage = nullptr;
	ActiveAttackSet = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

/* ================================================================== */
/* Node flow                                                          */
/* ================================================================== */
void UGa_ComboBase::StartNode(int32 NodeIndex)
{
	if (!ActiveAttackSet || !ActiveAttackSet->Nodes.IsValidIndex(NodeIndex))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	
	const FAttackNode& Node = ActiveAttackSet->Nodes[NodeIndex];
	
	ClearNodeState();
	CurrentNode = NodeIndex;
	bInputBuffered = false;      // the buffered press was consumed by this transition
 
	PayNodeCost(Node);
 
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		AppliedNodeTags = Node.GrantedTags;
		if (!AppliedNodeTags.IsEmpty()) { ASC->AddLooseGameplayTags(AppliedNodeTags); }
	}
 
	if (!PlayNodeMontage(Node))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	OnNodeStarted(NodeIndex, Node);
	SendComboEvent(GetAbilitySystemComponentFromActorInfo(), GetAvatarActorFromActorInfo(), CoreCombatMeterTags::Event_NodeStarted.GetTag(), ActiveAttackSet, NodeIndex, Node.GrantedTags, nullptr);
}

bool UGa_ComboBase::PlayNodeMontage(const FAttackNode& Node)
{
	if (!Node.AnimMontage)
	{
		return false;
	}
	
	UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->AnimInstance.Get() : nullptr;
	// Same montage, different section: jump instead of restarting (single-montage combos).
	if (MontageTask && AnimInstance && Node.AnimMontage == CurrentMontage
		&& !Node.StartSection.IsNone() && AnimInstance->Montage_IsPlaying(Node.AnimMontage))
	{
		AnimInstance->Montage_JumpToSection(Node.StartSection, Node.AnimMontage);
		AnimInstance->Montage_SetPlayRate(Node.AnimMontage, Node.PlayRate);
		return true;
	}
 
	if (MontageTask) { MontageTask->EndTask(); MontageTask = nullptr; }

	CurrentMontage = Node.AnimMontage;
	MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Node.AnimMontage, Node.PlayRate, Node.StartSection);
	if (!MontageTask)
	{
		return false;
	}
	
	MontageTask->OnCompleted.AddDynamic(this, &UGa_ComboBase::OnMontageFinished);
	MontageTask->OnBlendOut.AddDynamic(this, &UGa_ComboBase::OnMontageFinished);
	MontageTask->OnInterrupted.AddDynamic(this, &UGa_ComboBase::OnMontageInterrupted);
	MontageTask->OnCancelled.AddDynamic(this, &UGa_ComboBase::OnMontageInterrupted);
	MontageTask->ReadyForActivation();
	UAnimInstance* AI = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
	return true;

}

void UGa_ComboBase::RequestAdvance()
{
	OnInputPressed(0.f);
}

bool UGa_ComboBase::TryAdvance()
{
	UAbilitySystemComponent* AbilitySystemComponent = GetAbilitySystemComponentFromActorInfo();
	if (!AbilitySystemComponent || !ActiveAttackSet) return false;
	
	FGameplayTagContainer Tags;
	AbilitySystemComponent->GetOwnedGameplayTags(Tags);
	
	const int32 Next = ActiveAttackSet->FindNext(CurrentNode, Tags);
	if ( !ActiveAttackSet->Nodes.IsValidIndex(Next) ||  !CanAffordNode(ActiveAttackSet->Nodes[Next], AbilitySystemComponent)) return false;
	
	StartNode(Next);
	return true;
}

void UGa_ComboBase::ClearNodeState()
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		if (!AppliedNodeTags.IsEmpty()) { ASC->RemoveLooseGameplayTags(AppliedNodeTags); }
		if (bWindowOpen) { ASC->RemoveLooseGameplayTag(TAG_State_Attack_Cancelable); }
	}
	AppliedNodeTags.Reset();
	bWindowOpen = false;
}

/* Input / window */

void UGa_ComboBase::ListenForInput()
{
	// Generic replicated input event: the server instance sees the same presses as the client.
	if (UAbilityTask_WaitInputPress* Task = UAbilityTask_WaitInputPress::WaitInputPress(this, false))
	{
		Task->OnPress.AddDynamic(this, &UGa_ComboBase::OnInputPressed);
		Task->ReadyForActivation();
	}
}

void UGa_ComboBase::OnInputPressed(float TimeWaited)
{
	ListenForInput();

	if (bWindowOpen)
	{
		TryAdvance();
		return;
	}
	bInputBuffered = true;
	BufferedTime = GetWorld()->GetTimeSeconds();
}

void UGa_ComboBase::ListenForEvent(const FGameplayTag& Tag, bool bHit, bool bOpen)
{
	UAbilityTask_WaitGameplayEvent* Task = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, Tag, nullptr, /*OnlyTriggerOnce*/ false, /*OnlyMatchExact*/ true);
	if (!Task) { return; }
 
	if (bHit)       { Task->EventReceived.AddDynamic(this, &UGa_ComboBase::OnHitEvent); }
	else if (bOpen) { Task->EventReceived.AddDynamic(this, &UGa_ComboBase::OnWindowOpen); }
	else            { Task->EventReceived.AddDynamic(this, &UGa_ComboBase::OnWindowClose); }
	Task->ReadyForActivation();
}

void UGa_ComboBase::OnWindowOpen(FGameplayEventData Payload)
{
	if (bWindowOpen || IsStaleWindowEvent(Payload)) { return; }
	bWindowOpen = true;
 
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->AddLooseGameplayTag(TAG_State_Attack_Cancelable);
	}
 
	if (bInputBuffered)
	{
		bInputBuffered = false;
		if ((GetWorld()->GetTimeSeconds() - BufferedTime) <= InputBufferTime)
		{
			TryAdvance();
		}
	}
}

void UGa_ComboBase::OnWindowClose(FGameplayEventData Payload)
{
	if (!bWindowOpen || IsStaleWindowEvent(Payload)) { return; }
	bWindowOpen = false;
 
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(TAG_State_Attack_Cancelable);
	}
}

/* Montage end*/
bool UGa_ComboBase::IsCurrentMontageActive() const
{
	const UAnimInstance* AnimInstance = CurrentActorInfo ? CurrentActorInfo->GetAnimInstance() : nullptr;
	return AnimInstance && CurrentMontage
		&& AnimInstance->Montage_IsPlaying(CurrentMontage)
		&& !AnimInstance->Montage_GetIsStopped(CurrentMontage);
}
 
void UGa_ComboBase::OnMontageFinished()
{
	// A replaced node's montage can report late: ignore if the current node is still playing.
	if (IsCurrentMontageActive()) { return; }
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_ComboBase::OnMontageInterrupted()
{
	if (IsCurrentMontageActive()) { return; }
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

bool UGa_ComboBase::CanAffordNode(const FAttackNode& Node, const UAbilitySystemComponent* ASC) const
{
	if (Node.StaminaCost <= 0.f) { return true; }
	return UGa_Stamina::CanSpendStamina(ASC, FGameStaminaSpendParams(Node.StaminaCost));
}

void UGa_ComboBase::PayNodeCost(const FAttackNode& Node)
{
	if (Node.StaminaCost <= 0.f) { return; }
 
	UGa_Stamina::SpendStamina(GetAbilitySystemComponentFromActorInfo(), FGameStaminaSpendParams(Node.StaminaCost));
}
bool UGa_ComboBase::IsStaleWindowEvent(const FGameplayEventData& Payload) const
{
	const UAnimMontage* Source = Cast<UAnimMontage>(Payload.OptionalObject.Get());
	return Source && Source != CurrentMontage;
}

void UGa_ComboBase::OnHitEvent(FGameplayEventData Payload)
{
	if (!HasAuthority(&CurrentActivationInfo) || !ActiveAttackSet || !ActiveAttackSet->Nodes.IsValidIndex(CurrentNode)) { return; }
 
	AActor* Avatar = GetAvatarActorFromActorInfo();
	UWorld* World = GetWorld();
	if (!Avatar || !World) { return; }
 
	const FAttackNode& Node = ActiveAttackSet->Nodes[CurrentNode];
	const float Scale = FMath::IsNearlyZero(Payload.EventMagnitude) ? 1.f : Payload.EventMagnitude;
 
	const FVector Origin = Avatar->GetActorLocation() + Avatar->GetActorRotation().RotateVector(Node.Trace.Offset);
	const FVector End = Origin + Avatar->GetActorForwardVector() * Node.Trace.Distance;
 
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ComboHitPulse), false, Avatar);
	TArray<FHitResult> Hits;
	World->SweepMultiByChannel(Hits, Origin, End, FQuat::Identity, TraceChannel, FCollisionShape::MakeSphere(Node.Trace.Radius), Params);
 
	TSet<const AActor*> Seen; // one hit per actor per pulse
	for (const FHitResult& Hit : Hits)
	{
		const AActor* Target = Hit.GetActor();
		if (!Target || Seen.Contains(Target)) { continue; }
		Seen.Add(Target);
 
		if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target))
		{
			OnHitTarget(Node, TargetASC, Hit, Scale);
			SendComboEvent(GetAbilitySystemComponentFromActorInfo(), Avatar, CoreCombatMeterTags::Event_HitConfirmed.GetTag(), ActiveAttackSet, CurrentNode, Node.GrantedTags, Target);
		}
	}
}

void UGa_ComboBase::OnHitTarget(const FAttackNode& Node, UAbilitySystemComponent* TargetASC, const FHitResult& Hit, float Scale)
{
	UAbilitySystemComponent* SourceASC =
		GetAbilitySystemComponentFromActorInfo();

	if (!SourceASC || !TargetASC)
	{
		return;
	}

	const FPostureHitResult PostureResult = UPostureCombatLibrary::ProcessHit(
		SourceASC, TargetASC, Node.Damage * Scale, Node.PostureDamage * Scale, PostureRules, Node.AttackClass);

	const TSubclassOf<UGameplayEffect> DamageGE =
		Node.DamageEffectOverride
			? Node.DamageEffectOverride
			: DamageEffectClass;

	if (DamageGE && PostureResult.HealthDamage > 0.f)
	{
		FGameplayEffectSpecHandle SpecHandle =
			MakeOutgoingGameplayEffectSpec(
				DamageGE,
				GetAbilityLevel());

		if (SpecHandle.IsValid())
		{
			FGameplayEffectSpec* Spec = SpecHandle.Data.Get();

			if (Spec)
			{
				Spec->SetSetByCallerMagnitude(
						TAG_Data_Damage,
						PostureResult.HealthDamage);

				Spec->GetContext().AddHitResult(Hit);

				SourceASC->ApplyGameplayEffectSpecToTarget(
					*Spec,
					TargetASC);
			}
		}
	}

	if (PostureResult.bApplyOnHitEffects)
	for (const TSubclassOf<UGameplayEffect>& Extra : Node.OnHitEffects)
	{
		if (!Extra)
		{
			continue;
		}

		FGameplayEffectSpecHandle SpecHandle =
			MakeOutgoingGameplayEffectSpec(
				Extra,
				GetAbilityLevel());

		if (SpecHandle.IsValid())
		{
			FGameplayEffectSpec* Spec = SpecHandle.Data.Get();

			if (Spec)
			{
				Spec->GetContext().AddHitResult(Hit);

				SourceASC->ApplyGameplayEffectSpecToTarget(
					*Spec,
					TargetASC);
			}
		}
	}

}

UAttackSetData* UGa_ComboBase::ResolveAttackSet(const FGameplayAbilityActorInfo* ActorInfo) const
{
	if (bUseLoadoutAttackSet && ActorInfo)
	{
		if (const AActor* Avatar = ActorInfo->AvatarActor.Get())
		{
			if (UCombatLoadoutComponent* Loadout = Avatar->FindComponentByClass<UCombatLoadoutComponent>())
			{
				if (UAttackSetData* LoadoutSet = Loadout->GetActiveAttackSet()) return LoadoutSet;
			}
		}
	}
	return AttackSet;
}
