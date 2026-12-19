// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/CombatMeter/Ge_EvadeEffects.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Combat/CombatMeter/CoreCombatStateTags.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"

UGe_Invulnerability::UGe_Invulnerability()
{
	// The duration comes from the caller, like the stamina regen delay effect.
	DurationPolicy = EGameplayEffectDurationType::HasDuration;

	FSetByCallerFloat Seconds;
	Seconds.DataTag = CoreCombatStateTags::Data_InvulnerableSeconds.GetTag();
	DurationMagnitude = FGameplayEffectModifierMagnitude(Seconds);

	// (GEComponents is protected, so it is added here, in the effect's own constructor, as the time effects do.)
	UTargetTagsGameplayEffectComponent* TagComponent =
		CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("InvulnerableTags"));
	FInheritedTagContainer TagChanges;
	TagChanges.Added.AddTag(CoreCombatStateTags::State_Invulnerable.GetTag());
	TagComponent->SetAndApplyTargetTagChanges(TagChanges);
	GEComponents.Add(TagComponent);
}
