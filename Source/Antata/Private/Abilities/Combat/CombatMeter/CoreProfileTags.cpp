// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Combat/CombatMeter/CoreProfileTags.h"

namespace CoreProfileTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_VerbOveruse,         "Event.Profile.VerbOveruse",         "One temporal verb was used too often in a short time. InstigatorTags = the verb's Ability.Time.* tag; Magnitude = recent uses.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_RhythmPredictable,   "Event.Profile.RhythmPredictable",   "The player's strike rhythm became readable. Magnitude = predictability (0..1).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_RhythmUnpredictable, "Event.Profile.RhythmUnpredictable", "The player's strike rhythm is no longer readable. Magnitude = predictability.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Predictable,         "State.Combat.Predictable",          "Held on the player while their strike rhythm is readable.");
}
