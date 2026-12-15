// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/EngineTypes.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_Fold.generated.h"

class ACharacter;
class UAbilityTask_WaitDelay;

/**
 * FOLD (Verb IV, transposition): the caster and an enemy exchange positions. The enemy is disoriented for a moment.
 * Use it to bypass a guard, escape a trap, or end up behind an enemy.
 *
 * Choosing the enemy: the best valid enemy in front of the caster (CombatTargeting::FindBestEnemyInCone: closer and more
 * centered wins). Every rule below is checked while choosing, so only an enemy that can really be swapped is ever picked.
 *
 * A swap is allowed only if ALL of these hold (UGa_Fold::CanFoldWith):
 *  - the target is a valid enemy (CombatTargeting::IsValidEnemyTarget: alive, has an ASC, not the echo, not the caster);
 *  - the target is a Character in an allowed movement mode (AllowedTargetMovementModes);
 *  - the target has none of TargetBlockedTags (by default State.Combat.NoTranspose, for bosses and anything immune);
 *  - the flat distance is between MinRange and MaxRange;
 *  - BOTH destinations are free of blocking collision for the capsule that will stand there (each actor ignored for the
 *    other's test, since they trade places). Nothing is ever teleported into an invalid space.
 * The caster cannot start Fold while in a state listed in ActivationBlockedTags (by default dodging).
 *
 * Cost: ONE cost effect on the ability asset (Margin -30). Cooldown (7 s) is a cooldown effect on the asset.
 * Everything is validated BEFORE the cost is committed, so a swap that cannot happen costs nothing.
 *
 * What happens: both actors move (feet-to-feet, so different capsule heights are handled) and stop; the target's abilities
 * matching CancelTargetAbilityTags (by default attacks) are cancelled; the target gets UGe_Disoriented (0.5 s of
 * State.Combat.Disoriented); the caster turns to face the target. The enemy's own abilities and AI decide what
 * "disoriented" means: nothing is written to any AI variable.
 *
 * Below the Coherence threshold the verb waits longer to start (TemporalResources::GetCastDelay) on the world clock,
 * holding State.Time.Casting and spending nothing; the target is chosen after the wait, so a target that moved or died
 * during it is handled. Cancelling during the wait costs nothing.
 *
 * Events: Event.Time.AbilityActivated and Event.Time.FoldCompleted (Target = the swapped enemy).
 */
UCLASS()
class ANTATA_API UGa_Fold : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()

public:
	UGa_Fold();

protected:
	/** Farthest flat distance to a target. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold|Targeting", meta = (ClampMin = "1.0")) float MaxRange = 900.f;

	/** Closest flat distance to a target. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold|Targeting", meta = (ClampMin = "0.0")) float MinRange = 50.f;

	/** Half-angle of the cone in front of the caster in which a target is looked for. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold|Targeting", meta = (ClampMin = "1.0", ClampMax = "180.0")) float ConeHalfAngle = 60.f;

	/** Channel used to find targets and to test the destinations. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold|Targeting") TEnumAsByte<ECollisionChannel> CollisionChannel = ECC_Pawn;

	/** A target carrying any of these cannot be swapped. Add the tags of states that must not be interrupted (for example a posture break). */
	UPROPERTY(EditDefaultsOnly, Category = "Fold|Targeting") FGameplayTagContainer TargetBlockedTags;

	/** Movement modes a target may be in. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold|Targeting") TArray<TEnumAsByte<EMovementMode>> AllowedTargetMovementModes;

	/** How long the swapped enemy is disoriented. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold", meta = (ClampMin = "0.0")) float DisorientSeconds = 0.5f;

	/** The target's running abilities with one of these ability tags are cancelled by the swap (default: attacks). Empty = cancel nothing. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold") FGameplayTagContainer CancelTargetAbilityTags;

	/** After the swap the caster turns to face the swapped enemy. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold") bool bFaceTargetAfterSwap = true;

	/** How long State.Time.Folding is held after the swap (a window for effects and enemy reactions). 0 = none. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold", meta = (ClampMin = "0.0")) float RecoverySeconds = 0.2f;

	/** Extra activation seconds at 0 Coherence (falls to 0 at the Coherence threshold). 0 = no delay. */
	UPROPERTY(EditDefaultsOnly, Category = "Fold|Coherence", meta = (ClampMin = "0.0")) float MaxLowCoherenceDelay = 0.6f;

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	/** The best swappable enemy right now, or null. Every swap rule is applied. */
	AActor* ChooseTarget(const ACharacter* Caster) const;

	/** Every rule that decides whether Caster and Foe may swap. */
	bool CanFoldWith(const ACharacter* Caster, const ACharacter* Foe) const;

	/** Whether Mover's capsule would stand free at Other's spot (feet to feet), ignoring both actors. */
	bool IsDestinationFree(const ACharacter* Mover, const ACharacter* Other) const;

	/** Where Mover's capsule centre goes if it takes Other's place (feet to feet). */
	static FVector ComputeDestination(const ACharacter* Mover, const ACharacter* Other);

	/** Chooses the target, validates, commits the cost, swaps, applies the disorientation, sends the events. Ends the ability on failure. */
	void PerformFold();

	UFUNCTION() void OnCastDelayFinished();
	UFUNCTION() void OnRecoveryFinished();

	void RemoveCastTag();
	void RemoveFoldingTag();

	UPROPERTY() TObjectPtr<UAbilityTask_WaitDelay> CastDelayTask;
	UPROPERTY() TObjectPtr<UAbilityTask_WaitDelay> RecoveryTask;
	bool bCastTagApplied = false;
	bool bFoldingTagApplied = false;
};
