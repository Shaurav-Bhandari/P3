// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/*
 * MODULE: combat profile tags
 *
 * What UCombatProfileComponent publishes about the player's combat habits, for an adaptive enemy AI to read.
 * Design-document name for that enemy: the Erratum. Nothing here has logic, and no AI is built on top of it yet.
 *
 *   Event_VerbOveruse         sent when one verb has been used too often in a short time. InstigatorTags = that verb's
 *                             Ability.Time.* tag, Magnitude = how many recent uses.
 *   Event_RhythmPredictable   the player's strike rhythm has become readable. Magnitude = predictability (0..1).
 *   Event_RhythmUnpredictable it is no longer readable. Magnitude = predictability.
 *   State_Predictable         held on the player while the rhythm is readable (the same fact as a tag, for AI that polls tags).
 *
 * Which enemy counter each one is meant to trigger (the enemy side is NOT built):
 *   overuse of Hold -> delayed verdict, Redaction -> scar snare, Marginalia -> mirror chorus, Fold -> closed margin,
 *   predictable rhythm -> off-beat.
 */
namespace CoreProfileTags
{
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_VerbOveruse);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_RhythmPredictable);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_RhythmUnpredictable);

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Predictable);
}
