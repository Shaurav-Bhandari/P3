// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_Evade.generated.h"

class AActor;
class UAbilitySystemComponent;
class UAbilityTask_PlayMontageAndWait;
class UAnimMontage;
class UCapsuleComponent;
class UPrimitiveComponent;

/*
 * MODULE: evade abilities (dodge and duck)
 *
 * Two abilities share ONE input (Shift). Each checks in CanActivateAbility whether movement input is held, so only
 * one of them can start:
 *   movement input + Shift -> UGa_Dodge   (move away, pass through enemies, vault)
 *   Shift alone            -> UGa_Duck    (a short tap that ignores high attacks)
 * Give both Blueprint children the SAME InputTag, then bind Shift to that tag in the player's ability input bindings.
 * No change to the input rules is needed: the player's default press path tries every ability with that tag.
 *
 * Shared by both (UGa_EvadeBase): the stamina cost, cancelling a running attack, the timed invulnerability window,
 * playing the montage, and cleanup. The subclasses only add what makes them different.
 */

/**
 * Base for the evades. Costs stamina through the existing stamina API as a DEFENSIVE spend (never a direct attribute
 * write). Leave CostGameplayEffectClass empty; set CooldownGameplayEffectClass on the asset if you want a cooldown.
 */
UCLASS(Abstract)
class ANTATA_API UGa_EvadeBase : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()

public:
	UGa_EvadeBase();

protected:
	/** The montage that moves the character. Root motion in the montage sets the distance. Required. */
	UPROPERTY(EditDefaultsOnly, Category = "Evade") TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditDefaultsOnly, Category = "Evade", meta = (ClampMin = "0.1")) float PlayRate = 1.f;

	/** Optional section to start from. */
	UPROPERTY(EditDefaultsOnly, Category = "Evade") FName StartSection;

	/** Defensive stamina spend. 0 = free. */
	UPROPERTY(EditDefaultsOnly, Category = "Evade", meta = (ClampMin = "0.0")) float StaminaCost = 15.f;

	/** Real seconds in which ALL incoming damage is ignored, counted from the start. 0 = none. */
	UPROPERTY(EditDefaultsOnly, Category = "Evade", meta = (ClampMin = "0.0")) float InvulnerableSeconds = 0.25f;

	/** Movement input smaller than this counts as "no movement input". */
	UPROPERTY(EditDefaultsOnly, Category = "Evade", meta = (ClampMin = "0.0")) float MovementInputThreshold = 0.1f;

	/** Running abilities carrying one of these ability tags are cancelled when the evade starts (default: attacks). */
	UPROPERTY(EditDefaultsOnly, Category = "Evade") FGameplayTagContainer CancelOnStart;

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	// ---- Extension points ----
	/** The input gate. Dodge needs movement input, duck needs none. */
	virtual bool PassesInputGate(bool bHasMovementInput) const { return true; }
	/** Runs once, just before the montage starts. */
	virtual void OnEvadeStarted() {}
	/** Runs once from EndAbility, however the ability ends (finished, interrupted, cancelled, death). */
	virtual void OnEvadeEnded() {}

private:
	void StartInvulnerability(UAbilitySystemComponent* ASC);

	UFUNCTION() void OnMontageFinished();
	UFUNCTION() void OnMontageInterrupted();

	FActiveGameplayEffectHandle InvulnerableHandle;

	UPROPERTY() TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;
};

/**
 * Dodge: needs movement input. Turns toward the input direction, plays the montage, ignores damage for a short window,
 * lets the capsule pass through other pawns for its whole length, and VAULTS when it passes through a valid enemy:
 * State.Combat.Vaulting is held for the rest of the dodge and Event.Combat.VaultSuccess is sent once per enemy.
 * Add a profile entry for Event.Combat.VaultSuccess to make vaults fill the combat meter.
 */
UCLASS()
class ANTATA_API UGa_Dodge : public UGa_EvadeBase
{
	GENERATED_BODY()

public:
	UGa_Dodge();

protected:
	virtual bool PassesInputGate(bool bHasMovementInput) const override { return bHasMovementInput; }
	virtual void OnEvadeStarted() override;
	virtual void OnEvadeEnded() override;

private:
	UFUNCTION()
	void OnDodgeOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** The capsule we changed. Weak, so a destroyed character is harmless. */
	TWeakObjectPtr<UCapsuleComponent> BoundCapsule;
	TEnumAsByte<ECollisionResponse> SavedPawnResponse = ECR_Block;
	bool bPassThroughActive = false;

	/** Enemies already vaulted during this dodge. */
	TSet<TWeakObjectPtr<AActor>> VaultedActors;
	bool bVaulting = false;
};

/**
 * Duck: needs NO movement input. A tap, not a hold: it lasts as long as its montage. State.Combat.Ducking is held for
 * the whole duck, and the damage pipeline ignores damage marked Damage.High meanwhile. A short full-invulnerability
 * window (shorter than the dodge's) covers other attacks, so the duck leans towards high attacks.
 */
UCLASS()
class ANTATA_API UGa_Duck : public UGa_EvadeBase
{
	GENERATED_BODY()

public:
	UGa_Duck();

protected:
	virtual bool PassesInputGate(bool bHasMovementInput) const override { return !bHasMovementInput; }
};
