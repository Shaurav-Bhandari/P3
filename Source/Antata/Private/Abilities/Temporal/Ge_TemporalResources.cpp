// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Temporal/Ge_TemporalResources.h"

#include "Abilities/Temporal/CoreResourceTags.h"
#include "Globals/GlobalAttributeSet.h"

// Magnitude

UGeMMC_MarginRegen::UGeMMC_MarginRegen()
{
	RateDef = FGameplayEffectAttributeCaptureDefinition(
		UGlobalAttributeSet::GetMarginRegenRateAttribute(), EGameplayEffectAttributeCaptureSource::Target, /*bSnapshot*/ false);
	TimeScaleDef = FGameplayEffectAttributeCaptureDefinition(
		UGlobalAttributeSet::GetTimeScaleAttribute(), EGameplayEffectAttributeCaptureSource::Target, /*bSnapshot*/ false);

	if (RelevantAttributesToCapture.IsEmpty())
	{
		RelevantAttributesToCapture.Add(RateDef);
		RelevantAttributesToCapture.Add(TimeScaleDef);
	}
}

float UGeMMC_MarginRegen::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const
{
	FAggregatorEvaluateParameters Params;
	Params.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	Params.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	float Rate = 0.f;
	GetCapturedAttributeMagnitude(RateDef, Spec, Params, Rate);

	float Scale = 1.f;
	if (bFollowOwnerTimeScale)
	{
		GetCapturedAttributeMagnitude(TimeScaleDef, Spec, Params, Scale);
	}

	return FMath::Max(0.f, Rate) * FMath::Max(0.f, Scale) * TemporalResources::MarginTickPeriod;
}

// Effects

UGe_MarginRegen::UGe_MarginRegen()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	Period = FScalableFloat(TemporalResources::MarginTickPeriod);

	FCustomCalculationBasedFloat Custom;
	Custom.CalculationClassMagnitude = UGeMMC_MarginRegen::StaticClass();

	FGameplayModifierInfo Mod;
	Mod.Attribute = UGlobalAttributeSet::GetMarginAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Custom);
	Modifiers.Add(Mod);
}

UGe_MarginRefund::UGe_MarginRefund()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat Amount;
	Amount.DataTag = CoreResourceTags::Data_Margin.GetTag();

	FGameplayModifierInfo Mod;
	Mod.Attribute = UGlobalAttributeSet::GetMarginAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(Amount);
	Modifiers.Add(Mod);
}
