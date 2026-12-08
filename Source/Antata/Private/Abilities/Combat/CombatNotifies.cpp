// Fill out your copyright notice in the Description page of Project Settings.



#include "Abilities/Combat/CombatNotifies.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Components/SkeletalMeshComponent.h"


static void SendCombatEvent(USkeletalMeshComponent* MeshComp, const UAnimSequenceBase* Animation, const FGameplayTag& Tag, float Magnitude)
{
	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (!Owner || !UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner)) { return; }

	FGameplayEventData Payload;
	Payload.EventTag = Tag;
	Payload.Instigator = Owner;
	Payload.EventMagnitude = Magnitude;
	Payload.OptionalObject = Animation;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Owner, Tag, Payload);
}


void UAnimNotify_AttackHit::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	SendCombatEvent(MeshComp, Animation, TAG_Event_Attack_Hit, DamageScale);
}
 
void UAnimNotifyState_ComboWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	SendCombatEvent(MeshComp, Animation, TAG_Event_Attack_WindowOpen, 0.f);
}
 
void UAnimNotifyState_ComboWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	SendCombatEvent(MeshComp, Animation, TAG_Event_Attack_WindowClose, 0.f);
}