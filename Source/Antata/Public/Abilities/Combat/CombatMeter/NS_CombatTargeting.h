// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

class AActor;

/**
 * MODULE: combat targeting
 *
 * The one place that decides who counts as an enemy for combat abilities, so Vault (dodge), Fold and any later
 * ability agree. It only answers "is this a valid enemy". Distance, line of sight and collision at a destination
 * belong to the ability that needs them.
 */
namespace CombatTargeting
{
	/**
	 * Both actors valid, not the same actor, the target has an ability system component, is alive (Health above 0)
	 * and is not the player's temporal echo (State.Combat.Echo).
	 * Teams are not modeled yet (no faction data exists): every living, non-echo actor with an ASC counts.
	 */
	ANTATA_API bool IsValidEnemyTarget(const AActor* Source, const AActor* Target);

	/**
	 * The best valid enemy in front of Source: within MaxRange and inside a cone of HalfAngleDegrees around the actor's
	 * forward direction, that also passes Filter (the caller's own extra rules). Closer and more centered is better.
	 * Null if there is none. Used by Fold; any ability that needs "the enemy in front of me" can reuse it.
	 */
	ANTATA_API AActor* FindBestEnemyInCone(const AActor* Source, float MaxRange, float HalfAngleDegrees, ECollisionChannel Channel, TFunctionRef<bool(const AActor*)> Filter);
}
