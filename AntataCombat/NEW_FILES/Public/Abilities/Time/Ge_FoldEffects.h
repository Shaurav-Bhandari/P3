// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "Ge_FoldEffects.generated.h"

/**
 * MODULE: fold effects
 *
 * One effect: the disorientation a swapped enemy suffers. It only grants a tag for a while; it changes no AI variable and
 * no attribute. What "disoriented" MEANS is up to the enemy side, which reads State.Combat.Disoriented:
 *  - put the tag in the ActivationBlockedTags of the enemy's abilities so it cannot start new ones while disoriented, and/or
 *  - read it in the enemy's AI (behavior tree decorator, or a GAS tag-changed callback).
 * Fold also cancels the target's running attacks when the swap happens (see UGa_Fold::CancelTargetAbilityTags).
 */

/** HasDuration (SetByCaller Data.Time.DisorientSeconds). Grants State.Combat.Disoriented. Expires on its own. */
UCLASS()
class ANTATA_API UGe_Disoriented : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGe_Disoriented();
};
