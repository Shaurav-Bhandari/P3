// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/*
 * MODULE: combat state tags
 *
 * Tags for the evade abilities (dodge, duck), the vault interaction, damage negation and target filtering.
 * Nothing here has logic. Who uses what:
 *   Ga_Evade                : grants Dodging / Ducking / Vaulting, applies Invulnerable, sends VaultSuccess
 *   GlobalAttributeSet      : reads Invulnerable, Ducking and Damage.High to decide whether damage is ignored
 *   NS_CombatTargeting      : reads Echo to leave the player's own echo out of "valid enemy"
 *   UCombatMeterComponent   : can turn VaultSuccess into meter points through a profile entry
 */
namespace CoreCombatStateTags
{
	// STATES (held on the owner's ability system component)
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dodging);       // for the whole dodge ability
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Ducking);       // for the whole duck ability: high attacks are ignored
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);  // a timed window: all incoming damage is ignored
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Vaulting);      // a dodge has passed through at least one enemy
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Echo);          // put on the player's temporal echo (granted when the echo exists)

	// EVENTS
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_VaultSuccess);  // a dodge passed through an enemy. Target = that enemy

	// DAMAGE KIND: put this in the asset tags of an enemy damage effect to mark it as a high attack
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_High);

	// SET BY CALLER
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_InvulnerableSeconds); // length of the invulnerability window
}
