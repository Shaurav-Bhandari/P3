#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Abilities/Equipment/CombatEquipmentTypes.h"   // FCombatDefenseConfig
#include "Ga_Block.generated.h"

/**
 * The guard input. What it DOES depends on the active defensive source, which the character's UCombatLoadoutComponent resolves
 * in one place (this ability never inspects equipment or grip itself):
 *   - Shield:                       sustained guard until released; the first DeflectWindow is a perfect block.
 *   - Weapon parry / two-hand parry: a single timed parry (DeflectWindow) followed by RecoveryDuration, with no sustained guard.
 *   - No defensive source (empty hands, no defense configured): the ability cannot activate.
 * A character WITHOUT a loadout component (enemies) keeps the original behaviour: sustained guard with this class's DeflectWindow.
 *
 * Guard-cancel: may start during attack RECOVERY (State.Attack.Cancelable open) and cancels that attack; never during active frames.
 * The deflect/block tags are loose tags managed here and removed on every end path. A successful deflect grants the follow-up
 * Opening through UGa_DefenseOpening, not through this class.
 */
UCLASS()
class ANTATA_API UGa_Block : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_Block();

	/** Only used when the character has no loadout component: deflect window of the legacy sustained guard. */
	UPROPERTY(EditDefaultsOnly, Category = "Block") float DeflectWindow = 0.2f;

protected:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UFUNCTION() void OnDeflectWindowEnd();
	UFUNCTION() void OnInputReleased(float TimeHeld);
	UFUNCTION() void OnParryFinished();
	void RemoveGuardTags();

	/** Snapshot of the defensive source taken at activation: an equipment change mid-guard cannot alter a running guard. */
	FCombatDefenseConfig ActiveDefense;
	bool bDeflectTagApplied = false;
	bool bBlockTagApplied = false;
};
