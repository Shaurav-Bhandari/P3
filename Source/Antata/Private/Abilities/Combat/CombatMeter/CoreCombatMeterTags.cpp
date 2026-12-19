// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/CombatMeter/CoreCombatMeterTags.h"

namespace CoreCombatMeterTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_NodeStarted,    "Event.Combat.NodeStarted",    "An attack node started. Magnitude = node index; OptionalObject = attack set; InstigatorTags = the node's GrantedTags.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_HitConfirmed,   "Event.Combat.HitConfirmed",   "An attack pulse hit a target. Same payload as NodeStarted, plus Target.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_EncounterEnded, "Event.Combat.EncounterEnded", "Send to the player's ASC when a combat encounter ends; the combat meter resets.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_MeterChanged,   "Event.Combat.MeterChanged",   "The combat meter value changed. Magnitude = the new value.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_BoostStarted,   "Event.Combat.BoostStarted",   "The boost state began. Magnitude = its duration in seconds.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_BoostEnded,     "Event.Combat.BoostEnded",     "The boost state ended (expired or removed).");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Boosted,        "State.Combat.Boosted",        "Owner is in the boost state.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Finisher,       "State.Combat.Finisher",       "Marks an attack node as a finisher (put in the node's GrantedTags).");
}
