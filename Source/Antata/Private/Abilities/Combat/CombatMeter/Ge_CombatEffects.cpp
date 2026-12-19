// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/CombatMeter/Ge_CombatEffects.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Combat/CombatMeter/CoreCombatMeterTags.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Globals/GlobalAttributeSet.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"

// Damage

UGeMMC_Damage::UGeMMC_Damage()
{
	// Source capture, snapshot at spec creation: the multiplier in force when the hit landed is the one that counts.
	AttackPowerDef = FGameplayEffectAttributeCaptureDefinition(
		UGlobalAttributeSet::GetAttackPowerAttribute(), EGameplayEffectAttributeCaptureSource::Source, /*bSnapshot*/ true);

	if (RelevantAttributesToCapture.IsEmpty())
	{
		RelevantAttributesToCapture.Add(AttackPowerDef);
	}
}

float UGeMMC_Damage::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const
{
	const float Base = Spec.GetSetByCallerMagnitude(TAG_Data_Damage.GetTag(), /*bWarnIfNotFound*/ false, 0.f);

	FAggregatorEvaluateParameters Params;
	Params.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	Params.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	// If the capture fails (a source without the attribute set), AttackPower stays 1: no change to the damage.
	float AttackPower = 1.f;
	GetCapturedAttributeMagnitude(AttackPowerDef, Spec, Params, AttackPower);

	return FMath::Max(0.f, Base) * FMath::Max(0.f, AttackPower);
}

UGe_Damage::UGe_Damage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FCustomCalculationBasedFloat Custom;
	Custom.CalculationClassMagnitude = UGeMMC_Damage::StaticClass();

	FGameplayModifierInfo Mod;
	Mod.Attribute = UGlobalAttributeSet::GetPendingDamageAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Custom);
	Modifiers.Add(Mod);
}

// Combat boost (applied by the combat meter component)

UGe_CombatBoost::UGe_CombatBoost()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(CombatBoost::Duration));

	FGameplayModifierInfo Mod;
	Mod.Attribute = UGlobalAttributeSet::GetAttackPowerAttribute();
	Mod.ModifierOp = EGameplayModOp::MultiplyCompound;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(CombatBoost::DamageMultiplier));
	Modifiers.Add(Mod);

	// (GEComponents is protected, so it is added here, in the effect's own constructor, as the time effects do.)
	UTargetTagsGameplayEffectComponent* TagComponent =
		CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("CombatBoostTags"));
	FInheritedTagContainer TagChanges;
	TagChanges.Added.AddTag(CoreCombatMeterTags::State_Boosted.GetTag());
	TagComponent->SetAndApplyTargetTagChanges(TagChanges);
	GEComponents.Add(TagComponent);
}
