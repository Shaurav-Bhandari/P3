#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "Ge_Movement.generated.h"

/** Infinite MoveSpeed multiplier, removed by the ability's active-effect handle. */
UCLASS()
class ANTATA_API UGe_MoveSpeedMultiplier : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGe_MoveSpeedMultiplier();
};
