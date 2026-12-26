#pragma once

#include "CoreMinimal.h"
#include "Abilities/Counter/Ga_AttackCounter.h"
#include "Ga_ThrustCounter.generated.h"

/**
 * Answers EAttackClass::Thrust. Bind to its own input (it is not a block or a dodge).
 *
 * The movement: a committed step. Its direction is the movement input held at press (forward if none).
 * To counter, the step must actually carry the defender TOWARD the thrust's origin, inside the thrust corridor,
 * and the defender must be facing it. Stepping away or sideways does not counter: the thrust then either still hits
 * (normal hit) or misses because the defender left its volume (evasion), both handled by the normal pipeline.
 */
UCLASS()
class ANTATA_API UGa_ThrustCounter : public UGa_AttackCounter
{
	GENERATED_BODY()
public:
	UGa_ThrustCounter();

	/** The defender must be facing the attacker within this half-angle when the thrust lands (degrees). */
	UPROPERTY(EditDefaultsOnly, Category = "Counter|Thrust", meta = (ClampMin = "0.0", ClampMax = "180.0")) float FrontArcHalfAngle = 70.f;
	/** The step must have moved the defender at least this far (cm, horizontal) by the time the thrust lands. */
	UPROPERTY(EditDefaultsOnly, Category = "Counter|Thrust", meta = (ClampMin = "1.0")) float MinStepDistance = 25.f;
	/** Max angle (degrees) between the step's actual displacement and the direction to the attacker. */
	UPROPERTY(EditDefaultsOnly, Category = "Counter|Thrust", meta = (ClampMin = "0.0", ClampMax = "180.0")) float MaxStepAngle = 55.f;

protected:
	virtual FVector ComputeStepDirection() const override;
	virtual bool ValidateCounter(const UAbilitySystemComponent* Attacker) const override;
};
