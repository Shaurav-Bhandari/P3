#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

DECLARE_LOG_CATEGORY_EXTERN(LogCombatLoadout, Log, All);

// Ability asset tags
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Equipment_Switch);          // all four switching abilities
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Ability_Counter_DefenseOpening);    // child of Ability.Counter: consumed by CancelOnEntry, cancelled by a break

// States. Grip/CombatDefense tags are DERIVED mirrors of UCombatLoadoutComponent state (the component is authoritative).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Defending);                   // held by Ga_Block for its whole lifetime (guard OR tap parry incl. recovery)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Equipment_Switching);         // held by the switching ability for its whole lifetime
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Grip_TwoHandMain);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_Grip_TwoHandOff);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_CombatDefense_WeaponParry);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_CombatDefense_TwoHandParry);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_State_CombatDefense_Shield);

// Event sent by the AnimNotify at the point where the equipment state may change
UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_Event_Equipment_Commit);
