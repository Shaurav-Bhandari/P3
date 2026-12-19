// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/Ge_Heal.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "Abilities/Core/CoreVerbTags.h"

#include "Globals/GlobalAttributeSet.h"

UGe_Heal::UGe_Heal()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat Amount;
	Amount.DataTag = CoreVerbTags::Data_Heal.GetTag();

	FGameplayModifierInfo Mod;
	Mod.Attribute = UGlobalAttributeSet::GetHealthAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Amount);
	Modifiers.Add(Mod);
}
