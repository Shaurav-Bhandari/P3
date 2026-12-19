// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/CoreVerbCueTags.h"

namespace CoreVerbCueTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Casting,              "GameplayCue.Time.Casting",              "Persistent: a verb is waiting out the low-Coherence delay.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Denied,               "GameplayCue.Time.Denied",               "Execute: a verb failed after it started.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hold,                 "GameplayCue.Time.Hold",                 "Persistent: the Hold field exists. RawMagnitude = its radius.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Redaction_Depart,     "GameplayCue.Time.Redaction.Depart",     "Execute: where the caster was when it rewound (the scar).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Redaction_Arrive,     "GameplayCue.Time.Redaction.Arrive",     "Execute: where the caster landed. RawMagnitude = health restored.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Marginalia_Spawn,     "GameplayCue.Time.Marginalia.Spawn",     "Execute: the echo appears.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Echo,                 "GameplayCue.Time.Echo",                 "Persistent, on the echo: for as long as it exists.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Marginalia_Expire,    "GameplayCue.Time.Marginalia.Expire",    "Execute: the echo lived its full time. RawMagnitude = Margin refunded.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Marginalia_Destroyed, "GameplayCue.Time.Marginalia.Destroyed", "Execute: the echo was destroyed early.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Fold_Swap,            "GameplayCue.Time.Fold.Swap",            "Execute: at each actor's old spot, twice per swap.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Fold_Disoriented,     "GameplayCue.Time.Fold.Disoriented",     "Execute: on the swapped enemy. RawMagnitude = disorientation seconds.");
}
