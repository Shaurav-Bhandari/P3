#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

DECLARE_LOG_CATEGORY_EXTERN(LogPosture, Log, All);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Block);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_PostureBreak);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Deathblow);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_StaggerBlow); // current name for Ga_StaggerBlow
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Blocking);        // while block is held
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Deflecting);      // first moments of a block (the perfect-guard window)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_PostureBroken);   // staggered, deathblow-able (replicated, see Ga_PostureBreak)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Posture_Broken);  // attribute set -> owner: bar filled
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Posture_Deflected); // sent to both fighters (hook sparks/sfx in BP)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Posture_Blocked);   // sent to both fighters
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Data_PostureDamage);