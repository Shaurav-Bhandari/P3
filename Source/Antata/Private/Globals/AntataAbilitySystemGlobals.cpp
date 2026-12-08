// Fill out your copyright notice in the Description page of Project Settings.


#include "Globals/AntataAbilitySystemGlobals.h"

#include "GameplayEffect.h"
#include "Abilities/Posture/PostureAttributeSet.h"
#include "Abilities/Posture/PostureTags.h"


void UAntataAbilitySystemGlobals::InitGlobalData()
{
	Super::InitGlobalData();
	
	// shared runtime assets built here such that first hit of the game doesnt pay for it
	GetPostureDamageEffect();

	// Future: custom GameplayEffectContext allocation,
	// global tag registration, etc.
}

UAntataAbilitySystemGlobals* UAntataAbilitySystemGlobals::TryGet()
{
	return Cast<UAntataAbilitySystemGlobals>(&UAbilitySystemGlobals::Get());
}

UGameplayEffect* UAntataAbilitySystemGlobals::GetPostureDamageEffect()
{
	if (!PostureDamageEffect) PostureDamageEffect = BuildPostureDamageEffect();
	return PostureDamageEffect;
}

UGameplayEffect* UAntataAbilitySystemGlobals::BuildPostureDamageEffect()
{
	UGameplayEffect* GameplayEffect = NewObject<UGameplayEffect>(this, TEXT("GE_PostureDamage_Runtime"));
	GameplayEffect->DurationPolicy = EGameplayEffectDurationType::Instant;
	
	//magnitude assigned from spec
	FSetByCallerFloat SetByCaller;
	SetByCaller.DataTag = TAG_Data_PostureDamage;
	
	FGameplayModifierInfo Info;
	Info.Attribute = UPostureAttributeSet::GetIncomingPostureAttribute();
	Info.ModifierOp = EGameplayModOp::Additive;
	Info.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	GameplayEffect->Modifiers.Add(Info);
	return GameplayEffect;
}

