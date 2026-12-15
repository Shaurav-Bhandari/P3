#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Enemy-only tags (taunts). Generic combat tags live in AI/CombatAITags.h.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Taunt);     // asset tag on GA_EnemyTaunt
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Taunting);    // owned while the taunt GA runs
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Cue_Enemy_Taunt);   // GameplayCue executed on taunt start
