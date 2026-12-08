// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Posture/PostureAttributeSet.h"

#include "GameplayEffectExtension.h"
#include "Abilities/Posture/PostureTags.h"


UPostureAttributeSet::UPostureAttributeSet()
{
	// Max before Posture (Posture is clamped to Max). Same constructor-default convention as UGlobalAttributeSet.
	InitMaxPosture(100.f);
	InitPosture(0.f);
	InitPostureRegenRate(15.f);
	InitIncomingPosture(0.f);
}

void UPostureAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	if (Attribute == GetPostureAttribute()) NewValue = FMath::Clamp(NewValue, 0.0f, 1.0f);
	else if (Attribute == GetMaxPostureAttribute()) NewValue = FMath::Max(NewValue, 1.f);
	else if (Attribute == GetPostureRegenRateAttribute()) NewValue = FMath::Max(NewValue, 0.f);
}

bool UPostureAttributeSet::TryClaimDeathblow(const AActor* Executioner) const
{
	if (!Executioner || DeathblowClaimant.IsValid())
	{
		return false;
	}
	DeathblowClaimant = Executioner;
	return true;
}

void UPostureAttributeSet::ReleaseDeathblowClaim(const AActor* Executioner) const
{
	// Only the owner of the claim may release it (a stale/rejected executioner must not free someone else's claim).
	if (DeathblowClaimant.Get() == Executioner )
	{
		DeathblowClaimant.Reset();
	}
}

void UPostureAttributeSet::CheckPostureBreak(UAbilitySystemComponent& ASC, AActor* Instigator)
{
	const AActor* Owner = ASC.GetOwnerActor();
	if (!Owner || !Owner->HasAuthority()) { return; }
	if (GetPosture() < GetMaxPosture() || ASC.HasMatchingGameplayTag(TAG_State_PostureBroken)) { return; }

	FGameplayEventData Payload;
	Payload.EventTag = TAG_Event_Posture_Broken;
	Payload.Target = ASC.GetAvatarActor();
	Payload.Instigator = Instigator;

	// Synchronous on purpose (same pattern as Lyra's death event). Re-entrancy consequences are handled by callers:
	// the break ability cancels attacks, so OnHitEvent re-checks IsActive() inside its sweep loop.
	if (ASC.HandleGameplayEvent(TAG_Event_Posture_Broken, &Payload) == 0)
	{
		UE_LOG(LogPosture, Warning, TEXT("%s reached max posture but no ability answered Event.Posture.Broken. Is Ga_PostureBreak granted?"),
			*GetNameSafe(Owner));
	}
}

void UPostureAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	
	UAbilitySystemComponent& AbilitySystemComponent = Data.Target;

	if (Data.EvaluatedData.Attribute == GetIncomingPostureAttribute())
	{
		const float Delta = GetIncomingPosture();
		SetIncomingPosture(0.f);
		
		// Already broken: nothing more to add (a deathblow is the payoff, not more posture damage).
		if (FMath::IsNearlyZero(Delta) || AbilitySystemComponent.HasMatchingGameplayTag(TAG_State_PostureBroken)) { return; }

		const float MaxValue = GetMaxPosture();
		if (MaxValue <= 0.f)
		{
			// With Max == 0 every hit would satisfy Posture >= Max and "break" the owner. Refuse instead.
			UE_LOG(LogPosture, Warning, TEXT("%s: MaxPosture is %.1f, posture damage ignored. Initialise MaxPosture (before Posture)."),
				*GetNameSafe(AbilitySystemComponent.GetOwnerActor()), MaxValue);
			return;
		}
		
		SetPosture(FMath::Clamp(GetPosture() + Delta, 0.f, MaxValue));

		if (Delta > 0.f)
		{
			if (const UWorld* World = AbilitySystemComponent.GetWorld())
			{
				LastPostureDamageTime = World->GetTimeSeconds();
			}
			CheckPostureBreak(AbilitySystemComponent, Data.EffectSpec.GetContext().GetInstigator());
		}
	}
	else if (Data.EvaluatedData.Attribute == GetPostureAttribute())
	{
		// Someone modified Posture directly: still clamp, and still honour the break rule.
		const float MaxValue = FMath::Max(GetMaxPosture(), 0.f);
		SetPosture(FMath::Clamp(GetPosture(), 0.f, MaxValue));
		if (MaxValue > 0.f)
		{
			CheckPostureBreak(AbilitySystemComponent, Data.EffectSpec.GetContext().GetInstigator());
		}
	}
}
