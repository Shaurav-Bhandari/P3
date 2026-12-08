// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Posture/Regen/Ga_PostureRegen.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Posture/PostureAttributeSet.h"
#include "Abilities/Posture/PostureTags.h"
#include "Globals/GlobalAttributeSet.h"


class UGlobalAttributeSet;

UGa_PostureRegen::UGa_PostureRegen()
{
	// This passive must still start if it is granted/re-granted (respawn, avatar swap) while the owner is staggered.
	AllowWhilePostureBroken();
}

void UGa_PostureRegen::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);
	if (ActorInfo && ActorInfo->AbilitySystemComponent.IsValid())
	{
		// No-op if already active (avatar swap / respawn re-enters here).
		ActorInfo->AbilitySystemComponent->TryActivateAbility(Spec.Handle);
	}
}

void UGa_PostureRegen::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (UWorld* World = GetWorld())
	{
		LastRegenTime = World->GetTimeSeconds();
		World->GetTimerManager().SetTimer(RegenTimer, this, &UGa_PostureRegen::RegenTick, FMath::Max(TickInterval, 0.02f), true);
	}
}

float UGa_PostureRegen::ComputeHealthScale(const UAbilitySystemComponent& ASC)
{
	if (!bScaleRegenByHealth) { return 1.f; }

	const UGlobalAttributeSet* Vitals = ASC.GetSet<UGlobalAttributeSet>();
	if (!Vitals)
	{
		if (!bWarnedMissingVitals)
		{
			bWarnedMissingVitals = true;
			UE_LOG(LogPosture, Warning, TEXT("Ga_PostureRegen: owner has no UGlobalAttributeSet; regen is NOT health-scaled."));
		}
		return 1.f;
	}

	const float MaxHealth = Vitals->GetMaxHealth();
	if (MaxHealth <= 0.f)
	{
		UE_LOG(LogPosture, Warning, TEXT("Ga_PostureRegen: owner has invalid MaxHealth; regen is NOT health-scaled."));
		return 1.f;
	}

	const float Ratio = FMath::Clamp(Vitals->GetHealth() / MaxHealth, 0.f, 1.f);
	if (HealthRegenCurve)
	{
		return FMath::Max(0.f, HealthRegenCurve->GetFloatValue(Ratio));
	}
	return FMath::Lerp(MinHealthRegenScale, 1.f, Ratio);
}

void UGa_PostureRegen::RegenTick()
{
	UWorld* World = GetWorld();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const UPostureAttributeSet* Set = ASC ? ASC->GetSet<UPostureAttributeSet>() : nullptr;
	if (!World || !Set) return;
	
	// Measure Real Game elasped time instead of assuming tick INtervals: timers fire late on hitches
	const double Now = World->GetTimeSeconds();
	const double SinceLastTick = Now - LastRegenTime;
	LastRegenTime = Now; // Alway advance so skipped ticks are never paid back as a burst
	
	if (ASC->HasMatchingGameplayTag(TAG_State_PostureBroken)) return;
	
	//Only the part of this interval that lies AFTER the regen delay counts.
	const double RegenStart = Set->GetLastPostureDamageTime() * RegenDelay;
	const double Elasped = FMath::Min(SinceLastTick, Now - RegenStart);
	if (Elasped <= 0.0) return;
	
	float Rate = Set->GetPostureRegenRate() * ComputeHealthScale(*ASC);
	if (ASC->HasMatchingGameplayTag(TAG_State_Blocking)) Rate *= BlockingRegenScale;
	
	const float Amount = FMath::Min(Set->GetPosture(), Rate * static_cast<float>(Elasped));
	if (Amount > 0.f)
	{
		// Intentionally bypasses PostGameplayEffectExecute: regen only lowers posture, never breaks.
		ASC->ApplyModToAttribute(UPostureAttributeSet::GetPostureAttribute(), EGameplayModOp::Additive, -Amount);
	}
}


void UGa_PostureRegen::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (UWorld* World = GetWorld()) { World->GetTimerManager().ClearTimer(RegenTimer); }
	if (bWasCancelled)
	{
		UE_LOG(LogPosture, Warning, TEXT("Ga_PostureRegen was cancelled and will NOT restart on its own. Prefer tag-based CancelAbilities over CancelAllAbilities."));
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
