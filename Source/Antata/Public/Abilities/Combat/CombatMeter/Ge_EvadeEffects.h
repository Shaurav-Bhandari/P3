// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "Ge_EvadeEffects.generated.h"

/*
 * MODULE: evade effects
 *
 * One effect: a timed invulnerability window. The evade abilities apply it and remove it when they end, so it can
 * never outlive the ability that created it. GlobalAttributeSet ignores damage while the owner carries the tag.
 */

/**
 * HasDuration (SetByCaller Data.Combat.InvulnerableSeconds). Grants State.Combat.Invulnerable.
 * The effect expires on its own when the window is over, or earlier if the ability removes it.
 */
UCLASS()
class ANTATA_API UGe_Invulnerability : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGe_Invulnerability();
};
