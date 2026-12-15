// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/*
 * MODULE: temporal verb tags
 *
 * Tags shared by the four temporal verbs (Hold, Redaction, Marginalia, Fold). Nothing here has logic.
 * Each verb adds its own identity and state tag here when it is built; Hold is the first.
 *
 *   Ability_*            : identity of a verb. Put it in that ability's asset tags too (in the Blueprint child), and it is
 *                          also sent inside Event.Time.AbilityActivated so listeners (enemy AI) can tell which verb ran.
 *   State_*              : held on the caster while the verb is active.
 *   State_Casting        : the caster is waiting out the low-Coherence activation delay. Nothing has been spent yet.
 *   Event_AbilityActivated: sent to the caster's ASC once a verb has really started (cost committed, effect created).
 */
namespace CoreVerbTags
{
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Hold);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Redaction);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Marginalia);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Fold);

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Holding);   // for as long as the Hold field exists
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Redacting); // the short window right after a rewind
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Marginalia); // for as long as the echo ability runs
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Folding);    // the short window right after a swap

	// Crowd control and immunity used by Fold. The enemy side reads them: put State_Disoriented in the blocked tags of enemy
	// abilities (or read it in its AI), and put State_NoTranspose on anything that must never be swapped (bosses, huge enemies).
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Disoriented);   // a target that has just been swapped
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_NoTranspose);   // immune to Fold
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Casting);   // waiting out the low-Coherence delay

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AbilityActivated); // InstigatorTags holds the verb's Ability_* tag
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_FoldCompleted); // a swap happened. Target = the swapped enemy
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_EchoExpired);   // the echo lived its full duration. Magnitude = Margin refunded
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_EchoDestroyed); // the echo was destroyed early. Nothing refunded
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_RedactionCompleted); // a rewind happened. Magnitude = health restored. The scar is on the state history component

	// SET BY CALLER
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Heal);        // health to restore
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_DisorientSeconds); // length of the disorientation
}
