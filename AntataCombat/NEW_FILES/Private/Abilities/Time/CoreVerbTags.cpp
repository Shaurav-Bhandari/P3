// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/CoreVerbTags.h"

namespace CoreVerbTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Hold,           "Ability.Time.Hold",           "Identity of the Hold verb (stasis bubble).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Redaction,      "Ability.Time.Redaction",      "Identity of the Redaction verb (self rewind).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Marginalia,     "Ability.Time.Marginalia",     "Identity of the Marginalia verb (temporal echo).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Fold,           "Ability.Time.Fold",           "Identity of the Fold verb (transposition).");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Holding,          "State.Time.Holding",          "The caster's Hold field exists.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Redacting,        "State.Time.Redacting",        "The short window right after a Redaction rewind.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Marginalia,       "State.Time.Marginalia",       "The caster's echo ability is running.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Folding,          "State.Time.Folding",          "The short window right after a Fold swap.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Disoriented,      "State.Combat.Disoriented",    "Just swapped by a Fold: its abilities and AI should hold off while this is present.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_NoTranspose,      "State.Combat.NoTranspose",    "Immune to Fold. Put it on bosses and anything that must never be swapped.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Casting,          "State.Time.Casting",          "A temporal verb is waiting out the low-Coherence activation delay; nothing is spent yet.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_AbilityActivated, "Event.Time.AbilityActivated", "A temporal verb started. InstigatorTags holds the verb's Ability.Time.* tag.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_FoldCompleted,    "Event.Time.FoldCompleted",    "A Fold swap happened. Target = the swapped enemy.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_EchoExpired,      "Event.Time.EchoExpired",      "The echo lived its full duration. Magnitude = Margin refunded.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_EchoDestroyed,    "Event.Time.EchoDestroyed",    "The echo was destroyed before its time ran out. Nothing is refunded.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_RedactionCompleted, "Event.Time.RedactionCompleted", "A Redaction rewind happened. Magnitude = health restored. The scar is on the state history component.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Heal,             "Data.Time.Heal",              "SetByCaller: health to restore.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_DisorientSeconds, "Data.Time.DisorientSeconds",  "SetByCaller: seconds of disorientation.");
}
