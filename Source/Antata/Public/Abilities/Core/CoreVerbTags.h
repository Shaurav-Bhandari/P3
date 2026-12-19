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
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Casting);   // waiting out the low-Coherence delay
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Marginalia);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Folding);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Disoriented);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_NoTranspose);

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AbilityActivated); // InstigatorTags holds the verb's Ability_* tag
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_RedactionCompleted); // a rewind happened. Magnitude = health restored. The scar is on the state history component
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_EchoExpired);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_EchoDestroyed);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_FoldCompleted);

	// SET BY CALLER
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Heal);        // health to restore
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_DisorientSeconds);
}