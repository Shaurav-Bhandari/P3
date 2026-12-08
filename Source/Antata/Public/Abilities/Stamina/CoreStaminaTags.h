// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include  "NativeGameplayTags.h"

namespace CoreStaminaTags
{
	// State
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Low);             // Below LowEnterFraction (until LowExitFraction)
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Exhausted);       // Hit exhaust threshold, not yet recovered
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_RegenBlocked);    // Regen paused (post-loss delay)
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_RegenSuppressed); // Regen paused (mode / state gating)
 
	// SetByCaller keys
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Cost);             // Instant spend amount (negative)
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_DrainPerSecond);   // Drain rate per second (negative); UGeMMC_StaminaDrain scales it by TickPeriod and TimeScale
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_RegenDelay);       // Regen delay duration (seconds)

}