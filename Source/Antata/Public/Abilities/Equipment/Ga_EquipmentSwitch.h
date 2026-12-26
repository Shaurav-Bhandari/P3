#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Abilities/Equipment/CombatEquipmentTypes.h"
#include "Ga_EquipmentSwitch.generated.h"

class UAnimMontage;
class UCombatLoadoutComponent;
struct FGameplayEventData;

/**
 * Shared lifecycle of every equipment switch:
 *   validate -> begin transition -> play montage -> (Event.Equipment.Commit notify) -> atomic commit -> finish montage -> end.
 * Nothing changes (meshes, grip, tags, defense source) before the commit point. Failure paths:
 *   - montage interrupted before the commit   -> nothing changed, ability ends cancelled
 *   - notify missing                          -> commits when the montage ends (bCommitIfNotifyMissing) or after MaxDuration
 *   - no montage at all                       -> commits immediately (logged)
 *   - cancelled by a posture break            -> if not yet committed nothing changed; if committed the state is already consistent
 * Subclasses only choose the Operation. Give each one its own InputTag (UAntataGameplayAbilityBase::InputTag) in a Blueprint child
 * or leave it to your input layer to map the action to the ability class.
 */
UCLASS(Abstract)
class ANTATA_API UGa_EquipmentSwitch : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_EquipmentSwitch();

	/** Used when the item data supplies no montage for this transition. */
	UPROPERTY(EditDefaultsOnly, Category = "Equipment") TObjectPtr<UAnimMontage> FallbackMontage;
	/** If the montage finishes without the Equipment Commit notify firing, commit anyway (true) or abort (false). */
	UPROPERTY(EditDefaultsOnly, Category = "Equipment") bool bCommitIfNotifyMissing = true;
	/** Hard cap on the whole transition (safety net against a montage that never reports). */
	UPROPERTY(EditDefaultsOnly, Category = "Equipment", meta = (ClampMin = "0.1")) float MaxDuration = 3.f;

protected:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Set by the concrete subclasses in their constructors. */
	ECombatSwitchOp Operation = ECombatSwitchOp::CycleMainHand;

private:
	bool ValidateOperation(const UCombatLoadoutComponent& Loadout) const;
	void TryCommit();

	UFUNCTION() void OnCommitEvent(FGameplayEventData Payload);
	UFUNCTION() void OnMontageFinished();
	UFUNCTION() void OnMontageInterrupted();
	UFUNCTION() void OnTimeout();

	TWeakObjectPtr<UCombatLoadoutComponent> ActiveLoadout;
	bool bTransitionOpen = false;
	bool bCommitAttempted = false;
	bool bCommitSucceeded = false;
};

UCLASS() class ANTATA_API UGa_CycleMainHand : public UGa_EquipmentSwitch { GENERATED_BODY() public: UGa_CycleMainHand(); };
UCLASS() class ANTATA_API UGa_CycleOffHand : public UGa_EquipmentSwitch { GENERATED_BODY() public: UGa_CycleOffHand(); };
UCLASS() class ANTATA_API UGa_ToggleTwoHandMain : public UGa_EquipmentSwitch { GENERATED_BODY() public: UGa_ToggleTwoHandMain(); };
UCLASS() class ANTATA_API UGa_ToggleTwoHandOff : public UGa_EquipmentSwitch { GENERATED_BODY() public: UGa_ToggleTwoHandOff(); };
