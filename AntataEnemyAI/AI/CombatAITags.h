#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Generic combat tags used by every NPC brain. Enemy-only tags (taunts) live in Enemy/EnemyAITags.h.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Pattern_Counter);    // pattern is a reaction to a target mistake / taken bait
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Pattern_Punish);     // pattern only legal in a punish context
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Data_PostureDamage); // SetByCaller on the posture GE (sibling of your TAG_Data_Damage)
