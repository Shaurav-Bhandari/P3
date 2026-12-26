#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Ga_DefenseOpening.generated.h"

struct FGameplayEventData;

/**
 * Passive, event-triggered. A successful DEFLECT against this character (weapon parry, two-handed parry, shield perfect block;
 * Event.Posture.Deflected, sent by the existing hit pipeline) grants State.Counter.Opening for the active defensive source's
 * OpeningDuration. The combat data then decides the follow-up: an entry node whose EntryRequirements need State.Counter.Opening
 * (a riposte, a shield bash...) lives in the attack set of the active configuration.
 *
 * It reuses the thrust counter's Opening tag and its asset tag family (Ability.Counter.*), so the existing rules apply unchanged:
 * an attack consumes it (CancelOnEntry already lists Ability.Counter), a posture break or stagger blow cancels it, and the tag
 * is removed in EndAbility on every path. Grant it in the startup abilities of the player. An ordinary BLOCK grants nothing.
 */
UCLASS()
class ANTATA_API UGa_DefenseOpening : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_DefenseOpening();

	/** Used for a character that has no loadout component (or a source with no configured duration). 0 = no opening. */
	UPROPERTY(EditDefaultsOnly, Category = "Opening", meta = (ClampMin = "0.0")) float FallbackOpeningDuration = 0.f;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UFUNCTION() void OnOpeningElapsed();
	bool bTagApplied = false;
};
