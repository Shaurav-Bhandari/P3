// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/*
 * MODULE: combat meter tags
 *
 * Gameplay tags shared by the combat meter module (CombatMeterComponent, CombatMeterProfile, Ge_CombatEffects) and
 * by the combo ability that feeds it (Ga_ComboBase). Nothing here has logic.
 *
 * Design-document names, for orientation only: the "combat meter" is the Cadence system and the "boost state" is
 * Flow State. Code uses the generic names; these comments are where the design names live.
 */
namespace CoreCombatMeterTags
{
	// EVENTS: sent to the owner's ability system component with HandleGameplayEvent.
	// Combo ability -> meter component:
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_NodeStarted);     // an attack node began. Magnitude = node index, OptionalObject = attack set, InstigatorTags = the node's GrantedTags
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_HitConfirmed);    // an attack pulse hit a target. Same payload as NodeStarted, plus Target
	// Anything that ends an encounter -> meter component:
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_EncounterEnded);  // a combat encounter ended: the meter resets
	// Meter component -> anyone listening (UI, enemy AI, telemetry):
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_MeterChanged);    // the meter value changed. Magnitude = new value
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_BoostStarted);    // the boost state began. Magnitude = its duration in seconds
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_BoostEnded);      // the boost state expired or was removed

	// STATES
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Boosted);         // granted by UGe_CombatBoost while the boost lasts
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Finisher);        // put in an attack node's GrantedTags to mark that node as a finisher
}
