// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Core/CoreVerbTags.h"

namespace CoreVerbTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Hold,           "Ability.Time.Hold",           "Identity of the Hold verb (stasis bubble).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Redaction,      "Ability.Time.Redaction",      "Identity of the Redaction verb (self rewind).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Marginalia,     "Ability.Time.Marginalia",     "Identity of the Marginalia temporal echo verb.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Fold,           "Ability.Time.Fold",           "Identity of the Fold transposition verb.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Holding,          "State.Time.Holding",          "The caster's Hold field exists.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Redacting,        "State.Time.Redacting",        "The short window right after a Redaction rewind.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Casting,          "State.Time.Casting",          "A temporal verb is waiting out the low-Coherence activation delay; nothing is spent yet.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Marginalia,       "State.Time.Marginalia",       "The Marginalia echo is active.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Folding,          "State.Time.Folding",          "A Fold swap recovery window is active.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Disoriented,      "State.Combat.Disoriented",    "The target is temporarily disoriented after Fold.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_NoTranspose,      "State.Combat.NoTranspose",    "The actor cannot be transposed by Fold.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_AbilityActivated, "Event.Time.AbilityActivated", "A temporal verb started. InstigatorTags holds the verb's Ability.Time.* tag.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_RedactionCompleted, "Event.Time.RedactionCompleted", "A Redaction rewind happened. Magnitude = health restored. The scar is on the state history component.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_EchoExpired,      "Event.Time.EchoExpired",      "Marginalia echo survived for its full duration.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_EchoDestroyed,    "Event.Time.EchoDestroyed",    "Marginalia echo was destroyed before expiration.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_FoldCompleted,    "Event.Time.FoldCompleted",    "A Fold transposition completed.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Heal,             "Data.Time.Heal",              "SetByCaller: health to restore.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_DisorientSeconds,  "Data.Time.DisorientSeconds",  "SetByCaller: Fold disorientation duration.");
}