// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/Ge_TimeEffects.h"

#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "Globals/GlobalAttributeSet.h"
#include "Abilities/Time/CoreTimeTags.h"

//Magnitude

void UGeMMC_TimeScale::Configure(float InDefaultScale, ETimeResistance InResistance)
{
	DefaultScale = InDefaultScale;
	Resistance = InResistance;

	// Only effects that are actually resisted depend on TimeSense. Self-applied effects capture nothing.
	if (Resistance == ETimeResistance::TimeSense && RelevantAttributesToCapture.IsEmpty())
	{
		TimeSenseDef = FGameplayEffectAttributeCaptureDefinition(
			UGlobalAttributeSet::GetTimeSenseAttribute(), EGameplayEffectAttributeCaptureSource::Target, /*bSnapshot*/ false);
		RelevantAttributesToCapture.Add(TimeSenseDef);
	}
}

float UGeMMC_TimeScale::CalculateBaseMagnitude_Implementation(const FGameplayEffectSpec& Spec) const
{
	// A negative factor would flip the sign of the product, so floor at 0.
	const float Scale = FMath::Max(0.f, Spec.GetSetByCallerMagnitude(CoreTimeTags::Data_Scale.GetTag(), /*bWarnIfNotFound*/ false, DefaultScale));

	switch (Resistance)
	{
	case ETimeResistance::None:
		return Scale;

	case ETimeResistance::TimeSense:
	{
		FAggregatorEvaluateParameters Params;
		Params.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
		Params.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

		float TimeSense = 0.f;
		GetCapturedAttributeMagnitude(TimeSenseDef, Spec, Params, TimeSense);

		// Pulls the factor toward 1: TimeSense 0 = full effect, 1 = no effect. Symmetric for slow and haste.
		return FMath::Lerp(Scale, 1.f, FMath::Clamp(TimeSense, 0.f, 1.f));
	}
	}

	return Scale;
}

UGeMMC_SelfHaste::UGeMMC_SelfHaste()
{
	Configure(/*DefaultScale*/ 1.5f, ETimeResistance::None);
}

UGeMMC_WorldSlow::UGeMMC_WorldSlow()
{
	Configure(/*DefaultScale*/ 0.4f, ETimeResistance::TimeSense);
}

//Effects

void UGe_TimeScaleBase::SetupTimeScale(EGameplayModOp::Type Op, const FGameplayEffectModifierMagnitude& Magnitude, const FGameplayTag& GrantedTag)
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	// Same source re-applying to the same target refreshes the one instance instead of stacking a second factor.
	// Different sources keep separate instances, and their factors compound.
	StackingType = EGameplayEffectStackingType::None;
	StackLimitCount = 1;

	FGameplayModifierInfo Mod;
	Mod.Attribute = UGlobalAttributeSet::GetTimeScaleAttribute();
	Mod.ModifierOp = Op;
	Mod.ModifierMagnitude = Magnitude;
	Modifiers.Add(Mod);

	// (GEComponents is protected, so it is added here, in the effect's own constructor chain.)
	UTargetTagsGameplayEffectComponent* TagComponent =
		CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("TimeStateTags"));
	FInheritedTagContainer TagChanges;
	TagChanges.Added.AddTag(GrantedTag);
	TagComponent->SetAndApplyTargetTagChanges(TagChanges);
	GEComponents.Add(TagComponent);
}

void UGe_TimeScaleBase::SetupFactor(TSubclassOf<UGeMMC_TimeScale> MagnitudeClass, const FGameplayTag& GrantedTag)
{
	FCustomCalculationBasedFloat Custom;
	Custom.CalculationClassMagnitude = MagnitudeClass;

	SetupTimeScale(EGameplayModOp::MultiplyCompound, FGameplayEffectModifierMagnitude(Custom), GrantedTag);
}

UGe_SelfHaste::UGe_SelfHaste()
{
	SetupFactor(UGeMMC_SelfHaste::StaticClass(), CoreTimeTags::State_Hasted.GetTag());
}

UGe_WorldSlow::UGe_WorldSlow()
{
	SetupFactor(UGeMMC_WorldSlow::StaticClass(), CoreTimeTags::State_Slowed.GetTag());
}

UGe_TimeStop::UGe_TimeStop()
{
	// Override, not a factor: wins over every haste/slow modifier. Those stay applied underneath and resume when the stop ends.
	SetupTimeScale(EGameplayModOp::Override, FGameplayEffectModifierMagnitude(FScalableFloat(0.f)), CoreTimeTags::State_Stopped.GetTag());
}