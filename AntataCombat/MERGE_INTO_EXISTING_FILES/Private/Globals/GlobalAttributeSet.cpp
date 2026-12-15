// Fill out your copyright notice in the Description page of Project Settings.


#include "Globals/GlobalAttributeSet.h"

#include "GameplayEffectExtension.h"
#include "Abilities/Combat/CoreCombatStateTags.h"
#include "Logs.h"

namespace
{
	/**
	 * Damage that never reaches Health: everything while the owner is invulnerable (a dodge's window), and damage marked
	 * Damage.High (an effect asset tag) while the owner is ducking. Only the damage value is ignored; other effects the
	 * same hit applies (stun, knockback) are not touched here.
	 */
	bool IsDamageNegated(const UAbilitySystemComponent* ASC, const FGameplayEffectSpec& Spec)
	{
		if (!ASC) return false;

		if (ASC->HasMatchingGameplayTag(CoreCombatStateTags::State_Invulnerable.GetTag())) return true;

		if (ASC->HasMatchingGameplayTag(CoreCombatStateTags::State_Ducking.GetTag()))
		{
			FGameplayTagContainer AssetTags;
			Spec.GetAllAssetTags(AssetTags);
			return AssetTags.HasTag(CoreCombatStateTags::Damage_High.GetTag());
		}
		return false;
	}
}

UGlobalAttributeSet::UGlobalAttributeSet()
{
	InitHealth(100.f);
	InitMaxHealth(100.f);
	InitMaxStamina(100.f);
	InitStaminaRegenMultiplier(1.f);
	InitStaminaRegenRate(15.f);
	InitStamina(100.f);
	InitPendingDamage(0.f);
	InitMoveSpeed(300.f);
	InitArmor(0.f);
	InitDamageTakenMultiplier(1.f);
	InitAttackPower(1.f);
	InitCritRate(0.f);
	InitCritDamage(1.5f);
	InitMaxRewindFP(100.f);
	InitRewindFP(100.f);
	InitRewindGainMultiplier(1.f);
	InitMaxPosture(100.f);
	InitPosture(0.f);
	InitTimeScale(1.f);
	InitTimeSense(0.f);

	// Temporal resources. Margin regen starts only once UGe_MarginRegen is applied (player StartupEffects).
	InitMaxMargin(100.f);
	InitMargin(100.f);
	InitMarginRegenRate(9.f);
	InitMaxCoherence(100.f);
	InitCoherence(100.f);
}

void UGlobalAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
 
	// Clamp current values to their maximums.
	// NOTE: This clamps the *modifier query* result, not the base value.
	// Always re-clamp in PostGameplayEffectExecute too.
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
	}
	else if (Attribute == GetMaxStaminaAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
	else if (Attribute == GetStaminaRegenRateAttribute() || Attribute == GetStaminaRegenMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	} else if (Attribute == GetRewindFPAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxRewindFP());
	} else if (Attribute == GetMaxRewindFPAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	} else if (Attribute == GetRewindGainMultiplierAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
	else if (Attribute == GetPostureAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxPosture());
	}
	else if (Attribute == GetMaxPostureAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
	else if (Attribute == GetArmorAttribute() || Attribute == GetDamageTakenMultiplierAttribute() || Attribute == GetAttackPowerAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	} 	else if (Attribute == GetCritRateAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 1.f);
	}
	else if (Attribute == GetCritDamageAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
	else if (Attribute == GetTimeScaleAttribute())
	{
		// AActor::CustomTimeDilation floor is 0.0001 — a "stop" is effectively this value.
		NewValue = FMath::Clamp(NewValue, 0.0001f, 4.f);
	}
	else if (Attribute == GetTimeSenseAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, 1.f);
	}
	// Temporal resources
	else if (Attribute == GetMarginAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxMargin());
	}
	else if (Attribute == GetCoherenceAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxCoherence());
	}
	else if (Attribute == GetMaxMarginAttribute() || Attribute == GetMaxCoherenceAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
	else if (Attribute == GetMarginRegenRateAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
}

void UGlobalAttributeSet::PostGameplayEffectExecute(
	const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetPendingDamageAttribute())
	{
		// PendingDamage is a meta attribute — grab the value, then zero it out.
		const float DamageAmount = GetPendingDamage();
		SetPendingDamage(0.f);

		if (DamageAmount > 0.f && !IsDamageNegated(GetOwningAbilitySystemComponent(), Data.EffectSpec))
		{
			// Apply damage to Health.
			// In a real project, you'd check armor, shields, etc. here.
			const FGameplayEffectContextHandle& EffectContext = Data.EffectSpec.GetEffectContext();
			//FDamagePacket
			const float NewHealth = FMath::Clamp(
				GetHealth() - DamageAmount, 0.f, GetMaxHealth());
			SetHealth(NewHealth);

			// TODO: Extension point: check for death (NewHealth <= 0) and broadcast a gameplay event or tag.
		}
	} 
	else if (Data.EvaluatedData.Attribute == GetStaminaAttribute())
	{
		SetStamina(FMath::Clamp(GetStamina(), 0.f, GetMaxStamina()));
	}
	else if (Data.EvaluatedData.Attribute == GetMaxStaminaAttribute())
	{
		SetStamina(FMath::Clamp(GetStamina(), 0.f, GetMaxStamina()));
	}
	// Temporal resources: re-clamp the BASE value, so periodic regen and refunds can never bank above the maximum.
	else if (Data.EvaluatedData.Attribute == GetMarginAttribute() || Data.EvaluatedData.Attribute == GetMaxMarginAttribute())
	{
		SetMargin(FMath::Clamp(GetMargin(), 0.f, GetMaxMargin()));
	}
	else if (Data.EvaluatedData.Attribute == GetCoherenceAttribute() || Data.EvaluatedData.Attribute == GetMaxCoherenceAttribute())
	{
		SetCoherence(FMath::Clamp(GetCoherence(), 0.f, GetMaxCoherence()));
	}
}

void UGlobalAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);
 
	if (Attribute == GetTimeScaleAttribute())
	{
		ApplyTimeScaleToAvatar(); // avatar + AI controller, and releases a previous avatar
	}
}


void UGlobalAttributeSet::ApplyTimeScaleToAvatar()
{
	const UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
	AActor* Avatar = ASC ? ASC->GetAvatarActor() : nullptr;

	// Only AI controllers follow the pawn. A player controller drives camera and input, so dilating it would
	// speed up or slow down aiming instead of the character.
	AController* Controller = nullptr;
	if (const APawn* Pawn = Cast<APawn>(Avatar))
	{
		AController* PawnController = Pawn->GetController();
		if (PawnController && !PawnController->IsPlayerController())
		{
			Controller = PawnController;
		}
	}

	// Release anything we dilated before that is no longer ours (possession swap, respawn),
	// so no unrelated actor is left running at a stale scale.
	if (AActor* OldAvatar = DilatedAvatar.Get(); OldAvatar && OldAvatar != Avatar)
	{
		OldAvatar->CustomTimeDilation = 1.f;
	}
	if (AController* OldController = DilatedController.Get(); OldController && OldController != Controller)
	{
		OldController->CustomTimeDilation = 1.f;
	}

	DilatedAvatar = Avatar;
	DilatedController = Controller;

	const float Scale = GetTimeScale();
	if (Avatar)     { Avatar->CustomTimeDilation = Scale; }
	if (Controller) { Controller->CustomTimeDilation = Scale; }

	// Held weapons and other attached actors do not inherit CustomTimeDilation, so carry it to them.
	// At scale 1 (or with no avatar) release whatever was dilated, including after an avatar swap.
	if (Avatar && !FMath::IsNearlyEqual(Scale, 1.f))
	{
		DilatedAttachments.Apply(Avatar, Scale);
	}
	else
	{
		DilatedAttachments.Release();
	}
}

bool UGlobalAttributeSet::PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data)
{
	if (!Super::PreGameplayEffectExecute(Data)) return false;

	// RewindFP gate, kept for the future time-rewind implementation. DISABLED: it needs URewindGain, which does not exist yet.
	// When URewindGain (and RewindFP::Gain) are implemented, include its header and change "#if 0" to "#if 1".
#if 0
	if (Data.EvaluatedData.Attribute == GetRewindFPAttribute())
	{
		const float Current = GetRewindFP();
		const float Magnitude = Data.EvaluatedData.Magnitude;
 
		float Result = Current;
		switch (Data.EvaluatedData.ModifierOp)
		{
		case EGameplayModOp::Override:          Result = Magnitude; break;
		case EGameplayModOp::Multiplicitive:
		case EGameplayModOp::MultiplyCompound:  Result = Current * Magnitude; break;
		case EGameplayModOp::Division:          Result = FMath::IsNearlyZero(Magnitude) ? Current : Current / Magnitude; break;
		default:                                Result = Current + Magnitude; break; // Additive
		}
 
		const bool bFromGainEffect = Data.EffectSpec.Def && Data.EffectSpec.Def->IsA<URewindGain>();
		if (Result > Current + UE_KINDA_SMALL_NUMBER && !bFromGainEffect)
		{
			UE_LOG(LogAntataGAS, Warning, TEXT("Blocked a RewindFP increase from %s: only URewindGain may raise RewindFP (use RewindFP::Gain)."),
				*GetNameSafe(Data.EffectSpec.Def));
			return false;
		}
 
		bRewindGainInProgress = bFromGainEffect;
	}
#endif
	return true;
}
