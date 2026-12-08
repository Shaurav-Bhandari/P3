#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Counter);           // parent: every counter ability's asset tags sit under it
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Counter_Thrust);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Counter_Active);      // a counter ability is running (any phase)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Counter_Opening);     // a counter landed: the offensive follow-up window
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Counter_Success);     // sent to attacker and defender (hook FX / recoil in BP)
