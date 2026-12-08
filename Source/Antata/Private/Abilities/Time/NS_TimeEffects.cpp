// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/NS_TimeEffects.h"

#include "Globals/GlobalAttributeSet.h"
#include "Abilities/Time/CoreTimeTags.h"
#include "Abilities/Time/Ge_TimeEffects.h"

namespace 
{
	FActiveGameplayEffectHandle ApplyTimeEffect(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, TSubclassOf<UGameplayEffect> EffectClass, float Scale)
	{
		if (!Source || !Target || !EffectClass) return FActiveGameplayEffectHandle();;
		
		const FGameplayEffectSpecHandle SpecHandle = Source->MakeOutgoingSpec(EffectClass, 1.f, Source->MakeEffectContext());
		if (!SpecHandle.IsValid()) return FActiveGameplayEffectHandle();
		
		FGameplayEffectSpec* Spec = SpecHandle.Data.Get();
		Spec->SetSetByCallerMagnitude(CoreTimeTags::Data_Scale.GetTag(), Scale);
		
		return Source->ApplyGameplayEffectSpecToTarget(*Spec, Target);
	}
}

namespace TimeEffects	
{
	FActiveGameplayEffectHandle ApplySelfHaste(UAbilitySystemComponent* Self, float Scale)
	{
		if (!ensureMsgf(Scale > 1.f, TEXT("Self Haste needs a scale above 1 (got %f)"), Scale)) return FActiveGameplayEffectHandle();
		
		return ApplyTimeEffect(Self, Self, UGe_SelfHaste::StaticClass(), Scale);
	}

	bool IsEligibleForWorldSlow(const UAbilitySystemComponent* Source, const UAbilitySystemComponent* Target)
	{
		if (!Source || !Target || Source == Target) return false;
		
		// Fully immune targets are skipped, so they never receive the Slowed tag without actually being slowed.
		const float TimeSense = Target->GetNumericAttribute(UGlobalAttributeSet::GetTimeSenseAttribute());
		return TimeSense < 1.f - UE_KINDA_SMALL_NUMBER;
	}

	FActiveGameplayEffectHandle ApplyWorldSlow(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Scale)
	{
		if (!ensureMsgf(Scale > 0.f && Scale < 1.f, TEXT("World Slow needs a scale in (0, 1) (got %f)"), Scale))
			return FActiveGameplayEffectHandle();
 
		if (!IsEligibleForWorldSlow(Source, Target))
			return FActiveGameplayEffectHandle();
 
		return ApplyTimeEffect(Source, Target, UGe_WorldSlow::StaticClass(), Scale);
	}
	bool IsEligibleForTimeStop(const UAbilitySystemComponent* Source, const UAbilitySystemComponent* Target)
	{
		if (!Source || !Target || Source == Target) return false;
 
		const float TimeSense = Target->GetNumericAttribute(UGlobalAttributeSet::GetTimeSenseAttribute());
		return TimeSense < TimeStopMaxTimeSense;
	}
 
	FActiveGameplayEffectHandle ApplyTimeStop(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target)
	{
		if (!IsEligibleForTimeStop(Source, Target))
			return FActiveGameplayEffectHandle();
 
		// Stop ignores the Data.Time.Scale value; the shared helper still sets it, which is harmless.
		return ApplyTimeEffect(Source, Target, UGe_TimeStop::StaticClass(), 0.f);
	}
 
	void Remove(FActiveGameplayEffectHandle& Handle)
	{
		if (Handle.IsValid())
		{
			if (UAbilitySystemComponent* OwningASC = Handle.GetOwningAbilitySystemComponent())
			{
				OwningASC->RemoveActiveGameplayEffect(Handle);
			}
		}
		Handle = FActiveGameplayEffectHandle();
	}

}
