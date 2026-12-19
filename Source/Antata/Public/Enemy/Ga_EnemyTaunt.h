#pragma once

#include "CoreMinimal.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "GameplayEffectTypes.h"
#include "Ga_EnemyTaunt.generated.h"

class UEnemyBrain;

/**
 * Plays the taunt chosen by UEnemyBrain (montage, bark, GameplayCue, optional self-buff).
 * The brain stores the chosen FTauntEntry; this GA only performs it. One BP subclass, set as
 * UEnemyTauntSet::AbilityClass.
 */
UCLASS()
class ANTATA_API UGa_EnemyTaunt : public UAntataGameplayAbilityBase
{
	GENERATED_BODY()
public:
	UGa_EnemyTaunt();

protected:
	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UFUNCTION() void OnMontageDone();
	UFUNCTION() void OnMontageCancelled();

	FActiveGameplayEffectHandle BuffHandle;
	bool bRemoveBuffOnEnd = false;
};
