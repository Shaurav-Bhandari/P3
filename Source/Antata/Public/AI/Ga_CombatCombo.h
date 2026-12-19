#pragma once

#include "CoreMinimal.h"
#include "Abilities/Combat/Ga_ComboBase.h"
#include "Ga_CombatCombo.generated.h"

class UAbilityTask;
class UCombatMovesetData;

/**
 * NPC flavour of your combo GA (enemy, ally, neutral: anything driven by a UCombatBrain).
 * Same graph and node logic; this class EXECUTES the combat metadata:
 *  - AttackSet comes from the brain's UCombatMovesetData (set via SetMoveset) - no duplicate in the GA BP.
 *  - Per node (OnNodeStarted): target tracking (task) and root-motion movement (task) from FCombatMoveSpec.
 *  - Per hit (OnHitTarget): optional posture damage GE (SetByCaller Data.PostureDamage) + report to the brain.
 *  - AI "presses" attack via AdvanceFromAI() (needs RequestAdvance() in UGa_ComboBase, see README).
 *  - Stamina is free for NPCs (override CanAffordNode/PayNodeCost in a subclass if an archetype should pay).
 * Subclass in BP only for per-enemy GA defaults (DamageEffectClass, TraceChannel). Subclass in C++ for new node behaviour.
 */
UCLASS()
class ANTATA_API UGa_CombatCombo : public UGa_ComboBase
{
	GENERATED_BODY()
public:
	UGa_CombatCombo();

	/** Called by the brain on grant/swap. Replaces AttackSet and per-node metadata. Do not call while active. */
	void SetMoveset(UCombatMovesetData* InMoveset);
	UCombatMovesetData* GetMoveset() const { return Moveset; }

	int32 GetNodeIndex() const { return GetCurrentNode(); }
	void AdvanceFromAI() { RequestAdvance(); }

protected:
	virtual bool CanAffordNode(const FAttackNode& Node, const UAbilitySystemComponent* ASC) const override { return true; }
	virtual void PayNodeCost(const FAttackNode& Node) override {}
	virtual void OnNodeStarted(int32 NodeIndex, const FAttackNode& Node) override;
	virtual void OnHitTarget(const FAttackNode& Node, UAbilitySystemComponent* TargetASC, const FHitResult& Hit, float Scale) override;

private:
	void EndNodeTasks();
	UFUNCTION() void StartPendingMove();

	UPROPERTY(Transient) TObjectPtr<UCombatMovesetData> Moveset;

	TWeakObjectPtr<UAbilityTask> TrackTask;
	TWeakObjectPtr<UAbilityTask> MoveDelayTask;
	TWeakObjectPtr<UAbilityTask> MoveTask;

	FVector PendingMoveDir = FVector::ZeroVector;
	float PendingMoveStrength = 0.f;
	float PendingMoveDuration = 0.f;
};
