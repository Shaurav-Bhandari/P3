#pragma once

#include "CoreMinimal.h"
#include "Abilities/Tasks/AbilityTask.h"
#include "AbilityTask_TrackTarget.generated.h"

/**
 * Turns the avatar's yaw toward Target at a capped rate between Start and End (seconds after activation).
 * Spawned per node by UGa_CombatCombo from FCombatTrackingSpec. Ends with the ability or when End is reached.
 */
UCLASS()
class ANTATA_API UAbilityTask_TrackTarget : public UAbilityTask
{
	GENERATED_BODY()
public:
	UAbilityTask_TrackTarget();

	static UAbilityTask_TrackTarget* TrackTarget(UGameplayAbility* OwningAbility, AActor* Target, float TurnRateDegPerSec, float Start, float End);

	virtual void Activate() override {}
	virtual void TickTask(float DeltaTime) override;

private:
	TWeakObjectPtr<AActor> Target;
	float TurnRate = 0.f;
	float Start = 0.f;
	float End = 0.f;
	float Elapsed = 0.f;
};
