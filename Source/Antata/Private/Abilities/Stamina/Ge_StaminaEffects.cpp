// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Stamina/Ge_StaminaEffects.h"

#include "Abilities/Stamina/CoreStaminaTags.h"
#include "GameplayEffectComponents/TargetTagRequirementsGameplayEffectComponent.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "Globals/GlobalAttributeSet.h"

namespace 
{
	/** Builds a SetByCaller magnitude keyed on the given tag. */
	FGameplayEffectModifierMagnitude MakeSetByCaller(const FGameplayTag& Tag)
	{
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = Tag;
		return FGameplayEffectModifierMagnitude(SetByCaller);
	}
	/** Configures a component to grant the tag while the effect is active. (GEComponents is protected, so callers add it.) */
	UTargetTagsGameplayEffectComponent* ConfigureGrantedTag(UTargetTagsGameplayEffectComponent* Component, const FGameplayTag& Tag)
	{
		FInheritedTagContainer TagChanges;
		TagChanges.Added.AddTag(Tag);
		Component->SetAndApplyTargetTagChanges(TagChanges);
		return Component;
	}

}

//Stamina MMCs follow the owner's time

UGeMMC_StaminaTimeScaled::UGeMMC_StaminaTimeScaled()
{
	TimeScaleDef = FGameplayEffectAttributeCaptureDefinition(
		UGlobalAttributeSet::GetTimeScaleAttribute(), EGameplayEffectAttributeCaptureSource::Target, /*bSnapshot*/ false);

	RelevantAttributesToCapture.Add(TimeScaleDef);
}

float UGeMMC_StaminaTimeScaled::GetTimeScale(const FGameplayEffectSpec& Spec) const
{
	FAggregatorEvaluateParameters Params;
	Params.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	Params.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	float TimeScale = 1.f;
	GetCapturedAttributeMagnitude(TimeScaleDef, Spec, Params, TimeScale);
	return FMath::Max(0.f, TimeScale);
}

//Stamina Regeneration

UGeMMC_StaminaRegen::UGeMMC_StaminaRegen()
{
	RateDef = FGameplayEffectAttributeCaptureDefinition(
	UGlobalAttributeSet::GetStaminaRegenRateAttribute(), EGameplayEffectAttributeCaptureSource::Target, /*bSnapshot*/ false);
	MultiplierDef = FGameplayEffectAttributeCaptureDefinition(
		UGlobalAttributeSet::GetStaminaRegenMultiplierAttribute(), EGameplayEffectAttributeCaptureSource::Target, /*bSnapshot*/ false);
 
	RelevantAttributesToCapture.Add(RateDef);
	RelevantAttributesToCapture.Add(MultiplierDef);
}

float UGeMMC_StaminaRegen::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const
{
	FAggregatorEvaluateParameters Params;
	Params.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	Params.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();
 
	float Rate = 0.f;
	float Multiplier = 1.f;
	GetCapturedAttributeMagnitude(RateDef, Spec, Params, Rate);
	GetCapturedAttributeMagnitude(MultiplierDef, Spec, Params, Multiplier);
 
	// Rate is per character-second; the GE ticks on the world clock, so scale by the owner's TimeScale.
	return FMath::Max(0.f, Rate) * FMath::Max(0.f, Multiplier) * Stamina::TickPeriod * GetTimeScale(Spec);
}

//Stamina Drain

float UGeMMC_StaminaDrain::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const
{
	// Caller passes the rate per character-second. Abs guards against a positive value ever healing.
	const float PerSecond = FMath::Abs(Spec.GetSetByCallerMagnitude(CoreStaminaTags::Data_DrainPerSecond.GetTag(), /*bWarnIfNotFound*/ false, 0.f));

	return -PerSecond * Stamina::TickPeriod * GetTimeScale(Spec);
}


UGe_StaminaRegen::UGe_StaminaRegen()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	Period = Stamina::TickPeriod;
	bExecutePeriodicEffectOnApplication = false;
 
	FCustomCalculationBasedFloat Custom;
	Custom.CalculationClassMagnitude = UGeMMC_StaminaRegen::StaticClass();
 
	FGameplayModifierInfo Mod;
	Mod.Attribute = UGlobalAttributeSet::GetStaminaAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Custom);
	Modifiers.Add(Mod);
 
	// Paused (inhibited) while either block tag is on the target.
	UTargetTagRequirementsGameplayEffectComponent* Requirements =
		CreateDefaultSubobject<UTargetTagRequirementsGameplayEffectComponent>(TEXT("RegenTagRequirements"));
	Requirements->OngoingTagRequirements.IgnoreTags.AddTag(CoreStaminaTags::State_RegenBlocked.GetTag());
	Requirements->OngoingTagRequirements.IgnoreTags.AddTag(CoreStaminaTags::State_RegenSuppressed.GetTag());
	GEComponents.Add(Requirements);

}

//Regeneration Delay
UGe_StaminaRegenDelay::UGe_StaminaRegenDelay()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = MakeSetByCaller(CoreStaminaTags::Data_RegenDelay.GetTag());
 
	GEComponents.Add(ConfigureGrantedTag(CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("RegenDelayTags")),
		CoreStaminaTags::State_RegenBlocked.GetTag()));

}

//Exhausted State. The Most workable state/tag cuz of the possibilities that can be implemented here
UExhausted::UExhausted()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
 
	GEComponents.Add(ConfigureGrantedTag(CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("ExhaustedTags")),
		CoreStaminaTags::State_Exhausted.GetTag()));
}

// Instant Spend By performing Certain Actions
UStaminaSpend::UStaminaSpend()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	
	FGameplayModifierInfo Mod;
	Mod.Attribute = UGlobalAttributeSet::GetStaminaAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = MakeSetByCaller(CoreStaminaTags::Data_Cost.GetTag());
	Modifiers.Add(Mod);
}

// Continious Drain on stamina
UStaminaDrain::UStaminaDrain()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	Period = Stamina::TickPeriod;
	bExecutePeriodicEffectOnApplication = false;
 
	FGameplayModifierInfo Mod;
	Mod.Attribute = UGlobalAttributeSet::GetStaminaAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	FCustomCalculationBasedFloat Custom;
	Custom.CalculationClassMagnitude = UGeMMC_StaminaDrain::StaticClass();
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Custom);
	Modifiers.Add(Mod);
}

UStaminaRegenSuppressed::UStaminaRegenSuppressed()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
 
	GEComponents.Add(ConfigureGrantedTag(CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("RegenSuppressedTags")),
		CoreStaminaTags::State_RegenSuppressed.GetTag()));
}

UStaminaLow::UStaminaLow()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
 
	GEComponents.Add(ConfigureGrantedTag(CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("LowTags")),
		CoreStaminaTags::State_Low.GetTag()));
}