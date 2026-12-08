// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

/**
 * What KIND of attack a node is. Authored on FAttackNode (attack data), never inferred from montage names,
 * notifies or animation state. The hit pipeline hands this to the posture library, which asks the defender
 * whether it has an active counter for that class (see UGa_AttackCounterBase).
 *
 * Adding a class: append a value, author it on nodes, and add a counter by subclassing UGa_AttackCounterBase.
 * A class with no counter behaves exactly like Normal in the hit pipeline (Sweep and Grab today).
 */
UENUM(BlueprintType)
enum class EAttackClass : uint8
{
	Normal UMETA(DisplayName = "Normal"),
	Thrust UMETA(DisplayName = "Thrust"),
	Sweep  UMETA(DisplayName = "Sweep"),
	Grab   UMETA(DisplayName = "Grab"),
	// Append new classes below this line.
};