// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_StaggerBlow.generated.h"


class UAnimMontage;
class UGameplayEffect;
class UAbilitySystemComponent;

/**
 * Finisher on a target that has State.PostureBroken.
 * Flow: re-find target -> claim it (atomic, one executioner per victim) -> commit -> cancel own attack/guard -> damage.
 * The claim keeps the victim staggered for the whole execution and is released on every end path.
 */
UCLASS()
class ANTATA_API UGa_StaggerBlow : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_StaggerBlow();
	
	UPROPERTY(EditDefaultsOnly, Category = "Deathblow") float Range = 220.f;
	UPROPERTY(EditDefaultsOnly, Category = "Deathblow") float Radius = 60.f;
	UPROPERTY(EditDefaultsOnly, Category = "Deathblow") float Damage = 100000.f;
	UPROPERTY(EditDefaultsOnly, Category = "Deathblow") TObjectPtr<UAnimMontage> DeathblowMontage;
	/** Same kind of GE as your normal damage GE (SetByCaller Data.Damage). */
	UPROPERTY(EditDefaultsOnly, Category = "Deathblow") TSubclassOf<UGameplayEffect> DamageEffectClass;
	UPROPERTY(EditDefaultsOnly, Category = "Deathblow") TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Pawn;

protected:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	/** Nearest unclaimed, staggered target in front of the avatar, or null. */
	UAbilitySystemComponent* FindBrokenTarget(const FGameplayAbilityActorInfo* ActorInfo) const;
	UFUNCTION() void OnMontageDone();

	TWeakObjectPtr<UAbilitySystemComponent> ClaimedTarget;
};

