// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/Combat/AttackClassification.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_AttackCounter.generated.h"

class UAbilityTask_WaitDelay;

// what a successfull counter will ask the hit pipeline to do to the actor
struct FCounterResolution
{
	float AttackerPostureDamage;
	bool bInterruptAttacker = false;
};

/**
	Base for "Answer one class of attack with a timed, directional mocement"
	
	Lifecycle = 1 activation:
		[0 ... WindowStart] committing: stepping, vulnerable: hit = normal hit
		[WindowStart ... +WindowDuration] COUNTER window
		[WindowEnd ... +RecoveryDuration] recovery
	On success : blocks drop immediately : State.Counter.Opening is granted for opening duration and then the ability ends.
	An attack that starts while opening is up consumes it: add Ability.Counter to that comboo's Cancel On entry
	
	Resolution is driven by UPostureCombatLibrary::ProcessHit and never scans for attackers
 */
UCLASS()
class ANTATA_API UGa_AttackCounter : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_AttackCounter();
	EAttackClass GetCounteredClass() const { return CounteredClass; }
	
	//Called by the hit pipeline when an attack of GetCounteredClass lands on the owner while this ability is active
	//Validates timing and geometru: on success performs the defender side effects and fills onResolution
	bool TryResolveCounter(UAbilitySystemComponent* Attacker, float IncomingPostureDamage, FCounterResolution& OutResolution);
	
	//Timing(in seconds since activation) this is the precise timing requirement
	UPROPERTY(EditDefaultsOnly, Category="Counter|Timing") float WindowStart = 0.08f;
	UPROPERTY(EditDefaultsOnly, Category="Counter|Timing") float WindowDuration = 0.14f;
	// Commit vulnerable time after window close the punisher from a bad guess
	UPROPERTY(EditDefaultsOnly, Category="Counter|Timing") float RecoveryDuration = 0.5f;
	
	//The coounter movement. is a root movement and needs a character movement component. measured in cm*s^-1
	UPROPERTY(EditDefaultsOnly, Category="Counter|Step") float StepStrength = 600.0f;
	UPROPERTY(EditDefaultsOnly, Category="Counter|Step") float StepDuration = 00.25f;
	// optional visual montage
	UPROPERTY(EditDefaultsOnly, Category="Counter|Step") TObjectPtr<UAnimMontage> CounterMontage;
	
	//Counter Success
	//Attacker poosture damage = max(incoming posture damage * this, MinAttackerPosture). Deflectused 1.0 / 10 for comparision
	UPROPERTY(EditDefaultsOnly, Category="Counter|Success") float AttackerPostureScale = 3.f;
	UPROPERTY(EditDefaultsOnly, Category="Counter|Success") float MinAttackerPosture = 40.f;
	//Cancel the attacker's Ability.Attack.* Abilities
	UPROPERTY(EditDefaultsOnly, Category="Counter|Success") bool bInterruptAttacker = true;
	// How long the opening lasts
	UPROPERTY(EditDefaultsOnly, Category="Counter|Success") float OpeningDuration = 1.2f;
	
protected:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Direction of the counter movement (world space, horizontal, normalized). Default: avatar forward. */
	virtual FVector ComputeStepDirection() const;
	/** Class-specific geometry check at the moment the attack lands inside the window. Default: always valid. */
	virtual bool ValidateCounter(const UAbilitySystemComponent* Attacker) const { return true; }

	/** Set by the subclass constructor. */
	EAttackClass CounteredClass = EAttackClass::Normal;
	/** Avatar location when the step began (the reference for displacement checks). */
	FVector StepStartLocation = FVector::ZeroVector;

private:
	bool StartPhaseTimer(float Duration);
	UFUNCTION() void OnPhaseTimerFinished();

	UPROPERTY() TObjectPtr<UAbilityTask_WaitDelay> PhaseTimer;
	UPROPERTY() TObjectPtr<UAbilityTask_ApplyRootMotionConstantForce> StepTask;

	double ActivationTime = 0.0;
	double PhaseEndTime = 0.0;
	bool bResolved = false;
	bool bOpeningTagApplied = false;
};
