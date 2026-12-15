// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/*
 * MODULE: verb cue tags (presentation hooks)
 *
 * Gameplay cue tags for the temporal verbs. A cue is pure presentation (particles, sound, camera, screen effects): the C++
 * abilities only SAY that something happened, through VerbCues (NS_VerbCues.h). What it looks like is made in the editor,
 * with one Gameplay Cue Notify asset per tag below. No gameplay logic depends on a cue, so a missing asset is harmless.
 *
 * Two kinds:
 *   EXECUTE    : a one-shot at a place. Use a GameplayCueNotify_Static (or Burst).
 *   PERSISTENT : starts and stops with something. Use a GameplayCueNotify_Actor (or Looping). Added once, removed when it ends.
 *
 * Parameters every cue receives: Location (where), Instigator (the caster, or the echo for echo cues), RawMagnitude (below).
 *
 *   Cue                            Kind        When / where                               RawMagnitude
 *   GameplayCue.Time.Casting       persistent  on the caster while a verb waits out        0
 *                                              the low-Coherence delay
 *   GameplayCue.Time.Denied        execute     a verb failed after it started             0
 *                                              (caster's location)
 *   GameplayCue.Time.Hold          persistent  on the caster while the Hold field lasts   field radius
 *   GameplayCue.Time.Redaction.Depart  execute where the caster was when it rewound        0 (leave a scar here)
 *   GameplayCue.Time.Redaction.Arrive  execute where it landed                             health restored
 *   GameplayCue.Time.Marginalia.Spawn      execute the echo appears                        0
 *   GameplayCue.Time.Echo          persistent  on the echo for as long as it exists        0
 *   GameplayCue.Time.Marginalia.Expire     execute the echo lived its full time            Margin refunded
 *   GameplayCue.Time.Marginalia.Destroyed  execute the echo was destroyed early            0
 *   GameplayCue.Time.Fold.Swap     execute     at each actor's old spot (twice per swap)   0
 *   GameplayCue.Time.Fold.Disoriented  execute on the swapped enemy                        disorientation seconds
 *
 * (Design-document names: Hold, Redaction, Marginalia and Fold are the four temporal verbs.)
 */
namespace CoreVerbCueTags
{
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Casting);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Denied);

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hold);

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Redaction_Depart);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Redaction_Arrive);

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Marginalia_Spawn);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Echo);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Marginalia_Expire);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Marginalia_Destroyed);

	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Fold_Swap);
	ANTATA_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Fold_Disoriented);
}
