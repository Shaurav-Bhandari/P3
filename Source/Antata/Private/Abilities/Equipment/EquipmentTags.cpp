#include "Abilities/Equipment/EquipmentTags.h"

DEFINE_LOG_CATEGORY(LogCombatLoadout);

UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Equipment_Switch,        "Ability.Equipment.Switch");
UE_DEFINE_GAMEPLAY_TAG(TAG_Ability_Counter_DefenseOpening,  "Ability.Counter.DefenseOpening");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Defending,                "State.Defending");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Equipment_Switching,       "State.Equipment.Switching");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Grip_TwoHandMain,          "State.Grip.TwoHandMain");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_Grip_TwoHandOff,           "State.Grip.TwoHandOff");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_CombatDefense_WeaponParry, "State.CombatDefense.WeaponParry");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_CombatDefense_TwoHandParry,"State.CombatDefense.TwoHandParry");
UE_DEFINE_GAMEPLAY_TAG(TAG_State_CombatDefense_Shield,      "State.CombatDefense.Shield");
UE_DEFINE_GAMEPLAY_TAG(TAG_Event_Equipment_Commit,          "Event.Equipment.Commit");
