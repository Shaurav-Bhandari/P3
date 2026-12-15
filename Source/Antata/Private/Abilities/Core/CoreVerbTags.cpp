// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Core/CoreVerbTags.h"

namespace CoreVerbTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Hold,           "Ability.Time.Hold",           "Identity of the Hold verb (stasis bubble).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Redaction,      "Ability.Time.Redaction",      "Identity of the Redaction verb (self rewind).");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Holding,          "State.Time.Holding",          "The caster's Hold field exists.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Redacting,        "State.Time.Redacting",        "The short window right after a Redaction rewind.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Casting,          "State.Time.Casting",          "A temporal verb is waiting out the low-Coherence activation delay; nothing is spent yet.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_AbilityActivated, "Event.Time.AbilityActivated", "A temporal verb started. InstigatorTags holds the verb's Ability.Time.* tag.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_RedactionCompleted, "Event.Time.RedactionCompleted", "A Redaction rewind happened. Magnitude = health restored. The scar is on the state history component.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Heal,             "Data.Time.Heal",              "SetByCaller: health to restore.");
}