// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/Ge_FoldEffects.h"

#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "Abilities/Core/CoreVerbTags.h"

UGe_Disoriented::UGe_Disoriented()
{
	// The length comes from the caster, like the invulnerability and stamina regen delay effects.
	DurationPolicy = EGameplayEffectDurationType::HasDuration;

	FSetByCallerFloat Seconds;
	Seconds.DataTag = CoreVerbTags::Data_DisorientSeconds.GetTag();
	DurationMagnitude = FGameplayEffectModifierMagnitude(Seconds);

	// (GEComponents is protected, so it is added here, in the effect's own constructor, as the time effects do.)
	UTargetTagsGameplayEffectComponent* TagComponent =
		CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("DisorientedTags"));
	FInheritedTagContainer TagChanges;
	TagChanges.Added.AddTag(CoreVerbTags::State_Disoriented.GetTag());
	TagComponent->SetAndApplyTargetTagChanges(TagChanges);
	GEComponents.Add(TagComponent);
}
